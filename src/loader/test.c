#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define EFIAPI
typedef uint64_t efi_status;
#include "lease.h"
static unsigned held,fail,faildrop,badread,badverify,mismatch,refused;
static uint32_t freq[COUNT];
static efi_status id(fw_clk*c,const char*n,uintptr_t*r){
 for(int i=0;i<COUNT;i++)if(!strcmp(n,gpu_names[i])){*r=i;return 0;}return 1;
}
static efi_status take(fw_clk*c,uintptr_t i){
 assert(held==((1u<<i)-1));if(i==fail)return 1;held|=1u<<i;return 0;
}
static efi_status drop(fw_clk*c,uintptr_t i){
 assert(held==((2u<<i)-1));if(i==faildrop)return 1;held^=1u<<i;return 0;
}
static efi_status enabled(fw_clk*c,uintptr_t i,uint8_t*v){*v=refused==i;return 0;}
static efi_status on(fw_clk*c,uintptr_t i,uint8_t*v){*v=badread!=i;return 0;}
static efi_status set(fw_clk*c,uintptr_t i,uint32_t n,uint32_t m,uint32_t*v){
 assert(m==3 && !(held&(1u<<i)));freq[i]=n;*v=n+(mismatch==i&&n!=1);return 0;
}
static efi_status get(fw_clk*c,uintptr_t i,uint32_t*v){*v=freq[i];return 0;}
static int verify(unsigned i){return badverify!=i;}
int main(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=on,.set=set,.get=get};
 for(unsigned n=0;n<COUNT;n++)freq[n]=1;
 for(unsigned j=0;j<6;j++)for(unsigned n=0;n<=COUNT;n++){
  struct fw_gpu g={.c=&c};
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  unsigned *inject[]={&fail,&faildrop,&badread,&badverify,&mismatch,&refused};*inject[j]=n;
  int ok=fw_take(&g,verify);
  assert(ok==!(n<COUNT&&(j==0||(j==2&&(n==CFG||n==GMU||n==GFX))||(j==3&&(n==CFG||n==GMU||n==GX||n==CX||n==GFX))||(j>=4&&(n==GMU||n==GFX)))));
  assert(g.held==held);
  if(ok){
   assert(freq[GMU]==200000000 && freq[GFX]==320000000);
   if(faildrop!=COUNT){assert(!fw_release(&g)&&g.held==held&&held);faildrop=COUNT;}
   assert(fw_release(&g));
  }
  assert(!held&&!g.held&&!g.changed&&freq[GMU]==1&&freq[GFX]==1);
 }
 struct fw_gpu g={.c=&c};c.version=0x10009;assert(!fw_take(&g,verify)&&!held);
 puts("PASS 78 lease cases and version rejection");return 0;
}
