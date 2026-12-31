#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "a610.c"
#include "command.h"
#include "bridge.h"
#include "first.h"
int main(void){
 static uint32_t ring[A610_RING_WORDS],scratch[1024];
 struct bridge_slot s={.head=B_HEAD,.tail=B_TAIL,.epoch=42,.receipt_epoch=42,
  .kind=FENCED_JOB,.completion=31,.write_ptr=19,.read_ptr=19};
 assert(!first_stage(ring,18,scratch,1024,42));
 assert(!first_stage(ring,A610_RING_WORDS,scratch,1024,0));
 assert(first_stage(ring,A610_RING_WORDS,scratch,1024,42));
 assert(!first_stage(ring,A610_RING_WORDS,scratch,1024,42));
 assert(!scratch[0]&&!scratch[16]&&ring[9]==a610_type7(0x66,1)&&!ring[10]&&ring[12]==a610_type7(0x3f,3)&&ring[13]==0x1000200&&ring[15]==83);
 assert(!first_completed(&s,42));
 s.issued=bridge_cookie(42);s.seen=ring[B_IB+3];s.fence=ring[B_IB+B_WORDS-2];
 assert(first_completed(&s,42)&&!first_completed(&s,43));
 for(unsigned i=0;i<32;i++){
  struct bridge_slot t=s;t.seen^=1u<<i;assert(!first_completed(&t,42));
  t=s;t.fence^=1u<<i;assert(!first_completed(&t,42));
  t=s;t.read_ptr=t.write_ptr=19^(1u<<i);assert(!first_completed(&t,42));
 }
 assert(!b_check(scratch).valid);
 scratch[32]=0x5aa55aa5;
   memcpy(scratch+56,ring+B_IB+26,16);scratch[60]=0xffe29933;
   memcpy(scratch+48,ring+B_IB+31,16);memcpy(scratch+52,ring+B_IB+36,8);
 for(unsigned x=0;x<924;x++)scratch[80+x]=ring[1024+x*69/77];
 assert(b_check(scratch).edge==924 && b_check(scratch).valid);
 scratch[81]=ring[1025]; assert(!b_check(scratch).valid);
 for(unsigned x=0;x<924;x++)scratch[80+x]=ring[1024+(2*x+1)*69/154];
 assert(b_check(scratch).center==924&&b_check(scratch).valid);
 assert(ring[B_IB+39]==0x500030&&ring[B_IB+40]==0x833c&&ring[B_IB+41]==0x1001000&&ring[B_IB+43]==26624);
 assert(b_intact(ring));
 for(unsigned i=1024;i<2048;i++){ring[i]^=1;assert(!b_intact(ring));ring[i]^=1;}
 scratch[120]=scratch[60];assert(!b_check(scratch).valid);
 scratch[120]=ring[1024+81*69/154];
 assert(b_check(scratch).valid);
 for(unsigned i=1;i<1024;i++)if(i!=16){
  scratch[i]^=1;assert(!b_check(scratch).valid);scratch[i]^=1;
 }
 puts("PASS detached PM4 plan, 96 malformed completions rejected (mock only)");
}
