#include "a610.h"
#include <stdio.h>
#include <assert.h>
static unsigned char sqe[32264],mdt[6860],zap[2096];
static struct a610_blob readblob(const char *n, unsigned char *p,size_t len) {
    FILE *f=fopen(n,"rb"); assert(f);
    assert(fread(p,1,len,f)==len && getc(f)==EOF);
    fclose(f); return (struct a610_blob){p,len};
}
int main(void) {
    struct a610_blob s=readblob("firmware/a630_sqe.fw",sqe,sizeof sqe);
    struct a610_blob m=readblob("firmware/a610_zap.mdt",mdt,sizeof mdt);
    struct a610_blob z=readblob("firmware/a610_zap.b02",zap,sizeof zap);
    struct a610_fw f;
    uint32_t id=0x06010000;
    assert(a610_bind_fw(id,s,m,z,&f) && f.sqe.size==32260 && f.sqe.data==sqe+4);
    assert(!a610_bind_fw(0x06060010,s,m,z,&f) && !f.sqe.data);
    for (size_t i=0;i<s.size;i++) assert(!a610_bind_fw(id,(struct a610_blob){sqe,i},m,z,&f));
    mdt[132]^=1; assert(!a610_bind_fw(id,s,m,z,&f)); mdt[132]^=1;
    uint64_t v=0;
    assert(a610_param(id,1,&v) && v==610);
    assert(a610_param(id,2,&v) && v==135168);
    assert(a610_param(id,3,&v) && v==id);
    assert(a610_param(id,16,&v) && v==14);
    assert(!a610_param(id,18,&v) && !a610_param(id,19,&v));
    assert(!a610_iova_valid(0,4096) && !a610_iova_valid(1ULL<<32,4096));
    assert(!a610_iova_valid(4096,~4095ULL) && !a610_iova_valid(0xfffff000,8192));
    uint32_t p[4];
    assert(!a610_scratch_packet(1,1,p) && !a610_scratch_packet(4096,0,p));
    for(uint64_t i=4096;i<(1ULL<<32);i+=4096){
        assert(a610_scratch_packet(i,123,p));
        assert((p[0]>>28)==7 && ((p[0]>>16)&127)==0x3d && (p[0]&0x3fff)==3);
        assert(__builtin_parity((p[0]>>16)&255) && __builtin_parity(p[0]&65535));
        assert(p[1]==i && !p[2] && p[3]==123);
    }
    puts("PASS: actual firmware layouts, short SQE rejection, immutable parameters, 1048575 IOVA packet checks. CPU only.");
}
