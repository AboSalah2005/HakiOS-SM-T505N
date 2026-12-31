/* No access to the graphics core, SMMU context banks or secure memory.
 * Check power and clocks again before reading GR0. Do not infer an active
 * clock from an enable vote. The existing display owns its RPM channel. */
struct a610_link {
    volatile uint32_t *cc;
    uint32_t cx,cxhw,gx,ahb,smmu,clamp;
    int route;
    uint32_t id2,ctrl,cb0,gfault,cfault,layout,clear;
    uint32_t id0,id1,entries,candidates,exact,translated,stable;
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
    l->id0=id0;l->id1=id1;
    l->route=-4;
    if(!n || n>128 || (id0&0x48000100u)!=0x48000000u ||
        (id1>>28)!=2 || !(id1&255) || (id1&255)>8)return;
    for(unsigned i=0;i<n;i++){smr[i]=g[512+i];s2cr[i]=g[768+i];}
    /* Count only. Do not publish, program or borrow any route.
     * Preserve the original platform validator as the acceptance gate. */
    for(unsigned i=0;i<n;i++){
        if(!(smr[i]>>31))continue;
        l->entries++;
        unsigned mask=(smr[i]>>16)&0x7fff,id=smr[i]&0x7fff;
        if(id & ~mask & 0x7ffe)continue;
        l->candidates++;
        if(mask!=1 || id)continue;
        l->exact++;
        if(!(s2cr[i]&0x3030000) && (s2cr[i]&255)<(id1&255))l->translated++;
    }
    l->route=-6;
    if(!a610_powered(l)||g[8]!=id0||g[9]!=id1)return;
    for(unsigned i=0;i<n;i++)
        if(smr[i]!=g[512+i] || s2cr[i]!=g[768+i])return;
    l->stable=1;
    l->route=-7;
    /* SM-T505N DT gfx3d_user (0, mask 1), only the nonsecure CB0.
     * A stable empty set is not proof of ownership. Never install mappings
     * here. All reads below require measured ID, geometry and live clocks. */
    if(!l->entries && id0==0x4c017e04u && id1==0x20000005u && a610_powered(l)){
        l->id2=g[10];l->ctrl=g[0];l->gfault=g[0x48/4];
        if(!(l->id2&0x1000u)||l->gfault||(l->ctrl&8u))return;
        volatile const uint32_t *cb=(volatile const uint32_t *)ml_io_map(gta4l_a610.smmu+0x8000,0x1000);
        if(!cb||!a610_powered(l))return;
        l->cb0=cb[0];l->cfault=cb[0x58/4];
        if(!a610_powered(l)||cb[0]!=l->cb0||g[0]!=l->ctrl||g[10]!=l->id2)return;
        for(unsigned i=0;i<n;i++)
            if(smr[i]!=g[512+i] || s2cr[i]!=g[768+i])return;
        l->layout=1;
        l->clear=!(l->cb0&1u)&&!(l->cfault&~0x600u)&&!g[0x48/4]&&!(cb[0x58/4]&~0x600u);
        return;
    }
    if(!a610_user_route(id0,id1,smr,s2cr,n,&l->user))return;
    l->route=1;
}
