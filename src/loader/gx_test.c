#define main test_original
#include "test.c"
#undef main
#include "session.h"
static unsigned v[0x1600/4],writes,pattern,scenario,us;
static uint32_t rd(unsigned r){assert(r<sizeof v && !(r%4));return v[r/4];}
static void wr(unsigned r,uint32_t w){
 assert(r==GX_RESET_REG||r==GX_CLAMP_REG);
 assert(!((w^rd(r))&~1u));
 assert((rd(GX_POWER_REG)&0x80000007)==1);
 assert((held&0x3ff)==0x3ff);
 writes++;
 pattern=pattern*10+(r==GX_RESET_REG?1:3)+(w&1);
 if(scenario==1&&writes==1)return;
 if(scenario==2&&writes==2)return;
 if(scenario==3&&writes==3)return;
 if(scenario==4&&writes==4)return;
 v[r/4]=w;
}
static void delay_us(unsigned n){us+=n;}
static efi_status up(fw_clk*c,uintptr_t i){
 if(i==GX){
  assert(pattern==213 && us==1 && rd(GX_CLAMP_REG)==0x20 && rd(GX_RESET_REG)==0x10);
  if(scenario==5)return 1;
  v[GX_POWER_REG/4]=0x80222000;
 }
 return take(c,i);
}
static efi_status down(fw_clk*c,uintptr_t i){
 if(i==GX&&scenario!=6)v[GX_POWER_REG/4]=0x222001;
 return drop(c,i);
}
static int sample(struct rpm_mark *m){*m=(struct rpm_mark){0x5d8,0x368,20};return 1;}
#ifndef GX_TEST_ENTRY
#define GX_TEST_ENTRY main
#endif
int GX_TEST_ENTRY(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=up,.down=down,.enabled=enabled,.on=on,.set=set,.get=get};
 for(scenario=0;scenario<=12;scenario++){
  struct gx_control p={.read=rd,.write=wr,.delay_us=delay_us};
  struct fw_session s={.gpu={.c=&c,.gx=&p}};
  struct gpu_offer w={0};
  for(unsigned n=0;n<COUNT;n++)freq[n]=1;
  held=writes=pattern=us=0;
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  memset(v,0,sizeof v);
  v[GX_RESET_REG/4]=0x10;v[GX_CLAMP_REG/4]=0x21;v[GX_POWER_REG/4]=0x222001;
  if(scenario==7)v[GX_POWER_REG/4]=0x80222000;
  if(scenario==8)v[GX_CLAMP_REG/4]=0x20;
  if(scenario==9)v[GX_RESET_REG/4]=0x11;
  if(scenario==10)v[0x1054/4]=1;
  if(scenario==11)fail=GFX;
  if(scenario==12)badverify=GX;
  int ok=reserve_offer(&s,&w,17,verify,sample);
  assert(ok==(scenario==0||scenario==4||scenario==6));
  if(ok){
   assert(held==4095 && p.active==0x80222000 && pattern==213);
   assert(cancel_private(&s,&w,sample)==(scenario==0));
  }
  if(scenario==4||scenario==6){assert(s.quarantined&&held==1023&&p.unclamped);continue;}
  if(scenario>=7&&scenario<=10)assert(!writes);
  else assert(rd(GX_RESET_REG)==0x10&&rd(GX_CLAMP_REG)==0x21);
  assert(!held&&!p.unclamped&&!p.reset&&!s.gpu.changed);
  if(!scenario)assert(pattern==2134 && p.initial==p.final);
 }
 puts("PASS 13 GX reset and clamp cases, no live reset, reverse teardown and quarantine");return 0;
}
