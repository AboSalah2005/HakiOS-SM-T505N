#pragma once
/* ARM SMMUv2 CB_FSR[10:9] describes the active translation format.
 * Keep every other bit fatal, including SS, MULTI and unknown bits.
 * Never clear FSR, never filter global faults. */
#define BANK_FSR_STATUS (~0x600u)

/* Cold SM6115 CB0, isolated stream 0/1, no CP submissions. No global
 * resets or fault clearing. Abort rather than adopting an existing route.
 * Keep old state until the last write and prove rollback with readback. */
struct bind_io {
 void *ctx;
 int (*idle)(void *);
 uint32_t (*read)(void *,unsigned);
 void (*write)(void *,unsigned,uint32_t);
 void (*delay)(void *);
 /* Separate authorization from a lack of active routes. v7 has no
  * capability granting CB0, and may not use it for even an idle map. */
 int (*owns_bank)(void *);
 int (*run)(void *,uint64_t,const uint32_t *);

};
struct bind_report {
 unsigned retained,parked,empty_reads,cold_fsr,prior_tcr2,live_tcr2,rollback_offset,rollback_delta,fmt_seen,fail_offset,fail_mask,fail_before,fail_after,phase,format_stage,format_restored,armed_format,step,armed,bound,synced,restored,unsafe,reason,context,delta,pre[4];
};
enum { D_CB=0x8000,D_SMR=0x800,D_S2CR=0xc00,D_INV=0x8610,D_SYNC=0x87f0,D_BUSY=0x87f4 };
static int d_owned(const struct bind_io *p){
 return p->owns_bank && p->owns_bank(p->ctx) && p->idle(p->ctx);
}
static int d_sync(const struct bind_io *p){
 if(!d_owned(p))return 0;
 p->write(p->ctx,D_INV,0);
 if(!d_owned(p))return 0;
 p->write(p->ctx,D_SYNC,0);
 for(unsigned j=0;j<1000;j++){
  if(!d_owned(p))return 0;
  if(!(p->read(p->ctx,D_BUSY)&1))return 1;
  p->delay(p->ctx);
 }
 return 0;
}
static int d_stable(const struct bind_io *p,uint32_t cr){
 void *c=p->ctx;
 if(!d_owned(p)||p->read(c,0)!=cr||p->read(c,0x48)||(p->read(c,0x8058)&BANK_FSR_STATUS))return 0;
 if(p->read(c,0x1800)!=1||p->read(c,0x1000)!=0x1f301)return 0;
 for(unsigned j=0;j<4;j++)
  if(p->read(c,D_SMR+4*j)||(p->read(c,D_S2CR+4*j)&0x30000)!=0x20000)return 0;
 return 1;
}
static void d_prepared(const struct bind_io *p,uint64_t root,struct bind_report *r){
 void *c=p->ctx;
 *r=(struct bind_report){.reason=1};
 if(!root||root>>32||(root&4095)||!p->idle(c))return;
 if(!d_owned(p)){r->reason=5;return;}
 uint32_t cr=p->read(c,0);
 if((cr&9)||!(cr&(1u<<10))||!d_stable(p,cr)||
    p->read(c,0x20)!=0x4c017e04u||p->read(c,0x24)!=0x20000005u||
    p->read(c,0x28)!=0x5511||p->read(c,D_BUSY)&1)return;
 /* SM6115 live DT gfx3d_user and ARM SMMUv2. Hardware never sees a
  * valid SMR until the private tables and context have been verified. */
 const unsigned reg[]={0x1800,0x1000,0x8010,0x8030,0x8020,0x8024,0x8028,0x802c,0x8034,0x8038,0x803c,D_CB,D_S2CR,D_SMR};
 uint32_t value[]={1,0x1f301,0x38001,0x800020,(uint32_t)root,0,0,0,0,0x4ff44,0,0x27,0,0x80010000};
 enum { TOTAL=sizeof(reg)/sizeof(reg[0]), ENABLE=11 };
 uint32_t prev[TOTAL],set[TOTAL];
 unsigned n=0;
 r->reason=2;
 for(unsigned i=0;i<TOTAL;i++)prev[i]=p->read(c,reg[i]);
 /* Preserve the inherited TBI0/TBI1 pair. All test IOVAs are
  * untagged 32-bit, TTBR1 walks disabled. Reject readback drift
  * even in these two fields, and restore the exact snapshot. */
 r->prior_tcr2=prev[2];value[2]|=prev[2]&0x60u;
 /* SMR/S2CR are firmware-visible. This build does not write either.
  * CB0 is the board-specific nonsecure GPU bank with translation off. */
 for(unsigned j=0;j<4;j++)r->pre[j]=p->read(c,D_S2CR+4*j);
 /* Never change the meaning of GR1 while a bank is under inspection.
  * Require a prepared 64-bit stage-1 bank from the owner. Only the
  * type field classifies an inactive S2CR, preserve the entire word. */
 if((prev[ENABLE]&1)||prev[13]||prev[0]!=value[0]||prev[1]!=value[1])return;
 for(unsigned j=0;j<4;j++)
  if(p->read(c,D_SMR+4*j)||(r->pre[j]&0x30000)!=0x20000)return;
 for(unsigned i=0;i<TOTAL;i++)
  if(p->read(c,reg[i])!=prev[i])return;
 set[0]=prev[0];set[1]=prev[1];
 r->reason=3;
 if(!d_stable(p,cr))return;
 for(unsigned i=2;i<=ENABLE;i++){
  r->step=i+1;
  if(!d_stable(p,cr)||p->read(c,reg[i])!=prev[i])goto undo;
  if(i==ENABLE){
   if(!d_sync(p)){r->reason=4;goto unsafe;}
   r->synced++;
  }
  if(i==ENABLE){
   for(unsigned j=0;j<i;j++)if(p->read(c,reg[j])!=set[j])goto undo;
  }
  if(!d_stable(p,cr)||p->read(c,reg[i])!=prev[i])goto undo;
  for(unsigned j=0;j<4;j++)
   if(p->read(c,D_SMR+4*j)||p->read(c,D_S2CR+4*j)!=r->pre[j])goto unsafe;
  if(prev[i]!=value[i])p->write(c,reg[i],value[i]);
  r->armed=1;n=i+1;
  if(!d_owned(p))goto unsafe;
  set[i]=p->read(c,reg[i]);
  if(i==2)r->live_tcr2=set[i];
  if(set[i]!=value[i]){
   if(i!=ENABLE||(set[i]&0x11ffu)!=value[i]){
    r->fail_offset=reg[i];r->fail_mask=~0u;
    if(i<4||i>7){r->fail_before=value[i];r->fail_after=set[i];}
   }
   r->delta=(i==4||i==5||i==6||i==7)?1u:(set[i]^value[i]);
   if(i==ENABLE&&(set[i]&0x11ffu)==value[i])r->delta=0;
   if(set[i]==prev[i]){n=i;goto undo;}
   /* Read-as-one bits are allowed only on the disabled bank's SCTLR
    * when all effective feature bits match and the entry is ours. */
   if(i!=ENABLE||(set[i]&0x11ffu)!=value[i])goto undo;
  }
 }
 if(!d_stable(p,cr))goto undo;
 for(unsigned j=0;j<=ENABLE;j++)if(p->read(c,reg[j])!=set[j])goto undo;
 if(p->read(c,D_SMR)!=prev[13]||p->read(c,D_S2CR)!=prev[12])goto unsafe;
 r->context=1;r->reason=0;
 if(p->run){
  int rc=p->run(c,root,r->pre);
  if(rc==2){r->retained=r->bound=1;return;}
  if(rc<0)goto unsafe;
  if(rc==0)r->reason=7;
  else r->bound=1;
 }
undo:
 /* The callback must have stopped the engine and detached the route. Remove visibility
  * first, then drain ASID 0 before reverting the private root. */
 while(n>2){
  unsigned i=--n;
  if(!d_stable(p,cr)||p->read(c,reg[i])!=set[i])goto unsafe;
  for(unsigned j=0;j<4;j++)if(p->read(c,D_S2CR+4*j)!=r->pre[j])goto unsafe;
  if(set[i]!=prev[i])p->write(c,reg[i],prev[i]);
  if(!d_owned(p))goto unsafe;
  uint32_t back=p->read(c,reg[i]);
  if(back!=prev[i]){
   r->rollback_offset=reg[i];r->rollback_delta=i>=4&&i<=7?1u:back^prev[i];goto unsafe;
  }
  if(i==ENABLE){
   if(!d_sync(p))goto unsafe;
   r->synced++;
  }
 }
 if(!d_stable(p,cr))goto unsafe;
 for(unsigned i=0;i<TOTAL;i++)if(p->read(c,reg[i])!=prev[i])goto unsafe;
 for(unsigned j=0;j<4;j++)
  if(p->read(c,D_SMR+4*j)||p->read(c,D_S2CR+4*j)!=r->pre[j])goto unsafe;
 r->restored=1;
 return;
unsafe:
 r->unsafe=1;
}

