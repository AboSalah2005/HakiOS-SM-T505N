#include "vote.h"
#include "domain.h"
#include "bridge.h"
#include "mark.h"
#include "stamp.h"
#ifdef A610_XNU
#include "scm.h"
#include "pinned.h"
#include "first.h"
#include "strips.h"
#include "space.h"
#endif
extern void loader_checkpoint(uint64_t);
static volatile struct bridge_slot receipt __attribute__((used,aligned(128)))={
 .head=B_HEAD,.tail=B_TAIL
};
struct vctx {
 struct ui_reservation memory;
 unsigned stay;
 struct vote_report *vote;
 const volatile uint32_t *rpm;
 volatile uint32_t *cfg,*cc;
 struct bridge_slot *s;
 struct rpm_mark initial,frame;
 unsigned streaming;
 struct a610_link l;
 volatile uint32_t *gpu;
 uint64_t meta_pa;
 uintptr_t meta;
 const uint8_t *image;
 uint32_t *ring;
 volatile uint32_t *scratch;
 unsigned wp_reset,ctlrp,ctlwp,park_rp,park_wp,park_sqe,park_state,stable_park;
 uint32_t perf[7];
 struct pixel_proof pixels;
 unsigned group[5];
 unsigned samples,rbbm,cpirq,fsr,gfsr,syn,farlo,farhi;
 unsigned quirk,route_step,route_smr,route_s2,cp_idx,cp_value,cp_actual;
 unsigned phase,pas,op,answer,posted,last_rp,last_wp,cp_error;
 int rc;
 volatile uint32_t *mmu,*cb;
 struct bind_report bind;
#ifdef A610_XNU
 struct a610_dma dma;
#endif
 uint64_t root;
 unsigned stage,query,core,ticks,status,sqe,ints,rd,wr,fault,ctrl,slot;

};
static int vmark(struct vctx *v){
 struct rpm_mark now={0};
 struct bridge_slot *s=v->s;
 return bank_valid(s,s->epoch,s->bank.lo,s->bank.hi)&&!s->ack&&!s->result&&
    (v->streaming ? (now=v->frame,same_head(v->rpm,now)) : read_display_mark(v->rpm,&now))&&
    (rpm_same(v->initial,now)||(v->stay&&v->phase==6&&v->initial.last_ack==20&&now.last_ack==21))&&
    offer_valid(&s->offer,s->epoch,v->initial,1,s->kind==FENCED_JOB?ACCEPTED:OFFERED);
}
static int vsafe(void *a){
 struct vctx *v=a;
 return !v->bind.unsafe && vmark(v) && (v->cfg[1]&0x80000001u)==1 && supply_live(v->cc) &&
        sm6115_handoff(v->cc,gta4l_a610.chip,gta4l_a610.cc) && supply_live(v->cc);
}
static unsigned vmask(void *a){
 struct vctx *v=a;
 return fabric_mask(v->cfg,v->cc);
}
static uint32_t vread(void *a){return ((struct vctx *)a)->cc[0x5000/4];}
static void vwrite(void *a,uint32_t v){
 ((struct vctx *)a)->cc[0x5000/4]=v;
 hakios_barrier();
}
static void vdelay(void *a,unsigned usec){(void)a;delay(usec);}
/* Build and check the actual isolated bootstrap memory, without
 * publishing it to any SMMU bank or ringing the GPU doorbell. */
