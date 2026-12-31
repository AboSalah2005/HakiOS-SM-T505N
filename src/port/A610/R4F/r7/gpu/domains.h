/* SM6115 gpucc. Single owner, from an idle cold GPU, after the shared
 * supply provider has reserved compatible CX/MX levels. No blind handoff. */
#include <stdint.h>
#include <stdbool.h>
enum { CX=0x106c,CX_STAT=0x1540,GX=0x100c,GX_RST=0x1008,
       GX_CLAMP=0x1508,AHB=0x1078,MMU_CLK=0x5000 };
#define ONBIT (1u<<31)
struct domain_ops {
    void *ctx;
    uint32_t (*rd)(void*,unsigned);
    void (*wr)(void*,unsigned,uint32_t);
    void (*delay)(unsigned);
    bool (*reserve_supplies)(void*);
    bool (*release_supplies)(void*);
};
enum power_result { DOM_OK,DOM_BUSY,DOM_NO_SUPPLY,DOM_CX,DOM_GX,DOM_AHB,DOM_MMU,DOM_RESTORE };
struct domain_state {const struct domain_ops *ops; unsigned owned;};
enum { SUPPLY=1,CX_VOTE=2,UNCLAMP=4,GX_VOTE=8,MMU_VOTE=16 };
static uint32_t getreg(const struct domain_ops *p,unsigned o){return p->rd(p->ctx,o);}
static void bit0(const struct domain_ops *p,unsigned o,unsigned value){
    p->wr(p->ctx,o,(getreg(p,o)&~1u)|value);
    (void)getreg(p,o);
}
static bool waitreg(const struct domain_ops *p,unsigned o,uint32_t mask,uint32_t wanted){
    for(unsigned i=0;i<500;i++){
        p->delay(1);
        if((getreg(p,o)&mask)==wanted)return true;
    }
    return false;
}
/* Called only before submission or after all DMA and clocks have quiesced.
 * Never remove a parent if a child failed to quiesce. */
static bool domain_release(struct domain_state *s){
    const struct domain_ops *p=s->ops;
    if(s->owned&MMU_VOTE){
        bit0(p,MMU_CLK,0);
        if(!waitreg(p,MMU_CLK,ONBIT|1,ONBIT))return false;
        s->owned&=~MMU_VOTE;
    }
    if(s->owned&GX_VOTE){
        bit0(p,GX,1);
        if(!waitreg(p,GX,ONBIT|1,1))return false;
        s->owned&=~GX_VOTE;
    }
    if(s->owned&UNCLAMP){
        bit0(p,GX_CLAMP,1);
        if(!(getreg(p,GX_CLAMP)&1))return false;
        s->owned&=~UNCLAMP;
    }
    if(s->owned&CX_VOTE){
        bit0(p,CX,1);
        if(!waitreg(p,CX_STAT,ONBIT,0)||!(getreg(p,CX)&1))return false;
        s->owned&=~CX_VOTE;
    }
    if(s->owned&SUPPLY){if(!p->release_supplies(p->ctx))return false;s->owned&=~SUPPLY;}
    return true;
}
static enum power_result domain_acquire(struct domain_state *s){
    const struct domain_ops *p=s->ops;
    if(!p||s->owned||!p->rd||!p->wr||!p->delay)return DOM_BUSY;
    if(!p->reserve_supplies||!p->release_supplies||!p->reserve_supplies(p->ctx))return DOM_NO_SUPPLY;
    s->owned=SUPPLY;
    enum power_result err=DOM_BUSY;
    if((getreg(p,CX)&(ONBIT|3))!=1 || (getreg(p,CX_STAT)&ONBIT) ||
       (getreg(p,GX)&(ONBIT|3))!=1 || !(getreg(p,GX_CLAMP)&1) ||
       (getreg(p,GX_RST)&1) || !(getreg(p,AHB)&1) || (getreg(p,MMU_CLK)&1))goto fail;
    err=DOM_CX;
    bit0(p,CX,0);s->owned|=CX_VOTE;
    if(!waitreg(p,CX_STAT,ONBIT,ONBIT)||(getreg(p,CX)&1))goto fail;
    err=DOM_AHB;
    if(!waitreg(p,AHB,ONBIT|1,1))goto fail;
    err=DOM_GX;
    bit0(p,GX_RST,1);p->delay(1);bit0(p,GX_RST,0);
    if(getreg(p,GX_RST)&1)goto fail;
    bit0(p,GX_CLAMP,0);s->owned|=UNCLAMP;
    if(getreg(p,GX_CLAMP)&1)goto fail;
    bit0(p,GX,0);s->owned|=GX_VOTE;
    if(!waitreg(p,GX,ONBIT|1,ONBIT))goto fail;
    err=DOM_MMU;
    bit0(p,MMU_CLK,1);s->owned|=MMU_VOTE;
    if(!waitreg(p,MMU_CLK,ONBIT|1,1))goto fail;
    return DOM_OK;
fail:
    return domain_release(s)?err:DOM_RESTORE;
}
