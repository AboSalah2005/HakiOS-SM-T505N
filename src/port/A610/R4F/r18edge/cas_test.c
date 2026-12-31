#include <stdatomic.h>
#include <stdint.h>
#include <assert.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdio.h>
#define os_atomic_load(p,m) atomic_load_explicit(p,memory_order_relaxed)
#define os_atomic_cmpxchg(p,prev,next,m) atomic_compare_exchange_strong_explicit(p,&prev,next,memory_order_relaxed,memory_order_relaxed)
#include "cas.h"
static _Atomic uint64_t reg;
static void *worker(void *ctx){
 unsigned shift=2*(uintptr_t)ctx;
 uint64_t a,b,mask=3ull<<shift;
 for(unsigned j=0;j<100003;j++){
 bool ok=gta_registry_update(&reg,a,b,relaxed,{
   assert(((a&mask)>>shift)==(j&3));
   b=(a&~mask)|((uint64_t)((j+1)&3)<<shift);
 });
 assert(ok);
 }
 bool ok=gta_registry_update(&reg,a,b,relaxed,{
   if((a&mask)==mask)gta_registry_abort();
   b=0;
 });
 assert(!ok);
 return NULL;
}
int main(void){
 pthread_t t[7];
 for(uintptr_t i=0;i<7;i++)assert(!pthread_create(t+i,NULL,worker,(void*)i));
 for(unsigned i=0;i<7;i++)assert(!pthread_join(t[i],NULL));
 assert(reg==0x3fff);
 puts("PASS 700021 concurrent registry updates and abort");
}
