#include <stddef.h>
#include "quartzcore_fp16.h"
#include "sb-fcvt.h"
#include "fp16-extra.h"
static inline bool sb_half_move(uint32_t w, uint32_t fpcr) {
    return (w & 0xffe01fe0u)==0x1ee01000u && !(fpcr & 4u);
}
static inline bool sb_half_cmp(uint32_t w,uint32_t fpcr) {
    /* Ordinary IEEE binary16 FCMP Hn,Hm and FCMP Hn,#0 only. */
    const uint32_t unsupported=(1u<<26)|(1u<<19)|(1u<<8)|3u;
    return !(fpcr&unsupported) && ((w&0xffe0fc1fu)==0x1ee02000u || (w&0xfffffc1fu)==0x1ee02008u);
}
static inline bool sb_half_cond_cmp(uint32_t w,uint32_t fpcr) {
    const uint32_t unsupported=(1u<<26)|(1u<<19)|(1u<<8)|3u;
    return !(fpcr&unsupported) && (w&0xffe00c00u)==0x1ee00400u;
}
static inline bool sb_condition_holds(unsigned cond,uint32_t cpsr) {
    unsigned n=(cpsr>>31)&1, z=(cpsr>>30)&1, c=(cpsr>>29)&1, v=(cpsr>>28)&1;
    switch(cond) {
    case 0: return z; case 1: return !z;
    case 2: return c; case 3: return !c;
    case 4: return n; case 5: return !n;
    case 6: return v; case 7: return !v;
    case 8: return c&&!z; case 9: return !c||z;
    case 10: return n==v; case 11: return n!=v;
    case 12: return !z&&n==v; case 13: return z||n!=v;
    default: return true; /* AL and NV in this instruction class. */
    }
}
static inline bool sb_half_select(uint32_t w) {
    /* FCSEL Hd,Hn,Hm,cond. Only Rm, cond, Rn and Rd vary. */
    return (w & 0xffe00c00u)==0x1ee00c00u;
}
static inline unsigned __int128 sb_half_selected(uint32_t w, uint32_t nzcv,
        unsigned __int128 n, unsigned __int128 m) {
    /* Bitwise selection preserves NaN payloads and signed zero. */
    return (uint16_t)(sb_condition_holds((w>>12)&15,nzcv) ? n : m);
}
static inline bool sb_half_vector_neg(uint32_t w) {
    /* FNEG Vd.4H and Vd.8H: ignore Q and the two register fields only. */
    return (w & 0xbffffc00u)==0x2ef8f800u;
}
static inline unsigned __int128 sb_half_vector_negate(unsigned __int128 bits,uint32_t w) {
    unsigned __int128 signs=(unsigned __int128)0x8000800080008000ULL;
    if(w&(1u<<30)) signs|=signs<<64;
    return (bits^signs) & ((w&(1u<<30)) ?
        ~(unsigned __int128)0 : (unsigned __int128)0xffffffffffffffffULL);
}
static inline bool sb_half_vector_compare(uint32_t w,uint32_t fpcr) {
    const uint32_t unsupported=(1u<<26)|(1u<<19)|(1u<<8)|3u;
    if((fpcr&unsupported) || (w&0x9f60f400u)!=0x0e402400u)return false;
    unsigned op=((w>>23)&1u)<<2 | ((w>>29)&1u)<<1 | ((w>>11)&1u);
    return op==0 || op==2 || op==3 || op==6 || op==7;
}
static inline unsigned __int128 sb_half_vector_compare_result(
    unsigned __int128 lhs,unsigned __int128 rhs,uint32_t w,uint32_t *fpsr) {
    unsigned op=((w>>23)&1u)<<2 | ((w>>29)&1u)<<1 | ((w>>11)&1u);
    unsigned lanes=(w&(1u<<30))?8:4;
    unsigned __int128 result=0;
    for(unsigned lane=0;lane<lanes;lane++) {
        uint16_t a=(uint16_t)(lhs>>(lane*16)),b=(uint16_t)(rhs>>(lane*16));
        if(op&1u) {a&=0x7fffu;b&=0x7fffu;}
        uint32_t flags=quartzcore_fp16_compare(a,b,fpsr);
        bool nan=quartzcore_fp16_nan(a)||quartzcore_fp16_nan(b);
        if(op!=0 && nan)*fpsr|=1u; /* GE/GT comparisons signal all NaNs. */
        bool yes= op==0 ? !!(flags&0x40000000u) :
            op==2 || op==3 ? !!(flags&0x20000000u) && !nan :
            !!(flags&0x20000000u) && !(flags&0x40000000u) && !nan;
        if(yes)result|=(unsigned __int128)0xffffu<<(lane*16);
    }
    return result;
}
