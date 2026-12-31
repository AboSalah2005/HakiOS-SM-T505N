#define main run_lease_tests
#include "test.c"
#undef main
#include "session.h"
static unsigned reads,bad;
static int sample(struct rpm_mark *m){
 *m=(struct rpm_mark){0x648,0x3b8,22+(++reads==bad)};
 return 1;
}
int main(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=on,.set=set,.get=get};
 for(unsigned j=0;j<5;j++){
  for(unsigned n=0;n<COUNT;n++)freq[n]=1;
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  reads=held=0;bad=j;
  struct fw_session s={.gpu={.c=&c}};
  struct gpu_offer w={0};
  int ok=reserve_offer(&s,&w,10,verify,sample);
  if(j==1||j==2){assert(!ok&&s.quarantined&&!held);continue;}
  assert(ok&&held==4095);
  assert(offer_accept(&w,10,w.rpm,1,1));
  assert(!reclaim_offer(&s,&w,sample,0,0)&&held==4095);
  assert(offer_done(&w,10,w.rpm,1,1));
  assert(!reclaim_offer(&s,&w,sample,1,0)&&held==4095);
  ok=reclaim_offer(&s,&w,sample,1,1);
  if(j==3){assert(!ok&&s.quarantined&&held==4095);continue;}
  if(j==4){assert(!ok&&!held&&s.quarantined);continue;}
  assert(ok&&!held&&!s.gpu.changed&&w.phase==RETIRED);
  w=(struct gpu_offer){0};
  assert(!reserve_offer(&s,&w,10,verify,sample));
 }
 puts("PASS cross-owner acquisition, CPU/DMA release gates, RPM drift and replay rejection");
}

