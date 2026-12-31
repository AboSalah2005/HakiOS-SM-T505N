#pragma once
#include "contract.h"
#include "offer.h"
#define BRIDGE_CP 61023u
#define B_HEAD 0x3832475242445447ULL
#define B_TAIL 0x3832444e45415447ULL
/* Fixed, non-secure, one fixed self-test XNU bank lease on SM6115. No EFI
 * pointers, firmware pages, secure streams or global SMMU reset. */
struct bank_lease {
 uint64_t epoch,lo,hi;
 uint32_t chip,bank,sid,mask,mode,pages;
 uint64_t zap_pa,zap_check,reserved[8];
};
_Static_assert(sizeof(struct bank_lease)==128,"bank lease line");
struct bridge_slot {
 uint64_t head,epoch;
 struct gpu_offer offer;
 uint32_t result,ack;
 uint64_t receipt_epoch;
 uint32_t kind,completion,issued,seen,fence,read_ptr,write_ptr,fault;
 struct bank_lease bank;
 uint64_t tail;
};
_Static_assert(sizeof(struct bridge_slot)==256,"gta4l bridge slot");
static inline int bridge_layout(const struct bridge_slot *s){
 if(!s||s->head!=B_HEAD||s->tail!=B_TAIL)return 0;

 return 1;
}
static inline struct bridge_slot *select_slot(uintptr_t lo,uintptr_t hi,int ui){
 struct bridge_slot *hit=0;
 if(lo>hi||hi-lo<256||lo>~(uintptr_t)0-127)return 0;
 for(uintptr_t p=(lo+127)&~(uintptr_t)127;p<=hi-256;p+=128){
  struct bridge_slot *s=(struct bridge_slot*)p;
  if(ui?(s->head!=UI_HEAD||s->tail!=UI_TAIL):!bridge_layout(s))continue;
  if(hit)return 0;
  for(unsigned j=8;j<248;j++)if(((const unsigned char*)s)[j])return 0;
  hit=s;
 }
 return hit;
}

static inline struct bridge_slot *bridge_find(uintptr_t lo,uintptr_t hi){return select_slot(lo,hi,0);}
enum { INSPECT_ONLY=1, MAPPED_IDLE=2, FENCED_JOB=3 };
static inline int grant31(struct bridge_slot *s,uint64_t lo,uint64_t hi,uint64_t zap){
 if(!s||s->head!=UI_HEAD||s->tail!=UI_TAIL||!s->epoch||s->offer.rpm.last_ack!=20||
    !offer_valid(&s->offer,s->epoch,s->offer.rpm,1,OFFERED)||
    zap<0x80000000ULL||zap>=0x99000000ULL||(zap&0xfffffu)||zap+0x100000ULL>lo||
    hi<=lo||hi>0x100000000ULL||((lo|hi)&4095)||hi-lo<UI_BANK_PAGES*4096)return 0;
 const unsigned char *b=(const unsigned char*)s;
 for(unsigned j=72;j<248;j++)if(b[j])return 0;
 s->bank=(struct bank_lease){s->epoch,lo,hi,0x06010000,0,0,1,FENCED_JOB,UI_BANK_PAGES,zap,~zap,{0}};
 return 1;
}
/* v5 has its own markers so neither loader can accept the other ABI.
 * One outstanding request at most. A checkpoint proves CPU return only.
 * Completion is reported by the consumer after readback, never inferred
 * from a timeout. No jobs are issued by this interface. */

