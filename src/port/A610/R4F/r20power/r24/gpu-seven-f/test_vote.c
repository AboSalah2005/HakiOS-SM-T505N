#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "vote.h"
#define STOP 0x80000000u
struct sim {unsigned gates,reg,checks,fail,wr,us,route,ack,refuse,drop,shared,read,changed;};
static int safe(void *a){struct sim *s=a;return ++s->checks!=s->fail;}
static void valid(struct sim *s){assert(s->checks && (!s->fail||s->checks<s->fail));}
static unsigned mask(void *a){
 struct sim *s=a;valid(s);
 return s->gates|(((s->reg&(STOP|1))==1)?16:0);
}
static uint32_t rd(void *a){struct sim *s=a;valid(s);s->read++;return s->reg;}
static void wr(void *a,uint32_t val){
 struct sim *s=a;valid(s);
 assert((val^s->reg)==1);
 if(!s->wr){assert((val==1||val==(STOP|1))&&s->gates==15);}
 else assert(s->wr==1&&!(val&1));
 s->wr++;
 if(s->refuse==s->wr)return;
 s->reg=val;
 if(!(val&1)&&!s->shared)s->reg|=STOP;
 if((val&1)&&!s->ack)s->reg&=~STOP;
}
static void wait(void *a,unsigned n){
 struct sim *s=a;valid(s);s->us+=n;
 if(s->us>=s->ack&&(s->reg&1))s->reg&=~STOP;
}
static void route(void *a){
 struct sim *s=a;valid(s);assert(mask(s)==31);s->route++;
 if(s->drop)s->gates=7;
 if(s->changed)s->reg|=0x100;
}
static struct vote_report run(struct sim *s){
 struct vote_report r;
 struct vote_ops p={s,safe,mask,rd,wr,wait,route};
 vote_run(&p,&r);
 assert(s->us<=210 && s->route<=1 && s->wr<=2 && r.probed==s->route);
 return r;
}
int main(void){
 for(unsigned i=0;i<15;i++)for(unsigned j=0;j<2;j++){
  struct sim s={.gates=i,.reg=j?1:STOP};
  assert(!run(&s).probed&&!s.wr);
 }
 for(unsigned i=0;i<200;i++){
  struct sim s={.reg=STOP,.gates=15,.ack=i};
  struct vote_report r=run(&s);
  assert(r.mode==V_OWN&&r.first==31&&r.second==31&&r.clean&&r.probed&&s.wr==2&&s.reg==STOP&&s.us==10+i);
 }
 struct sim s={.reg=1,.gates=15};
 assert(run(&s).mode==V_INHERIT&&s.route&&!s.wr);
 s=(struct sim){.reg=0,.gates=15,.shared=1};
 struct vote_report pin=run(&s);
 assert(pin.raw==0&&pin.mode==V_OWN&&pin.probed&&pin.clean&&pin.polls==1&&s.wr==2&&s.reg==0);
 s=(struct sim){.reg=0,.gates=15};
 pin=run(&s);
 assert(pin.clean&&pin.probed&&s.wr==2&&s.reg==STOP);
 s=(struct sim){.reg=0,.gates=15,.refuse=1};
 pin=run(&s);
 assert(!pin.probed&&pin.clean&&s.wr==1&&pin.polls==200);
 s=(struct sim){.reg=0,.gates=15,.refuse=2};
 pin=run(&s);
 assert(pin.probed&&!pin.clean&&s.wr==2);
 unsigned unknown[]={2,STOP|1,STOP|2,STOP|0x100};
 for(unsigned i=0;i<4;i++){s=(struct sim){.reg=unknown[i],.gates=15};assert(!run(&s).probed&&!s.wr);}
 s=(struct sim){.reg=STOP,.gates=15,.ack=200};
 assert(!run(&s).probed&&s.wr==2&&s.reg==STOP);
 s=(struct sim){.reg=STOP,.gates=15,.refuse=1};
 assert(!run(&s).probed&&s.wr==1);
 s=(struct sim){.reg=STOP,.gates=15,.refuse=2};
 assert(!run(&s).clean&&s.wr==2);
 s=(struct sim){.reg=STOP,.gates=15,.shared=1,.changed=1,.drop=1};
 struct vote_report r=run(&s);
 assert(r.clean&&r.second!=31&&s.reg==0x100&&s.wr==2);
 for(unsigned i=1;i<=210;i++){
  s=(struct sim){.reg=STOP,.gates=15,.ack=199,.fail=i};
  r=run(&s);
  if(s.checks>=i)assert(s.checks==i && (!s.wr||!r.clean));
 }
 puts("PASS missing clocks, inherited vote, unknown states, 200 wait lengths, timeout, lost parent, shared clock, denied writes, loss of lease");
}
