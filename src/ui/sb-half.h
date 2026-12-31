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
#ifdef HOST_TEST
#include <assert.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
int main(void){
    assert(sb_half_select(0x1ee04c20u));
    assert(!sb_half_select(0x1e204c20u) && !sb_half_select(0x1e604c20u));
    assert(!sb_half_select(0x1ee20420u) && !sb_half_select(0x1ee02000u));
    for (unsigned f=0;f<16;f++) {
        int n=f>>3,z=(f>>2)&1,c=(f>>1)&1,v=f&1;
        int pass[16]={z,!z,c,!c,n,!n,v,!v,c&&!z,!c||z,n==v,n!=v,
                      !z&&n==v,z||n!=v,1,1};
        for(unsigned cond=0;cond<16;cond++) {
            uint32_t w=0x1ee00c00u|(cond<<12);
            assert(sb_half_selected(w,f<<28,0x17d01,0x18000)==(pass[cond]?0x7d01:0x8000));
            for(unsigned r=0;r<32768;r++)
                assert(sb_half_select(w|(r&1023)|((r>>10)<<16)));
        }
    }
    for (unsigned h=0;h<65536;h++) {
        assert(sb_half_selected(0x1ee04c20u,0x80000000u,h,~h)==h);
        assert(sb_half_selected(0x1ee04c20u,0,~h,h)==h);
    }
    puts("FCSEL: all 524288 encodings, NZCV conditions and 65536 bit patterns passed");
    for(unsigned i=0;i<256;i++)for(unsigned d=0;d<32;d++){
        uint32_t w=0x1ee01000u|(i<<13)|d;
        int exp=(int)(((i>>4)^4)&7)-3;
        _Float16 value=ldexp((i&128?-1.:1.)*(16+(i&15)),exp-4);
        uint16_t expected; memcpy(&expected,&value,2);
        assert(sb_half_move(w,0)&&!sb_half_move(w,4));
        assert(quartzcore_fp16_immediate(w)==expected);
    }
    assert(!sb_half_move(0x1ee12000,0)&&!sb_half_move(0x1e2e1000,0));
    assert(quartzcore_fp16_immediate(0x1eee1000)==0x3c00);
    assert(sb_half_cmp(0x1ee02008,0) && !sb_half_cmp(0x1ee02018,0) && !sb_half_cmp(0x1ee02008,1u<<19));
    assert(sb_half_cond_cmp(0x1ee20420u,0));
    assert(sb_half_cond_cmp(0x1ee6c4b7u,0));
    assert(!sb_half_cond_cmp(0x1ee02000u,0));
    assert(sb_condition_holds(0,0x40000000u) && !sb_condition_holds(0,0));
    assert(sb_condition_holds(8,0x20000000u) && !sb_condition_holds(8,0x60000000u));
    assert(sb_condition_holds(12,0) && !sb_condition_holds(12,0x40000000u));
    assert(sb_half_vector_neg(0x2ef8f800u));
    assert(sb_half_vector_neg(0x6ef8f821u));
    assert(!sb_half_vector_neg(0x2ef8f400u));
    assert(sb_half_vector_compare(0x2eca2580u,0));
    assert(sb_half_vector_compare(0x2ecb2541u,0));
    assert(!sb_half_vector_compare(0x2eca2580u,1u<<19));
    uint32_t vector_fpsr=0;
    unsigned __int128 lhs=0x3c00u | ((unsigned __int128)0xbc00u<<16) |
        ((unsigned __int128)0x7e00u<<32) | ((unsigned __int128)0x8000u<<48);
    unsigned __int128 rhs=0u | ((unsigned __int128)0x3c00u<<16);
    unsigned __int128 compared=sb_half_vector_compare_result(lhs,rhs,0x2eca2580u,&vector_fpsr);
    assert((uint64_t)compared==0xffffu);
    assert((uint64_t)(compared>>64)==0 && vector_fpsr==1u);
    for(unsigned value=0;value<65536;value++) {
        unsigned __int128 source=((unsigned __int128)0x0123456789abcdefULL<<64)|value;
        assert((uint16_t)sb_half_vector_negate(source,0x2ef8f800u)==(value^0x8000u));
        assert((uint64_t)(sb_half_vector_negate(source,0x2ef8f800u)>>64)==0);
        assert((uint64_t)(sb_half_vector_negate(source,0x6ef8f800u)>>64)==
            (0x0123456789abcdefULL^0x8000800080008000ULL));
    }
    for(unsigned v=0;v<65536;v++){
        uint32_t fpsr=0x80;
        uint32_t flags=quartzcore_fp16_compare(v,0,&fpsr);
        unsigned m=v&0x7fff;
        assert(flags==(m>0x7c00?0x30000000u:!m?0x60000000u:v&0x8000?0x80000000u:0x20000000u));
        assert(fpsr==(0x80u | (m>0x7c00 && m<0x7e00)));
    }
    puts("65536 binary16 zero comparisons passed");
    puts("8192 binary16 FMOV encodings passed");
}
#else
#include <signal.h>
#include <sys/ucontext.h>
static struct sigaction old_ill;
static void sb_ill(int sig,siginfo_t *info,void *ctx) {
    ucontext_t *u=ctx;
    mcontext_t m=u?u->uc_mcontext:NULL;
    if(m && info && info->si_code>0) {
        uintptr_t pc=__darwin_arm_thread_state64_get_pc(m->__ss);
        uint32_t w=*(const uint32_t *)pc;
        if(sb_half_move(w,m->__ns.__fpcr)) {
            m->__ns.__v[w&31]=quartzcore_fp16_immediate(w);
        } else if(sb_half_select(w)) {
            unsigned rn=(w>>5)&31, rm=(w>>16)&31;
            unsigned __int128 result=sb_half_selected(w,m->__ss.__cpsr,
                m->__ns.__v[rn],m->__ns.__v[rm]);
            m->__ns.__v[w&31]=result;
        } else if(sb_half_cmp(w,m->__ns.__fpcr)) {
            uint16_t a=(uint16_t)m->__ns.__v[(w>>5)&31];
            uint16_t b=(w&8)?0:(uint16_t)m->__ns.__v[(w>>16)&31];
            uint32_t flags=quartzcore_fp16_compare(a,b,&m->__ns.__fpsr);
            m->__ss.__cpsr=(m->__ss.__cpsr&0x0fffffffu)|flags;
        } else if(sb_half_cond_cmp(w,m->__ns.__fpcr)) {
            uint32_t flags=(w&15u)<<28;
            if(sb_condition_holds((w>>12)&15u,m->__ss.__cpsr)) {
                uint16_t a=(uint16_t)m->__ns.__v[(w>>5)&31];
                uint16_t b=(uint16_t)m->__ns.__v[(w>>16)&31];
                flags=quartzcore_fp16_compare(a,b,&m->__ns.__fpsr);
                if((w&16u) && (quartzcore_fp16_nan(a)||quartzcore_fp16_nan(b)))
                    m->__ns.__fpsr|=1u; /* FCCMPE signals invalid for quiet NaNs too. */
            }
            m->__ss.__cpsr=(m->__ss.__cpsr&0x0fffffffu)|flags;
        } else if(sb_half_vector_neg(w)) {
            unsigned rd=w&31, rn=(w>>5)&31;
            m->__ns.__v[rd]=sb_half_vector_negate(m->__ns.__v[rn],w);
        } else if(sb_half_vector_compare(w,m->__ns.__fpcr)) {
            unsigned rd=w&31, rn=(w>>5)&31, rm=(w>>16)&31;
            m->__ns.__v[rd]=sb_half_vector_compare_result(
                m->__ns.__v[rn],m->__ns.__v[rm],w,&m->__ns.__fpsr);
         } else if(!ui_step(w,m->__ns.__fpcr,&m->__ns.__fpsr,m->__ns.__v,m->__ss.__x)) goto unhandled;
        __darwin_arm_thread_state64_set_pc_fptr(m->__ss,(void(*)(void))(pc+4));
        return;
    }
unhandled:
    sigaction(sig,&old_ill,NULL);
    raise(sig);
}
static bool sb_install_half(void) {
    if(sigaction(SIGILL,NULL,&old_ill)||old_ill.sa_handler!=SIG_DFL)return false;
    struct sigaction a={0};
    a.sa_sigaction=sb_ill;
    a.sa_flags=SA_SIGINFO;
    return sigaction(SIGILL,&a,NULL)==0;
}
#endif
