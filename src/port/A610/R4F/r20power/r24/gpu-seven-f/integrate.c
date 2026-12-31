/* Run the actual cold consumer with memory-backed devices, including the
 * actual parent tests, RPM parser, route logic and firmware receipt. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
typedef uintptr_t vm_offset_t;
#include "bridge.h"
#include "mark.h"
#include "supply.h"
#include "handoff.h"
#include "fixture.inc"
#include "a610.c"
#include "command.h"
#include "first.h"
#include "pinned.h"
enum { SCM_64=0x40000000, SCM_SIP=0x2000000, SCM_PAS_INIT_IMAGE=0x201,
 SCM_PAS_MEM_SETUP=0x202, SCM_PAS_AUTH_AND_RESET=0x205, SCM_PAS_SHUTDOWN=0x206,
 SCM_ONE_VALUE=1, SCM_THREE_VALUES=3, SCM_VALUE_AND_BUFFER=130 };
static unsigned pas_calls,inject,posted;
static uint8_t zap_test[4096];
static uint32_t ring[8192],scratch[1024];
static uintptr_t ml_io_map_wcomb(unsigned a,unsigned n){
 assert(a==0x98f00000&&n==4096&&pas_calls==2);
 return inject==5?0:(uintptr_t)zap_test;
}
static int hakios_scm_call(uint64_t op,int args,int id,uint64_t x,uint64_t y,uint64_t *out){
 static const unsigned seq[]={0x201,0x202,0x205,0x206};
 assert(pas_calls<4&&id==13&&op==(uint64_t)(SCM_64|SCM_SIP|seq[pas_calls]));
 switch(++pas_calls){
 case 1:assert(args==130&&x==0xb0100000&&!y);break;
 case 2:assert(args==3&&x==0x98f00000&&y==4096);break;
 case 3:assert(!memcmp(zap_test,ref_zap,2096));break;
 case 4:assert(posted==3);break;
 }
 *out=(inject==pas_calls);
 return inject==pas_calls+20?-1:0;
}
static volatile uint32_t *gate_regs;
static uint32_t gate_read(unsigned i){return gate_regs[i];}
static void gate_set(uint32_t x){(void)x;assert(0);}
static void gate_wait(void){assert(0);}
#include "../../../../R4E/gate.h"
static unsigned maps,reads,stores,cp,mode;
static uint32_t cc[0x9000/4],gcc[0x4000/4],mmu[2048],gpu[0xc000];
static unsigned query_pas(void){return 31;}
#define G(i) gcc[0x2000/4+(i)]
#define C(i) cc[(i)/4]
#define V C(0x5000)
static unsigned cb0[1024],stage_calls;
struct vctx;
static unsigned domain_stage(struct vctx *);
static uintptr_t ml_io_map(uint32_t base,uint32_t n){
 maps++;
 if(base==0x45f0000&&n==sizeof b)return (uintptr_t)b;
 if(base==0x1434000&&n==sizeof gcc)return (uintptr_t)gcc;
 if(base==0x5990000&&n==sizeof cc)return (uintptr_t)cc;
 if(base==0x5900000&&n==0x30000&&V==1)return (uintptr_t)gpu;
 if(base==0x59a0000&&n==0x2000&&V==1)return (uintptr_t)mmu;
 if(base==0x59a8000){assert(n==4096&&V==1&&G(1)==1&&G(3)==1&&G(6)==1);return (uintptr_t)cb0;}
 assert(base==0x59a0000&&n==4096&&V==1&&G(1)==1&&G(3)==1&&G(6)==1);
 reads++;
 return (uintptr_t)mmu;
}
#include "linkcheck.h"
static char logs[2048];
static void hakios_tl(const char *fmt,...){
 va_list args;va_start(args,fmt);vsnprintf(logs+strlen(logs),sizeof logs-strlen(logs),fmt,args);va_end(args);
}
static void hakios_cache_flush(uintptr_t a,uintptr_t e){assert(e-a==256||e-a==8192||e-a==4096||e-a==128);}
static void delay(unsigned n){assert(n==1||n==10);gpu[0x980]+=n*19;}
static unsigned inject_state,initial_slot;
static void hakios_barrier(void){
 /* Model a pair latched on the THRESHOLDS_1 write. */
 if(inject>=84&&posted==3&&gpu[0x808]==3&&!gpu[0x800]){
  if(gpu[0x807]==19){gpu[0x806]=0;gpu[0x210]=0x800005;}
  else if(inject!=86)gpu[0x210]=1;
  if(inject==85)gpu[0x201]=1;
  if(inject==87)gpu[0x808]=2;
 }
 if(inject>=81&&inject<=83&&posted==3&&gpu[0x808]==3&&!gpu[0x802]){
  gpu[0x806]=inject==83?9:0;gpu[0x807]=inject==82?19:gpu[0x806];
 }
 if(inject==0||(inject>=76&&inject<=80)){
  if(!posted&&gpu[0x8c2]==0x00800060&&!gpu[0x8c1])gpu[0x8c2]=0;
  if(!posted&&gpu[0x8c1]==0x40201b16)gpu[0x8c2]=0x00800060;
  if(posted==3&&gpu[0x808]==3){
   if(gpu[0x8c1])gpu[0x8c2]=0x00800060;
   else gpu[0x8c2]=0;
   if(inject>=76){const unsigned regs[]={0x8c2,0x8c1,0x8c3,0x90e,0x98d};gpu[regs[inject-76]]=1;}
  }
 }
 if(inject>=67&&inject<=70&&pas_calls==3){
  if(mmu[768]==initial_slot&&mmu[512]==0&&cb0[0]==0x27&&gpu[0x808]!=1&&
     (gpu[0x808]==3||!posted)&&zap_test[0]==ref_zap[0]&&inject_state==1){
    mmu[768]=0x20006300;
  }
  if(mmu[768]==0x20006300)inject_state=1;
  if(mmu[768]==((initial_slot&~0x30000u)|0x10000u)){
    assert(!mmu[512]&&!mmu[513]&&!mmu[514]&&!mmu[515]);
    if(inject==67||(inject==69&&!posted)){mmu[768]=initial_slot;inject_state=0;}
    if(inject==70)mmu[768]=0x210263fe;
  }
 }
 if(inject==6&&mmu[768]==0x20006300)mmu[768]=0x210263ff;
 if(inject>=35&&inject<=66&&mmu[768]==0x20006300)mmu[768]^=1u<<(inject-35);
 if(inject==7&&mmu[512]==0x80010000)mmu[512]=0;
 if(inject>=71&&inject<=75){
  const unsigned regs[]={0x8c2,0x8c1,0x8c3,0x90e,0x98d};
  gpu[regs[inject-71]]=0;
 }
 if(inject==8&&gpu[0x808]==1)gpu[0x808]=0;
 if(gpu[0x808]==1&&gpu[0x807]!=gpu[0x806]&&!(posted&&inject==9)){
  assert(mmu[512]==0x80010000&&mmu[768]==0x20006300&&cb0[0]==0x27&&cb0[8]==0xb0000000&&pas_calls==3);
  assert(gpu[0x807]==(posted==0?9:posted==1?11:19)&&posted<3);
  assert(gpu[0xe0b]==0x100000&&gpu[0xe0d]==0x120000&&gpu[0xe18]==0x804);
  assert(gpu[0x8601]==1&&gpu[0x8e05]==1&&gpu[0xae01]==1&&gpu[0x8e10]==23&&gpu[0x8e11]==28);
  assert(gpu[0x842]==1&&gpu[0xe00]==1&&gpu[0x8c2]==0x00800060&&gpu[0x8c1]==0x40201b16);
  assert(gpu[0x8c3]==48&&gpu[0x90e]==47&&gpu[0x98d]==1);
  posted++;
  if(posted==2){
   assert(pas_calls==3&&ring[9]==a610_type7(0x66,1)&&!ring[10]);
   if(inject==88)gpu[0x821]=1;
   if(inject==89)scratch[0]=1;
  }
  if(inject==9)return;
  if(inject==10)gpu[0x821]=1;
  if(inject==11)mmu[0x48/4]=1;
  if(inject==12)cb0[0x58/4]|=1;
  if(inject==13)C(0x100c)=1;
  gpu[0x806]=gpu[0x807];
  if(posted==3){
   assert(ring[9]==a610_type7(0x66,1)&&!ring[10]&&ring[12]==a610_type7(0x3f,3)&&ring[13]==0x1000200&&ring[15]==83);
   assert(ring[B_IB+31]==0x30&&ring[B_IB+32]==0x1200140&&ring[B_IB+34]==58);
   assert(ring[B_IB+36]==0&&ring[B_IB+37]==923&&ring[B_IB+58]==a610_type7(0x2c,1));
   for(unsigned x=0;x<924;x++)scratch[80+x]=ring[1024+(2*x+1)*69/154];
   scratch[32]=0x5aa55aa5;
   memcpy(scratch+56,ring+B_IB+26,16);scratch[60]=0xffe29933;
   memcpy(scratch+48,ring+B_IB+31,16);memcpy(scratch+52,ring+B_IB+36,8);
   scratch[0]=ring[B_IB+3]^(inject==14);scratch[16]=inject==15?0:ring[B_IB+B_WORDS-2];
  }
 }

 cb0[0x58/4]=(cb0[0x58/4]&~0x600u)|(mmu[0x1800/4]?0x400:0);
 if(V==0x80000001u || (V==1 && mode==4&&stores==0)){
  stores++;
  if(mode==1)return;
  V=1;
  if(mode==2)toc[0]=0;
 }else if(!V&&stores==1){
  stores++;V=mode==3?1:mode==4?0:0x80000000u;
 }
}
#include "consumer.h"
static unsigned domain_stage(struct vctx *v){stage_calls++;v->root=0xb0000000;
 memset(ring,0,sizeof ring);memset(scratch,0,sizeof scratch);
 assert(first_stage(ring,8192,scratch,1024,v->s->epoch));
 if(inject==16)ring[10]^=4;
 v->meta=1;v->meta_pa=0xb0100000;v->image=ref_zap;
 v->ring=ring;v->scratch=scratch;
 return 2;}
