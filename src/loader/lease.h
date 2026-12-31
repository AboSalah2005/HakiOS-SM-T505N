/* SM-T505N, ClockDxe 1.8 only. Run from idle firmware before OS handoff.
 * BSP resource references, never synthesize a PMIC or RPM floor. */
#ifndef LEASE_FAIL
#define LEASE_FAIL(reason,a,b) ((void)0)
#endif
#include "gx.h"
#include "rcg.h"
typedef struct fw_clk fw_clk;
typedef efi_status (EFIAPI *lookup_t)(fw_clk*,const char*,uintptr_t*);
typedef efi_status (EFIAPI *ref_t)(fw_clk*,uintptr_t);
typedef efi_status (EFIAPI *on_t)(fw_clk*,uintptr_t,uint8_t*);
typedef efi_status (EFIAPI *rate_t)(fw_clk*,uintptr_t,uint32_t*);
struct fw_clk {
 uint64_t version;
 lookup_t id;
 ref_t enable,disable;
 on_t enabled,on;
 efi_status (EFIAPI *set)(fw_clk*,uintptr_t,uint32_t,uint32_t,uint32_t*);
 rate_t get;
 void *calc,*ext;
 lookup_t domain;
 ref_t up,down;
};
_Static_assert(__builtin_offsetof(fw_clk,domain)==80 && __builtin_offsetof(fw_clk,get)==56,"ClockDxe ABI");
enum {CFG,PLL_SRC,PLL_DIV,AXI,MEM,SNOC,CXO,AHB,CX,GMU,GX,GFX,COUNT};
static const char *const gpu_names[COUNT]={
 "gcc_gpu_cfg_ahb_clk","gcc_gpu_gpll0_clk_src","gcc_gpu_gpll0_div_clk_src",
 "gcc_bimc_gpu_axi_clk","gcc_gpu_memnoc_gfx_clk","gcc_gpu_snoc_dvm_gfx_clk",
 "gpu_cc_cxo_clk","gpu_cc_ahb_clk","cx_gdsc","gpu_cc_cx_gmu_clk","gx_gdsc","gpu_cc_gx_gfx3d_clk"};
