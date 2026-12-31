/* Active-set CX vote for the 320MHz SM6115 operating point only.
 * Caller serializes all RPM users. Does not infer ownership from a
 * clock enable bit, a transport ACK or zeroed memory. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "a610.h"
enum { RWCX610=0x78637772u, SWEN610=0x6e657773u, LVL610=0x6c766c76u };
struct cx_vote { uint32_t enabled,level; };
struct cx_ops {
    void *ctx;
    /* Hold exclusive ownership until release or externally reconciled failure. */
    bool (*lock_snapshot)(void *,struct cx_vote *);
    bool (*submit_ack)(void *,uint32_t type,uint32_t id,uint32_t key,uint32_t value);
    void (*unlock)(void *);
};
enum cx_phase { CX_FREE, CX_ACQUIRED, CX_UNCERTAIN };
struct cx_lease {
    const struct cx_ops *ops;
    struct cx_vote prior;
    enum cx_phase phase;
    bool raised,enabled;
};
static inline bool cx_request(struct cx_lease *s,uint32_t key,uint32_t value){
    if(s->ops->submit_ack(s->ops->ctx,RWCX610,0,key,value))return true;
    /* A late ACK may still be pending. Never issue the next packet. */
    s->phase=CX_UNCERTAIN;
    return false;
}
static inline bool cx_acquire(struct cx_lease *s,uint32_t chip,uint32_t speed_bin){
    if(!s||s->phase!=CX_FREE||!s->ops||!s->ops->lock_snapshot||
       !s->ops->submit_ack||!s->ops->unlock||chip!=0x06010000)return false;
    const struct a610_opp *p=a610_boot_opp(speed_bin);
    if(!p||p->hz!=320000000||p->rpm_level!=64)return false;
    struct cx_vote prior={UINT32_MAX,UINT32_MAX};
    if(!s->ops->lock_snapshot(s->ops->ctx,&prior))return false;
    if(prior.enabled>1||prior.level==UINT32_MAX){
        s->ops->unlock(s->ops->ctx);
        return false;
    }
    s->prior=prior;
    s->enabled=!prior.enabled;
    s->raised=prior.level<p->rpm_level;
    if(s->enabled&&!cx_request(s,SWEN610,1))return false;
    if(s->raised&&!cx_request(s,LVL610,p->rpm_level))return false;
    s->phase=CX_ACQUIRED;
    return true;
}
/* Parent release after the GPU's final child clock has been quiesced. */
static inline bool cx_release(struct cx_lease *s,bool quiesced){
    if(!s||s->phase!=CX_ACQUIRED||!quiesced)return false;
    if(s->raised&&!cx_request(s,LVL610,s->prior.level))return false;
    if(s->enabled&&!cx_request(s,SWEN610,0))return false;
    s->phase=CX_FREE;
    s->ops->unlock(s->ops->ctx);
    return true;
}
