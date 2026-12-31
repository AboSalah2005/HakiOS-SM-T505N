#define main old_main
#include "test.c"
#undef main
#include "session.h"
#include "bridge.h"
static struct rpm_mark mark={0x6b8,0x408,24};
static int read_mark(struct rpm_mark *m){*m=mark;return 1;}
static struct bridge_slot slots[3] __attribute__((aligned(128)));
int main(void){
 struct bridge_slot blank={.head=B_HEAD,.tail=B_TAIL};
 uintptr_t lo=(uintptr_t)&slots[0],hi=lo+sizeof slots;
 slots[1]=blank;
 assert(bridge_find(lo,hi)==slots+1&&bridge_find(lo+1,hi-1)==slots+1);
 assert(!bridge_find(lo,lo+383)&&!bridge_find(hi,lo)&&!bridge_find(lo,lo+1));
 slots[2]=blank;assert(!bridge_find(lo,hi));slots[2].head=0;
 slots[1].epoch=1;assert(!bridge_find(lo,hi));slots[1]=blank;
 fw_clk c={.version=0x10008,.id=id,.domain=id,.enable=take,.disable=drop,.up=take,.down=drop,.enabled=enabled,.on=on,.set=set,.get=get};
 struct fw_session s={.gpu={.c=&c}};
 struct bridge_slot *w=&slots[1];
 fail=faildrop=badread=badverify=mismatch=refused=COUNT;
 for(unsigned n=0;n<COUNT;n++)freq[n]=1;
 assert(reserve_offer(&s,&w->offer,47,verify,read_mark));w->epoch=47;
 const uint64_t low=0xa2000000,high=0xfff00000;
 assert(bank_grant(w,low,high,0x98f00000)&&!bank_grant(w,low,high,0x98f00000));
 assert(bank_page(&w->bank,low)&&!bank_page(&w->bank,high)&&!bank_page(&w->bank,low+1));
 assert(!bank_page(&w->bank,low-4096)&&!bank_page(&w->bank,0x55615000));
 for(unsigned j=0;j<sizeof w->bank;j++){
  struct bridge_slot bad=*w;((unsigned char*)&bad.bank)[j]^=1;
  assert(!bank_valid(&bad,47,low,high));
 }
 assert(!bank_valid(w,48,low,high)&&!bank_valid(w,47,low+4096,high));

 struct bridge_slot initial=*w,a;
 struct rpm_mark stale={0x648,0x3b8,22};
 assert(!bridge_begin_use(w,mark,0,FENCED_JOB)&&!bridge_begin_use(w,stale,1,FENCED_JOB));
 for(unsigned k=0;k<=4;k++)if(k!=FENCED_JOB)assert(!bridge_begin_use(w,mark,1,k));
 a=initial;a.bank.mode=MAPPED_IDLE;assert(!bridge_begin_use(&a,mark,1,FENCED_JOB));
 a=initial;a.head=0x3732475242445447ULL;assert(!bridge_begin_use(&a,mark,1,FENCED_JOB));
 assert(bridge_begin_use(w,mark,1,FENCED_JOB));
 assert(!bridge_begin_use(w,mark,1,FENCED_JOB));
 struct fw_session shadow=s;
 assert(!reclaim_verified(&shadow,&w->offer,read_mark,1,bridge_drained(w,47)));
 assert(shadow.quarantined&&held==4095);
 w->seen=w->issued;w->fence=~w->issued;
 for(unsigned i=0;i<=8192;i++){
  a=*w;a.completion=31;a.read_ptr=a.write_ptr=i;
  assert(bridge_finish_use(&a,mark,1,1)==(i==19));
 }
 w->read_ptr=w->write_ptr=19;
 for(unsigned i=0;i<64;i++){
  a=*w;a.completion=i;
  assert(bridge_finish_use(&a,mark,1,1)==(i==31));
  assert(bank_retired(&a,47,low,high)==(i==31));
 }
 w->completion=31;
 a=*w;assert(!bridge_finish_use(&a,mark,1,0));
 a=*w;assert(!bridge_finish_use(&a,stale,1,1));
 assert(bridge_finish_use(w,mark,1,1)&&!bridge_finish_use(w,mark,1,1));
 assert(bridge_returned(w,47,mark,1,2,BRIDGE_CP)&&bank_retired(w,47,low,high));
 for(unsigned j=0;j<sizeof a;j++)for(unsigned bit=0;bit<8;bit++){
  a=*w;((unsigned char*)&a)[j]^=1u<<bit;
  assert(!bridge_returned(&a,47,mark,1,2,BRIDGE_CP)||!bank_retired(&a,47,low,high));
 }
 for(unsigned i=0;i<16;i++)
  assert(bridge_returned(w,i&1?47:46,mark,!!(i&2),i&4?2:1,i&8?BRIDGE_CP:0)==(i==15));
 assert(held==4095&&reclaim_verified(&s,&w->offer,read_mark,1,bridge_drained(w,47)));
 assert(!held&&!s.gpu.changed&&!bridge_returned(w,47,mark,1,2,BRIDGE_CP));
 puts("PASS mock v5 exclusive fence, 8193 pointer pairs, 64 flag sets, 2048 corruptions, 16 return combinations, balanced release");
}
