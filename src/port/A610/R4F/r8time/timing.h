#include <kern/clock.h>
struct __attribute__((aligned(128))) time_shard {
    uint32_t seed;
    uint64_t samples[EMU_KINDS],ticks[EMU_KINDS],blank[EMU_KINDS],slow[EMU_KINDS];
};
static struct time_shard timing[32];
static inline uint64_t stamp(void){
    __asm__ volatile("isb" ::: "memory");
    uint64_t t=mach_absolute_time();
    __asm__ volatile("isb" ::: "memory");
    return t;
}
static inline bool pick_sample(struct time_shard *p,unsigned id){
    // Races in the sampler affect selection only. The measured counters are atomic.
    uint32_t seed=os_atomic_load(&p->seed,relaxed);
    if(!seed)seed=id+1;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    os_atomic_store(&p->seed,seed,relaxed);
    return (seed&4095u)==0;
}
static void dump_time(void){
    for(unsigned k=0;k<EMU_KINDS;k++){
        uint64_t n=0,t=0,b=0,late=0,ns=0,base=0;
        for(unsigned i=0;i<32;i++){
            struct time_shard *s=&timing[i];
            n+=os_atomic_load(&s->samples[k],relaxed);
            t+=os_atomic_load(&s->ticks[k],relaxed);
            b+=os_atomic_load(&s->blank[k],relaxed);
            late+=os_atomic_load(&s->slow[k],relaxed);
        }
        if(!n)continue;
        absolutetime_to_nanoseconds(t,&ns);
        absolutetime_to_nanoseconds(b,&base);
        hakios_tl("r8time k=%u n=%llu ns=%llu blank=%llu tail=%llu\n",k,(unsigned long long)n,(unsigned long long)ns,(unsigned long long)base,(unsigned long long)late);
    }
}
