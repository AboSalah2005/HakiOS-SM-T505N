#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include "supply.h"
#include "offer.h"
#include "input.h"
int main(void){
 uint32_t cc[0x1600/4]={0};
 #define SET(a,x) cc[(a)/4]=(x)
 SET(0x106c,1);SET(0x100c,1);SET(0x1508,1);
 assert(supply_stage(cc,R21_CFG)&&!supply_live(cc));
 SET(0x106c,0);SET(0x1540,0x80000000);SET(0x100c,0x80000000);SET(0x1508,0);
 SET(0x1124,0x505);SET(0x1098,1);SET(0x1020,0x303);SET(0x1054,1);
 SET(0x100,0x80000007);SET(0x104,0x21);SET(0x108,0x55555555);SET(0x10c,0x55);SET(0x110,0x01200002);
 assert(supply_live(cc));
 unsigned offsets[]={0x106c,0x1508,0x1008,0x100c,0x1120,0x1124,0x1098,0x101c,0x1020,0x1054,0x100,0x104,0x108,0x10c};
 for(unsigned i=0;i<sizeof(offsets)/sizeof(*offsets);i++){
  cc[offsets[i]/4]^=1; assert(!supply_live(cc));cc[offsets[i]/4]^=1;
 }
 for(unsigned i=0;i<256;i++)assert(local_link_allowed(i&32,i&64,i&31,31,i&128)==(i==255));
 struct gpu_offer o={0};struct rpm_mark m={16,32,22},n={16,32,24};
 assert(!offer_start(&o,1,4095,m,n,1,1));
 assert(!offer_start(&o,1,4094,m,m,1,1));
 assert(offer_start(&o,1,4095,m,m,1,supply_live(cc)));
 assert(!offer_accept(&o,2,m,1,1)&&!offer_accept(&o,1,n,1,1)&&!offer_accept(&o,1,m,0,1));
 for(unsigned j=0;j<sizeof(o);j++){
  struct gpu_offer bad=o; ((unsigned char*)&bad)[j]^=1;
  assert(!offer_accept(&bad,1,m,1,1));
 }
 assert(offer_accept(&o,1,m,1,1)&&!offer_accept(&o,1,m,1,1));
 assert(!offer_done(&o,1,m,1,0)&&offer_done(&o,1,m,1,1));
 struct input_history h={0};
 assert(cell_flow(0,-200)==UNTRUSTED && cell_flow(1,0)==NEUTRAL && cell_flow(1,-1)==WEAK_IN);
 assert(!observe(&h,100,0,1,NET_IN)&&!observe(&h,5200,0,1,NET_IN));
 assert(!observe(&h,10500,0,0,NEUTRAL)&&observe(&h,15600,0,0,DRAIN)==10400);
 for(unsigned j=0;j<4;j++){
  h=(struct input_history){0};
  observe(&h,100,0,1,NET_IN);observe(&h,5200,0,1,NET_IN);
  assert(h.running);
  observe(&h,j==0?21000:10500,j==1,j==2?255:0,j==3?UNTRUSTED:NEUTRAL);
  assert(!h.running);
 }
 puts("PASS supply, 256 local gates, 56 corrupted offers, stale peer, drain, gauge gaps");
}