#ifdef A610_XNU
static unsigned domain_stage(struct vctx *v){
 struct a610_dma d={0};
 if(!gta4l_a610_prepare_dma(&d,gta4l_a610.chip))return 0;
 struct ui_space *m=(struct ui_space*)d.base;
 struct ui_reservation *r=&v->memory;
 const struct bank_lease *lease=&v->s->bank;
 r->epoch=v->s->epoch;r->lo=lease->lo;r->hi=lease->hi;r->zap=lease->zap_pa;
 r->abi=6;r->chip=lease->chip;r->count=lease->pages;
 for(unsigned i=0;i<UI_ALLOC;i++)r->p[i]=kvtophys(d.base+4096*i);
 /* Detached freshly allocated memory, never zero an active root. */
 memset(&m->base,0,sizeof m->base);
 unsigned ok=make_ui(m,r,v->s->epoch)&&d.root==r->p[0];
 if(ok){hakios_cache_flush(d.base,d.base+sizeof *m);hakios_barrier();}
 uint32_t check[9];
 if(!a610_init_packet(check,9)||memcmp((void *)(d.base+4*4096),check,sizeof check)||
    memcmp((void *)(d.base+12*4096),d.firmware.sqe.data,d.firmware.sqe.size))ok=0;
 /* Pin split vendor files exactly. Copy the packed MDT into a separate
  * wired page and check its physical span. Never pass a pointer to
  * firmware here. Authentication is a separate PAS operation. */
 if(d.firmware.mdt.size!=sizeof ref_meta||d.firmware.zap.size!=sizeof ref_zap||
    d.firmware.sqe.size!=sizeof ref_sqe||memcmp(d.firmware.mdt.data,ref_meta,sizeof ref_meta)||
    memcmp(d.firmware.zap.data,ref_zap,sizeof ref_zap)||memcmp(d.firmware.sqe.data,ref_sqe,sizeof ref_sqe))ok=0;
 vm_offset_t meta=0;
 vm_size_t span=round_page(sizeof ref_meta);
 if(ok&&kmem_alloc(kernel_map,&meta,span,KMA_KOBJECT|KMA_ZERO|KMA_DATA,VM_KERN_MEMORY_IOKIT)==KERN_SUCCESS&&meta){
  uint64_t first=kvtophys(meta);
  ok=first&&!(first&4095u)&&first+span<=0x100000000ULL&&
     (first+span<=gta4l_a610.carveout||first>=gta4l_a610.carveout+gta4l_a610.carveout_size);
  for(unsigned i=0;i<span&&ok;i+=4096)if(kvtophys(meta+i)!=first+i)ok=0;
  if(ok){
   memcpy((void *)meta,d.firmware.mdt.data,sizeof ref_meta);
   hakios_cache_flush(meta,meta+span);
   hakios_barrier();
   ok=!memcmp((void *)meta,ref_meta,sizeof ref_meta);
  }
  if(ok){
   for(unsigned i=0;i<span;i+=4096)
    if(!bank_page(&v->s->bank,first+i))ok=0;
  }
  if(ok){v->meta=meta;v->meta_pa=first;v->image=ref_zap;}
  else kmem_free(kernel_map,meta,span);
 }else ok=0;
 if(ok){
  uint32_t *ring=(uint32_t *)(d.base+4*4096), *scratch=(uint32_t *)(d.base+20*4096);
  v->ring=ring;v->scratch=scratch;
  ok=first_stage(ring,A610_RING_WORDS,scratch,1024,v->s->epoch);
  if(ok){hakios_cache_flush(d.base+4*4096,d.base+6*4096);hakios_barrier();}
 }
 if(!ok){gta4l_a610_free_detached(&d);return 1;}
 v->dma=d;v->root=d.root;
 return 2;
}
#endif