struct fw_gpu {fw_clk *c;uintptr_t ids[COUNT];uint32_t held,changed,prior[COUNT];unsigned step;
 /* Optional only in the single-use cold bridge, never ordinary OS boot.
  * A first rate installed in firmware is not a restorable prior rate. */
 int (*cold_off)(unsigned);
 uint32_t initialized,retired;
 struct gx_control *gx;
 struct rcg_control *rcg;
};
static int is_domain(unsigned i){return i==CX||i==GX;}
static int lookup_all(struct fw_gpu *g){
 fw_clk *c=g->c;
 if(!c||g->held||g->changed||g->initialized||c->version!=0x10008||!c->id||!c->domain||
    !c->enable||!c->disable||!c->up||!c->down||!c->enabled||!c->on||!c->set||!c->get){
  LEASE_FAIL("protocol-abi",c?c->version:0,0x10008);return 0;
 }
 for(unsigned i=0;i<COUNT;i++){
  g->step=i;
  efi_status rc=(is_domain(i)?c->domain:c->id)(c,gpu_names[i],&g->ids[i]);
  if(rc){
   LEASE_FAIL(gpu_names[i],i,rc);return 0;
  }
  for(unsigned j=0;j<i;j++)if(is_domain(i)==is_domain(j)&&g->ids[i]==g->ids[j]){LEASE_FAIL("duplicate-id",i,j);return 0;}
 }
 return 1;
}
static int exact_rate(fw_clk *c,uintptr_t id,uint32_t target){
 uint32_t out=0,actual=0;
 efi_status rc=c->set(c,id,target,3,&out);
 if(rc||out!=target){LEASE_FAIL("rate-set",rc,out);return 0;}
 rc=c->get(c,id,&actual);
 if(rc||actual!=target){LEASE_FAIL("rate-verify",rc,actual);return 0;}
 return 1;
}
static int cold_idle(struct fw_gpu *g,unsigned i){
 uint8_t used=255,onval=255;
 fw_clk *c=g->c;
 if(!g->cold_off || (i!=GMU && i!=GFX))return 0;
 if(c->enabled(c,g->ids[i],&used)||used || c->on(c,g->ids[i],&onval)||onval)return 0;
 return g->cold_off(i);
}
static int fw_release(struct fw_gpu *g){
 fw_clk *c=g->c;
 for(int i=COUNT-1;i>=0;i--){
  unsigned b=1u<<i;
  if(i==GFX && g->rcg && !rcg_drop(g->rcg))return 0;
  if(g->held&b){
   if((is_domain(i)?c->down:c->disable)(c,g->ids[i]))return 0;
   g->held&=~b;
  }
  if(i==GX && g->gx && !gx_after(g->gx))return 0;
  if((g->initialized&b) && !(g->retired&b)){
   /* No SetClockFreq(0). The branch must be unreferenced and off.
    * Keep the initialization record until reset; no second acquisition. */
   if(!cold_idle(g,i)){LEASE_FAIL("cold-release",i,g->held);return 0;}
   g->retired|=b;
  }
  if(g->changed&b){
   if(!exact_rate(c,g->ids[i],g->prior[i]))return 0;
   g->changed&=~b;
  }
 }
 return 1;
}
/* Verify independently of firmware's requested frequency cache. */
typedef int (*verify_t)(unsigned);
static int fw_take(struct fw_gpu *g,verify_t verify){
 if(!verify||!lookup_all(g))return 0;
 fw_clk *c=g->c;
 for(unsigned i=0;i<COUNT;i++){
  g->step=i;
  uintptr_t id=g->ids[i];unsigned b=1u<<i;
  if(i==GMU||i==GFX){
   uint8_t enabled=255;
   uint32_t req=i==GMU?200000000:320000000;
   efi_status check=c->enabled(c,id,&enabled);
   if(check||enabled){LEASE_FAIL("already-enabled",check,enabled);goto fail;}
   check=c->get(c,id,&g->prior[i]);
   if(check){LEASE_FAIL("prior-rate",check,g->prior[i]);goto fail;}
   if(!g->prior[i]){
    if(!g->cold_off){LEASE_FAIL("prior-rate",check,0);goto fail;}
    if(!cold_idle(g,i)){LEASE_FAIL("cold-not-idle",i,g->held);goto fail;}
    uint32_t out=0;
    g->initialized|=b;
    check=c->set(c,id,req,3,&out);
    if(check||out!=req){LEASE_FAIL("cold-rate-set",check,out);goto fail;}
   }else if(g->prior[i]!=req){
    g->changed|=b;
    if(!exact_rate(c,id,req))goto fail;
   }
  }
  if(i==GX && g->gx){
   if(g->held!=((1u<<GX)-1) || !verify(CX) || !verify(GMU)){
    LEASE_FAIL("gx-parents",g->held,0);goto fail;
   }
   if(!gx_before(g->gx))goto fail;
  }
  efi_status status=(is_domain(i)?c->up:c->enable)(c,id);
  if(status){LEASE_FAIL(is_domain(i)?"domain-up":"clock-enable",i,status);goto fail;}
  g->held|=b;
  if(i==GX && g->gx){
   g->gx->delay_us(2);
   g->gx->active=g->gx->read(GX_POWER_REG);
  }
  if((i==CFG||i==GMU||i==GFX)){
   uint8_t on=255;
   status=c->on(c,id,&on);
   if(status||on!=1){LEASE_FAIL("clock-on",status,on);goto fail;}
  }
  if(g->initialized&b){
   uint32_t hz=0;
   status=c->get(c,id,&hz);
   if(status||hz!=(i==GMU?200000000u:320000000u)){
    LEASE_FAIL("cold-rate-live",status,hz);goto fail;
   }
  }
  if(i==GFX && g->rcg){
   if(g->held!=0xfff || g->rcg->io!=g->gx || !g->gx)goto fail;
   if(!rcg_acquire(g->rcg))goto fail;
  }
  if((i==CFG||i==CX||i==GMU||i==GX||i==GFX)&&!verify(i)){LEASE_FAIL("register-readback",i,g->held);goto fail;}
 }
 g->step=COUNT;
 return 1;
fail:
 return fw_release(g)?0:-1;
}
