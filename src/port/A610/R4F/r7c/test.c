#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdatomic.h>
#define os_atomic_load(p,m) __atomic_load_n(p,__ATOMIC_RELAXED)
#define os_atomic_xchg(p,x,m) __atomic_exchange_n(p,x,__ATOMIC_RELAXED)
#define os_atomic_cmpxchg(p,a,b,m) __atomic_compare_exchange_n(p,&a,b,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED)
#define os_atomic_inc_orig(p,m) __atomic_fetch_add(p,1,__ATOMIC_RELAXED)
#define hakios_tl printf
#include "attribution.h"

int main(void){
 for(unsigned i=1;i<=9;i++)r6_record(1,4,512*i);
 assert(r6_lost==1);
 for(unsigned i=0;i<200;i++)r6_record(0,234,0x102);
 r6_record(2,1,1ULL<<32);assert(r6_lost==2);
 unsigned total=0;
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<R6_SLOTS;j++)total+=r6_bins[i][j]&65535;
 assert(total==208);
 r6_drain();assert(!r6_lost);
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<R6_SLOTS;j++)assert(!r6_bins[i][j]);
 puts("PASS");
}
