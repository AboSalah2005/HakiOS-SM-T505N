#include <assert.h>
#include <stdio.h>
#include "a610.h"
#include "command.h"
static uint32_t cc[0x9000/4],g[1024],h[6];
static unsigned maps;
static uint32_t gate_read(unsigned i){return h[i];}
static uintptr_t ml_io_map(uint32_t pa,unsigned len){
 assert(pa==0x59a0000 && len==4096);maps++;return (uintptr_t)g;
}
#include "linkcheck.h"
int main(void){
 struct a610_link l={.cc=cc};
 a610_check_route(&l);assert(l.route==-1 && !maps);
 h[0]=9;a610_check_route(&l);assert(l.route==-2 && !maps);
 cc[0x106c/4]=cc[0x1540/4]=cc[0x100c/4]=0x80000000;
 cc[0x1078/4]=cc[0x5000/4]=1;
 h[2]=0x80004221;h[5]=1;
 a610_check_route(&l);assert(l.route==-3 && !maps);
 h[2]=0x4221;a610_check_route(&l);assert(l.route==-4 && maps==1);
 g[8]=0x48000003;g[9]=0x20000008;
 g[512]=0x80010000;g[513]=0x80000002;g[514]=0x80000007;
 g[769]=1;g[770]=2;
 a610_check_route(&l);assert(l.route==1 && l.user.bank==0 && l.user.match==0);
 g[769]=0;a610_check_route(&l);assert(l.route==-4);
 unsigned offsets[]={0x106c,0x1540,0x100c,0x1078,0x5000,0x1508};
 for(unsigned i=0;i<6;i++){
  unsigned before=maps;cc[offsets[i]/4]^=1;
  a610_check_route(&l);assert(l.route==-2 && maps==before);
  cc[offsets[i]/4]^=1;
 }
 puts("PASS GR0 read gating, isolated SID, conflict and six missing prerequisites");
}
