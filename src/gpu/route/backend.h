#pragma once
#include "submit.h"
#include "route31.h"
/* SM-T505N cold bootstrap only. No registers for global SMMU, trust,
 * protection ranges or device reset are changed. One fixed private ring.
 * A failed handoff retains all pages and clocks until a cold restart. */
static int board_live(struct vctx *v){
 return bank_held(v)&&runtime_live(v)&&v->mmu[0]==v->l.ctrl&&
  !v->mmu[0x48/4]&&!(v->cb[0x58/4]&BANK_FSR_STATUS)&&
  (v->cb[0]&1)&&v->cb[8]==v->root&&!v->cb[9]&&
  v->mmu[0x1800/4]==1&&v->mmu[0x1000/4]==0x1f301;
}
/* ID0.EXIDS=0. Preserve implementation-specific non-routing bits. The
  * only writable fields requested are PRIVCFG, TYPE and CBNDX. No
  * identity mapping. Translation to CB0 or the original FAULT state. */
#define S2_ROUTE_FIELDS 0x030300ffu
static uint32_t s2_cb0(const struct vctx *v){return v->bind.pre[0]&~S2_ROUTE_FIELDS;}
static int route_is(struct vctx *v,uint32_t smr,uint32_t s2){
 if(!board_live(v))return 0;
 v->route_smr=v->mmu[512];v->route_s2=v->mmu[768];
 if(v->route_smr!=smr||v->route_s2!=s2)return 0;
 for(unsigned i=0;i<4;i++)
  if(v->mmu[512+i]!=(i?0:smr)||v->mmu[768+i]!=(i?v->bind.pre[i]:s2))return 0;
 return 1;
}
static int pas_step(struct vctx *v,unsigned op,unsigned args,uint64_t b,uint64_t c){
 if(!board_live(v))return 0;
 uint64_t answer=~0ULL;
 int rc=hakios_scm_call(SCM_64|SCM_SIP|op,args,13,b,c,&answer);
 v->op=op;v->rc=rc;v->answer=(uint32_t)answer;
 return !rc&&!answer&&board_live(v);
}
static int authenticate(struct vctx *v){
 /* Supplied MDT and B02 are byte-pinned in domain_stage. Relocatable
  * single PT_LOAD 0x830 bytes, page-rounded PAS extent 4096. */
 if(!v->meta||!v->image||v->query!=31||!board_live(v))return 0;
 /* Pinned ELF32 MDT: the only PT_LOAD must explicitly be relocatable.
  * Reject drift even if the next firmware update passes a size check. */
 uint32_t hdr[8];
 memcpy(hdr,ref_meta+52+2*32,sizeof hdr);
 if(hdr[0]!=1||hdr[3]!=0x5000||hdr[4]!=sizeof ref_zap||
    hdr[5]!=hdr[4]||hdr[6]!=0x08000007||hdr[7]!=0x100000)return 0;
 const uint64_t pa=v->s->bank.zap_pa;
 if(pa==gta4l_a610.carveout||pa>=v->s->bank.lo||v->meta_pa< v->s->bank.lo||
    !bank_page(&v->s->bank,v->meta_pa))return 0;
 if(!pas_step(v,SCM_PAS_INIT_IMAGE,SCM_VALUE_AND_BUFFER,v->meta_pa,0))return 0;
 v->pas=1;
 if(!pas_step(v,SCM_PAS_MEM_SETUP,SCM_THREE_VALUES,pa,4096))return 0;
 v->pas=2;
 volatile uint8_t *dst=(volatile uint8_t*)ml_io_map_wcomb(pa,4096);
 if(!dst||!board_live(v))return 0;
 for(unsigned i=0;i<2096;i++)dst[i]=v->image[i];
 hakios_barrier();
 for(unsigned i=0;i<2096;i++)if(dst[i]!=v->image[i])return 0;
 if(!pas_step(v,SCM_PAS_AUTH_AND_RESET,SCM_ONE_VALUE,0,0))return 0;
 v->pas=3;
 return 1;
}
static int cp_gate(void *a,uint64_t e){
 struct vctx *v=a;
 /* route_is -> board_live checks bank_held and runtime_live. Do
  * this once, before any GPU register access. */
 if(e!=v->s->epoch||v->pas!=3||!route_is(v,0x80010000,s2_cb0(v)))return 0;
 v->fsr=v->cb[0x58/4];v->gfsr=v->mmu[0x48/4];
 if(v->fsr&BANK_FSR_STATUS){
  v->syn=v->cb[0x68/4];v->farlo=v->cb[0x60/4];v->farhi=v->cb[0x64/4];
 }
 v->rbbm=v->gpu[0x210];v->cpirq=v->gpu[0x823];
 return v->gpu[0x808]==1&&v->gpu[0x800]==A610_RING_IOVA&&!v->gpu[0x801]&&
  v->gpu[0x802]==0x0800020c&&v->gpu[0x830]==A610_SQE_IOVA&&!v->gpu[0x831];
}
static int cp_readback(void *a,struct cp_sample *q){
 struct vctx *v=a;
 if(!cp_gate(v,v->s->epoch))return 0;
 v->samples++;
 q->rp=v->gpu[0x806];q->wp=v->gpu[0x807];
 q->fault=v->gpu[0x821]|v->gpu[0x201];
 q->idle=!(v->gpu[0x210]&~1u);
 hakios_cache_flush((uintptr_t)v->scratch,(uintptr_t)v->scratch+128);
 q->seen=v->scratch[0];q->fence=v->scratch[16];
 v->last_rp=q->rp;v->last_wp=q->wp;v->cp_error=q->fault;
 return 1;
}
static int cp_post(void *a,uint32_t end){
 struct vctx *v=a;
 if(!cp_gate(v,v->s->epoch)||end!=(v->posted==0?9u:v->posted==1?11u:19u)||v->posted>2||
    v->gpu[0x807]!=(v->posted==0?0u:v->posted==1?9u:11u)||v->gpu[0x806]!=v->gpu[0x807]||
    (v->gpu[0x210]&~1u)||v->gpu[0x821]||v->gpu[0x201])return 0;
 hakios_cache_flush((uintptr_t)v->ring,(uintptr_t)v->ring+8192);
 v->posted++;
 v->gpu[0x807]=end;hakios_barrier();
 return 1;
}
static int cp_wait(void *a){(void)a;delay(1);return 1;}
static int gpu_reg_set(struct vctx *v,unsigned idx,uint32_t word){
 if(!route_is(v,0x80010000,s2_cb0(v)))return 0;
 v->gpu[idx]=word;hakios_barrier();
 if(!route_is(v,0x80010000,s2_cb0(v)))return 0;
 v->cp_idx=idx;v->cp_value=word;v->cp_actual=v->gpu[idx];
 return v->cp_actual==word;
}
/* Restore while every stream is invalid. Some Qualcomm firmware
 * ignores raw FAULT, requiring the vendor encoding of FAULT.
 * Linux arm-smmu-qcom.c:qcom_smmu_write_s2cr. No live identity route.
 * PRIVCFG varies at reset. Match fixed fields only, and require byte-for-byte restoration
 * before any SMR can become valid. A different result is a hard stop. */
