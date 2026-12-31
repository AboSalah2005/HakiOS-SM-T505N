#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "row.h"
int main(void){
 _Alignas(8) uint32_t buf[829],dst[1200]; uint32_t seed=1;
 for(int i=0;i<4096;i++){
  uint32_t *src=buf+((i>>1)&1); uint32_t mask=i%2?0xff000000u:0;
  for(int j=0;j<828;j++)src[j]=(seed=1664525u*seed+1013904223u);
  for(int x=0;x<1200;x++)dst[x]=42;
  assert(gta_row(dst,src,0,828,138,1062,138,1062,mask));
  for(int x=0;x<1200;x++)assert(dst[x]==(x>=138&&x<1062?(src[(x-138)*828/924]|mask):42));
 }
 uint32_t *src=buf; assert(!gta_row(dst+1,src,0,828,138,1062,138,1062,0)); assert(!gta_row(dst,src,0,828,138,1062,139,1062,0));
 assert(!gta_row(dst,src,0,829,138,1062,138,1062,0));
 assert(!gta_row(dst,src,1,828,138,1062,138,1062,0));
 assert(!gta_row(dst,dst,0,828,138,1062,138,1062,0));
 puts("PASS 4096 rows, both alpha modes, margins, clipping, width, origin, alias");
}

