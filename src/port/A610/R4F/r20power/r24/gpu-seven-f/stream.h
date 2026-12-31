#pragma once
/* Single serialized display worker. Bind only after the initial row proof
 * and before releasing its private domain. No pointer received from userspace.
 * Hardware callbacks MUST validate ownership and apply DMA barriers.
 * On failure the entire reservation stays wired until external drain. */
struct stream_ops {
 void *ctx;
 int (*live)(void *,uint64_t,const struct ui_space *);
 int (*sync_out)(void *,struct ui_space *,unsigned,unsigned);
 int (*publish)(void *,unsigned);
 int (*sample)(void *,struct cp_sample *);
 int (*wait)(void *);
 int (*sync_in)(void *,struct ui_space *);
 int (*present)(void *,unsigned,const uint32_t *,unsigned);
};
struct stream {
 struct ui_space *mem;
 struct stream_ops b;
 uint64_t epoch;
 unsigned head,token,quarantined;
};
static int stream_live(struct stream *s){
 return !s->quarantined && s->b.live(s->b.ctx,s->epoch,s->mem);
}
static int stream_job(void *ptr,const uint32_t *ib,unsigned n,unsigned id){
 struct stream *s=ptr;struct ui_space *m=s->mem;struct stream_ops *b=&s->b;
 struct cp_sample q={0};
 uint32_t exact[B_WORDS],stub[B_WORDS],primary[10];
 unsigned from=s->head;
 if(n!=B_WORDS||!ib||!id||id!=s->token||!strip_plan(exact,id)||memcmp(exact,ib,sizeof exact)||
    !b_plan(primary,stub,id)||!stream_live(s)||!b->sample(b->ctx,&q)||q.idle!=1||q.fault||
    q.rp!=from||q.wp!=from||from>=A610_RING_WORDS)return 0;
 /* Initial head=19. Pad five words at 8187 once; subsequent heads are
  * divisible by 8. A packet never straddles the physical ring boundary. */
 unsigned at=from;
 if(at+8>A610_RING_WORDS){
  if(at!=8187)return 0;
  m->ring[at]=a610_type7(0x10,4);
  for(unsigned i=1;i<5;i++)m->ring[at+i]=0;
  at=0;
 }
 unsigned end=(at+8)%A610_RING_WORDS;
 primary[4]=UI_IB_VA;
 memcpy(m->ring+at,primary+2,8*4);
 memcpy(m->indirect,exact,sizeof exact);
 memset(m->scratch,0,sizeof m->scratch);
 ++s->token; /* consumed even on ambiguous publication */
 if(!b->sync_out(b->ctx,m,from,end)||!stream_live(s)||!b->publish(b->ctx,end))return 0;
 unsigned last=0,dist=(end+A610_RING_WORDS-from)%A610_RING_WORDS;
 for(unsigned poll=0;poll<4096;poll++){
  if(!stream_live(s)||!b->sample(b->ctx,&q)||q.wp!=end||q.rp>=A610_RING_WORDS||q.fault||q.idle>1)return 0;
  unsigned moved=(q.rp+A610_RING_WORDS-from)%A610_RING_WORDS;
  if(moved<last||moved>dist)return 0;
  last=moved;
  if(q.idle&&q.rp==end&&a610_fence_done(q.rp,end,q.fault,id,q.seen,q.fence)){
   if(!b->sync_in(b->ctx,m)||!stream_live(s))return 0;
   const uint32_t *p=m->scratch;
   if(p[0]!=id||p[16]!=~id||p[32]!=0x5aa55aa5||p[48]!=0x30||p[49]!=DST_SLOT||
      p[50]||p[51]!=OUT_P/16||p[52]||p[53]!=exact[37]||p[60]!=m->target[0]||
      p[60]!=(m->source[0]|0xff000000u))return 0;
   s->head=end;
   return 1;
  }
  if(!b->wait(b->ctx))return 0;
 }
 return 0;
}
static int stream_present(void *ptr,unsigned y,const uint32_t *p,unsigned pitch){
 struct stream *s=ptr;
 return stream_live(s)&&s->b.present(s->b.ctx,y,p,pitch);
}
static int stream_open(struct stream *s,struct ui_space *m,const struct ui_reservation *r,
 uint64_t e,const struct stream_ops *b){
 if(!s||s->epoch||s->quarantined||!b||!b->live||!b->sample||!b->publish||!b->wait||
    !b->sync_in||!b->sync_out||!b->present||!audit_ui(m,r,e))return 0;
 struct cp_sample q={0};
 if(!b->live(b->ctx,e,m)||!b->sample(b->ctx,&q)||q.wp!=19||q.idle!=1||
    !a610_fence_done(q.rp,19,q.fault,bridge_cookie(e),q.seen,q.fence)||
    !b->sync_in(b->ctx,m)||!b->live(b->ctx,e,m)||m->scratch[0]!=q.seen||m->scratch[16]!=q.fence||!b_check(m->scratch).valid||!b_intact(m->ring))return 0;
 *s=(struct stream){m,*b,e,19,1,0};return 1;
}
static int stream_draw(struct stream *s,const uint32_t *src,size_t bytes,unsigned pitch){
 if(!s||!s->epoch||s->quarantined||!s->mem||!separate(src,bytes,s->mem,sizeof *s->mem))return 0;
 struct ui_space *m=s->mem;
 struct strip_io io={s,stream_job,stream_present,m->source,m->target,sizeof m->source,sizeof m->target};
 if(s->token<=bridge_cookie(s->epoch) && bridge_cookie(s->epoch)-s->token<STRIPS)
  s->token=bridge_cookie(s->epoch)+1;
 if(!stream_live(s)||!strip_frame(&io,6,s->token,src,bytes,pitch)){
  s->quarantined=1;return 0;
 }
 return 1;
}
