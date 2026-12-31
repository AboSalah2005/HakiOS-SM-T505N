/* 24B119 __TEXT,__text from the two mapped system libraries, not process names.
 * Exact opcode guards still apply. No instruction patching or memory mapping. */
static inline bool ui_lib_pc(uint64_t pc, uint64_t slide){
    if (pc<slide || (pc & 3)) return false;
    uint64_t v=pc-slide;
    return (v>=0x1b3abd520ULL && v<0x1b3c2cfa4ULL) ||
           (v>=0x1842d5e48ULL && v<0x1846db2b0ULL);
}
static uint16_t ui_num(uint16_t a,uint16_t b,bool minop,uint32_t *f){
    unsigned x=a&32767u,y=b&32767u;
    if(x>31744 && !(a&512))return quiet_h(a,f);
    if(y>31744 && !(b&512))return quiet_h(b,f);
    if(x>31744)return y>31744?a:b;
    if(y>31744)return a;
    if(!x&&!y)return minop?a|b:a&b;
    return (h_compare(a,b,f)==0x80000000u)==minop?a:b;
}
static bool ui_half(uint32_t w,uint32_t ctl,uint32_t *fpsr,uint32_t *nz,void *q){
    if(gta_fcsel_h(w,*nz,q) || pref_compare(w,ctl,fpsr,nz,q))return true;
    if(ctl&((3u<<22)|(1u<<26)|(1u<<25)|(1u<<19)|(0x9fu<<8)|7u))return false;
    if(rb_step(w,ctl,fpsr,nz,q))return true;
    unsigned n=(w>>5)&31, m=(w>>16)&31, d=w&31;
    uint64_t a=h_load(q,n),b=h_load(q,m),out=0,zero=0;
    if ((w&0xffe0fc10u)==0x1ee05400u || (w&0xffe0fc10u)==0x1ee0d400u) {
        bool take=(w&0x8000)?((*nz&0x40000000u)||(((*nz>>31)^(*nz>>28))&1)):!(*nz>>31);
        *nz=(*nz&0xfffffffu)|(take?h_compare(a,b,fpsr):(d&15u)<<28);
        return true;
    }
    uint32_t op=w&0xffe0fc00u;
    if ((w&0xffc0f400u)==0x4f009000u) {
        uint64_t hi;
        unsigned char *base=(unsigned char *)q;
        __builtin_memcpy(&hi,base+n*16+8,8);
        unsigned index=((w>>20)&3)|((w>>9)&4);
        uint16_t scalar;
        __builtin_memcpy(&scalar,base+(m&15)*16+index*2,2);
        for(unsigned j=0;j<64;j+=16) {
            out|=(uint64_t)lane_h(MUL,(uint16_t)(a>>j),scalar,0,fpsr)<<j;
            zero|=(uint64_t)lane_h(MUL,(uint16_t)(hi>>j),scalar,0,fpsr)<<j;
        }
    }
    else if ((w&0xffe08000u)==0x1fc08000u)
        out=lane_h(FMAH,(uint16_t)a^32768,b,h_load(q,(w>>10)&31),fpsr);
    else if ((w&0xfffffc00u)==0x1ee14000u) out=(uint16_t)a^32768;
    else if ((w&0xfffffc00u)==0x1ee0c000u) out=a&32767;
    else if ((w&0xfffffc00u)==0x2ef8f800u) out=a^0x8000800080008000ULL;
    else {
        unsigned count=1;
        if (op==0x0e401400u||op==0x0ec01400u||op==0x0e400400u||op==0x0ec00400u||
             (w&0xfffffc00u)==0x0ef8d800u||(w&0xfffffc00u)==0x0ef8e800u)count=4;
        for(unsigned j=0;j<count*16;j+=16){
            uint16_t x=a>>j,y=b>>j,v;
            switch(op){
            case 0x1ee03800u:case 0x0ec01400u:
                v=lane_h(ADD,x,(y&32767)>31744?y:y^32768,0,fpsr);break;
            case 0x0e401400u:v=lane_h(ADD,x,y,0,fpsr);break;
            case 0x1ee08800u:v=lane_h(MUL,x,y,0,fpsr)^32768;break;
            case 0x1ee06800u:case 0x0e400400u:v=ui_num(x,y,false,fpsr);break;
            case 0x1ee07800u:case 0x0ec00400u:v=ui_num(x,y,true,fpsr);break;
            case 0x0ee0d800u:case 0x0ee0e800u:{
                if(count!=4)return false;
                uint32_t flags=h_compare(x,0,fpsr);
                if (op==0x0ee0e800u && flags==0x30000000u)*fpsr|=1;
                v=flags==(op==0x0ee0e800u?0x80000000u:0x60000000u)?65535:0;break;
            }
            default:return false;
            }
            out|=(uint64_t)v<<j;
        }
    }
    unsigned char *dst=(unsigned char *)q+16*d;
    __builtin_memcpy(dst,&out,8);
    __asm__ volatile("" ::: "memory");
    __builtin_memcpy(dst+8,&zero,8);
    return true;
}
