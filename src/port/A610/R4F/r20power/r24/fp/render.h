#include "math16.h"
/* Only scalar and 4H forms. Read operands before zeroing the destination high half.
 * Unsupported FP environment or instruction falls through to the original handler. */
static inline uint32_t h_compare(uint16_t a,uint16_t b,uint32_t *f){
    unsigned x=a&32767,y=b&32767;
    if(x>31744||y>31744){
        if((x>31744&&!(a&512))||(y>31744&&!(b&512))) *f|=1;
        return 0x30000000u;
    }
    int l=a&32768?-(int)x:(int)x,r=b&32768?-(int)y:(int)y;
    return l==r?0x60000000u:l<r?0x80000000u:0x20000000u;
}
static inline uint64_t h_load(const void *q,unsigned idx){
    uint64_t v;
    __builtin_memcpy(&v,(const unsigned char*)q+16*idx,8);
    return v;
}
static bool rb_step(uint32_t w,uint32_t fpcr,uint32_t *fpsr,uint32_t *nz,void *q){
    if(fpcr&((3u<<22)|(1u<<26)|(1u<<25)|(1u<<19)|(0x9fu<<8)|7u))return false;
    unsigned d=w&31,n=(w>>5)&31,m=(w>>16)&31;
    unsigned lanes=1;
    enum uiop op=MUL;
    bool indexed=false,eq=false,pair=false;
    uint64_t a,b,c,out=0;
    switch(w&0xffe0fc00u){
    case 0x1ee02000u:
        if(d)return false;
        *nz=(*nz&0x0fffffffu)|h_compare(h_load(q,n),h_load(q,m),fpsr);
        return true;
    case 0x1ee01400u: /* FCCMP Hn,Hm,#nzcv,NE */
        if(d&16)return false;
        *nz=(*nz&0x0fffffffu)|((*nz&0x40000000u)?d<<28:h_compare(h_load(q,n),h_load(q,m),fpsr));
        return true;
    case 0x0e402400u: eq=true;lanes=4;break;
    case 0x0e400c00u: op=FMAH;lanes=4;break;
    case 0x2e401c00u: lanes=4;break;
    case 0x1ee00800u: break;
    case 0x1ee02800u: op=ADD;break; /* RGBAf16_image_mark FADD Hd,Hn,Hm */
    case 0x1ee01800u: op=DIV;break;
    default:
        if((w&0xfffffc00u)==0x5e30d800u){pair=true;op=ADD;}
        else if((w&0xffe08000u)==0x1fc00000u){op=FMAH;}
        else {
            switch(w&0xffc0fc00u){
            case 0x0f001000u: op=FMAH;lanes=4;break;
            case 0x0f009000u: lanes=4;break;
            case 0x5f009000u: break;
            default:return false;
            }
            indexed=true;
        }
    }
    a=h_load(q,n);
    b=indexed?(uint16_t)(h_load(q,m&15)>>(((w>>20)&3)*16)):h_load(q,m);
    if(pair)b=a>>16;
    c=h_load(q,(w&0xffe08000u)==0x1fc00000u?(w>>10)&31:d);
    /* Identical lanes accumulate the same sticky exception bits. */
    const uint64_t rep=0x0001000100010001ULL;
    bool same=lanes==4 && a==rep*(uint16_t)a && (indexed||b==rep*(uint16_t)b)
              && (op!=FMAH||c==rep*(uint16_t)c);
    for(unsigned j=0;j<(same?16:lanes*16);j+=16){
        uint16_t x=a>>j,y=indexed?b:b>>j;
        uint16_t v=eq?(h_compare(x,y,fpsr)==0x60000000u?65535:0):lane_h(op,x,y,c>>j,fpsr);
        out|=(uint64_t)v<<j;
    }
    if(same)out*=rep;
    unsigned char *dst=(unsigned char*)q+16*d;
    uint64_t zero=0;
    __builtin_memcpy(dst,&out,8);
    __asm__ volatile("" ::: "memory");
    __builtin_memcpy(dst+8,&zero,8);
    return true;
}

