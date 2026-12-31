/* Before display handoff only. A vote is scoped to this AP, active set,
 * SM6115 RWCX id 0. Never translate a max limit to a prior active vote.
 * A timeout leaves channel ownership uncertain, even on release. */
#pragma once
#include "rails.h"
enum { GPU_SWEN=0x6e657773, GPU_VLVL=0x6c766c76, GPU_RWCX=0x78637772 };
struct gpu_transaction {
 struct cx_fields prior;
 unsigned count;
 bool held, uncertain;
};
typedef bool (*gpu_send_t)(uint32_t,uint32_t);
static inline bool gpu_apply(struct gpu_transaction *s,gpu_send_t send,uint32_t key,uint32_t value){
 if(s->uncertain || !send(key,value)){s->uncertain=true;return false;}
 return true;
}
static inline bool gpu_take(struct gpu_transaction *s,struct cx_fields v,gpu_send_t send){
 if(!s||!send||s->held||s->uncertain||s->count||!rail_complete(v)||
    (v.seen&~7u)||((v.seen&1)&&v.limit<64))return false;
 s->prior=v;
 if(!v.enable){
  if(!gpu_apply(s,send,GPU_SWEN,1))return false;
  s->count++;
 }
 if(v.level<64){
  if(!gpu_apply(s,send,GPU_VLVL,64))return false;
  s->count++;
 }
 s->held=true;
 return true;
}
static inline bool gpu_drop(struct gpu_transaction *s,bool quiesced,gpu_send_t send){
 if(!s||!send||!quiesced||!s->held||s->uncertain)return false;
 if(s->prior.level<64&&!gpu_apply(s,send,GPU_VLVL,s->prior.level))return false;
 if(!s->prior.enable&&!gpu_apply(s,send,GPU_SWEN,0))return false;
 s->count=0;s->held=false;
 return true;
}

