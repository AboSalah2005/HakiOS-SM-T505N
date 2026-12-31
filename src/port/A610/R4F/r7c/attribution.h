/* Approximately one sample per 2048 successful traps, per kind/shard.
 * No allocation, locks or printing in exception context. Counts are events,
 * not CPU time. Packed atomic keys prevent cross-thread attribution on drain. */
#define R6_SLOTS 512u
static uint64_t r6_bins[3][R6_SLOTS],r6_lost;
static void r6_record(unsigned group,uint64_t pid,uint64_t tid){
    if(group>=3||!tid||tid>0xffffffffu||pid>65535)goto miss;
    uint64_t key=(tid<<32)|(pid<<16);
    for(unsigned i=0;i<8;i++){
        uint64_t *slot=&r6_bins[group][(tid*37+i*73)%R6_SLOTS];
        uint64_t old=os_atomic_load(slot,relaxed);
        if(old&&((old>>16)!=(key>>16)||(old&65535)==65535))continue;
        if(os_atomic_cmpxchg(slot,old,(old?old:key)+1,relaxed))return;
    }
miss:
    (void)os_atomic_inc_orig(&r6_lost,relaxed);
}
static void r6_drain(void){
    uint64_t lost=os_atomic_xchg(&r6_lost,0,relaxed);
    for(unsigned g=0;g<3;g++){
        uint64_t best=0;
        unsigned total=0;
        for(unsigned i=0;i<R6_SLOTS;i++){
            uint64_t v=os_atomic_xchg(&r6_bins[g][i],0,relaxed);
            total+=(unsigned)(v&65535);
            if((v&65535)>(best&65535))best=v;
        }
        if(total||(!g&&lost))hakios_tl("r6-traps: group=%u pid=%u tid=%x samples=%u total=%u lost_all=%llu\n",
            g,(unsigned)(best>>16)&65535,(unsigned)(best>>32),(unsigned)best&65535,total,(unsigned long long)lost);
    }
}
