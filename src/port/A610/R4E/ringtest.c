#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
typedef uintptr_t vm_offset_t;
static uint32_t area[0x7000/4];
static uint32_t rd(uintptr_t a){return *(uint32_t*)a;}
#include "ring.inc"
static void put(struct gta_ring q,unsigned pos,uint32_t v){*(uint32_t*)(q.base+8+pos)=v;}
static void fixture(unsigned count){
 memset(area,0,sizeof area); gta_msg=0;
 area[0x6f00/4]=0x67727430;area[0x6f04/4]=2;
 for(unsigned i=0;i<2;i++){
  unsigned a=0x6f08/4+3*i,off=i?0x900:0x200,id=(1+i)<<16;
  area[a]=i?0x72326170:0x61703272;area[a+1]=off;area[a+2]=0x6f8;
  uint32_t *base=area+off/4;
  base[0]=base[1]=i?0x368+40*count:0x5d8+56*count;
  base[2]=id|2;base[4]=0x5f6d7072;base[5]=0x75716572;base[6]=0x73747365;
 }
 assert(gta_rpm_channels((uintptr_t)area));
 for(unsigned i=0;i<=count;i++){
  unsigned tx=0x5d8-56+56*i, rx=0x368-40+40*i;
  unsigned t[]={0x10009,0,40,0,0x716572,32,20+i,0,0x69786d6d,1,12,i?0x7a484b:0x78616d,4,i%2?39786:0};
  unsigned r[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,20+i,0};
  for(unsigned j=0;j<14;j++)put(gta_tx,tx+4*j,t[j]);
  for(unsigned j=0;j<10;j++)put(gta_rx,rx+4*j,r[j]);
 }
}
int main(void){
 for(unsigned n=0;n<=4;n++){
  fixture(n);assert(gta_handoff(gta_tx,gta_rx)==!(n%2));
  assert(gta_msg==(n%2?0:20+n));
 }
 fixture(2);
 for(unsigned i=0;i<28;i++){
  uint32_t *w=area+(0x208+0x5d8)/4+i; *w^=1;
  assert(!gta_handoff(gta_tx,gta_rx)&&!gta_msg);*w^=1;
 }
 put(gta_rx,0x368+32,23);assert(!gta_handoff(gta_tx,gta_rx));
 fixture(2);put(gta_tx,0,0);assert(!gta_handoff(gta_tx,gta_rx));
 fixture(2);area[0x200/4]-=8;assert(!gta_rpm_channels((uintptr_t)area));
 puts("PASS cold, 1/2 balanced pairs, incomplete, 28 corrupt words, wrong ACK, lost OPEN, busy");
}
