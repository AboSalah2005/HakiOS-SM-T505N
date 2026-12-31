#ifndef HAKIOS_SB_FCVT_H
#define HAKIOS_SB_FCVT_H
#include <stdint.h>
#include <stdbool.h>

/* Integer-only IEEE-754 conversions. The target CPU has no scalar FP16. */
static inline uint64_t sb_h_to_d(uint16_t h, uint32_t *fpsr) {
    uint64_t sign=(uint64_t)(h&0x8000u)<<48;
    unsigned exp=(h>>10)&31u, frac=h&1023u;
    if(exp==31u) {
        if(frac && !(frac&0x200u)) *fpsr|=1u;
        return sign|0x7ff0000000000000ULL|((uint64_t)(frac ? (frac|0x200u) : 0u)<<42);
    }
    if(!exp) {
        if(!frac) return sign;
        int e=-14;
        while(!(frac&1024u)) { frac<<=1; --e; }
        return sign|((uint64_t)(e+1023)<<52)|((uint64_t)(frac&1023u)<<42);
    }
    return sign|((uint64_t)(exp+1008u)<<52)|((uint64_t)frac<<42);
}

static inline uint64_t sb_rne_shift(uint64_t value, unsigned shift, bool *inexact) {
    if(shift>=64) { *inexact=value!=0; return 0; }
    if(!shift) return value;
    uint64_t mask=(1ULL<<shift)-1u, rem=value&mask, half=1ULL<<(shift-1u);
    uint64_t result=value>>shift;
    *inexact=rem!=0;
    return result+(rem>half || (rem==half && (result&1u)));
}

/* Supports the architecturally default RN, IEEE half, untrapped mode only. */
static inline bool sb_fcvt_fpcr_supported(uint32_t fpcr) {
    const uint32_t unsupported=(3u<<22)|(1u<<26)|(1u<<25)|(1u<<24)|
        (1u<<19)|(0x1fu<<8);
    return !(fpcr&unsupported);
}

static inline uint16_t sb_d_to_h(uint64_t d, uint32_t *fpsr) {
    uint16_t sign=(uint16_t)((d>>48)&0x8000u);
    unsigned exp=(unsigned)((d>>52)&0x7ffu);
    uint64_t frac=d&0xfffffffffffffULL;
    if(exp==0x7ffu) {
        if(!frac) return sign|0x7c00u;
        if(!(frac&(1ULL<<51))) *fpsr|=1u;
        return sign|0x7c00u|0x0200u|(uint16_t)((frac>>42)&0x01ffu);
    }
    if(!exp && !frac) return sign;
    int e=exp ? (int)exp-1023 : -1022;
    uint64_t mant=exp ? ((1ULL<<52)|frac) : frac;
    if(e>15) { *fpsr|=(1u<<2)|(1u<<4); return sign|0x7c00u; }
    bool inexact=false;
    if(e>=-14) {
        uint64_t rounded=sb_rne_shift(mant,42,&inexact);
        if(rounded==2048u) { rounded=1024u; ++e; }
        if(e>15) { *fpsr|=(1u<<2)|(1u<<4); return sign|0x7c00u; }
        if(inexact) *fpsr|=1u<<4;
        return sign|(uint16_t)((e+15)<<10)|(uint16_t)(rounded&1023u);
    }
    unsigned shift=(unsigned)(28-e);
    uint64_t rounded=sb_rne_shift(mant,shift,&inexact);
    if(inexact) *fpsr|=1u<<4;
    if(inexact) *fpsr|=1u<<3; /* Tininess before rounding, even when rounded to min normal. */
    return sign|(uint16_t)rounded;
}
#endif