void loader_checkpoint(uint64_t n){assert(n==61023);cp++;}
static struct rpm_mark m;
static void init(unsigned n){
 pas_calls=posted=inject=0;memset(zap_test,0,sizeof zap_test);
 memset(gpu,0,sizeof gpu);stage_calls=0;memset(cb0,0,sizeof cb0);fill(n);logs[0]=0;gate_regs=NULL;
 mode=maps=reads=stores=cp=0;
 memset(cc,0,sizeof cc);memset(gcc,0,sizeof gcc);memset(mmu,0,sizeof mmu);
 C(0x1540)=C(0x100c)=V=0x80000000;
 C(0x1098)=C(0x1054)=C(0x1078)=G(1)=G(3)=G(6)=1;
 C(0x1124)=0x505;C(0x1020)=0x303;
 C(0x100)=0x80000007;C(0x104)=0x21;C(0x108)=0x55555555;C(0x10c)=0x55;C(0x110)=0x01200002;
 mmu[8]=0x48000004;mmu[9]=0x20000004;mmu[513]=0x80010000;mmu[769]=2;
 struct bridge_slot s={.head=B_HEAD,.tail=B_TAIL,.epoch=17};
 assert(read_display_mark(b,&m)&&offer_start(&s.offer,17,4095,m,m,1,1));
 assert(bank_grant(&s,0xa2000000,0xfff00000,0x98f00000));receipt=s;
}

