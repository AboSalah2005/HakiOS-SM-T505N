#include "supply.h"
#include "lease.h"
#include "session.h"
static int gpu_used,os_started;
static int gpu_readback(unsigned i){
 volatile uint32_t *cc=(volatile uint32_t *)(uintptr_t)0x05990000;
 unsigned stage;
 switch(i){
 case CFG:stage=R21_CFG;break;
 case CX:stage=R21_CX;break;
 case GMU:stage=R21_GMU;break;
 case GX:stage=R21_GX;break;
 case GFX:stage=R21_GFX;break;
 default:return 0;
 }
 for(unsigned n=0;n<50;n++){
  if(supply_stage(cc,stage) && (i!=GFX||supply_live(cc)))return 1;
  BS->stall(10);
 }

 return 0;
}
static int gpu_once(void){
 static efi_guid clock_id={0x241afae6,0x885f,0x4f6c,{0xa7,0xea,0xc2,0x8e,0xab,0x79,0xc3,0xe5}};
 static struct fw_session owner;
 struct gpu_offer private_offer={0};
 if(!PLAT||!str_eq(PLAT->name,"gta4l")||running_live||os_started||gpu_used)return 0;
 locate_power();
 gta_sample s;
 if(!primary_sample(&s)||s.mv<3800||s.temp<10||s.temp>35)return 0;
 if(BS->locate_protocol(&clock_id,NULL,(void**)&owner.gpu.c)||!lookup_all(&owner.gpu))return 0;
 uint64_t epoch;
 __asm__ volatile("mrs %0,cntvct_el0":"=r"(epoch));
 gpu_used=1;
 int enabled=reserve_offer(&owner,&private_offer,epoch,gpu_readback,fw_mark);
 /* Single-owner test only. Never publish this record or touch the GPU ring. */
 int live=enabled && gpu_readback(GFX);
 int released=enabled && cancel_private(&owner,&private_offer,fw_mark);
 print("a610-fw step=%d live=%d ack=%d released=%d held=%x changed=%x quarantine=%d\n",
  (uint64_t)owner.gpu.step,(uint64_t)live,(uint64_t)owner.saved.rpm.last_ack,
  (uint64_t)released,(uint64_t)owner.gpu.held,(uint64_t)owner.gpu.changed,(uint64_t)owner.quarantined);
 return live && released && !owner.quarantined;
}