/* One owner, one cold nonsecure bank. No client can see a valid SMR.
 * GR1 is a distinct transaction. A format change may alter the view of
 * bank registers, so snapshot that view only after the format is stable,
 * then verify the original view again after rollback. */
static int match_field(const struct bind_io *p,struct bind_report *r,
                       unsigned offset,uint32_t mask,uint32_t want){
 uint32_t got=p->read(p->ctx,offset);
 if((got&mask)==(want&mask))return 1;
 if(!r->fail_mask){
  r->fail_offset=offset;r->fail_mask=mask;
  r->fail_before=want;r->fail_after=got;
 }
 return 0;
}
static int cold_ok(const struct bind_io *p,uint32_t cr,const uint32_t *slots,struct bind_report *r){
 if(!d_owned(p)){r->fail_offset=0xffff;r->fail_mask=~0u;return 0;}
 if(!match_field(p,r,0,~0u,cr)||!match_field(p,r,0x48,~0u,0)||
    !match_field(p,r,0x8058,BANK_FSR_STATUS,0)||!match_field(p,r,D_CB,1,0)||
    !match_field(p,r,D_BUSY,1,0))return 0;
 for(unsigned i=0;i<4;i++)if((slots[i]&0x30000)!=0x20000||
  !match_field(p,r,D_SMR+4*i,~0u,0)||!match_field(p,r,D_S2CR+4*i,~0u,slots[i]))return 0;
 return 1;
}
static void d_bind(const struct bind_io *p,uint64_t root,struct bind_report *r){
 void *c=p->ctx;
 *r=(struct bind_report){.reason=5};
 if(!root||root>>32||(root&4095)||!d_owned(p))return;
 uint32_t cr=p->read(c,0);
 if((cr&9)||!(cr&1024)||p->read(c,0x20)!=0x4c017e04||
    p->read(c,0x24)!=0x20000005||p->read(c,0x28)!=0x5511)return;
 uint32_t slots[4];
 for(unsigned i=0;i<4;i++)slots[i]=p->read(c,D_S2CR+4*i);
 if(!cold_ok(p,cr,slots,r))return;
 const unsigned fmt[]={0x1800,0x1000};
 const uint32_t expected[]={1,0x1f301};
 const unsigned fields[]={D_CB,0x8010,0x8020,0x8024,0x8028,0x802c,0x8030,0x8034,0x8038,0x803c};
 uint32_t before[10];
 for(unsigned i=0;i<10;i++)before[i]=p->read(c,fields[i]);
 if(p->read(c,fmt[0])==1&&p->read(c,fmt[1])==expected[1]){
  d_prepared(p,root,r);return;
 }
 if(p->read(c,fmt[0])||p->read(c,fmt[1]))return;
 unsigned written=0;
 r->reason=6;
 for(unsigned i=0;i<2;i++){
  r->format_stage=i+1;r->phase=1;
  if(!cold_ok(p,cr,slots,r)||!match_field(p,r,fmt[i],~0u,0)||
    (i&&!match_field(p,r,fmt[0],~0u,expected[0])))goto lost;
  p->write(c,fmt[i],expected[i]);
  r->armed_format=1;r->phase=2;
  if(!d_owned(p)){r->fail_offset=0xffff;r->fail_mask=~0u;goto lost;}
  /* Synchronize a posted write by reading its own register first.
   * A stale read must never authorize the next register. */
  uint32_t val=p->read(c,fmt[i]);
  if(val!=expected[i]){
    r->fail_offset=fmt[i];r->fail_mask=~0u;r->fail_before=expected[i];r->fail_after=val;
    if(!val&&cold_ok(p,cr,slots,r))goto unwind;
    goto lost;
  }
  r->phase=3;
  if(i==0)r->fmt_seen=p->read(c,0x8058);
  if(!cold_ok(p,cr,slots,r))goto lost;
  written++;
 }
 if(!d_stable(p,cr))goto lost;
 uint32_t parked_view[10];
 for(unsigned i=0;i<10;i++)parked_view[i]=p->read(c,fields[i]);
 unsigned fmt_seen=r->fmt_seen;
 d_prepared(p,root,r);
 r->fmt_seen=fmt_seen;
 r->format_stage=3;r->armed_format=1;
 if(r->retained)return;
 if(r->unsafe||(r->armed&&!r->restored))goto lost;
 /* A610 ID0 4c017e04 has S1TS, no S2TS. Do not request TYPE=0
  * (stage 2 only) on retirement. GR1 stays initialized. The inactive
  * CB register view must exactly match the disabled stage-1 snapshot.
  * Check the original cold routes independently of d_prepared. */
 if(written==2 && r->context && r->restored && r->synced==2 &&
    p->read(c,0x20)==0x4c017e04u){
  r->phase=6;
  for(unsigned i=0;i<16;i++){
   if(!cold_ok(p,cr,slots,r)||!d_stable(p,cr))goto lost;
   if((p->read(c,0x8020)&~4095u)==(uint32_t)root||
      (p->read(c,0x8028)&~4095u)==(uint32_t)root)goto lost;
   for(unsigned j=0;j<4;j++)if(slots[j]!=r->pre[j])goto lost;
   for(unsigned j=0;j<10;j++)if(p->read(c,fields[j])!=parked_view[j])goto lost;
   r->empty_reads++;
   if(i!=15)p->delay(c);
  }
  r->parked=1;
  return;
 }
 if(written==2)goto lost;
unwind:
 r->phase=4;
 while(written){
  unsigned i=--written;
  if(!cold_ok(p,cr,slots,r)||!match_field(p,r,fmt[i],~0u,expected[i]))goto lost;
  p->write(c,fmt[i],0);
  if(!cold_ok(p,cr,slots,r)||!match_field(p,r,fmt[i],~0u,0)){
   r->rollback_offset=fmt[i];goto lost;
  }
 }
 r->phase=5;
 if(!match_field(p,r,fmt[0],~0u,0)||!match_field(p,r,fmt[1],~0u,0))goto lost;
 for(unsigned i=0;i<10;i++){
  uint32_t restored=p->read(c,fields[i]);
  if(restored==before[i])continue;
  r->rollback_offset=fields[i];r->rollback_delta=i>=2&&i<=5?1u:restored^before[i];
  r->fail_offset=fields[i];r->fail_mask=~0u;goto lost;
 }
 r->format_restored=1;return;
lost:
 r->unsafe=1;r->restored=0;
}