static void setup(unsigned n){
 init(n);V=0;mode=4;mmu[513]=0;mmu[8]=0x4c017e04;mmu[9]=0x20000005;mmu[10]=0x5511;
 mmu[0]=0x220406;mmu[768]=0x210263ff;mmu[769]=0x2182e3ff;mmu[770]=0x11e263ff;mmu[771]=0x201e91ff;
 cb0[0]=0x21c10118;cb0[4]=0x60;
}
int main(void){
 assert(!inspect_handoff()&&!maps);
 for(unsigned priv=0;priv<4;priv++)for(unsigned n=0;n<=4;n+=2)for(unsigned k=0;k<=89;k++){
  setup(n);initial_slot=mmu[768]=0x200263ffu|(priv<<24);inject_state=0;inject=k;
  if(k==17)receipt.bank.mask=2;
  if(k==18)receipt.bank.mode=MAPPED_IDLE;
  if(k==19)mmu[513]=0x80010000;
  if(k==20)gpu[0x807]=1;
  if(k==25)mmu[0x48/4]=1;
  if(k==26)cb0[0x58/4]=2;
  if(k==27)receipt.bank.epoch++;
  if(k==28)receipt.head=0x3732475242445447ULL;
  if(k==29)gpu[0x830]=1;
  if(k==30)receipt.bank.zap_pa=0x55615000;
  if(k==31)receipt.bank.zap_pa=0x98f01000;
  if(k==32)receipt.bank.zap_pa=0xb0000000;
  if(k==33)receipt.bank.zap_pa=0;
  if(k==34)receipt.bank.zap_check++;
  if(k>=30&&k<=33)receipt.bank.zap_check=~receipt.bank.zap_pa;
  assert(inspect_handoff()&&cp==1&&!gate_regs);
  struct bridge_slot r=receipt;
  int ok=bridge_returned(&r,17,m,1,2,61023)&&bank_retired(&r,17,0xa2000000,0xfff00000);
  if(!k&&!n)printf("%s",logs);
  if(ok!=(k==0||k==67||k==81||k==84))fprintf(stderr,"unexpected case %u %s",k,logs);
  assert(ok==(k==0||k==67||k==81||k==84));
  if(k==17||k==18||k==27||k==28||(k>=30&&k<=34))assert(!maps);
  if((k>=1&&k<=8&&k!=4)||k==16||(k>=17&&k<=75&&k!=24&&k!=67&&k!=69))assert(!posted);
  if(k>=88)assert(posted==2&&pas_calls==3&&!ok);
  if(k>=76&&k<=87&&k!=81&&k!=84)assert(posted==3&&pas_calls==3&&!ok);
  if(k==67)assert(strstr(logs,"restores=2"));
  if(k==84)assert(strstr(logs,"stable=1 reset=1"));
  if(k&&k!=67&&k!=81&&k!=84){assert(!r.result||r.result==2);continue;}
  assert(!gpu[0x8601]&&!gpu[0x8e05]&&!gpu[0xae01]&&!gpu[0x8e10]&&!gpu[0x8e11]);
  assert(!gpu[0x842]&&!gpu[0xe00]&&!gpu[0x8c2]&&!gpu[0x8c1]);
  assert(!gpu[0x8c3]&&!gpu[0x90e]&&!gpu[0x98d]);
  assert(strstr(logs,"blit: row828 hits=924 bad=0 guard=0 first=ffe29933 stamp=5aa55aa5 valid=1"));
  assert(pas_calls==4&&posted==3&&r.completion==31&&first_completed(&r,17));
  assert(gpu[0x808]==3&&!gpu[0x830]&&!gpu[0x800]&&mmu[512]==0&&mmu[768]==initial_slot);
  assert(!cb0[8]&&cb0[0]==0x21c10118&&strstr(logs,"parked=1 inactive_reads=16"));
 }
 puts("PASS 1080 simulated cold boots including PAS, power, route, CP, DMA, stale loader and teardown rejection");
}
