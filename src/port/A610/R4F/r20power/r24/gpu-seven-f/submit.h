#pragma once
/* Three-phase self-test. The backend owns MMIO and firmware.
 * Only call on an exclusively owned, already coherent ring. Callers
 * must quarantine on any failure, including a partially posted WPTR. */
struct cp_sample {
 uint32_t rp,wp,fault,idle,seen,fence;
};
struct cp_backend {
 void *arg;
 int (*gate)(void *,uint64_t); /* live power, authenticated firmware, private route */
 int (*sample)(void *,struct cp_sample *); /* coherent read including scratch */
 int (*publish)(void *,uint32_t); /* flush and advance, once per phase */
 int (*wait_one)(void *); /* bounded deadline */
};
static int cp_checked_post(struct bridge_slot *s,const struct cp_backend *b,
 const uint32_t *ring,size_t n,uint64_t epoch){
 if(!s||!b||!b->gate||!b->sample||!b->publish||!b->wait_one||!ring||
    n!=A610_RING_WORDS||!epoch||s->receipt_epoch!=epoch||s->kind!=FENCED_JOB||
    !bank_valid(s,epoch,s->bank.lo,s->bank.hi)||s->offer.phase!=ACCEPTED||
    s->result||s->ack||s->completion||s->seen||s->fence||s->read_ptr||
    s->write_ptr||s->fault||s->issued!=bridge_cookie(epoch))return 0;
 uint32_t exact[19]={0},ib[B_WORDS]={0};
 if(!a610_init_packet(exact,9)||!b_plan(exact+9,ib,s->issued))return 0;
 struct cp_sample q={0};
 if(!b->gate(b->arg,epoch)||!b->sample(b->arg,&q)||q.rp||q.wp||q.fault||
    q.idle!=1||q.seen||q.fence)return 0;
 for(unsigned pass=0;pass<3;pass++){
  unsigned end=pass==0?9:pass==1?11:19;
  if(!b->gate(b->arg,epoch)||!b_intact(ring)||memcmp(ring,exact,sizeof exact)||memcmp(ring+B_IB,ib,sizeof ib))return 0;
  s->write_ptr=end; /* consume token before attempted publication */
  if(!b->publish(b->arg,end))return 0;
  unsigned last=pass==0?0:pass==1?9:11,done=0;
  for(unsigned k=0;k<4096;k++){
   q=(struct cp_sample){0};
   if(!b->gate(b->arg,epoch)||!b->sample(b->arg,&q)||q.wp!=end||
      q.rp<last||q.rp>end||q.fault||q.idle>1)return 0;
   last=q.rp;
   if(pass<2&&(q.seen||q.fence))return 0;
   if((q.seen&&q.seen!=s->issued)||(q.fence&&q.fence!=~s->issued))return 0;
   if(q.rp==end&&q.idle&&(pass<2||a610_fence_done(q.rp,end,q.fault,s->issued,q.seen,q.fence))){
    done=1;break;
   }
   if(!b->wait_one(b->arg))return 0;
  }
  if(!done)return 0;
 }
 if(!b->gate(b->arg,epoch))return 0;
 s->read_ptr=q.rp;s->seen=q.seen;s->fence=q.fence;
 s->completion=FENCE_SEEN; /* separate teardown must prove the remaining four flags */
 return 1;
}
