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
