#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <assert.h>
#include <string.h>
static unsigned reports;
static void print(const char *s,...){reports++;}
#include "diag.h"
#define main old_main
#include "test.c"
#undef main
#include "session.h"
static unsigned reads,bad;
static int sample(struct rpm_mark *m){*m=(struct rpm_mark){1,2,22+(++reads==bad)};return 1;}
static int no_mark(struct rpm_mark *m){return 0;}
static efi_status missing(fw_clk*c,const char*n,uintptr_t*r){return 42;}
int main(void){
 const char *why[]={"protocol-abi","gcc_gpu_cfg_ahb_clk","initial-mark","already-enabled","prior-rate","rate-set","domain-up","clock-enable","clock-on","register-readback","rpm-drift","session-state",0};
 for(unsigned k=0;k<13;k++){
  fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=on,.set=set,.get=get};
  struct fw_session s={.gpu={.c=&c}};
  struct gpu_offer w={0};
  for(unsigned n=0;n<COUNT;n++)freq[n]=1;
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  held=reads=bad=reports=0;lease_fault.why=0;
  switch(k){
   case 0:c.version++;break;
   case 1:c.id=missing;break;
   case 3:refused=GMU;break;
   case 4:freq[GMU]=0;break;
   case 5:mismatch=GFX;break;
   case 6:fail=GX;break;
   case 7:fail=GMU;break;
   case 8:badread=GFX;break;
   case 9:badverify=CX;break;
   case 10:bad=2;break;
   case 11:w.phase=OFFERED;break;
  }
  int ok=reserve_offer(&s,&w,42,verify,k==2?no_mark:sample);
  assert(ok==(why[k]==0)&&!reports);
  if(ok){assert(!lease_fault.why);assert(cancel_private(&s,&w,sample));}
  else{
   LEASE_FAIL("later",1,2);
   assert(lease_fault.why&&!strcmp(lease_fault.why,why[k]));
   if(k==1)assert(lease_fault.b==42);
   report_fault();assert(reports==1);
  }
  assert(!held&&!s.gpu.held&&!s.gpu.changed);
 }
 puts("PASS 12 first-fault routes and clean private release");
}
