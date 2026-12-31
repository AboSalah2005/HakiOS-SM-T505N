#pragma once
/* SM6115 only. gpucc-sm6115.c: GPU_GX_BCR, CLAMP_IO | SW_RESET | VOTABLE.
 * Leave the power switch and every voltage vote with ClockDxe. */
enum { GX_RESET_REG=0x1008, GX_POWER_REG=0x100c, GX_CLAMP_REG=0x1508 };
struct gx_control {
 uint32_t (*read)(unsigned);
 void (*write)(unsigned,uint32_t);
 void (*delay_us)(unsigned);
 unsigned reset,unclamped;
 uint32_t initial,active,final;
};
static int gx_bit(struct gx_control *p,unsigned reg,unsigned set){
 uint32_t v=p->read(reg);
 p->write(reg,(v&~1u)|set);
 return (p->read(reg)&1u)==set;
}
static int gx_before(struct gx_control *p){
 if(p->reset||p->unclamped)return 0;
 p->initial=p->read(GX_POWER_REG);
 if((p->initial&0x80000007u)!=1 || !(p->read(GX_CLAMP_REG)&1) ||
    (p->read(GX_RESET_REG)&1) || (p->read(0x1054)&1)){
  LEASE_FAIL("gx-not-idle",p->initial,p->read(GX_CLAMP_REG));return 0;
 }
 p->reset=1;
 if(!gx_bit(p,GX_RESET_REG,1)){LEASE_FAIL("gx-assert",p->initial,0);return 0;}
 p->delay_us(1);
 if(!gx_bit(p,GX_RESET_REG,0)){LEASE_FAIL("gx-deassert",p->initial,0);return 0;}
 p->reset=0;
 p->unclamped=1;
 if(!gx_bit(p,GX_CLAMP_REG,0)){LEASE_FAIL("gx-unclamp",p->initial,0);return 0;}
 return 1;
}
static int gx_after(struct gx_control *p){
 if(!p->reset&&!p->unclamped)return 1;
 /* ClockDxe down issues a request. Do not assert isolation on a live GX. */
 for(unsigned n=0;n<500;n++){
  p->delay_us(1);
  p->final=p->read(GX_POWER_REG);
  if((p->final&0x80000007u)==1){
   if(p->reset){
    if(!gx_bit(p,GX_RESET_REG,0))return 0;
    p->reset=0;
   }
   if(p->unclamped){
    if(!gx_bit(p,GX_CLAMP_REG,1))return 0;
    p->unclamped=0;
   }
   return !(p->read(GX_RESET_REG)&1)&&(p->read(GX_CLAMP_REG)&1);
  }
 }
 LEASE_FAIL("gx-down-timeout",p->initial,p->final);
 return 0;
}
