#pragma once
/* SM6115 GPU_CC_GX_GFX3D_CLK_SRC. Firmware owns PLL1, the domain
 * and branch. No modification of PLL, supply, or vote registers.
 * Only change the observed idle selector on a live, signed-off tree. */
enum { RCG_CMD=0x101c,RCG_CFG=0x1020,RCG_320=0x303, RCG_UPDATE=1, RCG_DIRTY_CFG=1u<<4 };
struct rcg_control {
 struct gx_control *io;
 int (*ready)(void);
 uint32_t prior,current,owned,restored;
};
static int rcg_ready(struct rcg_control *s){
 struct gx_control *p=s->io;
 return p&&p->unclamped&&!p->reset&&s->ready&&s->ready()&&
        (p->read(0x1054)&0x80000001u)==1 &&
        (p->read(0x100)&0x80400007u)==0x80000007u &&
        p->read(0x104)==0x21 && p->read(0x108)==0x55555555 &&
        (p->read(0x10c)&255)==0x55 &&
        (p->read(0x110)&0x01338002u)==0x01200002u;
}
static int rcg_change(struct rcg_control *s,unsigned from,unsigned to){
 struct gx_control *p=s->io;
 if(!rcg_ready(s)||p->read(RCG_CMD)!=0||p->read(RCG_CFG)!=from)return 0;
 p->write(RCG_CFG,to);
 /* CMD_DIRTY_CFG signals a staged selector. On gta4l the measured
  * state here is 0x10, before the UPDATE strobe, in either direction.
  * Never echo status bits, force ROOT_EN, or commit another change. */
 uint32_t cfg=p->read(RCG_CFG),status=p->read(RCG_CMD);
 if(cfg!=to){
  if(from==s->prior && cfg==from && !status &&
     p->read(RCG_CFG)==from && !p->read(RCG_CMD))s->owned=0;
  return 0;
 }
 if(status!=0 && status!=RCG_DIRTY_CFG)return 0;
 if(!rcg_ready(s))return 0;
 p->write(RCG_CMD,RCG_UPDATE);
 for(unsigned n=0;n<500;n++){
  p->delay_us(1);
  uint32_t cmd=p->read(RCG_CMD);
  if(cmd&~(RCG_UPDATE|RCG_DIRTY_CFG))return 0;
  if(cmd&(RCG_UPDATE|RCG_DIRTY_CFG))continue;
  s->current=p->read(RCG_CFG);
  return !cmd && s->current==to && rcg_ready(s);
 }
 return 0;
}
static int rcg_acquire(struct rcg_control *s){
 struct gx_control *p=s->io;
 if(!p||s->owned||s->restored)return 0;
 if(!rcg_ready(s)){
  LEASE_FAIL("gfx-parent",p->read(0x104),p->read(0x110));return 0;
 }
 s->prior=s->current=p->read(RCG_CFG);
 if(s->prior==RCG_320&&p->read(RCG_CMD)==0)return 1;
 if(s->prior!=0||p->read(RCG_CMD)!=0){
  LEASE_FAIL("gfx-rcg-busy",p->read(RCG_CMD),s->prior);return 0;
 }
 s->owned=1;
 if(!rcg_change(s,0,RCG_320)){
  LEASE_FAIL("gfx-rcg-update",p->read(RCG_CMD),p->read(RCG_CFG));return 0;
 }
 return 1;
}
static int rcg_drop(struct rcg_control *s){
 if(!s->owned)return 1;
 /* No blind rollback of a busy or externally modified root. */
 if(!rcg_change(s,RCG_320,s->prior)){
  LEASE_FAIL("gfx-rcg-restore",s->io->read(RCG_CMD),s->io->read(RCG_CFG));return 0;
 }
 s->owned=0;s->restored=1;
 return 1;
}
