/* No access to the graphics core, SMMU context banks or secure memory.
 * Check power and clocks again before reading GR0. Do not infer an active
 * clock from an enable vote. The existing display owns its RPM channel. */
struct a610_link {
    volatile uint32_t *cc;
    uint32_t cx,cxhw,gx,ahb,smmu,clamp;
    int route;
    struct a610_route user;
};
static bool a610_powered(struct a610_link *l) {
    volatile uint32_t *cc=l->cc;
    l->cx=cc[0x106c/4];l->cxhw=cc[0x1540/4];l->gx=cc[0x100c/4];
    l->ahb=cc[0x1078/4];l->smmu=cc[0x5000/4];l->clamp=cc[0x1508/4];
    /* SM6115 CX collapse request is in GDSCR, power status in GDS_HW_CTRL. */
    return !(l->cx&1u) && (l->cxhw&0x80000000u)!=0 &&
        (l->gx&0x80000001u)==0x80000000u && !(l->clamp&1u) &&
        (l->ahb&0x80000001u)==1 && (l->smmu&0x80000001u)==1;
}
static void a610_check_route(void *opaque){
    struct a610_link *l=opaque;
    l->route=-1;
    if((gate_read(0)&0x80000001u)!=1 || !l->cc)return;
    l->route=-2;
    if(!a610_powered(l))return;
    l->route=-3;
    if((gate_read(2)&0x80000001u)!=1 || (gate_read(5)&0x80000001u)!=1)return;
    volatile uint32_t *g=(volatile uint32_t *)ml_io_map(gta4l_a610.smmu,0x1000);
    if(!g || !a610_powered(l))return;
    uint32_t id0=g[8],id1=g[9],n=id0&255;
    uint32_t smr[128],s2cr[128];
    l->route=-4;
    if(!n || n>128 || (id0&0x48000100u)!=0x48000000u ||
        (id1>>28)!=2 || !(id1&255) || (id1&255)>8)return;
    for(unsigned i=0;i<n;i++){smr[i]=g[512+i];s2cr[i]=g[768+i];}
    if(!a610_user_route(id0,id1,smr,s2cr,n,&l->user))return;
    l->route=1;
}
