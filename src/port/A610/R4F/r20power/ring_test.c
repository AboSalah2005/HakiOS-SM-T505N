#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define hakios_tl(...) ((void)0)
typedef uintptr_t vm_offset_t;
static uint32_t rd(uintptr_t a){return *(uint32_t*)a;}
struct gta_ring { vm_offset_t base; uint32_t len, at; };
static uint32_t
gta_word(struct gta_ring q, uint32_t off)
{
	return rd(q.base + 8 + (q.at + off) % q.len);
}
static bool
gta_ack(struct gta_ring rx, uint32_t msg)
{
	/* Exactly one unfragmented RPM req response with only the msg# KVP.
	 * An error KVP, mismatched sequence or another channel is not ours. */
	return gta_word(rx,0) == 0x20009 && gta_word(rx,8) == 20 &&
	    !gta_word(rx,12) && gta_word(rx,16) == 0x716572 && gta_word(rx,20) == 12 &&
	    gta_word(rx,24) == 0x2367736d && gta_word(rx,28) == 4 && gta_word(rx,32) == msg;
}

#include "intact.h"
int main(void){
 uint32_t t[448]={0},r[448]={0};
 t[0]=t[1]=0x5d8;r[0]=r[1]=0x368;
 struct gta_ring tx={(uintptr_t)t,0x6f8,t[0]},rx={(uintptr_t)r,0x6f8,r[0]};
 unsigned a=2+(0x5d8-19*56-72)/4,b=2+(0x368-20*40)/4;
 for(unsigned i=1;i<=20;i++){
 uint32_t n=i==2?24:12;
 uint32_t q[]={0x10009,0,28+n,0,0x716572,20+n,i,0,i==1?0x78637772:0x123,0,n,0x78616d,4,UINT32_MAX,0x111,4,4,0};
 uint32_t ack[]={0x20009,0,20,0,0x716572,12,0x2367736d,4,i,0};
 memcpy(t+a,q,n==24?72:56);memcpy(r+b,ack,40);
 a+=n==24?18:14;b+=10;
 }
 assert(!gta_capture_fixed(tx,rx,0,0));
 assert(gta_capture_votes(tx,rx,0,0)&&gta_supply.valid&&gta_supply.cx.kind==CX_LIMIT_ONLY);
 assert(!gta_capture_votes(tx,rx,8,0)&&!gta_supply.valid);
 for(int j=0;j<20;j++){
 unsigned i=b-10*(j+1)+8;r[i]++;
 assert(!gta_capture_votes(tx,rx,0,0)&&!gta_supply.valid);r[i]--;
 }
 assert(gta_capture_votes(tx,rx,0,0));
 puts("PASS 20 variable-size requests, max-only CX, overwritten epoch and 20 wrong ACKs");
 return 0;
}