enum { VOTE_OUT=1, ROUTE_OUT=2, TLB_OUT=4, GPU_IDLE=8, FENCE_SEEN=16 };
static inline int bridge_clean(const struct bridge_slot *s){
 return bridge_layout(s)&&!s->result&&!s->ack&&!s->receipt_epoch&&!s->kind&&
    !s->completion&&!s->issued&&!s->seen&&!s->fence&&!s->read_ptr&&!s->write_ptr&&!s->fault;
}
static inline uint32_t bridge_cookie(uint64_t epoch){
 uint32_t x=(uint32_t)epoch ^ (uint32_t)(epoch>>32);
 x=(x^(x>>16))*0x7feb352du;
 x=(x^(x>>15))*0x846ca68bu;
 x^=x>>16;
 return (x==0 || x==0xffffffffu)?0x610ab239u:x;
}
static inline int bridge_drained(const struct bridge_slot *s,uint64_t e){
 if(!bridge_layout(s)||!e||s->receipt_epoch!=e||s->epoch!=e||s->fault)return 0;
 const unsigned detached=VOTE_OUT|ROUTE_OUT|TLB_OUT|GPU_IDLE;
 if(s->kind==FENCED_JOB)
  return s->completion==(detached|FENCE_SEEN) &&
   s->issued==bridge_cookie(e)&&s->seen==s->issued&&s->fence==~s->issued&&
   s->write_ptr==19&&s->read_ptr==s->write_ptr;
 return 0;
}
static inline int bank_valid(const struct bridge_slot *,uint64_t,uint64_t,uint64_t);
static inline int bridge_begin_use(struct bridge_slot *s,struct rpm_mark now,
 int valid,unsigned kind){
 if(!bridge_clean(s)||kind!=FENCED_JOB||!bank_valid(s,s->epoch,s->bank.lo,s->bank.hi)||
    !offer_accept(&s->offer,s->epoch,now,valid,1))return 0;
 s->kind=kind;
 s->receipt_epoch=s->epoch;
 if(kind==FENCED_JOB)s->issued=bridge_cookie(s->epoch);
 return 1;
}
static inline int bridge_finish_use(struct bridge_slot *s,struct rpm_mark now,int valid,int live){
 if(!bridge_layout(s)||s->result||s->ack)return 0;
 if(!live||!bridge_drained(s,s->epoch)||!offer_done(&s->offer,s->epoch,now,valid,1)){
  s->result=2;return 0;
 }
 s->ack=now.last_ack;s->result=1;return 1;
}
static inline int bridge_consume(struct bridge_slot *s,struct rpm_mark now,int valid,int live){
 if(!bridge_begin_use(s,now,valid,INSPECT_ONLY))return 0;
 if(live)s->completion=VOTE_OUT;
 return bridge_finish_use(s,now,valid,live);
}
static inline int bridge_returned(const struct bridge_slot *s,uint64_t epoch,
 struct rpm_mark saved,unsigned all_off,uint64_t why,uint64_t at){
 return all_off==1 && why==2 && at==BRIDGE_CP && bridge_layout(s) &&
   s->epoch==epoch && s->result==1 && s->ack==saved.last_ack &&
   offer_valid(&s->offer,epoch,saved,1,QUIESCENT);
}

static inline int bank_valid(const struct bridge_slot *s,uint64_t e,uint64_t lo,uint64_t hi){
 if(!bridge_layout(s)||!e||e!=s->epoch||e!=s->offer.epoch||!lo||hi<=lo||
    hi>0x100000000ULL||((hi|lo)&4095)||hi-lo<21u*4096u)return 0;
 const struct bank_lease *b=&s->bank;
 if(b->epoch!=e||b->lo!=lo||b->hi!=hi||b->chip!=0x06010000||b->bank||b->sid||
    b->mask!=1||b->mode!=FENCED_JOB||b->pages!=21)return 0;
 if(b->zap_pa<0x80000000ULL||b->zap_pa>=0x99000000ULL||(b->zap_pa&0xfffffu)||
    b->zap_check!=~b->zap_pa||b->zap_pa+0x100000ULL>lo)return 0;
 for(unsigned i=0;i<8;i++)if(b->reserved[i])return 0;
 return 1;
}
static inline int bank_grant(struct bridge_slot *s,uint64_t lo,uint64_t hi,uint64_t zap){
 if(!bridge_clean(s)||!offer_valid(&s->offer,s->epoch,s->offer.rpm,1,OFFERED))return 0;
 const unsigned char *b=(const unsigned char*)&s->bank;
 for(unsigned i=0;i<sizeof s->bank;i++)if(b[i])return 0;
 s->bank=(struct bank_lease){s->epoch,lo,hi,0x06010000,0,0,1,FENCED_JOB,21,zap,~zap,{0}};
 return bank_valid(s,s->epoch,lo,hi);
}
static inline int bank_page(const struct bank_lease *b,uint64_t p){
 return !(p&4095)&&p>=b->lo&&p<b->hi&&p<0x100000000ULL&&
  !(p>=0x55615000ULL&&p<0x55617000ULL);
}
static inline int bank_retired(const struct bridge_slot *s,uint64_t e,uint64_t lo,uint64_t hi){
 return bank_valid(s,e,lo,hi)&&bridge_drained(s,e)&&
   s->kind==FENCED_JOB&&s->result==1&&s->offer.phase==QUIESCENT;
}
