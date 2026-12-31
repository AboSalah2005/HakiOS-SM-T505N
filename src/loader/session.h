#pragma once
#include "offer.h"
/* Private loader state. The shared record never supplies resource IDs. */
struct fw_session {
 struct fw_gpu gpu;
 struct gpu_offer saved;
 uint64_t epoch;
 unsigned quarantined;
};
typedef int (*rpm_reader)(struct rpm_mark *);
static inline int reserve_offer(struct fw_session *s,struct gpu_offer *wire,uint64_t epoch,
 verify_t verify,rpm_reader read_mark){
 struct rpm_mark before={0},now={0};
 if(!s||!wire||!read_mark||!epoch||epoch<=s->epoch||wire->phase||s->quarantined||
    s->gpu.held||s->gpu.changed){LEASE_FAIL("session-state",epoch,s?s->epoch:0);return 0;}
 if(!read_mark(&before)){LEASE_FAIL("initial-mark",0,0);return 0;}
 s->epoch=epoch;
 int result=fw_take(&s->gpu,verify);
 if(result!=1){
  if(result<0||!read_mark(&now)||!rpm_same(before,now))s->quarantined=1;
  return 0;
 }
 int valid=read_mark(&now);
 int live=valid&&verify(GFX);
 if(!valid||!offer_start(wire,epoch,s->gpu.held,before,now,1,live)){
  LEASE_FAIL(!valid?"final-mark":!live?"final-gfx":!rpm_same(before,now)?"rpm-drift":"offer-state",
             before.last_ack,now.last_ack);
  /* No consumer has seen this offer. Any unexpected RPM movement
   * invalidates the cold-display chain even if clocks unwind. */
  s->quarantined=1;
  (void)fw_release(&s->gpu);
  return 0;
 }
 s->saved=*wire;
 return 1;
}
static inline int reclaim_offer(struct fw_session *s,struct gpu_offer *wire,rpm_reader read_mark,
                                int cpu_returned,int dma_idle){
 struct rpm_mark now={0};
 if(!s||!wire||!read_mark||s->quarantined||!cpu_returned||!dma_idle||
    s->saved.phase!=OFFERED || s->gpu.held!=s->saved.held||
    !offer_valid(wire,s->epoch,s->saved.rpm,1,QUIESCENT))return 0;
 if(!read_mark(&now)||!rpm_same(now,s->saved.rpm)||
    !offer_valid(wire,s->epoch,now,1,QUIESCENT)){s->quarantined=1;return 0;}
 if(!fw_release(&s->gpu)||!read_mark(&now)||!rpm_same(now,s->saved.rpm)){
  s->quarantined=1;
  return 0;
 }
 wire->phase=s->saved.phase=RETIRED;
 return 1;
}

/* Only for an offer never sent to any consumer. No kernel or DMA started.
 * A failed channel read still requires reverse release of our own clocks. */
static inline int cancel_private(struct fw_session *s,struct gpu_offer *w,rpm_reader read_mark){
 if(!s||!w||!read_mark||s->quarantined||s->saved.phase!=OFFERED||
    s->saved.held!=s->gpu.held||!offer_valid(w,s->epoch,s->saved.rpm,1,OFFERED))return 0;
 struct rpm_mark m={0};
 int stable=read_mark(&m)&&rpm_same(m,s->saved.rpm);
 int restored=fw_release(&s->gpu);
 if(!restored||!read_mark(&m)||!rpm_same(m,s->saved.rpm)||!stable){
  s->quarantined=1;
  return 0;
 }
 s->saved.phase=w->phase=RETIRED;
 return 1;
}

/* Quarantine here, in the common return path used by firmware and tests. */
static inline int reclaim_verified(struct fw_session *s,struct gpu_offer *wire,
 rpm_reader mark,int returned,int drained){
 if(!s)return 0;
 if(!returned||!drained||!reclaim_offer(s,wire,mark,returned,drained)){
  s->quarantined=1;return 0;
 }
 return 1;
}
