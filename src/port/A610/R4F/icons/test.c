#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "render.h"
typedef struct {U128 v[32];uint64_t g[29];uint32_t f,nz;} regs;
_Static_assert(offsetof(regs,f)==744,"layout");
static bool step(regs*r,uint32_t w){
return rb_step(w,0,&r->f,&r->nz,r->v);
}
#define WORD(w) extern void test##w(regs*);
#include "words.inc"
#undef WORD
#define WORD(w) {w,test##w},
struct {uint32_t w; void (*fn)(regs*);} tests[]={
#include "words.inc"
};
static uint64_t state=131;
static uint64_t rng(void){state^=state<<13;state^=state>>7;state^=state<<17;return state;}
int main(){
 uint16_t special[]={0,32768,1,1023,1024,0x3c00,0xbc00,0x7bff,0x7c00,0xfc00,0x7e12,0x7d34,0xfe11,0xfd22,0x3800,0x4000};
 unsigned errors=0,total=0;

 regs x={0},y=x;
 assert(!step(&x,0xffffffff)&&!step(&x,0x1ee02008)&&!memcmp(&x,&y,sizeof x));
 assert(!rb_step(0xf001023,1<<19,&x.f,&x.nz,x.v)&&!memcmp(&x,&y,sizeof x));
 for(unsigned t=0;t<sizeof(tests)/sizeof(*tests);t++){
  uint32_t w=tests[t].w;
  for(unsigned i=0;i<4096;i++){
   regs a={0};
   for(int j=0;j<32;j++){
    if(i<128)for(int l=0;l<8;l++)a.v[j]|=(U128)special[i<16?i:rng()%16]<<(l*16);
    else a.v[j]=((U128)rng()<<64)|rng();
    if(j<29)a.g[j]=rng()>>(i%64);
   }
   a.nz=(i%16u)<<28;a.f=i&1?0x80:0;
   regs b=a;
   tests[t].fn(&b);total++;
   if(!step(&a,w)||memcmp(&a,&b,sizeof a)){
    if(errors++<25)printf("fail %08x i=%d dst=%lx/%lx fpsr=%x/%x nz=%x/%x\n",w,i,(uint64_t)a.v[w&31],(uint64_t)b.v[w&31],a.f,b.f,a.nz,b.nz);
    break;
   }
  }
 }
 printf("%u cases %u failed words\n",total,errors);return !!errors;
}
