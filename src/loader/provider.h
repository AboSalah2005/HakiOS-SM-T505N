#include "supply.h"
#include "lease.h"
#include "session.h"
static int gpu_used,os_started;
static uint32_t gx_rd(unsigned reg){
 return ((volatile uint32_t *)(uintptr_t)GPU_CC_BASE)[reg/4];
}
static void gx_wr(unsigned reg,uint32_t word){
 if(reg==RCG_CMD){if(word!=1)return;}
 else if(reg==RCG_CFG){if(word!=0 && word!=RCG_320)return;}
 else if(reg!=GX_CLAMP_REG && reg!=GX_RESET_REG)return;
 ((volatile uint32_t *)(uintptr_t)GPU_CC_BASE)[reg/4]=word;
 __asm__ volatile("dsb sy":::"memory");
}
static void gx_wait(unsigned us){BS->stall(us);}
static struct gx_control gx_ctl={.read=gx_rd,.write=gx_wr,.delay_us=gx_wait};
static int rcg_parents(void){
 volatile uint32_t *cc=(volatile uint32_t *)(uintptr_t)GPU_CC_BASE;
 return supply_stage(cc,R21_CX)&&supply_stage(cc,R21_GMU)&&supply_stage(cc,R21_GX);
}
static struct rcg_control gfx_root={.io=&gx_ctl,.ready=rcg_parents};
static void gx_report(void){
 print("r24 rcg prior=%x final=%x owned=%d restored=%d\n",
  (uint64_t)gfx_root.prior,(uint64_t)gfx_root.current,(uint64_t)gfx_root.owned,(uint64_t)gfx_root.restored);
 print("r24 gx initial=%x active=%x final=%x reset=%d unclamped=%d\n",
    (uint64_t)gx_ctl.initial,(uint64_t)gx_ctl.active,(uint64_t)gx_ctl.final,
    (uint64_t)gx_ctl.reset,(uint64_t)gx_ctl.unclamped);
}
static unsigned last_stage;
static uint32_t last_cmd,last_cfg,last_gate,last_pll;
static int gpu_idle(unsigned i){
 if(i!=GMU && i!=GFX)return 0;
 volatile const uint32_t *cc=(volatile const uint32_t *)(uintptr_t)GPU_CC_BASE;
 const unsigned reg=(i==GMU?0x1098:0x1054)/4;
 const unsigned cmd=(i==GMU?0x1120:0x101c)/4;
 int preserve=lease_fault.why!=NULL;
 if(!preserve)last_stage=i;
 /* GFX branch uses BRANCH_HALT_SKIP; require no enable request and the
  * firmware's independent off answer. GMU has a reliable HALT bit. */
 for(unsigned n=0;n<50;n++){
  uint32_t gate=cc[reg],request=cc[cmd];
  if(!preserve){last_gate=gate;last_cmd=request;last_cfg=cc[cmd+1];}
  if(!(request&1) && !(gate&1) && (i==GFX||(gate&0x80000000u)))return 1;
  BS->stall(10);
 }
 return 0;
}
static int gpu_readback(unsigned i){
 volatile uint32_t *cc=(volatile uint32_t *)(uintptr_t)GPU_CC_BASE;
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

 last_stage=i;
 if(i==GX){
  last_cmd=cc[0x100c/4];last_cfg=cc[0x1508/4];last_gate=cc[0x1008/4];
  last_pll=cc[0x1540/4];
  LEASE_FAIL("gx-readback",last_cmd,last_cfg);
 }
 if(i==GFX||i==GMU){
  unsigned cmd=(i==GMU?0x1120:0x101c)/4;
  last_cmd=cc[cmd];last_cfg=cc[cmd+1];last_gate=cc[(i==GMU?0x1098:0x1054)/4];
  if(i==GFX)last_pll=cc[0x100/4];
  LEASE_FAIL("register-readback",last_cmd,last_cfg);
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
 if(!primary_sample(&s)||s.mv<GTA_GPU_LEASE_MV||s.temp<10||s.temp>35)return 0;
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
