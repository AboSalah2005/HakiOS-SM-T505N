#include <assert.h>
#include <stdio.h>
#include "vote.h"
static unsigned calls,failat;
static uint32_t keys[4],values[4];
static bool send_test(uint32_t key,uint32_t value){
 assert(calls<4);keys[calls]=key;values[calls]=value;
 return ++calls!=failat;
}
int main(void){
 for(unsigned seen=0;seen<8;seen++)for(unsigned e=0;e<2;e++)for(unsigned l=0;l<=128;l+=32){
  struct cx_fields f={seen,UINT32_MAX,e,l};
  struct gpu_transaction t={0};
  calls=failat=0;
  if((seen&6)!=6){assert(!gpu_take(&t,f,send_test)&&!calls);continue;}
  assert(gpu_take(&t,f,send_test)&&!gpu_take(&t,f,send_test));
  assert(!gpu_drop(&t,false,send_test));
  assert(gpu_drop(&t,true,send_test)&&!t.held);
  assert(calls==2*((!e)+(l<64)));
  if(!e)assert(keys[0]==GPU_SWEN&&values[0]==1&&keys[calls-1]==GPU_SWEN&&!values[calls-1]);
  if(l<64)assert(keys[!e]==GPU_VLVL&&values[!e]==64&&keys[!e+1]==GPU_VLVL&&values[!e+1]==l);
 }
 for(failat=1;failat<=4;failat++){
  calls=0;
  struct gpu_transaction t={0};
  struct cx_fields v={7,UINT32_MAX,0,32};
  if(gpu_take(&t,v,send_test))assert(!gpu_drop(&t,true,send_test));
  assert(t.uncertain&&!gpu_take(&t,v,send_test)&&!gpu_drop(&t,true,send_test)&&calls==failat);
 }
 puts("PASS CX active lease, 80 histories, 4 uncertain ACKs, restore, child quiescence");
}
