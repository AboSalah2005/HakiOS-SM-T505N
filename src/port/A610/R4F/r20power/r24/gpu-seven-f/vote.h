#pragma once
#include "fabric.h"
/* R23Bridge cold, single-core only. No concurrent OS client. A temporary
 * HLOS1 GPU SMMU clock vote is not ownership of the SMMU or its page tables.
 * gpucc-sm6115.c: gpu_cc_hlos1_vote_gpu_smmu_clk, BRANCH_VOTED.
 * clk-branch.c: wait for enable, 10us settle on unvote, not global halt. */
enum { V_SKIP=0, V_INHERIT=1, V_OWN=2 };
struct vote_report {
 unsigned retained,initial,mode,first,second,polls,probed,clean,raw,end;
};
struct vote_ops {
 void *arg;
 int (*safe)(void *);
 unsigned (*mask)(void *);
 uint32_t (*read_vote)(void *);
 void (*write_vote)(void *, uint32_t);
 void (*wait_us)(void *,unsigned);
 void (*inspect)(void *);
};
static inline void vote_run(const struct vote_ops *p,struct vote_report *r){
 void *a=p->arg;
 *r=(struct vote_report){0};
 int active=0;
 const unsigned parents=FAB_ALL^FAB_MMU;
 if(!p->safe(a))return;
 r->initial=p->mask(a);
 if(!p->safe(a))return;
 r->raw=p->read_vote(a);
 r->clean=1;
 if(r->initial==FAB_ALL && (r->raw&0x80000001u)==1){
  r->mode=V_INHERIT;
  active=1;
 }else if(r->initial==parents && (r->raw==0 || r->raw==0x80000000u)){
  /* BRANCH_VOTED: bit 31 is aggregate halt, not our enable.
   * R24D-Commit on gta4l starts with 0 (running, no HLOS1 vote).
   * Pin our own request across the inspection even in this case.
   * Only accept known states and require a matching second sample. */
  if(!p->safe(a)){r->clean=0;return;}
  if(p->mask(a)!=parents||p->read_vote(a)!=r->raw)return;
  r->mode=V_OWN;
  r->clean=0;
  p->write_vote(a,r->raw|1u);
  for(unsigned i=0;i<200;i++){
   if(!p->safe(a))return;
   r->polls++;
   if((p->read_vote(a)&0x80000001u)==1){active=1;break;}
   p->wait_us(a,1);
  }
 }else return;
 if(!p->safe(a)){r->clean=0;return;}
 r->first=p->mask(a);
 if(!p->safe(a)){r->clean=0;return;}
 if(active && r->first==FAB_ALL && p->mask(a)==FAB_ALL){
  p->inspect(a);
  r->probed=1;
  if(r->retained)return; /* explicit lifetime through firmware reset */
 }
 if(!p->safe(a)){r->clean=0;return;}
 r->second=p->mask(a);
 r->end=p->read_vote(a);
 if(r->mode==V_INHERIT){
  r->clean=(r->end&0x80000001u)==1;
  return;
 }
 /* No further MMIO on loss of CX, CFG, RPM identity or lease. The caller
  * withholds the receipt so firmware cannot collapse an uncertain domain. */
 if(!p->safe(a))return;
 uint32_t v=p->read_vote(a);
 if(v&1u){
  p->write_vote(a,v&~1u);
  p->wait_us(a,10);
 }
 if(!p->safe(a))return;
 r->end=p->read_vote(a);
 r->clean=!(r->end&1u);
}

