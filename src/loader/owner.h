#include "bridge.h"
static struct fw_session gpu_session;
static struct bridge_slot *gpu_slot;
static uint64_t grant_lo,grant_hi,grant_zap;
#include "private_pool.h"
static int ui_owned;
static int bridge_begin(uintptr_t lo,uintptr_t hi,uint64_t first,uint64_t limit,int ui){
 if(first<hi||limit<=first||limit>0x100000000ULL||((limit|first)&4095)||
    limit-first<21u*4096u)return 0;
 static efi_guid clock_id={0x241afae6,0x885f,0x4f6c,{0xa7,0xea,0xc2,0x8e,0xab,0x79,0xc3,0xe5}};
 if(gpu_used||gpu_slot||running_live||!PLAT||!str_eq(PLAT->name,"gta4l")){
  print("r24 lease fail precondition used=%d slot=%d live=%d\n",
    (uint64_t)gpu_used,(uint64_t)(gpu_slot!=0),(uint64_t)(running_live!=0)); return 0;
 }
 struct bridge_slot *s=select_slot(lo,hi,ui);
 if(!s){print("r24 lease fail bridge slot\n");return 0;}
 locate_power();
 gta_sample v={0};
 if(!primary_sample(&v)){print("r24 lease fail gauge\n");return 0;}
 if(v.mv<GTA_GPU_LEASE_MV||v.temp<10||v.temp>35){
  print("r24 lease fail power mv=%d temp=%d\n",(uint64_t)v.mv,(uint64_t)v.temp);return 0;
 }
 if(!reserve_zap()){print("r24 lease fail private allocation\n");return 0;}
 print("r27p: private allocation pa=%x span=100000 type=2\n",grant_zap);
 efi_status status=BS->locate_protocol(&clock_id,NULL,(void**)&gpu_session.gpu.c);
 if(status){
  print("r24 lease fail clock protocol status=%x\n",(uint64_t)status);return 0;
 }
 if(!lookup_all(&gpu_session.gpu)){
  report_fault();
  print("r24 lease fail resource step=%d\n",(uint64_t)gpu_session.gpu.step);return 0;
 }
 uint64_t e;
 __asm__ volatile("mrs %0,cntvct_el0":"=r"(e));
 gpu_session.gpu.cold_off=gpu_idle;
 gpu_session.gpu.gx=&gx_ctl;
 gpu_session.gpu.rcg=&gfx_root;
 gpu_used=1;
 if(!reserve_offer(&gpu_session,&s->offer,e,gpu_readback,fw_mark)){
  report_fault();gx_report();
  print("r24 cold stage=%d cmd=%x cfg=%x gate=%x pll=%x init=%x retired=%x\n",
     (uint64_t)last_stage,(uint64_t)last_cmd,(uint64_t)last_cfg,(uint64_t)last_gate,(uint64_t)last_pll,
     (uint64_t)gpu_session.gpu.initialized,(uint64_t)gpu_session.gpu.retired);
  unsigned i=gpu_session.epoch==e && e?gpu_session.gpu.step:COUNT;
  print("r24 reserve failed step=%d name=%s held=%x changed=%x quarantine=%d\n",
    (uint64_t)i,i<COUNT?gpu_names[i]:(gpu_session.epoch?"offer":"pre-take"),(uint64_t)gpu_session.gpu.held,
    (uint64_t)gpu_session.gpu.changed,(uint64_t)gpu_session.quarantined);
  return 0;
 }
 print("r24 lease active ack=%d held=%x changed=%x\n",(uint64_t)s->offer.rpm.last_ack,
    (uint64_t)gpu_session.gpu.held,(uint64_t)gpu_session.gpu.changed);
 s->epoch=e;
 if(!zap_check_alloc(grant_zap,EfiLoaderData)||!(ui?grant31(s,first,limit,grant_zap):bank_grant(s,first,limit,grant_zap))){gpu_session.quarantined=1;return 0;}
 ui_owned=ui;
 grant_lo=first;grant_hi=limit;gpu_slot=s;
 clean_dcache((uintptr_t)s,(uintptr_t)s+sizeof(*s));
 return 1;
}
static void bridge_end(int off,uint64_t reason,uint64_t cp){
 if(!gpu_slot)return;
 /* Never trust a one-row receipt as proof that a live UI domain is idle.
  * Quarantine all owned pages, clocks and route until a physical reset. */
 if(ui_owned){
  gpu_session.quarantined=1;
  print("r31: UI domain retained until reset, no warm reuse\n");
  return;
 }
 struct bridge_slot *s=gpu_slot;
 gpu_slot=NULL;
 flush_dcache((uintptr_t)s,(uintptr_t)s+sizeof(*s));
 int returned=bridge_returned(s,gpu_session.epoch,gpu_session.saved.rpm,off,reason,cp);
 int drained=s->bank.zap_pa==grant_zap&&zap_check_alloc(grant_zap,EfiLoaderData)&&bank_retired(s,gpu_session.epoch,grant_lo,grant_hi);
 print("r24 receipt cpu=%d drained=%d kind=%d flags=%x\n",(uint64_t)returned,
  (uint64_t)drained,(uint64_t)s->kind,(uint64_t)s->completion);
 int released=reclaim_verified(&gpu_session,&s->offer,fw_mark,returned,drained);
 gx_report();
 if(!released)report_fault();
 print("r24 cold init=%x retired=%x\n",(uint64_t)gpu_session.gpu.initialized,(uint64_t)gpu_session.gpu.retired);
 print("r23 lease returned=%d off=%d released=%d quarantine=%d held=%x changed=%x\n",
   (uint64_t)returned,(uint64_t)off,(uint64_t)released,(uint64_t)gpu_session.quarantined,
   (uint64_t)gpu_session.gpu.held,(uint64_t)gpu_session.gpu.changed);
}