static int restore_detached(struct vctx *v){
 uint32_t old=v->bind.pre[0],trans=s2_cb0(v);
 if(!route_is(v,0,trans)||(old&0x30000u)!=0x20000u)return 0;
 v->route_step=v->phase==2?2:6;
 v->mmu[768]=old;hakios_barrier();
 if(route_is(v,0,old))return 1;
 if(!r31_cold_route(old)||v->l.id0!=0x4c017e04u||v->l.id1!=0x20000005u||
    !(v->l.ctrl&1024)||!route_is(v,0,trans))return 0;
 for(unsigned i=0;i<8;i++){
  delay(1);
  if(route_is(v,0,old))return 1;
  if(!route_is(v,0,trans))return 0;
 }
 v->route_step=v->phase==2?12:16;
 v->mmu[768]=(old&~0x30000u)|0x10000u;hakios_barrier();
 for(unsigned i=0;i<8;i++){
  if(!route_is(v,0,old))return 0;
  delay(1);
 }
 v->quirk++;
 return 1;
}
/* The two ROQ fields are a coupled layout. On the SM-T505N the
 * new THRESHOLDS_2 was not visible until the remaining writes.
 * Replay the group in the same direction on rollback with SQE parked. */
static int config_idle(struct vctx *v){
 if(!route_is(v,0x80010000,s2_cb0(v)))return 0;
 if(v->phase==4)return d_idle(v);
 return v->phase==7&&v->posted==3&&v->gpu[0x808]==3&&
  !(v->gpu[0x210]&~1u)&&!v->gpu[0x821]&&!v->gpu[0x201]&&
  v->gpu[0x806]==19&&v->gpu[0x807]==19;
}
static int config_group(struct vctx *v,const unsigned *idx,const uint32_t *target){
 if(!config_idle(v))return 0;
 for(unsigned i=2;i<7;i++){
  v->gpu[idx[i]]=target[i];hakios_barrier();
 }
 for(unsigned k=0;k<16;k++){
  if(!config_idle(v))return 0;
  unsigned bad=0;
  for(unsigned i=2;i<7;i++){
   uint32_t now=v->gpu[idx[i]];
   if(v->phase==4)v->group[i-2]=now;
   if(now!=target[i]&&!bad){bad=i;v->cp_idx=idx[i];v->cp_value=target[i];v->cp_actual=now;}
  }
  if(!bad)return 1;
  if(k==15)return 0;
  delay(1);
 }
 return 0;
}
#include "attach31.h"
static int board_job(void *a,uint64_t root,const uint32_t *slots){
 struct vctx *v=a;
 if(root!=v->root||!d_idle(v)||!v->ring||!v->scratch||
    !route_is(v,0,slots[0])||slots!=v->bind.pre)return -1;
 /* a6xx_hw_init, Linux drm/msm: CP and UCHE 64-bit address modes,
  * A610 ROQ thresholds, 48-entry pool, last pool slot and CP AHB.
  * Keep the SQE stopped while configuring and restoring the queue. */
 const unsigned idx[]={0x842,0xe00,0x8c2,0x8c1,0x8c3,0x90e,0x98d,
                       0x830,0x831,0x800,0x801,0x802};
 const uint32_t target[]={1,1,0x00800060,0x40201b16,48,47,1,
                         A610_SQE_IOVA,0,A610_RING_IOVA,0,0x0800020c};
 enum { nreg=sizeof(idx)/sizeof(idx[0]) };
 _Static_assert(sizeof target==nreg*sizeof(uint32_t),"queue register count");
 uint32_t saved[nreg];
 for(unsigned i=0;i<nreg;i++)saved[i]=v->gpu[idx[i]];
 for(unsigned i=nreg-5;i<nreg-1;i++)if(saved[i])return -1;
 v->phase=1;
 if(!authenticate(v)||!route_is(v,0,slots[0])||!d_idle(v))return -1;
 /* Never publish a match until translation to our verified CB0 is
  * visible. Rehearse restoration with no match before attaching. */
 v->phase=2;
 if(v->stay){
  if(!attach31(v,slots[0]))return -1;
 }else for(unsigned i=0;i<2;i++){
  if(!route_is(v,0,slots[0]))return -1;
  v->route_step=1+2*i;v->mmu[768]=s2_cb0(v);hakios_barrier();
  if(!route_is(v,0,s2_cb0(v)))return -1;
  if(i==0){
   if(!restore_detached(v))return -1;
   if(!route_is(v,0,slots[0]))return -1;
  }
 }
 v->phase=3;v->route_step=4;
 v->mmu[512]=0x80010000;hakios_barrier();
 if(!route_is(v,0x80010000,s2_cb0(v)))return -1;
 v->phase=4;
 /* Linux and KGSL program both halves of the ROQ layout, then the
  * reduced pool, before enabling the queue. Never start on drift. */
 for(unsigned i=0;i<2;i++)if(!gpu_reg_set(v,idx[i],target[i]))return -1;
 /* A6xx address units must use a consistent mode in the 2D path.
  * Use only the listed local selectors and restore them on retirement. */
 const unsigned gfx[]={0xc01,0x8601,0x8e05,0x9e01,0xbe05,0xa601,0x9601,0xae01,0xb601,
                        0x9e34,0x8610,0x8e10,0x8e11,0x8e18,0x500,0x8e19,0x8e1a,
   /* A610 Linux a6xx_hw_init: UCHE max, trap/write-through,
    * on-chip GMEM 1 MiB + 132 KiB, filter and four cache ways. */
   0xe05,0xe06,0xe09,0xe0a,0xe07,0xe08,0xe0b,0xe0c,0xe0d,0xe0e,0xe18,0xe17};
 const uint32_t setting[]={1,1,1,1,1,1,1,1,1,31,17,23,28,5,1,27,28,
   0xffffffc0,0x1ffff,0xfffff000,0x1ffff,0xfffff000,0x1ffff,0x100000,0,
   /* On this 610 MAX retains the address of the final GMEM page.
    * Keep full equality on readback. 33 pages from 0x100000. */
   0x100000+132*1024-4096,0,0x804,4};
 const unsigned counter[]={0x424,0x466,0x4d6,0x4d8,0x45c,0x45e,0x460};
 enum { ng=sizeof gfx/sizeof gfx[0] };
 _Static_assert(sizeof setting==ng*sizeof(uint32_t),"engine count");
 uint32_t backup[ng];
 for(unsigned i=0;i<ng;i++){
  if(!route_is(v,0x80010000,s2_cb0(v))||gfx[i]>=0xc000)return -1;
  backup[i]=v->gpu[gfx[i]];
  if(!gpu_reg_set(v,gfx[i],setting[i]))return -1;
 }
 if(!config_group(v,idx,target))return -1;
 for(unsigned i=7;i<nreg;i++)if(!gpu_reg_set(v,idx[i],target[i]))return -1;
 if(!gpu_reg_set(v,0x808,1))return -1;
 const struct cp_backend ops={v,cp_gate,cp_readback,cp_post,cp_wait};
 uint32_t before[7];
 for(unsigned i=0;i<7;i++)before[i]=v->gpu[counter[i]];
 v->phase=5;
 if(!cp_checked_post(v->s,&ops,v->ring,A610_RING_WORDS,v->s->epoch))return -1;
 v->phase=6;
 struct cp_sample q={0};
 if(!cp_readback(v,&q)||!q.idle||q.wp!=19||
    !a610_fence_done(q.rp,19,q.fault,v->s->issued,q.seen,q.fence))return -1;
 if(!route_is(v,0x80010000,s2_cb0(v)))return -1;
 for(unsigned i=0;i<7;i++)v->perf[i]=v->gpu[counter[i]]-before[i];
 if(v->stay){
  hakios_cache_flush((uintptr_t)v->scratch,(uintptr_t)v->scratch+4096);
  hakios_cache_flush((uintptr_t)v->ring+4096,(uintptr_t)v->ring+8192);
  hakios_barrier();
  v->pixels=b_check(v->scratch);
  if(!v->pixels.valid||!b_intact(v->ring)||!cp_gate(v,v->s->epoch))return -1;
  return 2;
 }
 if(!gpu_reg_set(v,0x808,3))return -1;
 for(unsigned j=0;j<16;j++){
  if(!route_is(v,0x80010000,s2_cb0(v))||v->gpu[0x808]!=3||
    (v->gpu[0x210]&~1u)||v->gpu[0x821]||v->gpu[0x201]||
    v->gpu[0x806]!=19||v->gpu[0x807]!=19)return -1;
  delay(1);
 }
 hakios_cache_flush((uintptr_t)v->scratch,(uintptr_t)v->scratch+4096);
 hakios_barrier();
 v->pixels=b_check(v->scratch);
 hakios_cache_flush((uintptr_t)v->ring+4096,(uintptr_t)v->ring+8192);
 hakios_barrier();
 if(!b_intact(v->ring))v->pixels.valid=0;
 v->phase=7;
 /* Keep the ring unchanged through the coupled layout restore.
  * Capture the detached ring state only after the final base restore.
  * The completion proof above must always be 19/19 before detaching. */
 for(unsigned i=ng;i>0;i--)if(!gpu_reg_set(v,gfx[i-1],backup[i-1]))return -1;
 if(!config_group(v,idx,saved))return -1;
 if(!config_idle(v))return -1;
 for(unsigned i=nreg;i>7;i--){
  if(!gpu_reg_set(v,idx[i-1],saved[i-1]))return -1;
  if(i==nreg){v->ctlrp=v->gpu[0x806];v->ctlwp=v->gpu[0x807];}
 }
 for(unsigned i=2;i>0;i--)if(!gpu_reg_set(v,idx[i-1],saved[i-1]))return -1;
 if(!route_is(v,0x80010000,s2_cb0(v)))return -1;
 v->park_rp=v->gpu[0x806];v->park_wp=v->gpu[0x807];
 v->park_state=v->gpu[0x210];v->park_sqe=v->gpu[0x808];
 /* A610 on gta4l: restoring the base resets RPTR, not WPTR.
  * Restore the initial empty WPTR only after verifying SQE parked,
  * old bases zero, both markers, and the exact observed empty-read
  * transition. This must never advance a live ring or start a wrap. */
 if(!v->park_rp&&v->park_wp==19){
  if(v->park_sqe!=3||(v->park_state&~0x800005u)||v->ctlrp!=19||v->ctlwp!=19||
     v->posted!=3||v->last_rp!=19||v->last_wp!=19||v->s->completion!=FENCE_SEEN||
     !a610_fence_done(v->last_rp,19,v->cp_error,v->s->issued,v->s->seen,v->s->fence))return -1;
  for(unsigned j=0;j<2;j++){
   if(!route_is(v,0x80010000,s2_cb0(v))||v->gpu[0x808]!=3||v->gpu[0x806]||
      v->gpu[0x807]!=19||v->gpu[0x800]||v->gpu[0x801]||v->gpu[0x830]||v->gpu[0x831]||
      v->gpu[0x821]||v->gpu[0x201]||(v->gpu[0x210]&~0x800005u))return -1;
  }
  v->gpu[0x807]=0;hakios_barrier();
  if(!route_is(v,0x80010000,s2_cb0(v)))return -1;
  v->park_wp=v->gpu[0x807];v->park_state=v->gpu[0x210];
  v->wp_reset=1;
 }
 if(v->park_rp!=v->park_wp||(v->park_rp!=19&&v->park_rp!=0))return -1;
 for(unsigned i=0;i<16;i++){
  if(!route_is(v,0x80010000,s2_cb0(v))||v->gpu[0x808]!=3||
    (v->gpu[0x210]&~1u)||v->gpu[0x821]||v->gpu[0x201]||
    v->gpu[0x806]!=v->park_rp||v->gpu[0x807]!=v->park_wp)return -1;
  delay(1);
 }
 v->stable_park=1;
 for(unsigned i=0;i<nreg;i++)if(v->gpu[idx[i]]!=saved[i])return -1;
 if(!route_is(v,0x80010000,s2_cb0(v)))return -1;
 v->route_step=5;v->mmu[512]=0;hakios_barrier();
 if(!route_is(v,0,s2_cb0(v)))return -1;
 if(!restore_detached(v))return -1;
 if(!route_is(v,0,slots[0]))return -1;
 v->phase=8;
 if(!pas_step(v,SCM_PAS_SHUTDOWN,SCM_ONE_VALUE,0,0))return -1;
 v->pas=4;
 v->phase=9;
 return d_idle(v)&&route_is(v,0,slots[0])?1:-1;
}
