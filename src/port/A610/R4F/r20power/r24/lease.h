/* SM-T505N, ClockDxe 1.8 only. Run from idle firmware before OS handoff.
 * BSP resource references, never synthesize a PMIC or RPM floor. */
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
struct fw_gpu {fw_clk *c;uintptr_t ids[COUNT];uint32_t held,changed,prior[COUNT];unsigned step;};
static int is_domain(unsigned i){return i==CX||i==GX;}
static int lookup_all(struct fw_gpu *g){
 fw_clk *c=g->c;
 if(!c||g->held||g->changed||c->version!=0x10008||!c->id||!c->domain||
    !c->enable||!c->disable||!c->up||!c->down||!c->enabled||!c->on||!c->set||!c->get)return 0;
 for(unsigned i=0;i<COUNT;i++){
  g->step=i;
  if((is_domain(i)?c->domain:c->id)(c,gpu_names[i],&g->ids[i]))return 0;
  for(unsigned j=0;j<i;j++)if(is_domain(i)==is_domain(j)&&g->ids[i]==g->ids[j])return 0;
 }
 return 1;
}
static int exact_rate(fw_clk *c,uintptr_t id,uint32_t target){
 uint32_t out=0,actual=0;
 return !c->set(c,id,target,3,&out)&&out==target&&!c->get(c,id,&actual)&&actual==target;
}
/* Preserve the public offer bitmap. CX before fabric gates is a candidate
 * for cold SM6115, not a reason to relax the independent readbacks. */
static const uint8_t fw_order[]={CFG,PLL_SRC,PLL_DIV,CXO,AHB,CX,AXI,MEM,SNOC,GMU,GX,GFX};
_Static_assert(sizeof fw_order==COUNT,"clock order length");
static int fw_release(struct fw_gpu *g){
 fw_clk *c=g->c;
 for(int k=COUNT-1;k>=0;k--){
  unsigned i=fw_order[k];
  unsigned b=1u<<i;
  if(g->held&b){
   if((is_domain(i)?c->down:c->disable)(c,g->ids[i]))return 0;
   g->held&=~b;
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
 if(!g||g->held||g->changed||!verify||!lookup_all(g))return 0;
 fw_clk *c=g->c;
 for(unsigned k=0;k<COUNT;k++){
  unsigned i=fw_order[k];
  g->step=i;
  uintptr_t id=g->ids[i];unsigned b=1u<<i;
  if(i==GMU||i==GFX){
   uint8_t enabled=255;
   uint32_t req=i==GMU?200000000:320000000;
   if(c->enabled(c,id,&enabled)||enabled||c->get(c,id,&g->prior[i])||!g->prior[i])goto fail;
   if(g->prior[i]!=req){
    g->changed|=b;
    if(!exact_rate(c,id,req))goto fail;
   }
  }
  if((is_domain(i)?c->up:c->enable)(c,id))goto fail;
  g->held|=b;
  if((i==CFG||i==GMU||i==GFX)){
   uint8_t on=255;
   if(c->on(c,id,&on)||on!=1)goto fail;
  }
  if((i==CFG||i==CX||i==GMU||i==GX||i==GFX)&&!verify(i))goto fail;
 }
 g->step=COUNT;
 return 1;
fail:
 return fw_release(g)?0:-1;
}
