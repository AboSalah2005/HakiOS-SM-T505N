#include "sm6115_plan.h"
/* Validate a firmware-owned SM6115 clock tree. Never reprogram a shared PLL.
 * Linux gpucc-sm6115.c and clk-alpha-pll.c, DEFAULT layout. */
static bool sm6115_configured(volatile uint32_t *cc,uint32_t chip,uint32_t base){
    struct a610_clock_plan p;
    if(!cc||!a610_make_plan(chip,base,19200000,320000000,&p))return false;
    unsigned i=p.pll/4,g=p.gfx.cmd/4,m=p.gmu.cmd/4;
    uint32_t mode=cc[i],user=cc[i+4],gm=cc[m],gx=cc[g];
    if((mode&0x80400007u)!=0x80000007u || (user&0x01338002u)!=0x01200002u ||
       cc[i+1]!=0x21 || cc[i+2]!=0x55555555 || (cc[i+3]&255)!=0x55 ||
       ((gm|gx)&1u))return false;
    uint32_t gm_cfg=cc[m+1],gx_cfg=cc[g+1];
    return a610_clocks_ready(&p,gm,gm_cfg,gx,gx_cfg,mode>>31,user&2)
      && mode==cc[i] && user==cc[i+4] && gm==cc[m] && gx==cc[g]
      && cc[i+1]==0x21 && cc[i+2]==0x55555555 && (cc[i+3]&255)==0x55
      && gm_cfg==cc[m+1] && gx_cfg==cc[g+1];
}

static bool sm6115_handoff(volatile uint32_t *cc,uint32_t chip,uint32_t base){
 return sm6115_configured(cc,chip,base)&&!((cc[0x1120/4]|cc[0x101c/4])&0x80000001u);
}
