#include "bridge.h"
static struct fw_session gpu_session;
static struct bridge_slot *gpu_slot;
static int bridge_begin(uintptr_t lo,uintptr_t hi){
 static efi_guid clock_id={0x241afae6,0x885f,0x4f6c,{0xa7,0xea,0xc2,0x8e,0xab,0x79,0xc3,0xe5}};
 if(gpu_used||gpu_slot||running_live||!PLAT||!str_eq(PLAT->name,"gta4l"))return 0;
 struct bridge_slot *s=bridge_find(lo,hi);
 if(!s)return 0;
 locate_power();
 gta_sample v;
 if(!primary_sample(&v)||v.mv<3800||v.temp<10||v.temp>35)return 0;
 if(BS->locate_protocol(&clock_id,NULL,(void**)&gpu_session.gpu.c)||
    !lookup_all(&gpu_session.gpu))return 0;
 uint64_t e;
 __asm__ volatile("mrs %0,cntvct_el0":"=r"(e));
 gpu_used=1;
 if(!reserve_offer(&gpu_session,&s->offer,e,gpu_readback,fw_mark)){
  print("r24 reserve failed mark=%d resource=%d held=%x changed=%x quarantine=%d\n",
    (uint64_t)(gpu_session.epoch==e),(uint64_t)gpu_session.gpu.step,
    (uint64_t)gpu_session.gpu.held,(uint64_t)gpu_session.gpu.changed,(uint64_t)gpu_session.quarantined);
  return 0;
 }
 s->epoch=e;
 gpu_slot=s;
 clean_dcache((uintptr_t)s,(uintptr_t)s+sizeof(*s));
 return 1;
}
static void bridge_end(int off,uint64_t reason,uint64_t cp){
 if(!gpu_slot)return;
 struct bridge_slot *s=gpu_slot;
 gpu_slot=NULL;
 flush_dcache((uintptr_t)s,(uintptr_t)s+sizeof(*s));
 int returned=bridge_returned(s,gpu_session.epoch,gpu_session.saved.rpm,off,reason,cp);
 if(!returned)gpu_session.quarantined=1;
 int released=returned&&reclaim_offer(&gpu_session,&s->offer,fw_mark,off,returned);
 print("r23 lease returned=%d off=%d released=%d quarantine=%d held=%x changed=%x\n",
   (uint64_t)returned,(uint64_t)off,(uint64_t)released,(uint64_t)gpu_session.quarantined,
   (uint64_t)gpu_session.gpu.held,(uint64_t)gpu_session.gpu.changed);
}
