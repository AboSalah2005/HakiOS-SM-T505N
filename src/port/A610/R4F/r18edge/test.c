#include "inspect.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 uint32_t t[448]={0x10009,0,40,0,0x716572,32,1,0,0x78637772,0,12,0x78616d,4,UINT32_MAX,0x6e657773,4,1,0x6c766c76,4,64};
 uint32_t r[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,1,0};
 size_t used=0;struct cx_fields o={0};
 for(unsigned i=1;i<=3;i++){
  t[10]=i*12;t[2]=28+t[10];t[5]=20+t[10];
  unsigned n=(11+3*i+1)&~1;
  for(unsigned j=0;j<n;j++)assert(inspect_packet(t,j,r,10,1,&o,&used)==PKT_SHORT);
  assert(inspect_packet(t,n,r,10,1,&o,&used)==PKT_OK);
  assert(used==n&&o.seen==(1u<<i)-1&&o.limit==UINT32_MAX);
 }
 assert(o.enable==1&&o.level==64);
 t[14]=t[11];assert(inspect_packet(t,20,r,10,1,&o,&used)==PKT_KVP);
 t[14]=0x6e657773;
 for(int j=0;j<10;j++)assert(inspect_packet(t,20,r,j,1,&o,&used)==PKT_SHORT);
 r[8]=2;assert(inspect_packet(t,20,r,10,1,&o,&used)==PKT_ACK);r[8]=1;
 for(unsigned k=0;k<65536;k++){
  t[12]=k;
  assert((inspect_packet(t,20,r,10,1,&o,&used)==PKT_OK)==(k==4));
 }
 t[12]=UINT32_MAX;assert(inspect_packet(t,20,r,10,1,&o,&used)==PKT_KVP);
 assert(o.enable==1&&o.level==64&&used==20);
 puts("PASS single/multi KVP, alignment, truncation, ACK mismatch, duplicates, length range, unchanged output on error");
}