#ifdef A610_XNU
/* Availability only. No PAS initialization, memory transfer, auth, or reset. */
static unsigned query_pas(void){
 const uint64_t ids[]={SCM_IS_CALL_AVAILABLE,SCM_PAS_INIT_IMAGE,SCM_PAS_MEM_SETUP,
                         SCM_PAS_AUTH_AND_RESET,SCM_PAS_SHUTDOWN};
 unsigned mask=0;
 for(unsigned i=0;i<5;i++){
  uint64_t available=0;
  int result=hakios_scm_call(SCM_FAST|SCM_64|SCM_SIP|SCM_IS_CALL_AVAILABLE,
      SCM_ONE_VALUE,SCM_SIP|ids[i],0,0,&available);
  if(result || available!=1)break;
  mask|=1u<<i;
 }
 return mask;
}
#endif
static int runtime_live(struct vctx *v){
 return vsafe(v)&&vmask(v)==FAB_ALL&&a610_powered(&v->l);
}
static int d_idle(void *a){
 struct vctx *v=a;
 const volatile uint32_t *g=v->gpu;
 if(!runtime_live(v)||(g[0x210]&~1u)||g[0x201]||g[0x821])return 0;
 if(v->phase==9)return v->pas==4&&g[0x808]==3&&v->stable_park&&
  g[0x806]==v->park_rp&&g[0x807]==v->park_wp&&v->park_rp==v->park_wp&&
  (v->park_rp==19||!v->park_rp)&&v->last_rp==19&&v->last_wp==19;
 return !g[0x808]&&!g[0x806]&&!g[0x807];
}
static uint32_t d_read(void *a,unsigned x){
 struct vctx *v=a;
 return x<D_CB?v->mmu[x/4]:v->cb[(x-D_CB)/4];
}
static int bank_held(void *a){
 struct vctx *v=a;
 const struct bridge_slot *s=v->s;
 return s->kind==FENCED_JOB&&s->epoch==s->receipt_epoch&&
   !(s->completion&~FENCE_SEEN)&&!s->fault&&s->issued==bridge_cookie(s->epoch)&&bank_page(&s->bank,v->root)&&
   s->epoch==receipt.epoch&&s->bank.lo==receipt.bank.lo&&s->bank.hi==receipt.bank.hi&&s->bank.zap_pa==receipt.bank.zap_pa&&
   vmark(v);
}
#include "backend.h"
static void d_write(void *a,unsigned x,uint32_t y){
 struct vctx *v=a;
 if(!bank_held(v))return;
 if(x==0x1000||x==0x1800)v->mmu[x/4]=y;
 else if(x==D_CB||x==0x8010||(x>=0x8020&&x<=0x803c)||x==D_INV||x==D_SYNC)v->cb[(x-D_CB)/4]=y;
 else return;
 hakios_barrier();
}
static void d_delay(void *a){(void)a;delay(1);}
static void vroute(void *a){
 struct vctx *v=a;
 v->l.cc=v->cc;
 gate_regs=gate_base(v->cfg);
 a610_check_route(&v->l);
 gate_regs=NULL;
 if(!v->l.layout||!v->l.clear||v->l.route!=-7||!runtime_live(v))return;
 /* Detached storage is valid only within this invocation. */
 v->stage=domain_stage(v);
 if(v->stage!=2||!runtime_live(v)||v->l.id2!=0x5511 || (v->l.ctrl&9u))return;
 v->query=query_pas();
 if(!runtime_live(v)||gta4l_a610.gpu!=0x05900000u||gta4l_a610.gpu_size<0x30000)return;
 const volatile uint32_t *g=(const volatile uint32_t *)ml_io_map(gta4l_a610.gpu,0x30000);
 const volatile uint32_t *m=(const volatile uint32_t *)ml_io_map(gta4l_a610.smmu,0x2000);
 if(!g||!m||!runtime_live(v))return;
 v->ctrl=(m[0x1000/4]>>16)&3;
 v->slot=(m[0x800/4]==0) | ((m[0xc00/4]==0)<<1);
 uint32_t start=g[0x980];
 for(unsigned i=0;i<2;i++){
  if(!runtime_live(v))return;
  v->status|=g[0x210];
  v->ints|=g[0x201];
  v->fault|=g[0x821];
  v->sqe=g[0x808];
  v->rd=g[0x806];v->wr=g[0x807];
  if((v->status&~1u)||v->fault||v->ints||v->rd||v->wr||v->sqe)return;
  delay(10);
 }
 v->ticks=g[0x980]-start;
 v->core=v->ticks&&v->ticks<1000000u&&runtime_live(v);
 if(!v->core||v->query!=31||v->ctrl||!(v->slot&1u))return;
 v->gpu=(volatile uint32_t*)g;
 v->mmu=(volatile uint32_t *)m;
 v->cb=(volatile uint32_t *)ml_io_map(gta4l_a610.smmu+0x8000,0x1000);
 if(!v->cb||!d_idle(v)||!bank_page(&v->s->bank,v->root)||
    !bridge_begin_use(v->s,v->initial,vmark(v),FENCED_JOB))return;
 const struct bind_io io={v,d_idle,d_read,d_write,d_delay,bank_held,board_job};
 d_bind(&io,v->root,&v->bind);
 if(v->stay&&(v->bind.unsafe||v->bind.retained)){
  v->vote->retained=1;return;
 }
 if(v->bind.armed&&(!v->bind.restored||!d_idle(v)))v->bind.unsafe=1;
 if(v->bind.bound&&v->phase==9&&v->s->completion==FENCE_SEEN&&!v->bind.unsafe&&v->bind.parked&&v->bind.empty_reads==16&&v->bind.restored&&v->bind.context&&v->bind.synced==2&&
    d_idle(v)&&bank_held(v))v->s->completion|=GPU_IDLE|ROUTE_OUT|TLB_OUT;
}

