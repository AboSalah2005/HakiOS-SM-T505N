#define main run_prior
#include "test.c"
#undef main
#include "session.h"
static unsigned calls,drift;
static int read_mark(struct rpm_mark *m){
 *m=(struct rpm_mark){0x6b8,0x408,24};
 return ++calls!=drift;
}
int main(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=on,.set=set,.get=get};
 for(unsigned j=0;j<=COUNT+5;j++){
  struct fw_session s={.gpu={.c=&c}};
  struct gpu_offer w={0};
  for(unsigned n=0;n<COUNT;n++)freq[n]=1;
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  calls=held=0;drift=j;
  int ok=reserve_offer(&s,&w,10,verify,read_mark);
  if(j==1||j==2){assert(!ok&&!held&&s.quarantined==(j==2));continue;}
  assert(ok);
  if(j==5){w.phase=ACCEPTED;assert(!cancel_private(&s,&w,read_mark)&&held==4095);continue;}
  if(j>=6)faildrop=j-6;
  ok=cancel_private(&s,&w,read_mark);
  if(j>=6){assert(!ok&&s.quarantined&&held==s.gpu.held&&held);continue;}
  assert(ok==(j==0)&&!held&&!s.gpu.changed&&s.quarantined==!ok&&freq[GMU]==1&&freq[GFX]==1);
 }
 puts("PASS private offer release, all reader failures, accepted ownership and 12 release failures");
}
