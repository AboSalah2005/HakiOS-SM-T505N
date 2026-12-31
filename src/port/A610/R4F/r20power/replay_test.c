#define main run_old_test
#include "ring_test.c"
#undef main
#include "vote.h"
#include "replay.h"
int main(void){
 uint32_t t[448]={0},r[448]={0};
 struct gta_ring a={(uintptr_t)t,0x6f8,0x5d8},b={(uintptr_t)r,0x6f8,0x368};
 uint32_t keys[]={GPU_SWEN,GPU_VLVL,GPU_VLVL,GPU_SWEN};
 uint32_t vals[]={1,64,32,0};
 unsigned used=0;
 for(unsigned i=0;i<4;i++){
   uint32_t q[]={0x10009,0,40,0,0x716572,32,21+i,0,GPU_RWCX,0,12,keys[i],4,vals[i]};
   uint32_t ack[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,21+i,0};
   memcpy(t+2+a.at/4+14*i,q,56);memcpy(r+2+b.at/4+10*i,ack,40);
   assert(gpu_replay_at(a,b,i+1,0,&used)==(i==3));
 }
 assert(used==4);
 for(unsigned i=0;i<4;i++){
  unsigned j=2+b.at/4+10*i+8;r[j]++;
  assert(!gpu_replay_at(a,b,4,0,&used));r[j]--;
 }
 unsigned j=2+a.at/4+14+11;
 t[j]=GPU_SWEN;t[j+2]=0;assert(gpu_replay_at(a,b,2,0,&used)&&used==2);
 t[j+2]=1;assert(!gpu_replay_at(a,b,2,0,&used));
 puts("PASS CX replay, short transcript, duplicate enable, 4 malformed replies");
 return 0;
}
