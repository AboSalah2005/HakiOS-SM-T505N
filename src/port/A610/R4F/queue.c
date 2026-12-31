#include "queue.h"
static bool wait610(struct q610 *q,unsigned begin,unsigned end,uint32_t c){
    for(unsigned i=0;i<2000;i++){
        uint32_t r=0,w=0,s=0,f=0;
        if(!q->owned(q->ctx)||!q->sample(q->ctx,&r,&w,&s,&f)||
            r<begin||r>end||w!=end||f)return false;
        if(r==end && !(s&~1u)){
            if(!c)return true;
            if(!q->sync(q->ctx,q->scratch,128))return false;
            if(a610_fence_done(r,end,f,c,q->scratch[0],q->scratch[16])){
                return q->owned(q->ctx)&&q->sample(q->ctx,&r,&w,&s,&f)&&
                  r==end&&w==end&&!(s&~1u)&&!f;
            }
        }
        if(!q->delay(q->ctx))return false;
    }
    return false;
}
/* Only after the platform owner has completed CP initialization, including
 * the platform's authenticated handoff. No transition out of secure mode here. */
bool a610_verify_execution(struct q610 *q,uint32_t c){
    if(!q||q->phase!=READY610||!c||c==UINT32_MAX||!q->ring||!q->scratch||
       !q->owned||!q->sample||!q->sync||!q->publish||!q->delay)return false;
    q->phase=QUARANTINE610;
    uint32_t r=0,w=0,s=0,f=0;
    if(!q->owned(q->ctx)||!q->sample(q->ctx,&r,&w,&s,&f)||
       f||r!=w||!w||w>=A610_RING_WORDS-10||(s&~1u))return false;
    uint32_t *p=q->ring+w;
    if(!a610_fence_packet(p,A610_RING_WORDS-w,c))return false;
    q->scratch[0]=0;
    q->scratch[16]=0;
    if(!q->sync(q->ctx,q->scratch,128)||!q->sync(q->ctx,p,40)||
       !q->owned(q->ctx)||!q->publish(q->ctx,w+10)||!wait610(q,w,w+10,c))return false;
    q->phase=VERIFIED610;
    return true;
}
