#include <assert.h>
#include <stdio.h>
#include "rails.h"
#include "budget.h"
static int writes;
static struct rail_pair pair;
static uint32_t cc[0x6000/4];
static void hakios_barrier(void){writes++;}
static void delay(unsigned n){(void)n;}
static bool gta4l_gpu_reserve(void){return rails_ready(&pair);}
static bool gta4l_gpu_release(void){return true;}
#include "handoff.h"
#include "adapter.h"
int main(void){
 uint32_t t[]={0x10009,0,52,0,0x716572,44,1,0,0x786d7772,0,24,0x6e657773,4,1,0x6c766c76,4,64,0};
 uint32_t a[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,1,0};struct cx_fields f={0};size_t u=0;
 assert(inspect_packet(t,18,a,10,1,&f,&u)==PKT_OK&&u==18&&rail_merge(&pair,t[8],f)&&pair.mx.level==64&&!pair.cx.seen);
 cc[64]=0x80000007;cc[65]=0x21;cc[66]=0x55555555;cc[67]=0x55;cc[68]=0x01200002;
 cc[0x1124/4]=0x505;cc[0x1020/4]=0x303;
 struct borrowed_power p={.cc=cc};
 struct domain_ops ops={&p,local_read,local_write,local_wait,local_reserve,local_release};
 struct domain_state ds={&ops,0};
 for(int c=0;c<=7;c++)for(int m=0;m<=7;m++){
  pair=(struct rail_pair){{c,UINT32_MAX,1,64},{m,UINT32_MAX,1,64}};
  if((c&6)==6&&(m&6)==6){assert(local_reserve(&p));assert(local_release(&p));}
  else assert(domain_acquire(&ds)==DOM_NO_SUPPLY);
  assert(!writes&&!p.borrowed&&!ds.owned);
 }
 pair.mx.level=32;assert(!local_reserve(&p));
 pair.mx.level=128;pair.cx.enable=0;assert(!local_reserve(&p));
 pair.cx.enable=1;pair.cx.limit=63;assert(!local_reserve(&p));
 pair.cx.limit=UINT32_MAX;
 cc[CX/4]=cc[GX/4]=0x222001;cc[CX_STAT/4]=0x5ff4;cc[GX_CLAMP/4]=1;
 cc[AHB/4]=0x80000001;cc[MMU_CLK/4]=0x80000000;
 assert(domain_acquire(&ds)==DOM_CX&&!ds.owned&&!p.borrowed&&writes==2&&cc[CX/4]==0x222001);
 puts("PASS 64 vote masks, invalid floors, inactive CX, timeout rollback");
 assert(gta_budget("remindd",1,0)==25&&!gta_budget("remindd",0,0)&&!gta_budget("remindd",1,1));
 assert(gta_budget("mediaanalysisd",1,0)==15 && gta_budget("photoanalysisd",1,0)==15);
 assert(gta_budget("homed",1,0)==20 && gta_budget("assetsd",1,0)==25);
 assert(gta_budget("BackgroundShortcutRunner",1,0)==25);
 const char *n[]={"analyticsdX","axassetsd","dasd","iconservicesagent","mobileassetd","PosterBoard","profiled","lsd","launchd","SpringBoard","backboardd","runningboardd","reminddX","Preferences","cfprefsd"};
 for(unsigned i=0;i<sizeof(n)/sizeof(*n);i++)assert(!gta_budget(n[i],1,0));
 puts("PASS exact process policy");
}
