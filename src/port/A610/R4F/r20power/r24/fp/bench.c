#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include HEADER
#define COUNT 4096
struct element {uint16_t a,b,c,op;} v[COUNT];
static unsigned s=43;
static unsigned rand16(void){s^=s<<13;s^=s>>17;s^=s<<5;return s&65535;}
int main(void){
 for(int mode=0;mode<3;mode++){
  uint16_t ui[]={0,0,0,0x3800,0x3c00,0x3c00,0xbc00,0x5400,0x4c00,0x4000};
  for(int i=0;i<COUNT;i++){
    uint16_t vals[3];
    for(int j=0;j<3;j++){
     unsigned x=rand16();
     vals[j]=mode==0?ui[x%10]:mode==1?x%0x3c01:x;
    }
    v[i]=(struct element){vals[0],vals[1],vals[2],i%4};
  }
  uint64_t sum=0;
  clock_t t=clock();
  for(int k=0;k<1024;k++)for(unsigned j=0;j<COUNT;j++){
   struct element a=v[(j+k)%COUNT];
   uint32_t f=0;
   sum+=lane_h(a.op,a.a,a.b,a.c,&f)+(f<<16);
  }
  printf("%d %llu %.3f\n",mode,(unsigned long long)sum,1e9*(clock()-t)/CLOCKS_PER_SEC/(1024.*COUNT));
 }
}
