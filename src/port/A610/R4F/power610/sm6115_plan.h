/* SM6115 only. Frequencies in Hz. This module creates a clock plan; it does
 * not request shared rails or write hardware. Sources in ../r5/ports.md. */
#include <stdint.h>
#include <stdbool.h>
struct rcg_plan {uint32_t cmd,src,hid,parent,target;};
struct a610_clock_plan {uint32_t pll,wait;struct rcg_plan gmu,gfx;};
static bool a610_rate_ok(struct rcg_plan c){
    return c.hid<32 && c.src<8 && c.target &&
        (uint64_t)c.parent*2 == (uint64_t)c.target*(1+c.hid);
}
static bool a610_make_plan(uint32_t chip,uint32_t cc,uint32_t xo,uint32_t rate,
                           struct a610_clock_plan *out){
    if(!out||chip!=0x06010000||cc!=0x5990000||xo!=19200000||rate!=320000000)return false;
    struct a610_clock_plan q={.pll=0x100,.wait=8,
      .gmu={0x1120,5,5,600000000,200000000},
      .gfx={0x101c,3,3,640000000,320000000}};
    if(!a610_rate_ok(q.gmu)||!a610_rate_ok(q.gfx))return false;
    *out=q;
    return true;
}
static bool a610_clocks_ready(const struct a610_clock_plan *p,uint32_t gmu_cmd,
                              uint32_t gmu_cfg,uint32_t gfx_cmd,uint32_t gfx_cfg,
                              bool pll1_locked,bool aux_enabled){
    return p && p->pll==0x100 && p->gfx.src==3 && p->gfx.hid==3 &&
        p->gmu.src==5 && p->gmu.hid==5 && pll1_locked && aux_enabled &&
        !((gmu_cmd|gfx_cmd)&1) && (gmu_cfg&0x371f)==0x505 &&
        (gfx_cfg&0x371f)==0x303;
}
