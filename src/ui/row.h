/* Exact 24B119 BGRA conversion. ARMv8.0 scalar conversions only.
 * All finite half products fit exactly in float. Use double for half FMA:
 * here input <=1, and the addend and multiplier are finite binary16.
 * Even the unused EXT lane is evaluated for sticky exceptions. */
typedef unsigned __int128 pixel_vec;
static inline int row_channel(unsigned byte,unsigned scale,unsigned offset,int red,int raw){
    int result;
    __asm__ volatile(
        "cbnz %w[raw],1f\n"
        "ucvtf s0,%w[b]\n"
        "fmov s1,%w[n]\nfcvt s1,h1\nfmul s0,s0,s1\nfcvt h0,s0\nb 2f\n"
        "1: fmov s0,%w[b]\n"
        "2: fmov s1,%w[s]\nfmov s2,%w[o]\n"
        "cbz %w[r],3f\n"
        "fcvt s0,h0\nfmadd s0,s1,s0,s2\nfcvt h0,s0\nb 4f\n"
        "3: fcvt d0,h0\nfcvt d1,h1\nfcvt d2,h2\nfmadd d0,d0,d1,d2\nfcvt h0,d0\n"
        "4: fcvt s0,h0\nfmov s1,%w[m]\nfcvt s1,h1\nfmul s0,s0,s1\nfcvt h0,s0\n"
        "cbnz %w[raw],5f\n"
        "fcvt s0,h0\n"
        "cbnz %w[r],6f\n"
        "fmov s2,%w[lo]\nfmaxnm s0,s0,s2\nfminnm s0,s0,s1\n"
        "6: fcvtzs %w[out],s0\nb 7f\n5: mov %w[out],wzr\n7:\n"
        :[out]"=r"(result):[b]"r"(byte),[s]"r"(scale),[o]"r"(offset),[r]"r"(red),
        [raw]"r"(raw),[n]"r"(0x1c04),[m]"r"(0x57f0),[lo]"r"(0xc3000000u)
        :"v0","v1","v2","memory");
    return result;
}
static __attribute__((noinline)) int pixel_row(const uint32_t *code,const uint64_t *x,
        const pixel_vec *v,uint32_t control,uint32_t *status){
    static const uint32_t original[]={
#include "loop.inc"
    };
    unsigned n=(unsigned)x[19];
    uintptr_t dst=x[20],src=x[21];
    if(n<2 || n>16384 || !dst || !src || ((dst|src)&3) ||
       dst>UINTPTR_MAX-4*n || src>UINTPTR_MAX-4*n ||
       (dst!=src && (dst>src?dst-src:src-dst)<4*n) ||
       (control&~0x03000000u) || x[8]!=0xffff8000u || x[9]!=32767 ||
       v[2]!=(uint64_t)(uint16_t)v[2]*0x1000100010001ULL ||
       v[3]!=0x1c041c041c041c04ULL || v[5]!=0x57f0 ||
       v[6]!=0x57f057f057f057f0ULL || v[7] ||
       v[16]!=0xd800d800ULL || v[17]!=0x57f057f0ULL || v[18]>255 ||
       ((unsigned)v[0]&0x7f800000)==0x7f800000 || ((unsigned)v[1]&0x7f800000)==0x7f800000 ||
       (v[2]&0x7c00)==0x7c00 || (v[4]&0x7c00)==0x7c00) return 0;
    for(unsigned j=0;j<sizeof(original)/4;j++)if(code[j]!=original[j])return 0;
    uint64_t oldctl,oldstat,flags;
    __asm__ volatile("mrs %0,fpcr\nmrs %1,fpsr\nmsr fpcr,%2\nmsr fpsr,xzr"
        :"=&r"(oldctl),"=&r"(oldstat):"r"((uint64_t)control):"memory");
    int16_t rt[256]; uint8_t ct[256]; uint64_t seen[8]={0};
    row_channel((uint16_t)v[0],v[4],v[2],0,1);
    row_channel(0,v[4],v[2],0,1);
    for(unsigned i=0;i<n-1;i++){
        const uint8_t *p=(const uint8_t *)(src+4*i);
        unsigned b=i?p[0]:(unsigned)v[18],g=p[1],r=p[2];
        uint64_t bit=1ULL<<(r&63);
        if(!(seen[r>>6]&bit)){
            int value=row_channel(r,v[0],v[1],1,0);
            rt[r]=value<-32768?-32768:value>32767?32767:value;
            seen[r>>6]|=bit;
        }
        for(unsigned j=0;j<2;j++){
            unsigned k=j?b:g;
            bit=1ULL<<(k&63);
            if(!(seen[4+(k>>6)]&bit)){
                ct[k]=(uint8_t)row_channel(k,v[4],v[2],0,0);
                seen[4+(k>>6)]|=bit;
            }
        }
        uint32_t value=(uint16_t)rt[r]|((uint32_t)ct[g]<<16)|((uint32_t)ct[b]<<24);
        __builtin_memcpy((void*)(dst+4*i),&value,4);
    }
    __asm__ volatile("mrs %0,fpsr\nmsr fpcr,%1\nmsr fpsr,%2"
        :"=&r"(flags):"r"(oldctl),"r"(oldstat):"memory");
    *status|=(uint32_t)flags;
    return 4*(n-1);
}
