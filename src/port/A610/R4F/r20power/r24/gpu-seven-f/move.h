/* Scalar FMOV H,W and W,H copy bits. No arithmetic or FP environment changes.
 * xreg/set_xreg with sp=false implement WZR. Both destinations zero extend. */
static inline bool transfer_half(uint32_t w, arm_saved_state_t *ss, void *q)
{
    unsigned d=w&31, n=(w>>5)&31;
    if ((w&0xfffffc00u)==0x1ee70000u) {
        uint64_t low=(uint16_t)xreg(ss,n,false), high=0;
        unsigned char *dst=(unsigned char *)q+16*d;
        __builtin_memcpy(dst,&low,8);
        __asm__ volatile("" ::: "memory");
        __builtin_memcpy(dst+8,&high,8);
        return true;
    }
    if ((w&0xfffffc00u)==0x1ee60000u) {
        set_xreg(ss,d,(uint16_t)h_load(q,n),false);
        return true;
    }
    return false;
}
static inline bool half_cond_compare(uint32_t w)
{
    /* FCCMP (not FCCMPE), EQ or NE only. */
    return (w&0xffe0ec10u)==0x1ee00400u;
}
static inline bool prefs_render_math(uint32_t w)
{
    return (w&0xffe0fc00u)==0x0e402400u || (w&0xffe0fc00u)==0x1ee00800u;
}
