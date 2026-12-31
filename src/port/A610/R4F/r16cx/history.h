#pragma once
#include "snapshot.h"
/* This belongs to the owner of the RPM channel. Epoch must come from
 * the owner, never from a reused message id. No hardware access here. */
struct power_history {
    uint64_t epoch;
    uint32_t last;
    struct cx_observed cx;
    bool valid;
};
static bool history_begin(struct power_history *h,uint64_t epoch,const struct rpm_capture *capture){
    *h=(struct power_history){0};
    if(!epoch || !cx_snapshot(capture,&h->cx))return false;
    h->last=capture->last;
    h->epoch=epoch;
    h->valid=true;
    return true;
}
/* Only the exact SM6115 display on/off exchange may advance the saved
 * state. Revoke it on any uncertain completion, gap or owner change. */
static bool history_display(struct power_history *h,uint64_t epoch,
        const struct cx_exchange *exchange,bool exclusive,bool drained){
    if(!h->valid)return false;
    h->valid=false;
    if(!exclusive || !drained || h->epoch!=epoch || !exchange || h->last==UINT32_MAX)return false;
    const uint32_t id=h->last+1;
    const uint32_t tx[14]={0x10009,0,40,0,0x716572,32,id,0,0x69786d6d,1,12,0x7a484b,4,(id&1)?39786:0};
    const uint32_t rx[9]={0x20009,0,20,0,0x716572,12,0x2367736d,4,id};
    for(unsigned i=0;i<14;i++)if(tx[i]!=exchange->tx[i])return false;
    for(unsigned i=0;i<9;i++)if(rx[i]!=exchange->rx[i])return false;
    h->last=id;
    h->valid=true;
    return true;
}
