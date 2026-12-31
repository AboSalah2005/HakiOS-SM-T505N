#pragma once
#include "decode.h"
/* Check the producer's epoch before accepting the resource snapshot.
   Screen and GPU share the transport. Call only under its owner lock. */
struct rpm_capture {
    const struct cx_exchange *data;
    unsigned count, first, last, overwritten;
    bool exclusive, same_epoch, queues_drained;
};
static bool cx_snapshot(const struct rpm_capture *p,struct cx_observed *out){
    if(!p || !out || !p->exclusive || !p->same_epoch || !p->queues_drained ||
       p->overwritten || !p->first || p->last<p->first ||
       p->last-p->first+1!=p->count)return false;
    return cx_recover(p->data,p->count,p->last,out)!=CX_INVALID;
}
