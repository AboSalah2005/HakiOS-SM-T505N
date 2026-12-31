/* SM6115: validate an inherited, already powered translation context.
 * User SIDs 0 and 1, mask 1; the secure SID 2 and SID 7 are never adopted.
 * qcom,skip-init and qcom,retention mean we must not clear the shared table. */
struct a610_route { unsigned match, bank; };
static bool a610_user_route(uint32_t id0,uint32_t id1,const uint32_t *smr,
    const uint32_t *s2cr,unsigned n,struct a610_route *route){
    if(!route || !smr || !s2cr || !n || n>128 || n!=(id0&255) ||
       !(id0&(1u<<30)) || !(id0&(1u<<27)) || (id0&(1u<<8)) ||
       (id1>>31) || ((id1>>28)&7)!=2 || !(id1&255) || (id1&255)>8) return false;
    unsigned match=n;
    for(unsigned i=0;i<n;i++){
        if(!(smr[i]>>31))continue;
        unsigned mask=(smr[i]>>16)&0x7fff,id=smr[i]&0x7fff;
        if(id & ~mask & 0x7ffe)continue;
        if(match!=n || mask!=1 || id || (s2cr[i]&0x3030000) ||
           (s2cr[i]&255)>=(id1&255))return false;
        match=i;
    }
    if(match==n)return false;
    unsigned cb=s2cr[match]&255;
    for(unsigned i=0;i<n;i++)
        if(i!=match && (smr[i]>>31) && (s2cr[i]&0x300ff)==cb)return false;
    *route=(struct a610_route){match,cb};
    return true;
}
/* Stage private ring words without publishing WPTR. CP init must complete
 * before the next submission, and the platform must have authenticated ZAP. */
enum { A610_RING_IOVA=0x1000000, A610_SQE_IOVA=0x1100000,
       A610_SCRATCH_IOVA=0x1200000, A610_RING_WORDS=8192 };
static uint32_t a610_type7(unsigned op,unsigned count){
    return 0x70000000u | op<<16 | count |
        ((uint32_t)!__builtin_parity(op)<<23) | ((uint32_t)!__builtin_parity(count)<<15);
}
static bool a610_init_packet(uint32_t *out,size_t count){
    if(!out || count<9)return false;
    out[0]=a610_type7(0x48,8);
    out[1]=0x2f;out[2]=3;out[3]=0x20000000;
    for(unsigned i=4;i<9;i++)out[i]=0;
    return true;
}
static bool a610_fence_packet(uint32_t *out,size_t count,uint32_t cookie){
    if(!out || count<10 || !cookie || cookie==UINT32_MAX ||
       !a610_scratch_packet(A610_SCRATCH_IOVA,cookie,out))return false;
    out[4]=a610_type7(0x46,4);
    out[5]=4; /* CACHE_FLUSH_TS, polled, no IRQ */
    out[6]=A610_SCRATCH_IOVA+64;out[7]=0;out[8]=~cookie;
    out[9]=a610_type7(0x26,0);
    return true;
}
static bool a610_fence_done(unsigned read,unsigned expected,uint32_t fault,
    uint32_t cookie, uint32_t seen, uint32_t fence){
    return cookie && cookie!=UINT32_MAX && !fault && expected<A610_RING_WORDS &&
        read==expected && seen==cookie && fence==~cookie;
}

