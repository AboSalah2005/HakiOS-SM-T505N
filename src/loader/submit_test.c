#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bridge.h"
#include "../r24/gpu-retire/a610.c"
#include "command.h"
#include "../r24/gpu-retire/first.h"
#include "submit.h"
static uint32_t ring[A610_RING_WORDS],scratch[1024];
struct fake { unsigned pass,fail,waits; };
static int gate(void *a,uint64_t e){
 struct fake *f=a;return e==47&&f->fail!=1&&!(f->fail==2&&f->pass);
}
static int publish(void *a,uint32_t end){
 struct fake *f=a;
 assert(f->pass<2&&end==(f->pass?19:9));f->pass++;
 return f->fail!=3;
}
static int wait_one(void *a){return ++((struct fake *)a)->waits<4;}
static int sample(void *a,struct cp_sample *q){
 struct fake *f=a;unsigned p=f->pass,t=f->fail;
 q->idle=1;q->rp=q->wp=p==2?19:p?9:0;
 if(p==2){q->seen=ring[12];q->fence=ring[17];}
 if(t==4&&p==1)q->idle=0;
 if(t==5&&p==1)q->rp=8;
 if(t==6&&p==1)q->fault=1;
 if(t==7&&p==1)q->seen=ring[12];
 if(t==8&&p==1)ring[10]^=1;
 if(t==9&&p==2)q->seen^=1;
 if(t==10&&p==2)q->fence=0;
 if(t==11&&p==2)q->fault=1;
 if(t==12&&p==2)q->rp=8;
 if(t==13&&p==2)q->wp=18;
 if(t==14&&p==2)q->idle=0;
 if(t==15&&!p)q->fence=1;
 if(t==16&&!p)q->wp=1;
 if(t==17)return 0;
 return 1;
}
int main(void){
 struct rpm_mark m={0x5d8,0x368,20};
 struct bridge_slot init={.head=B_HEAD,.tail=B_TAIL,.epoch=47};
 assert(offer_start(&init.offer,47,4095,m,m,1,1));
 assert(bank_grant(&init,0xa2000000,0xfff00000,0x98f00000)&&bridge_begin_use(&init,m,1,FENCED_JOB));
 for(unsigned i=0;i<18+19*32;i++){
  struct bridge_slot s=init;
  struct fake f={.fail=i};
  struct cp_backend b={&f,gate,sample,publish,wait_one};
  memset(ring,0,sizeof ring);
  assert(first_stage(ring,A610_RING_WORDS,scratch,1024,47));
  if(i>=18)ring[(i-18)/32]^=1u<<((i-18)%32);
  int ok=cp_checked_post(&s,&b,ring,A610_RING_WORDS,47);
  assert(ok==(i==0)&&!bridge_drained(&s,47));
  if(i>=18||i==1||i>=15)assert(!f.pass);
  if(i>=2&&i<=8)assert(f.pass==1);
  if(!ok){assert(!bridge_finish_use(&s,m,1,1));continue;}
  assert(f.pass==2&&!cp_checked_post(&s,&b,ring,A610_RING_WORDS,47));
  s.completion|=GPU_IDLE|TLB_OUT|ROUTE_OUT|VOTE_OUT; /* mock teardown only */
  assert(first_completed(&s,47)&&bridge_finish_use(&s,m,1,1));
  assert(bank_retired(&s,47,0xa2000000,0xfff00000));
 }
 puts("PASS mock split 9/19, 17 gate/timeout/fault cases and 608 command bit mutations, no device access");
}
