#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include "math16.h"
int main(void){
 uint16_t v[]={0,0x8000,0x3c00,0xbc00,0x7c00,0x7e11,0x7d00,0x3ff,0x7bff};
 unsigned n=0;
 for(unsigned i=0;i<65536;i++)for(unsigned j=0;j<9;j++)for(unsigned op=0;op<4;op++)for(unsigned z=0;z<3;z++){
   uint32_t f=128,g=f;
   uint16_t a=z==0?i:v[j], b=z==1?i:z==2?0:v[j], c=z==2?i:v[(i+j)%9];
   assert(lane_h(op,a,b,c,&f)==baseline_lane(op,a,b,c,&g)&&f==g);
   n++;
 }
 printf("PASS %u operand cases and FPSR\n",n);
}
