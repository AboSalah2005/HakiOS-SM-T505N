// FNEG Vd.4H/8H,Vn.4H/8H is a sign-bit operation, including NaN payloads.
// Stage both halves before touching Rd. In 4H form the upper half is zero.
static inline bool gta_fneg_h(uint32_t w,void *regs) {
    if ((w&0xbffffc00u)!=0x2ef8f800u)return false;
    unsigned char *q=(unsigned char *)regs;
    unsigned rn=(w>>5)&31,rd=w&31;
    uint64_t a,b=0;
    const uint64_t sign=0x8000800080008000ULL;
    __builtin_memcpy(&a,q+16*rn,8);
    if(w&0x40000000u){
        __builtin_memcpy(&b,q+16*rn+8,8);
        b^=sign;
    }
    a^=sign;
    __builtin_memcpy(q+16*rd,&a,8);
    __builtin_memcpy(q+16*rd+8,&b,8);
    return true;
}
