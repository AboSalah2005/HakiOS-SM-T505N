#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "handoff.h"
static uint32_t cc[0x6000/4];
static unsigned fail,stuck,writes;
static void hakios_barrier(void){writes++;}
static void delay(unsigned n){
 assert(n==1);
 unsigned reg[]={0x1120/4,0x101c/4};
 for(unsigned i=0;i<2;i++){
  uint32_t *v=&cc[reg[i]];
  if(*v&2){if(!(fail&(1u<<i)))*v&=0x7fffffff;}
  else if(!stuck)*v|=0x80000000;
 }
}
#include "roots.h"
int main(void){
 cc[64]=0x80000007;cc[65]=0x21;cc[66]=0x55555555;cc[67]=0x55;cc[68]=0x01200002;
 cc[0x1124/4]=0x505;cc[0x1020/4]=0x303;
 struct root_lease r={0};
 for(unsigned i=0;i<3;i++){
  cc[68]|=1u<<(15+i);assert(!roots_take(cc,&r)&&!writes);cc[68]=0x01200002;
 }
 cc[64]&=0x7fffffff;assert(!roots_take(cc,&r)&&!writes);cc[64]|=0x80000000;
 for(fail=0;fail<4;fail++){
  cc[0x1120/4]=cc[0x101c/4]=0x80000000;
  assert(roots_take(cc,&r)==!fail);
  assert(roots_drop(cc,&r)&&!r.owned);
  assert(cc[0x1120/4]==0x80000000&&cc[0x101c/4]==0x80000000);
 }
 fail=0;cc[0x1120/4]=2;
 assert(roots_take(cc,&r)&&r.owned==2);
 stuck=1;assert(!roots_drop(cc,&r)&&r.owned==2&&cc[0x1120/4]==2);
 puts("PASS root activation, PLL unlock, divider guards, rollback, existing clock ownership and stuck root");
}