static int begin_r31_frame(struct vctx *v){
 if(v->streaming || v->phase!=6 || !v->bind.retained || !read_display_mark(v->rpm,&v->frame))return 0;
 v->streaming=1;
 if(!vmark(v)){v->streaming=0;return 0;}
 return 1;
}
static int end_r31_frame(struct vctx *v){
 struct rpm_mark last={0};
 v->streaming=0;
 return read_display_mark(v->rpm,&last)&&rpm_same(last,v->frame);
}
#include "runtime.h"
#include "general_ib.h"
#include "ui_backend.h"
static int inspect_handoff(void){
 static struct bridge_slot s;
 static struct vctx v;
 static struct vote_report r;
 static int once;
 if(!receipt.epoch)return 0;
 if(__atomic_exchange_n(&once,1,__ATOMIC_ACQ_REL))return 1;
 s=receipt;v.s=&s;v.l.route=-5;v.stay=1;v.vote=&r;
 if(bridge_clean(&s)&&bank_valid(&s,s.epoch,s.bank.lo,s.bank.hi)&&
    gta4l_a610.cc_size>=0x5004&&s.offer.rpm.last_ack==20){
  v.rpm=(const volatile uint32_t*)ml_io_map(0x045f0000,0x7000);
  vm_offset_t gcc=ml_io_map(0x01434000,0x4000);
  if(v.rpm&&gcc&&read_display_mark(v.rpm,&v.initial)&&vmark(&v)){
   v.cfg=(volatile uint32_t *)(gcc+0x2000);
   if((v.cfg[1]&0x80000001u)==1){
    v.cc=(volatile uint32_t*)ml_io_map(gta4l_a610.cc,gta4l_a610.cc_size);
    if(v.cc){
     const struct vote_ops ops={&v,vsafe,vmask,vread,vwrite,vdelay,vroute};
     vote_run(&ops,&r);
    }
   }
  }
 }
 hakios_tl("r31b: route step=%u old=%x smr=%x seen=%x pas=%u cr=%x idx=%x expected=%x read=%x\n",
  v.route_step,v.bind.pre[0],v.route_smr,v.route_s2,v.pas,v.l.ctrl,v.cp_idx,v.cp_value,v.cp_actual);
 int live=r.retained&&v.bind.retained&&!v.bind.unsafe&&v.pixels.valid&&ui_attach(&v);
 if(live){a610_general_prepare(&v);gta4l_ui_start(&v);}
 hakios_tl("r31: boot phase=%u retained=%u ready=%u rp=%u wp=%u proof=%u unsafe=%u\n",
   v.phase,v.bind.retained,live,v.last_rp,v.last_wp,v.pixels.hits,v.bind.unsafe);
 /* Keep the outstanding grant and its wired pages until a firmware reset.
  * Never send a single-job retirement receipt for a continuous session. */
 return 1;
}
