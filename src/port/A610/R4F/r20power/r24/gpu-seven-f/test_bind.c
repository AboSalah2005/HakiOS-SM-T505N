#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "domain.h"
static uint32_t regs[0x9000/4],base[0x9000/4];
static unsigned permit,revoke,writes,drift;
static int owner(void *c){(void)c;return permit&&(!revoke||writes<revoke);}
static unsigned disturb;
static unsigned ro60,flip_tbi;
static unsigned inject_fsr,report_format;
static unsigned deny,lost,timeout,syncs,waits;
static int idle(void *c){(void)c;return !lost||writes<lost;}
static uint32_t read_reg(void *c,unsigned x){assert(idle(c)&&!(x%4)&&x<sizeof regs);return regs[x/4];}
static void write_reg(void *c,unsigned x,uint32_t v){
 assert(idle(c));
 assert(x!=D_SMR&&x!=D_S2CR);
 assert(x==0x1800||x==0x1000||x==D_INV||x==D_SYNC||x==0x8000||x==0x8010||
        (x>=0x8020&&x<=0x803c)||x==D_SMR||x==D_S2CR);
 if(x==D_INV||x==D_SYNC){
  assert(!v);
  if(x==D_SYNC){syncs++;if(timeout==syncs)regs[D_BUSY/4]=1;}
  return;
 }
 if(++writes==deny)return;
 if(x!=D_SMR)assert(!regs[D_SMR/4]);
 if(x==D_SMR&&v){
  assert(v==0x80010000&&!regs[D_S2CR/4]&&regs[D_CB/4]==0x27&&regs[0x8020/4]==0x70000000&&syncs);
 }
 if(x==0x8010&&ro60){assert((v&0x60)==0x60);v|=0x60;}
 if(x==0x8010&&flip_tbi&&v==0x38061)v^=0x40;
 regs[x/4]=v;
 if(x==0x1800&&report_format)regs[0x8058/4]=v?0x400|inject_fsr:0;
 if(writes==drift)regs[0x1000/4]^=0x10000;
}
static void spin(void *c){(void)c;waits++;
 if(waits==disturb){
  if(disturb%3==0)regs[D_SMR/4+1]|=0x80000000u;
  if(disturb%3==1)regs[0x8058/4]|=0x2;
  if(disturb%3==2)regs[D_CB/4]|=1;
 }}
