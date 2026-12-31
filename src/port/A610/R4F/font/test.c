#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include "fneg.h"
int main(void){
 uint64_t q[64],ref[64];unsigned count=0;
 for(unsigned i=0;i<65536;i++){
  unsigned n=(i>>5)&31,d=i&31;
  for(unsigned j=0;j<64;j++)q[j]=0x0001000100010001ull*i^(j*0x87e0abfdd3210100ull);
  for(unsigned wide=0;wide<2;wide++){
   memcpy(ref,q,sizeof q);
   if (wide) __asm__ volatile("ldr q0,[%0]; fneg v0.8h,v0.8h; str q0,[%1]"::"r"(ref+n*2),"r"(ref+d*2):"memory","v0");
   else __asm__ volatile("ldr q0,[%0]; .inst 0x2ef8f800; str q0,[%1]"::"r"(ref+n*2),"r"(ref+d*2):"memory","v0");
   assert(gta_fneg_h(0x2ef8f800u|(wide<<30)|(n<<5)|d,q));
   assert(!memcmp(ref,q,sizeof q));count++;
  }
 }
 for(int i=10;i<32;i++)if(i!=30)assert(!gta_fneg_h(0x2ef8f800u^(1u<<i),q));
 printf("PASS %u differential cases incl register alias and upper lanes, 21 negative decodes\n",count);
}
