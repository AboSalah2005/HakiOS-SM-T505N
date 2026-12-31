#pragma once
/* Single-threaded, pre-OS handshake. Pass snapshots by value, never
 * expose EFI pointers. Caller supplies independent RPM validation. */
struct rpm_mark { uint32_t tx,rx,last_ack; };
struct gpu_offer {
 uint32_t magic,version,size,owner;
 uint64_t epoch;
 uint32_t chip,held,gmu,gfx;
 struct rpm_mark rpm;
 uint32_t phase;
};
_Static_assert(sizeof(struct gpu_offer)==56,"gta4l offer ABI");
enum { OFFERED=1, ACCEPTED, QUIESCENT, RETIRED };
static inline int rpm_same(struct rpm_mark a,struct rpm_mark b){
 return a.tx==b.tx && a.rx==b.rx && a.last_ack==b.last_ack;
}
static inline int offer_valid(const struct gpu_offer *o,uint64_t epoch,struct rpm_mark now,
                              int rpm_valid,unsigned phase){
 return o && epoch && o->epoch==epoch && o->magic==0x41363130 && o->version==1 &&
  o->size==sizeof(*o) && o->owner==1 && o->chip==0x06010000 && o->held==0xfff &&
  o->gmu==200000000 && o->gfx==320000000 && o->phase==phase &&
  rpm_valid && rpm_same(o->rpm,now);
}
static inline int offer_start(struct gpu_offer *o,uint64_t epoch,unsigned held,
 struct rpm_mark before,struct rpm_mark now,int rpm_valid,int live){
 if(!o||o->phase||!epoch||held!=0xfff||!live||!rpm_valid||!rpm_same(before,now))return 0;
 *o=(struct gpu_offer){0x41363130,1,sizeof(*o),1,epoch,0x06010000,held,
                       200000000,320000000,now,OFFERED};
 return 1;
}
static inline int offer_accept(struct gpu_offer *o,uint64_t epoch,struct rpm_mark now,
 int rpm_valid,int live){
 if(!live||!offer_valid(o,epoch,now,rpm_valid,OFFERED))return 0;
 o->phase=ACCEPTED;
 return 1;
}
static inline int offer_done(struct gpu_offer *o,uint64_t epoch,struct rpm_mark now,
 int rpm_valid,int drained){
 if(!drained||!offer_valid(o,epoch,now,rpm_valid,ACCEPTED))return 0;
 o->phase=QUIESCENT;
 return 1;
}
