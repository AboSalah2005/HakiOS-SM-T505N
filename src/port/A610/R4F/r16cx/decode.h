#pragma once
#include "../r7/gpu/cx.h"
/* Pure decoder. Caller supplies a complete, chronological series of active-set
 * requests and replies, under the same lock as the validated GLINK handoff.
 * Cannot establish a channel epoch or authorize writes on its own. */
struct cx_exchange { uint32_t tx[14],rx[10]; };
/* SM6115 sends a maximum-only request at id 1. It never supplies a
 * current level. Preserve presence separately, even when max=UINT32_MAX. */
enum cx_kind { CX_INVALID, CX_LIMIT_ONLY, CX_VOTE };
struct cx_observed { enum cx_kind kind; uint32_t max; bool have_max; struct cx_vote vote; };
static enum cx_kind cx_recover(const struct cx_exchange *log,unsigned count,uint32_t last,struct cx_observed *out){
    if(!log||!out||!count||count>31||count>last)return false;
    *out=(struct cx_observed){0};
    bool limit=false;
    uint32_t max=0;
    struct cx_vote v={UINT32_MAX,UINT32_MAX};
    for(unsigned i=0;i<count;i++){
        const uint32_t *t=log[i].tx,*r=log[i].rx;
        uint32_t id=last-count+1+i;
        if(t[0]!=0x10009||t[2]!=40||t[3]||t[4]!=0x716572||t[5]!=32||
           t[6]!=id||t[7]||t[10]!=12||t[12]!=4)return false;
        if(r[0]!=0x20009||r[2]!=20||r[3]||r[4]!=0x716572||r[5]!=12||
           r[6]!=0x2367736d||r[7]!=4||r[8]!=id)return false;
        if(t[8]!=RWCX610||t[9])continue;
        if(t[11]==0x78616d && id==1 && !limit && t[13]==UINT32_MAX){
            limit=true; max=t[13];
        } else if(t[11]==SWEN610&&t[13]<=1)v.enabled=t[13];
        else if(t[11]==LVL610&&t[13]!=UINT32_MAX)v.level=t[13];
        else return false;
    }
    enum cx_kind k=CX_INVALID;
    if(v.enabled<=1 && v.level!=UINT32_MAX)k=CX_VOTE;
    else if(limit && v.enabled==UINT32_MAX && v.level==UINT32_MAX)k=CX_LIMIT_ONLY;
    if(k!=CX_INVALID)*out=(struct cx_observed){k,max,limit,v};
    return k;
}
