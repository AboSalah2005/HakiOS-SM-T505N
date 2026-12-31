/* 24B119 scalar FCSEL H. Move raw half bits, without FP arithmetic or
 * raising exceptions. No FEAT_AFP merging on this ARMv8.0 profile. */
static inline bool gta_fcsel_h(uint32_t op, uint32_t nzcv, void *q)
{
    if ((op & 0xffe00c00u) != 0x1ee00c00u) return false;
    unsigned cond=(op>>12)&15;
    bool n=(nzcv>>31)&1, z=(nzcv>>30)&1, c=(nzcv>>29)&1, v=(nzcv>>28)&1;
    bool take;
    switch (cond>>1) {
        case 0: take=z; break;
        case 1: take=c; break;
        case 2: take=n; break;
        case 3: take=v; break;
        case 4: take=c && !z; break;
        case 5: take=n==v; break;
        case 6: take=n==v && !z; break;
        default: take=true; break;
    }
    if ((cond&1) && cond!=15) take=!take;
    unsigned src=(op>>(take?5:16))&31;
    unsigned char *base=(unsigned char *)q, *dst=base+16*(op&31);
    uint16_t bits;
    __builtin_memcpy(&bits,base+16*src,sizeof(bits));
    uint64_t lo=bits, hi=0;
    __builtin_memcpy(dst,&lo,8);
    __asm__ volatile("" ::: "memory");
    __builtin_memcpy(dst+8,&hi,8);
    return true;
}
