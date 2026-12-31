#include <assert.h>
#include <stdio.h>
#include "a610.h"
#include "command.h"
int main(void){
 uint32_t a[3]={0x80010000,0x80000002,0x80000007},b[3]={0,1,2};
 unsigned id0=(1u<<30)|(1u<<27)|3,id1=(2u<<28)|8;
 struct a610_route r={99,99};
 assert(a610_user_route(id0,id1,a,b,3,&r) && r.match==0 && r.bank==0);
 for(unsigned i=0;i<32768;i++){
    a[0]=0x80000000|(i<<16);
    assert(a610_user_route(id0,id1,a,b,3,&r)==(i==1));
 }
 a[0]=0x80010000;
 b[1]=0;assert(!a610_user_route(id0,id1,a,b,3,&r));b[1]=1;
 a[1]=0x80000001;assert(!a610_user_route(id0,id1,a,b,3,&r));a[1]=0x80000002;
 assert(!a610_user_route(id0,id1,a,b,2,&r));
 assert(!a610_user_route(id0|256,id1,a,b,3,&r));
 assert(!a610_user_route(id0,id1|0x80000000,a,b,3,&r));
 uint32_t packet[20]={0};
 assert(!a610_init_packet(packet,8) && a610_init_packet(packet,9));
 assert(packet[0]==0x70c80008 && packet[1]==47 && packet[3]==0x20000000 && !packet[8]);
 uint32_t c=0x6a10d0ee;
 assert(!a610_fence_packet(packet+9,9,c));
 assert(a610_fence_packet(packet+9,10,c));
 assert(packet[9]==0x703d8003 && packet[10]==0x1200000 && packet[12]==c);
 assert(packet[13]==0x70460004 && packet[15]==0x1200040 && packet[17]==~c && packet[18]==0x70268000 && !packet[19]);
 assert(a610_fence_done(19,19,0,c,c,~c));
 for(unsigned j=0;j<32;j++){
  assert(!a610_fence_done(19,19,0,c,c^(1u<<j),~c));
  assert(!a610_fence_done(19,19,0,c,c,~c^(1u<<j)));
  assert(!a610_fence_done(19,19,1u<<j,c,c,~c));
 }
 assert(!a610_fence_done(18,19,0,c,c,~c));
 puts("PASS user SID pair and 32768 masks, isolation, packet parity, stale cookies, faults and incomplete reads");
}

