#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
#include "bridge.h"
static struct bridge_slot slots[2] __attribute__((aligned(128)));
int main(void){
 uintptr_t lo=(uintptr_t)slots,hi=lo+sizeof slots;
 slots[0].head=B_HEAD;slots[0].tail=B_TAIL;
 slots[1].head=UI_HEAD;slots[1].tail=UI_TAIL;
 assert(bridge_find(lo,hi)==slots&&select_slot(lo,hi,1)==slots+1);
 slots[0]=slots[1];assert(!select_slot(lo,hi,1));
 slots[0].head=0;
 for(unsigned i=8;i<248;i++){
  ((unsigned char*)(slots+1))[i]=1;assert(!select_slot(lo,hi,1));
  ((unsigned char*)(slots+1))[i]=0;
 }
 for(int n=0;n<256;n++)assert(ui_preflight((n&1)?7:1,n&2,n&4,n&8,n&16,n&32,n&64,(n&128)?1:173228032,0xb0000000,0xf0000000)==(n==15));
 struct bridge_slot *s=slots+1;
 s->epoch=23;
 struct rpm_mark m={0x5d8,0x368,20};
 assert(offer_start(&s->offer,23,0xfff,m,m,1,1));
 assert(!grant31(s,0xb0000000,0xb0001000,0x98000000));
 assert(grant31(s,0xb0000000,0xf0000000,0x98000000));
 assert(!grant31(s,0xb0000000,0xf0000000,0x98000000));
 assert(s->bank.pages==232&&!bridge_layout(s));
 puts("PASS producer: 256 gates, 240 dirty offsets, v5/v6 separation, duplicates, private allocation");
}