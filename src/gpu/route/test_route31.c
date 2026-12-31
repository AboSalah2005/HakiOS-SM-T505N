#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "route31.h"

struct vctx {
 unsigned stay,phase,pas,posted,route_step;
 struct {uint32_t id0,id1,ctrl;} l;
 uint32_t *mmu;
};
static int d_idle(struct vctx *v){return v->posted==0;}
static uint32_t s2_cb0(struct vctx *v){return r31_cb0_route(v->mmu[768]);}
static void delay(unsigned n){assert(n==1);}
static void hakios_barrier(void){}
static int route_is(struct vctx *v,uint32_t smr,uint32_t s2){
 return v->mmu[512]==smr && v->mmu[768]==s2;
}
#include "attach31.h"

int main(void){
 const uint32_t originals[]={0x200263ffu,0x210263ffu,0x290263ffu,0x2b0263ffu,0x210273ffu};
 for(unsigned i=0;i<4;i++){
  uint32_t mmu[769]={0};mmu[768]=originals[i];
  struct vctx v={.stay=1,.phase=2,.pas=3,
   .l={0x4c017e04u,0x20000005u,0x220406u},.mmu=mmu};
  assert(r31_cold_route(originals[i]));
  assert(attach31(&v,originals[i]));
  assert(v.route_step==33 && mmu[768]==r31_cb0_route(originals[i]));
  assert((mmu[768]&0x08000000u)==(originals[i]&0x08000000u));
  assert((mmu[768]&0x00001000u)==(originals[i]&0x00001000u));
 }
 const uint32_t bad[]={0x280163ffu,0x290363ffu,0x290263feu,
  0x390263ffu,0x2d0263ffu,0x29026300u,0x290273ffu,0x210273feu};
 for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
  uint32_t mmu[769]={0};mmu[768]=bad[i];
  struct vctx v={.stay=1,.phase=2,.pas=3,
   .l={0x4c017e04u,0x20000005u,0x220406u},.mmu=mmu};
  assert(!r31_cold_route(bad[i]));
  assert(!attach31(&v,bad[i]));
  assert(!v.route_step && mmu[768]==bad[i]);
 }
 puts("PASS observed FAULT routes, preserved bits 27 and 12, hostile routes rejected");
}
