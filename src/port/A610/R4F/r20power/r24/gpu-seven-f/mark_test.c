#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "mark.h"
#include "stamp.h"
static uint32_t b[0x7000/4];
static uint32_t *toc=b+0x6f00/4,*t=b+0x200/4,*r=b+0x900/4;
static void fill(unsigned n){
 memset(b,0,sizeof b);
 const uint32_t entries[]={0x67727430,2,0x61703272,0x200,0x6f8,0x72326170,0x900,0x6f8};
 memcpy(toc,entries,sizeof entries);
 t[0]=t[1]=0x5d8+56*n;r[0]=r[1]=0x368+40*n;
 for(unsigned i=1;i<=2;i++){
  uint32_t open[]={(i<<16)|2,0,0x5f6d7072,0x75716572,0x73747365,0};
  memcpy((i==1?t:r)+2,open,sizeof open);
 }
 for(unsigned i=0;i<=n;i++){
  unsigned id=20+i;
  uint32_t request[]={0x10009,0,40,0,0x716572,32,id,0,0x69786d6d,1,12,i?0x7a484b:0x78616d,4,(id&1)?39786:0};
  uint32_t response[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,id,0};
  memcpy(t+2+0x5d8/4-14+14*i,request,sizeof request);
  memcpy(r+2+0x368/4-10+10*i,response,sizeof response);
 }
}
static unsigned rejected;
static void corrupt(uint32_t *p){
 struct rpm_mark out={1,2,3};
 struct rpm_mark cached={0};assert(read_display_mark(b,&cached));
 *p^=1;assert(!same_head(b,cached));assert(!read_display_mark(b,&out));*p^=1;
 assert(out.tx==1&&out.rx==2&&out.last_ack==3);rejected++;
}

int main(void){
 struct rpm_mark m={0};
 for(unsigned i=0;i<6;i++){fill(i);assert(read_display_mark(b,&m)==(i<2));}
 fill(0);assert(read_display_mark(b,&m)&&same_head(b,m));fill(1);assert(!same_head(b,m));
 assert(read_display_mark(b,&m)&&same_head(b,m));fill(2);assert(!same_head(b,m));
 fill(1);
 for(unsigned i=0;i<14;i++)corrupt(t+2+0x5d8/4+i);
 for(unsigned i=0;i<10;i++)if(i!=1&&i!=9)corrupt(r+2+0x368/4+i);
 corrupt(t);corrupt(t+1);corrupt(r);corrupt(r+1);
 assert(read_display_mark(b,&m)&&m.last_ack==21);
 printf("PASS exact display ACK21, %u invalid marks rejected\n",rejected);
}
