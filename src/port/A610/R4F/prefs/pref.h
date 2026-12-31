/* Only comparison forms used by 24B119 RenderBox. No FP instructions in kernel. */
static bool pref_compare(uint32_t w,uint32_t ctl,uint32_t *fpsr,uint32_t *nz,void *q){
    if(ctl&((1u<<26)|(1u<<19)|(0x9fu<<8)|7u))return false;
    unsigned n=w>>5&31,m=w>>16&31;
    if((w&0xffe0fc00u)==0x2ec02400u){
        uint64_t a=h_load(q,n),b=h_load(q,m),out=0,zero=0;
        for(unsigned j=0;j<4;j++){
            uint16_t l=a>>(16*j),r=b>>(16*j);
            uint32_t cmp=h_compare(l,r,fpsr);
            if(cmp==0x30000000u)*fpsr|=1; /* FCMGT signals for quiet NaN too */
            if(cmp==0x20000000u)out|=(uint64_t)65535<<(16*j);
        }
        unsigned char *dst=(unsigned char*)q+16*(w&31);
        __builtin_memcpy(dst,&out,8);
        __asm__ volatile("" ::: "memory");
        __builtin_memcpy(dst+8,&zero,8);
        return true;
    }
    bool cond=(w&0xffe0ec10u)==0x1ee00400u;
    if(!cond && (w&0xffe0fc1fu)!=0x1ee02000u)return false;
    bool eq=(*nz&0x40000000u)!=0;
    uint32_t flags=cond && (eq==!!(w&4096)) ? (w&15)<<28 : h_compare(h_load(q,n),h_load(q,m),fpsr);
    *nz=(*nz&0x0fffffffu)|flags;
    return true;
}
