#include "fabric.h"
#include "bridge.h"
#include "mark.h"
extern void loader_checkpoint(uint64_t);
static volatile struct bridge_slot receipt __attribute__((used,aligned(128)))={
 .head=B_HEAD,.tail=B_TAIL
};
static int inspect_handoff(void){
 if(receipt.epoch==0)return 0;
 struct bridge_slot s=receipt;
 struct rpm_mark m={0},n={0};
 vm_offset_t rpm=ml_io_map(0x045f0000,0x7000);
 vm_offset_t gcc=ml_io_map(0x01434000,0x4000);
 int good=rpm && gcc && read_display_mark((const volatile uint32_t*)rpm,&m) &&
    offer_valid(&s.offer,s.epoch,m,1,OFFERED);
 int live=0;
 unsigned mask=0,again=0;
 struct a610_link route={.route=-5};
 if(good){
  const volatile uint32_t *cfg=(const volatile uint32_t*)(gcc+0x2000);
  if((cfg[1]&0x80000001u)==1){
   volatile uint32_t *cc=(volatile uint32_t*)ml_io_map(gta4l_a610.cc,gta4l_a610.cc_size);
   live=cc && supply_live(cc) && sm6115_handoff(cc,gta4l_a610.chip,gta4l_a610.cc) &&
      supply_live(cc);
   /* Only read inherited non-secure route metadata under an active offer.
    * No gate exercise, table replacement, DMA or CP submission. */
   if(live){
    mask=fabric_mask(cfg,cc);
    if(mask==FAB_ALL){
     gate_regs=gate_base((volatile uint32_t *)cfg);
     route.cc=cc;
     a610_check_route(&route);
     gate_regs=NULL;
    }
    again=fabric_mask(cfg,cc);
    live=(again&FAB_CFG) && supply_live(cc) &&
         sm6115_handoff(cc,gta4l_a610.chip,gta4l_a610.cc);
   }
  }
  good=read_display_mark((const volatile uint32_t*)rpm,&n)&&rpm_same(m,n);
 }
 int ok=bridge_consume(&s,m,good,live);
 receipt=s;
 hakios_cache_flush((vm_offset_t)&receipt,(vm_offset_t)&receipt+sizeof receipt);
 hakios_barrier();
 hakios_tl("r23: independent ACK=%u stable=%u live=%u accepted=%u\n",m.last_ack,good,live,ok);
 hakios_tl("r24: fabric=%x after=%x route=%d cb=%u match=%u ready_for_validation=%d\n",
   mask,again,route.route,route.user.bank,route.user.match,
   fabric_stable(mask,again,route.route,ok));
 loader_checkpoint(BRIDGE_CP);
 return 1;
}