static void init(void){
 memset(regs,0,sizeof regs);
 regs[0]=0x260406;regs[8]=0x4c017e04;regs[9]=0x20000005;regs[10]=0x5511;
 regs[D_CB/4]=0x21c14118;
 regs[0x1800/4]=1;regs[0x1000/4]=0x1f301;
 for(unsigned j=0;j<4;j++)regs[D_S2CR/4+j]=0x20000;
 permit=1;revoke=0;disturb=0;ro60=flip_tbi=0;report_format=inject_fsr=0;drift=0;
 writes=lost=deny=timeout=syncs=waits=0;
}
static struct bind_report run(uint64_t root){
 struct bind_io io={0,idle,read_reg,write_reg,spin,owner,0};
 struct bind_report r;
 memcpy(base,regs,sizeof regs);
 d_bind(&io,root,&r);
 if(r.parked){
  assert(!r.unsafe&&r.context&&r.restored&&r.synced==2&&r.empty_reads==16&&!r.format_restored);
  assert(!base[0x1800/4]&&!base[0x1000/4]);
  base[0x1800/4]=1;base[0x1000/4]=0x1f301;
  if(report_format)base[0x8058/4]=0x400;
 }
 if(!r.unsafe)assert(!memcmp(base,regs,sizeof regs));
 return r;
}
int main(void){
 init();struct bind_report r=run(0x70000000);
 assert(r.context&&r.restored&&!r.unsafe&&r.synced==2);
 unsigned max=writes;
 for(unsigned i=1;i<=max;i++){
  init();deny=i;r=run(0x70000000);assert(!r.context||r.unsafe);
  init();lost=i;r=run(0x70000000);assert(r.unsafe);
  init();drift=i;r=run(0x70000000);assert(r.unsafe&&writes==i);
  init();revoke=i;r=run(0x70000000);assert(r.unsafe&&writes==i);
 }
 for(unsigned i=0;i<4;i++){
  init();regs[D_SMR/4+i]=0x80000002;r=run(0x70000000);assert(!r.context&&!writes);
 }
 for(unsigned i=1;i<=2;i++){
  init();timeout=i;r=run(0x70000000);assert(waits==1000&&r.unsafe&&!r.restored);
 }
 unsigned reject[]={0,8,9,10,D_CB/4,D_BUSY/4,0x48/4,0x8058/4};
 for(unsigned i=0;i<sizeof(reject)/sizeof(reject[0]);i++){
  init();regs[reject[i]]^=1;r=run(0x70000000);assert(!r.context&&!writes);
 }
 init();regs[D_S2CR/4]=0x1200ff;assert(run(0x70000000).context&&regs[D_S2CR/4]==0x1200ff);
 init();run(0);run(1ull<<32);run(4097);assert(!writes);
 const uint32_t observed[]={0x210263ff,0x182e3ff,0x11e263ff,0x201e91ff};
 for(unsigned variant=0;variant<8;variant++){
  init();permit=variant&1;regs[0x1800/4]=(variant>>1)&1;
  regs[0x1000/4]=variant&4?0x1f301:0;
  regs[D_CB/4]=0x21c10118;memcpy(regs+D_S2CR/4,observed,sizeof observed);
  r=run(0x70000000);
  if(variant!=7&&variant!=1)assert(!r.context&&!r.armed&&!writes&&!syncs&&!r.unsafe);
  else assert(r.context&&r.restored&&syncs==2);
 }
 for(unsigned j=0;j<4;j++){
  init();regs[D_S2CR/4+j]=0;run(0x70000000);assert(!writes&&!syncs);
 }
 for(unsigned i=1;i<=max+2;i++){
  init();regs[0x1800/4]=regs[0x1000/4]=0;deny=i;r=run(0x70000000);
  assert(!r.context||r.unsafe);
  init();regs[0x1800/4]=regs[0x1000/4]=0;revoke=i;r=run(0x70000000);
  assert(r.unsafe&&writes==i);
 }
 init();regs[0x1800/4]=regs[0x1000/4]=0;drift=1;
 r=run(0x70000000);
 assert(r.unsafe&&r.fail_offset==0x1000&&r.fail_after==0x10000&&writes==1);
 init();regs[0x1800/4]=regs[0x1000/4]=0;deny=1;
 r=run(0x70000000);
 assert(!r.unsafe&&r.format_restored&&r.fail_offset==0x1800&&!r.fail_after);
 init();regs[0x1800/4]=regs[0x1000/4]=0;report_format=1;
 r=run(0x70000000);
 assert(r.context&&r.synced==2&&r.restored&&r.parked&&r.fmt_seen==0x400);
 for(unsigned b=0;b<32;b++){
  if(b==9||b==10)continue;
  init();regs[0x1800/4]=regs[0x1000/4]=0;report_format=1;inject_fsr=1u<<b;
  r=run(0x70000000);
  assert(r.unsafe&&r.fail_offset==0x8058&&r.fail_after==(0x400|inject_fsr)&&writes==1);
 }
 puts("PASS FSR 0x400 format change and all 30 non-format bits individually rejected");
 init();regs[0x1800/4]=regs[0x1000/4]=0;report_format=1;
 regs[0x8010/4]=0x60;ro60=1;r=run(0x70000000);
 assert(r.context&&r.parked&&r.restored&&r.live_tcr2==0x38061&&r.prior_tcr2==0x60);
 flip_tbi=1;r=run(0x70000000);
 assert(!r.context&&r.fail_offset==0x8010&&r.delta==0x40&&r.restored&&!r.parked);
 puts("PASS TCR2 preserve 0x60, observed 0x38061, reject TBI drift");
 for(unsigned i=1;i<=15;i++){
  init();regs[0x1800/4]=regs[0x1000/4]=0;disturb=i;
  r=run(0x70000000);assert(!r.parked&&r.unsafe&&!r.restored);
 }
 init();regs[0x1800/4]=regs[0x1000/4]=0;regs[0x8020/4]=0x70000000;
 r=run(0x70000000);assert(!r.parked&&r.unsafe);
 puts("PASS reject late fault, late stream, enable drift and retained table root");
 puts("PASS posted readback, inter-register drift, ignored first write");
 puts("PASS observed slots, prepared and cold CB0, idle stage 1 retirement, owner revoked at every store");
 puts("PASS CB0 rollback, denied writes, interrupted access, bounded sync and foreign contexts");
}