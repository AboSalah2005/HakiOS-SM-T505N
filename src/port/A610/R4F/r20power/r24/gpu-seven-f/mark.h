#pragma once
#include "offer.h"
/* SM-T505N only, word-aligned read-only view. No wrapping accepted.
 * Never infer a rail vote from a valid display transaction. */
static inline int mark_ack(const volatile uint32_t *r,unsigned id){
 return r[0]==0x20009 && r[2]==20 && !r[3] && r[4]==0x716572 &&
        r[5]==12 && r[6]==0x2367736d && r[7]==4 && r[8]==id;
}
static inline int mark_open(const volatile uint32_t *q,unsigned words,unsigned side){
 int open=0,mm=side==2;
 for(unsigned j=0;j+2<=words;j+=2){
  unsigned k=q[j];
  if(k==((side<<16)|2) && j+6<=words && q[j+2]==0x5f6d7072 &&
     q[j+3]==0x75716572 && q[j+4]==0x73747365)open=1;
  if(k==((side<<16)|3))open=0;
  if(side==1 && k==0x10009 && j+14<=words && q[j+4]==0x716572 &&
     !q[j+7] && q[j+8]==0x69786d6d && q[j+9]==1){
   if(q[j+11]==0x7a484b)return 0;
   mm=q[j+11]==0x78616d;
  }
 }
 return open&&mm;
}
static inline int read_display_mark(const volatile uint32_t *b,struct rpm_mark *out){
 if(!b||!out)return 0;
 const volatile uint32_t *toc=b+0x6f00/4;
 unsigned count=toc[1],seen=0;
 if(toc[0]!=0x67727430 || count>20)return 0;
 for(unsigned i=0;i<count;i++){
  const volatile uint32_t *e=toc+2+i*3;
  unsigned id=e[0],bit=id==0x61703272?1:id==0x72326170?2:0;
  if(!bit)continue;
  if((seen&bit)||e[1]!=(bit==1?0x200u:0x900u)||e[2]!=0x6f8)return 0;
  seen|=bit;
 }
 if(seen!=3)return 0;
 const volatile uint32_t *t=b+0x200/4,*r=b+0x900/4;
 unsigned x=t[0],y=r[0];
 if(x!=t[1]||y!=r[1]||y<0x368||y>0x390||(y-0x368)%40)return 0;
 unsigned n=(y-0x368)/40;
 if(x!=0x5d8+56*n)return 0;
 const volatile uint32_t *p=t+2+(0x5d8-56)/4;
 if(!mark_open(t+2,0x5d8/4,1)||!mark_open(r+2,0x368/4,2)||
    p[0]!=0x10009||p[2]!=40||p[3]||p[4]!=0x716572||p[5]!=32||p[6]!=20||
    !mark_ack(r+2+(0x368-40)/4,20))return 0;
 for(unsigned i=0;i<n;i++){
  const uint32_t expect[]={0x10009,0,40,0,0x716572,32,21+i,0,
      0x69786d6d,1,12,0x7a484b,4,(i&1)?0:39786};
  for(unsigned j=0;j<14;j++)if(t[2+0x5d8/4+14*i+j]!=expect[j])return 0;
  if(!mark_ack(r+2+0x368/4+10*i,21+i))return 0;
 }
 __atomic_thread_fence(__ATOMIC_SEQ_CST);
 if(t[0]!=x||t[1]!=x||r[0]!=y||r[1]!=y||toc[1]!=count||toc[0]!=0x67727430)return 0;
 *out=(struct rpm_mark){x,y,20+n};
 return 1;
}
