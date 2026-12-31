#pragma once
#include "stream.h"
typedef int (*r31_present_fn)(void *,unsigned,const uint32_t *,unsigned);
struct r31_device {
 struct stream stream;
 struct vctx *v;
 r31_present_fn present;
 void *user;
 unsigned ready,busy,frames,submitted;
};
static struct r31_device r31;
/* The stream's logical checks protect the CPU buffers. Full hardware
 * gates remain mandatory before every publication and every readback. */
static int r31_owner(void *ptr,uint64_t epoch,const struct ui_space *m){
 struct vctx *v=ptr;
 return v->phase==6&&v->posted==3&&v->bind.retained&&v->s->epoch==epoch&&
  v->dma.base==(uintptr_t)m&&v->memory.p[0]==v->root&&!v->gfsr&&!(v->fsr&BANK_FSR_STATUS);
}
static int r31_live(void *ptr,uint64_t epoch,const struct ui_space *m){
 struct vctx *v=ptr;
 return v->phase==6&&v->posted==3&&v->bind.retained&&v->s->epoch==epoch&&
  v->dma.base==(uintptr_t)m&&v->memory.p[0]==v->root&&
  cp_gate(v,epoch)&&!v->gfsr&&!(v->fsr&BANK_FSR_STATUS)&&!v->gpu[0x821]&&!v->gpu[0x201];
}
static void r31_cache(void *p,size_t bytes){
 hakios_cache_flush((uintptr_t)p,(uintptr_t)p+bytes);
}
static int r31_clean(void *p,struct ui_space *m,unsigned from,unsigned end){
 struct vctx *v=p;
 if(!r31_owner(p,v->s->epoch,m)||from>=A610_RING_WORDS||end>=A610_RING_WORDS)return 0;
 r31_cache(m->source,sizeof m->source);r31_cache(m->target,sizeof m->target);
 r31_cache(m->scratch,sizeof m->scratch);r31_cache(m->indirect,B_WORDS*4);
 if(end<from){
  r31_cache(m->ring+from,(A610_RING_WORDS-from)*4);
  if(end)r31_cache(m->ring,end*4);
 }else r31_cache(m->ring+from,(end-from)*4);
 hakios_barrier();
 return 1;
}
static int r31_publish(void *ptr,unsigned end){
 struct vctx *v=ptr;
 unsigned head=r31.stream.head,at=head==8187?0:head;
 if(end!=(at+8)%A610_RING_WORDS||!r31_live(v,v->s->epoch,r31.stream.mem)||
   v->gpu[0x806]!=head||v->gpu[0x807]!=head||(v->gpu[0x210]&~1u))return 0;
 hakios_barrier();v->gpu[0x807]=end;hakios_barrier();
 ++r31.submitted;
 return 1;
}
static int r31_invalidate(void *ptr,struct ui_space *m){
 struct vctx *v=ptr;
 if(!r31_owner(v,v->s->epoch,m))return 0;
 r31_cache(m->scratch,sizeof m->scratch);r31_cache(m->target,sizeof m->target);hakios_barrier();
 return 1;
}
static int r31_present(void *ctx,unsigned y,const uint32_t *line,unsigned pitch){
 if(ctx!=r31.v||!r31.present||y>1875||y%125||pitch!=928||line!=r31.stream.mem->target)return 0;
 /* One complete reference frame before trusting this board's vertical phase. */
 if(!r31.frames)for(unsigned row=0;row<125;row++)for(unsigned x=0;x<924;x++)
  if(line[row*928+x]!=r31.stream.mem->source[((2*row+1)*112/250)*832+(2*x+1)*828/1848])return 0;
 return r31.present(r31.user,y,line,pitch);
}
static int ui_attach(struct vctx *v){
 const struct stream_ops b={v,r31_owner,r31_clean,r31_publish,cp_readback,cp_wait,r31_invalidate,r31_present};
 if(!stream_open(&r31.stream,(struct ui_space *)v->dma.base,&v->memory,v->s->epoch,&b))return 0;
 r31.v=v;
 __atomic_store_n(&r31.ready,1,__ATOMIC_RELEASE);
 return 1;
}
int gta31_draw(const uint32_t *,size_t,unsigned,r31_present_fn,void *);
int gta31_draw(const uint32_t *src,size_t bytes,unsigned pitch,r31_present_fn present,void *user){
 if(!__atomic_load_n(&r31.ready,__ATOMIC_ACQUIRE)||!present||!user||
   __atomic_exchange_n(&r31.busy,1,__ATOMIC_ACQUIRE))return 0;
 int result=0;
 if(__atomic_load_n(&r31.ready,__ATOMIC_ACQUIRE)){
  r31.present=present;r31.user=user;
  unsigned prior=r31.submitted;
  int ok=begin_r31_frame(r31.v);
  if(ok){
   ok=stream_draw(&r31.stream,src,bytes,pitch);
   if(!end_r31_frame(r31.v))ok=0;
  }
  r31.present=NULL;r31.user=NULL;
  if(ok&&r31.submitted-prior==16){
   result=1;
   if(++r31.frames==1||!(r31.frames%120))
    hakios_tl("r31: GPU frames=%u posted=%u head=%u fence=%x\n",r31.frames,r31.submitted,r31.stream.head,r31.stream.mem->scratch[16]);
  }else{
   __atomic_store_n(&r31.ready,0,__ATOMIC_RELEASE);
   hakios_tl("r31: quarantine frames=%u posted=%u rp=%u wp=%u fault=%x\n",r31.frames,r31.submitted,r31.v->last_rp,r31.v->last_wp,r31.v->cp_error);
   result=-1;
  }
 }
 __atomic_store_n(&r31.busy,0,__ATOMIC_RELEASE);
 return result;
}
