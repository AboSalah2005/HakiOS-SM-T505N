#include "hw.h"
static bool owner610(void *p){
    struct hw610 *h=p;
    if(!h->owned(h->platform))return false;
    volatile uint32_t *r=h->regs;
    __asm__ volatile("dmb osh" ::: "memory");
    return r[0x800]==A610_RING_IOVA && !r[0x801] &&
        (r[0x802]&0x3fu)==12 && r[0x830]==A610_SQE_IOVA && !r[0x831];
}
static bool state610(void *p,uint32_t *rp,uint32_t *wp,uint32_t *status,uint32_t *fault){
    struct hw610 *h=p;
    if(!owner610(p))return false;
    volatile uint32_t *r=h->regs;
    *rp=r[0x806];*wp=r[0x807];*status=r[0x210];
    *fault=r[0x821]|h->translation_fault(h->platform);
    if(!h->published)h->old_tail=*wp;
    __asm__ volatile("dmb osh" ::: "memory");
    return true;
}
static bool sync610(void *p,volatile uint32_t *mem,unsigned bytes){
    struct hw610 *h=p;
    return h->dma_sync(h->platform,mem,bytes);
}
static bool doorbell610(void *p,unsigned next){
    struct hw610 *h=p;
    if(h->published||h->old_tail+10!=next||next>=A610_RING_WORDS||!owner610(p))return false;
    volatile uint32_t *r=h->regs;
    if(r[0x806]!=h->old_tail||r[0x807]!=h->old_tail||(r[0x210]&~1u)||
       r[0x821]||h->translation_fault(h->platform))return false;
    h->published=true;
    __asm__ volatile("dsb osh" ::: "memory");
    r[0x807]=next;
    __asm__ volatile("dsb osh" ::: "memory");
    return true;
}
static bool pause610(void *p){
    struct hw610 *h=p;
    return h->wait_us(h->platform,5);
}
bool a610_hw_verify(struct q610 *q,struct hw610 *h,uint32_t cookie){
    if(!q||!h||q->phase!=READY610||!h->regs||h->published||
       !h->platform||!h->owned||!h->translation_fault||!h->dma_sync||!h->wait_us)return false;
    q->ctx=h;q->owned=owner610;q->sample=state610;q->sync=sync610;
    q->publish=doorbell610;q->delay=pause610;
    return a610_verify_execution(q,cookie);
}
