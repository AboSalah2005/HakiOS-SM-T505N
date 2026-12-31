#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "a610.h"
static _Alignas(4096) struct a610_boot_space s;
int main(void) {
    unsigned valid=0;
    for(unsigned id=0;id<=255;++id) {
        const struct a610_opp *o=a610_boot_opp(id);
        if(!o) continue;
        ++valid;
        assert(o->speed_bin==id && o->hz==320000000 && o->rpm_level==64 && o->bus==4);
        assert(o->index==(id==127?2:id==157?3:6));
    }
    assert(valid==5 && !a610_boot_opp(256));
    uint64_t pa[A610_PAGES];
    for(unsigned i=0;i<A610_PAGES;++i) pa[i]=0x82000000u+i*0x5000;
    assert(!a610_build_space(&s,pa,20));
    for (unsigned i=0;i<A610_PAGES;++i) {
        uint64_t old=pa[i],invalid[]={0,1,0x55615000,0x55616000,0x100000000ULL,pa[(i+1)%A610_PAGES]};
        for(unsigned j=0;j<6;++j) { pa[i]=invalid[j]; assert(!a610_build_space(&s,pa,A610_PAGES)); }
        pa[i]=old;
    }
    assert(a610_build_space(&s,pa,A610_PAGES));
    assert(!a610_build_space(&s,pa,A610_PAGES));
    unsigned live=0;
    for(uint64_t va=0;va<(1ull<<32);va+=4096) {
        uint64_t desc=s.table[0][va>>30];
        if(desc) {assert(desc==(pa[1]|3));desc=s.table[1][(va>>21)&511];}
        if(desc) {assert(desc==(pa[2]|3)||desc==(pa[3]|3));desc=s.table[desc==(pa[2]|3)?2:3][(va>>12)&511];}
        if(va>=0x1000000 && va<0x1008000) assert(desc==(pa[4+((va>>12)&7)]|0xe43));
        else if(va>=0x1100000 && va<0x1108000) assert(desc==(pa[12+((va>>12)&7)]|0xec3));
        else if(va==0x1200000) assert(desc==(pa[20]|0xe43));
        else assert(!desc);
        live+=!!desc;
    }
    assert(live==17);
    puts("PASS five speed bins, 126 bad pages rejected, 1048576 IOVAs checked, 17 mapped");
}
