#define GX_TEST_ENTRY run_gx_cases
#include "gx_test.c"
#undef main
static unsigned rcg_writes,updates,stuck,delay_count,invalid,plain,extra,lag,ignore_cfg;
static void write_mock(unsigned r,uint32_t w){
 if(r==RCG_CMD||r==RCG_CFG){
  assert(held==4095 && rd(GX_POWER_REG)==0x80222000 && pattern==213);
  if(r==RCG_CMD){
   assert(w==1 && rd(RCG_CMD)==(plain?0:0x10));
   updates++;w|=rd(RCG_CMD);
  }
  else {
   assert(w==RCG_320||w==0);
   if(ignore_cfg){rcg_writes++;return;}
   if(!plain)v[RCG_CMD/4]=0x10|extra;
  }
  rcg_writes++;v[r/4]=w;return;
 }
 wr(r,w);
}
static void advance(unsigned n){
 delay_us(n);
 if(rd(RCG_CMD)&1){
  delay_count++;
  if(!stuck||updates!=stuck)v[RCG_CMD/4]=lag?0x10:0;
 }else if(updates && lag==1 && rd(RCG_CMD)==0x10)v[RCG_CMD/4]=0;
}
static int parent(void){return !invalid;}
static efi_status sim_enable(fw_clk *c,uintptr_t i){
 efi_status r=take(c,i);if(!r&&i==GFX)v[0x1054/4]=0x4221;return r;
}
int main(void){
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=up,.down=down,.enabled=enabled,.on=on,.set=set,.get=get};
 for(unsigned n=0;n<22;n++){
  struct gx_control p={.read=rd,.write=write_mock,.delay_us=advance};
  struct rcg_control g={.io=&p,.ready=parent};
  struct fw_session s={.gpu={.c=&c,.gx=&p,.rcg=&g}};
  struct gpu_offer w={0};
  held=writes=pattern=us=rcg_writes=updates=stuck=invalid=delay_count=plain=extra=lag=ignore_cfg=0;
  fail=faildrop=badread=badverify=mismatch=refused=COUNT;
  for(unsigned j=0;j<COUNT;j++)freq[j]=1;
  memset(v,0,sizeof v);
  v[GX_RESET_REG/4]=0x10;v[GX_CLAMP_REG/4]=0x21;v[GX_POWER_REG/4]=0x222001;
  v[0x100/4]=0xc0000007;v[0x104/4]=0x21;v[0x108/4]=0x55555555;v[0x10c/4]=0x55;v[0x110/4]=0x01200002;
  switch(n){
   case 1:v[RCG_CFG/4]=RCG_320;break;
   case 2:v[RCG_CFG/4]=0x203;break;
   case 3:v[RCG_CMD/4]=2;break;
   case 4:invalid=1;break;
   case 5:v[0x100/4]^=1u<<31;break;
   case 6:v[0x104/4]++;break;
   case 7:v[0x108/4]++;break;
   case 8:v[0x10c/4]++;break;
   case 9:v[0x110/4]^=2;break;
   case 10:stuck=1;break;
   case 11:stuck=2;break;
   case 12:badverify=GFX;break;
   case 13:v[0x110/4]|=0x8000;break;
   case 14:fail=GFX;break;
   case 16:plain=1;break;
   case 17:lag=1;break;
   case 18:lag=2;break;
   case 19:extra=0x20;break;
   case 20:v[RCG_CMD/4]=0x10;break;
   case 21:ignore_cfg=1;break;
  }
  /* Gate comes on with the branch and is removed on drop. */
  c.enable=sim_enable;
  int ok=reserve_offer(&s,&w,11,verify,sample);
  assert(ok==(n==0||n==1||n==11||n==15||n==16||n==17));
  if(ok){
   assert(rd(RCG_CFG)==RCG_320&&held==4095);
   if(n==15)v[RCG_CFG/4]=0x203;
   assert(cancel_private(&s,&w,sample)==(n<2||n==16||n==17));
  }
  if(n==19)assert(!updates);
  if(n==10||n==11||n==15||n==18||n==19){assert(s.quarantined&&held==4095&&g.owned);continue;}
  assert(!held&&!p.reset&&!p.unclamped&&!g.owned&&!s.quarantined);
  if(n==21)assert(!updates&&rcg_writes==1&&rd(RCG_CFG)==0);
  else if(n==0||n==12||n==16||n==17)assert(updates==2 && rcg_writes==4 && rd(RCG_CFG)==0 && g.restored);
  else assert(!rcg_writes&&!updates&&!g.restored);
 }
 puts("PASS 22 selector cases with CFG_DIRTY on acquire and restore: PLL1, live parents, inherited root, rejected transitions, restore and quarantine");
 return 0;
}
