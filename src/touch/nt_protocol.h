/* TXD INX portrait panel only. The caller owns the bus for each transaction. */
#include "ntfw.h"
#include "nt_events.h"
static uint8_t tx[258], rx[258];
static bool nt_page(unsigned a) {
    tx[0]=255; tx[1]=(uint8_t)(a>>15); tx[2]=(uint8_t)(a>>7);
    return nt_xfer(3);
}
static bool nt_put(unsigned a,const uint8_t *data,unsigned n) {
    if (!n || n>256 || !nt_page(a)) return false;
    tx[0]=(a&127)|128; memcpy(tx+1,data,n); return nt_xfer(n+1);
}
static bool nt_get(unsigned a,uint8_t *data,unsigned n) {
    if (!n || n>256 || !nt_page(a)) return false;
    memset(tx,0,n+2);tx[0]=a&127;
    if (!nt_xfer(n+2))return false;
    memcpy(data,rx+2,n);return true;
}
static bool nt_wr(unsigned a,unsigned v,unsigned n) {
    uint8_t b[4]={(uint8_t)v,(uint8_t)(v>>8),(uint8_t)(v>>16),(uint8_t)(v>>24)};
    return n<=4 && nt_put(a,b,n);
}
static uint8_t nt_reset_state;
static bool nt_ready(unsigned minimum) {
    uint8_t r[5];
    if(!nt_get(0x2fe60,r,sizeof(r))) {nt_reset_state=0xff;return false;}
    nt_reset_state=r[0];
    return r[0]>=minimum && r[0]<=0xaf;
}
static bool nt_region(unsigned off,unsigned addr,unsigned len) {
    if (off>=sizeof(ntfw)||len>sizeof(ntfw)-off||!len) return false;
    while(len){
        unsigned n=len>256?256:len;
        if(!nt_put(addr,ntfw+off,n))return false;
        addr+=n; off+=n; len-=n;
    }
    return true;
}
static int nt_boot(void) {
    uint8_t id[6],flag;
    /* No touch reset if the matching firmware is already reporting. */
    if (!nt_get(0x3f004,id,6))return 2;
    if (id[3]!=0x23 || id[4]!=0x65 || id[5]!=3)return 3;
    if (nt_ready(0xa1))return 0;
    if(!nt_wr(0x3f0fe,0x69,1))return 1;
    nt_wait(6);
    if(!nt_wr(0x3f310,0,1)||!nt_get(0x3f004,id,6))return 2;
    if(id[3]!=0x23||id[4]!=0x65||id[5]!=3)return 3;
    if(!nt_wr(0x3f0fe,0x69,1))return 4;
    nt_wait(6);
    if(!nt_wr(0x3f310,0,1))return 5;
    /* Fixed image pinned by SHA-256 at build time. CRC lengths are inclusive. */
    if(!nt_wr(0x3f128,0,3)||!nt_wr(0x3f118,0x1ffff,3)||!nt_put(0x3f100,ntfw+24,4)||
       !nt_wr(0x3f12c,0x20000,3)||!nt_wr(0x3f130,0xb687,3)||!nt_put(0x3f104,ntfw+28,4))return 6;
    /* nvt_fw_work 0x1808/0x15b4: header bit 1 selects hardware auto-copy. */
    if(!(ntfw[32]&2) || !nt_wr(0x3f7e8,0x69,1))return 14;
    if(!nt_region(0x200,0,0x20000)||!nt_region(0x22000,0x20000,0xb688))return 7;
    /* TXD INX dual header. nvt_fw_work 0x1d90, 0x19a4: last entry is
     * at header_size - 16. Both inclusive 0xff records must be staged. */
    for(unsigned i=0;i<2;i++){
        const unsigned off=i*256, dest=0x2b688+off;
        const uint8_t *e=ntfw+0xf0+off;
        for(unsigned j=0;j<4;j++){
            if(e[j]!=(uint8_t)(dest>>(8*j)) || e[4+j]!=(j?0:255) ||
               e[8+j]!=(uint8_t)(off>>(8*j)))return 18;
        }
        if(!nt_region(off,dest,256))return 15;
    }
    for(unsigned i=0;i<200;i++){
        if(!nt_get(0x3f7f1,&flag,1))return 16;
        if(!flag)break;
        if(i==199)return 17;
        nt_wait(1);
    }
    if(!nt_get(0x3f30e,&flag,1)||!nt_wr(0x3f30e,flag|128,1)||
       !nt_wr(0x2fe60,0,1)||!nt_wr(0x2fe50,0xae,1)||!nt_wr(0x3f10d,1,1))return 8;
    /* Initial boot reset, then normal event reporting. */
    nt_wait(5);
    for(unsigned i=0;!nt_ready(0xa0);i++){if(i==10)return 19;nt_wait(10);}
    for(unsigned i=0;i<=50;i++){if(nt_ready(0xa1))return 0;if(i<50)nt_wait(10);}
    return 9;
}
static int nt_frame_read(struct nt_frame *contacts) {
    uint8_t p[65];
    if(!nt_get(0x2fe00,p,65))return -5;
    return nt_events(contacts,p,65,1200,2000);
}

