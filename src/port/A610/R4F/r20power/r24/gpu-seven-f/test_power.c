#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "moderate.h"
#include "neutral.h"
#include "light31.h"
#include "cadence.h"
#include "../../flow.h"
struct vctx { unsigned stay,phase,pas,posted,route_step;struct{uint32_t id0,id1,ctrl;}l;uint32_t *mmu;};
static unsigned reads,bad;
static int d_idle(struct vctx*v){return v->posted==0;}
static unsigned s2_cb0(struct vctx*v){(void)v;return 0x20006300u;}
static void delay(unsigned n){assert(n==1);}
static void hakios_barrier(void){}
static int route_is(struct vctx*v,unsigned m,unsigned p){return !m && ++reads!=bad&&v->mmu[768]==p&&!v->mmu[512];}
#include "attach31.h"
int main(void){
 assert(ui_default(50,50,1)==600&&ui_default(50,50,0)==50);
 for(unsigned t=0;t<=1000;t++)for(unsigned power=0;power<=1000;power+=5)for(unsigned i=0;i<=1000;i+=50){
  unsigned w=ui_light(i,t,power);
  assert(w<=t&&w<=power&&w<=i&&(w==i||w==t||w==power));
 }
 struct light_guard light={0};
 assert(panel_limit(&light,1,1,true,3751,25,490)==165);
 assert(panel_limit(&light,1,1,true,3751,25,490)==165);
 assert(panel_limit(&light,1,2,true,3751,25,490)==165);
 assert(panel_limit(&light,1,3,true,3751,25,490)==1000);
 assert(panel_limit(&light,1,4,true,3749,25,490)==165);
 assert(panel_limit(&light,1,5,true,3799,25,490)==165);
 assert(panel_limit(&light,1,7,true,3799,25,490)==165);
 for(unsigned i=0;i<3;i++){
  assert(panel_limit(&light,i,8,false,3800,21,500)<=165);
  assert(panel_limit(&light,i,9,true,3749,21,500)<=165);
  assert(panel_limit(&light,i,10,true,3800,34,500)<=165);
  assert(panel_limit(&light,i,11,true,3800,21,551)<=165);
 }
 assert(panel_limit(&light,2,12,true,3800,21,500)==115);
 struct ui_cadence a={0};
 assert(ui_hardware(&a,100,200,16,0));ui_completed(&a,132);
 for(unsigned i=1;i<=500;i++)assert(!ui_hardware(&a,100+40*i,200,16,0));
 assert(ui_hardware(&a,20300,200,16,0));ui_completed(&a,20315);
 for(unsigned i=1;i<=500;i++){assert(ui_hardware(&a,20300+i*17,200,16,0));ui_completed(&a,20315+i*17);}
 assert(a.cpu==500 && a.gpu==502);
 puts("PASS R31E consecutive power samples, low-voltage and temperature limits, 1002 cadence decisions");
 struct ui_cadence b={0};
 assert(ui_hardware(&b,100,200,16,99));ui_completed(&b,134);
 assert(!ui_hardware(&b,400,200,16,396));
 assert(!ui_hardware(&b,905,200,16,410));
 assert(!ui_hardware(&b,940,200,16,910));
 assert(b.avoided==2 && b.cpu==3);
 assert(ui_hardware(&b,1140,200,16,910));ui_completed(&b,1156);
 assert(ui_hardware(&b,1440,200,16,1439));ui_completed(&b,1473);
 assert(!ui_hardware(&b,1640,200,16,1641));
 assert(!ui_hardware(&b,1840,200,16,1641));
 assert(ui_hardware(&b,2040,200,16,1641));
 assert(b.avoided==4 && b.cpu==5 && b.gpu==3);
 puts("PASS R31F delayed gestures, idle recovery, on-budget hardware, timestamp race");
 struct mid_guard mid={0};
 struct flow_guard g={0};
 for(unsigned i=1;i<=3;i++)assert(!flow_allow(&g,i,true,3800,76));
 assert(g.conserve);
 for(unsigned i=4;i<=7;++i){
  bool can=flow_allow(&g,i,true,3800,22);
  assert(!can);
  bool m=moderate(&mid,1,i,true,3800,22,21,450);
  assert(ui_medium(m,can,g.conserve,22)==(i==7));
 }
 assert(!moderate(&mid,1,9,true,3800,22,21,450));
 for(unsigned i=10;i<=12;i++)(void)moderate(&mid,1,i,true,3800,22,21,450);
 assert(mid.streak==4);
 for(int i=0;i<8;i++){
  struct mid_guard copy=mid;
  assert(!moderate(&copy,i==0?2:1,13,i!=1,i==2?3749:3800,i==3?50:i==4?-50:22,i==5?36:21,i==6?600:i==7?99:450));
 }
 struct burst_state bs={0}; assert(!allow_burst(&bs,false,1,1,1));
 uint32_t mmu[769]={0};
 for(unsigned sel=1;sel<=3;sel+=2)for(bad=0;bad<=13;bad++){
  reads=0;
  uint32_t old=0x200263ffu|(sel<<24);mmu[768]=old;
  struct vctx v={1,2,3,0,0,{0x4c017e04,0x20000005,0x220406},mmu};
  assert(!attach31(&v,old^1));assert(mmu[768]==old);
  assert(attach31(&v,old)==(bad==0));
  assert(!mmu[512]&&mmu[768]==((bad&&bad<=4)?old:0x20006300u));
 }
 puts("PASS R31B display and power caps, medium recovery, 26 route read failures, both detached snapshots");
}