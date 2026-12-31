/* SM6115 GCC, offsets relative to GPU_CFG_AHB_CBCR. Boot-thread only.
 * Never adopt a firmware-owned clock or edit the shared MEMNOC vote. */
static inline bool branch_on(uint32_t v) {
    return !(v & 0x80000000u) || ((v>>28)&7u)==2;
}
struct gate_sample {uint32_t cfg,mem,snoc,active,active_mem,end;};
static unsigned gate_exercise(struct gate_sample *s,void (*use)(void *),void *arg) {
    s->cfg=gate_read(0); s->mem=gate_read(2); s->snoc=gate_read(5);
    if (!(s->cfg&1) || !branch_on(s->cfg) || !(s->mem&1) ||
        s->snoc!=0x80000000u || gate_read(5)!=s->snoc) return 1;
    gate_set(s->snoc|1);
    unsigned state=2;
    for(unsigned i=0;i<200;i++) {
        s->active=gate_read(5);
        if((s->active&1) && branch_on(s->active)) {state=0;break;}
        gate_wait();
    }
    s->active_mem=gate_read(2);
    if(!state && use)use(arg);
    uint32_t now=gate_read(5);
    if(now&1) gate_set(now&~1u);
    for(unsigned i=0;i<200;i++) {
        s->end=gate_read(5);
        if(!(s->end&1) && (s->end&0x80000000u)) return state;
        gate_wait();
    }
    return 3;
}
static inline volatile uint32_t *gate_base(volatile uint32_t *group) {return group+1;}
