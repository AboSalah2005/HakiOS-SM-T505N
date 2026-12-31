#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include "math16.h"
static uint64_t s=987113;
static unsigned next_u16(void){s^=s<<13;s^=s>>7;s^=s<<17;return s&65535;}
int main(void){
 for(unsigned i=0;i<8000000;i++){
  uint16_t a=next_u16(),b=next_u16(),c=next_u16();
  if(i%8==3)c=(i&8)?0xf400:0x7400;
  uint32_t f=(i>>8)&128,g=f;
  uint16_t x=lane_h(i&3,a,b,c,&f),y=baseline_lane(i&3,a,b,c,&g);
  if(x!=y||f!=g){printf("mismatch %x %x %x op %u\n",a,b,c,i&3);return 1;}
 }
 puts("PASS 8000000 random/edge operands + sticky flags");
}
