#pragma once
#include "offer.h"
#define BRIDGE_CP 61023u
#define B_HEAD 0x3332475242445447ULL
#define B_TAIL 0x3332444e45415447ULL
struct bridge_slot {
 uint64_t head,epoch;
 struct gpu_offer offer;
 uint32_t result,ack;
 uint64_t reserved[5],tail;
};
_Static_assert(sizeof(struct bridge_slot)==128,"gta4l bridge slot");
static inline int bridge_layout(const struct bridge_slot *s){
 if(!s||s->head!=B_HEAD||s->tail!=B_TAIL)return 0;
 for(unsigned i=0;i<5;i++)if(s->reserved[i])return 0;
 return 1;
}
static inline struct bridge_slot *bridge_find(uintptr_t lo,uintptr_t hi){
 struct bridge_slot *hit=0;
 if(lo>hi||hi-lo<128||lo>~(uintptr_t)0-127)return 0;
 for(uintptr_t p=(lo+127)&~(uintptr_t)127;p<=hi-128;p+=128){
  struct bridge_slot *s=(struct bridge_slot*)p;
  if(!bridge_layout(s))continue;
  if(hit)return 0;
  for(unsigned j=8;j<120;j++)if(((const unsigned char*)s)[j])return 0;
  hit=s;
 }
 return hit;
}
/* This consumer never submits work or binds an address space.
 * The receipt certifies completion of a read-only inspection only. */
static inline int bridge_consume(struct bridge_slot *s,struct rpm_mark now,int valid,int live){
 if(!bridge_layout(s)||s->result||s->ack||!offer_valid(&s->offer,s->epoch,now,valid,OFFERED))return 0;
 if(!live){s->result=2;return 0;}
 if(!offer_accept(&s->offer,s->epoch,now,valid,live)||
    !offer_done(&s->offer,s->epoch,now,valid,1))return 0;
 s->ack=now.last_ack;
 s->result=1;
 return 1;
}
static inline int bridge_returned(const struct bridge_slot *s,uint64_t epoch,
 struct rpm_mark saved,unsigned all_off,uint64_t why,uint64_t at){
 return all_off==1 && why==2 && at==BRIDGE_CP && bridge_layout(s) &&
   s->epoch==epoch && s->result==1 && s->ack==saved.last_ack &&
   offer_valid(&s->offer,epoch,saved,1,QUIESCENT);
}
