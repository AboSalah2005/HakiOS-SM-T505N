#define main first_suite
#include "test.c"
#undef main
#include "session.h"
static unsigned bad, coldmask, writes[COUNT], tries,off_reads[COUNT];
static int good_off(unsigned i){
 assert((i==GMU||i==GFX)&& !(held&(1u<<i)));
 assert(held==((1u<<i)-1));
 off_reads[i]++;
 if(bad==1&&off_reads[i]==1)return 0;
 if(bad==2&&off_reads[i]==2)return 0;
 return 1;
}
static efi_status cold_on(fw_clk *c,uintptr_t i,uint8_t *p){
 *p=!!(held&(1u<<i));
 if(bad==3 && !*p)*p=1;
 return 0;
}
static efi_status cold_set(fw_clk *c,uintptr_t i,uint32_t n,uint32_t mode,uint32_t *out){
 assert(n!=0 && (i==GMU||i==GFX) && !(held&(1u<<i)));
 assert(mode==3);
 writes[i]++;
 if(bad==4)return 1;
 *out=freq[i]=n;
 if(bad==5)(*out)++;
 return 0;
}
static efi_status cold_get(fw_clk *c,uintptr_t i,uint32_t *p){
 *p=freq[i];
 if(bad==6 && held&(1u<<i))*p=0;
 if(bad==7)return 1;
 return 0;
}
static int ack(struct rpm_mark *m){*m=(struct rpm_mark){0x5d8,0x368,20};return 1;}
int main(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=cold_on,.set=cold_set,.get=cold_get};
 for(unsigned combination=0;combination<4;combination++)
 for(bad=0;bad<11;bad++){
  if(bad&&combination!=3)continue;
  struct fw_session s={.gpu={.c=&c,.cold_off=good_off}};
  struct gpu_offer w={0};
  held=0;fail=faildrop=badverify=refused=COUNT;
  memset(writes,0,sizeof writes);memset(off_reads,0,sizeof off_reads);
  if(bad==8)fail=GFX;
  if(bad==9)badverify=GMU;
  if(bad==10)faildrop=GFX;
  freq[GMU]=(combination&1)?0:100000000;
  freq[GFX]=(combination&2)?0:465000000;
  coldmask=((combination&1)?1u<<GMU:0)|((combination&2)?1u<<GFX:0);
  int ok=reserve_offer(&s,&w,10,verify,ack);
  assert(ok==(!bad||bad==2||bad==10));
  if(ok){
   assert(held==4095&&s.gpu.initialized==coldmask&&!s.gpu.retired);
   assert(freq[GMU]==200000000&&freq[GFX]==320000000);
   assert(offer_accept(&w,10,w.rpm,1,1)&&offer_done(&w,10,w.rpm,1,1));
   assert(reclaim_offer(&s,&w,ack,1,1)==(!bad));
  }
  if(bad==2||bad==10){assert(s.quarantined&&held);continue;}
  if(bad==1||bad==3||bad==7)assert(!writes[GMU]&&!writes[GFX]);
  assert(!s.quarantined&&!held&&!s.gpu.held&&!s.gpu.changed&&s.gpu.initialized==s.gpu.retired);
  if(s.gpu.initialized)assert(!fw_take(&s.gpu,verify));
  if(!bad){
   if(!(combination&1))assert(freq[GMU]==100000000&&writes[GMU]==2);
   if(!(combination&2))assert(freq[GFX]==465000000&&writes[GFX]==2);
  }
  tries++;
 }
 puts("PASS 14 cold clock cases: gated-only, mixed prior rates, no zero writes, release, quarantine and no reacquisition");
}
