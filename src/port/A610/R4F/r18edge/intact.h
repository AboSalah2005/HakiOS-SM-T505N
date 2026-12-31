/* Called on initial channel handoff only, before display starts sending.
 * A partial history must never be treated as a zero CX request. */
#include "history.h"
static struct power_history gta_supply;
#include "inspect.h"
static uint32_t gta_cold_tx[0x5d8/4], gta_cold_rx[0x368/4];
static struct cx_exchange gta_boot_log[20];
static bool gta_capture_fixed(struct gta_ring tx,struct gta_ring rx,unsigned overwritten,unsigned n){
    gta_supply.valid=false;
    if(overwritten || n>4 || (n&1) || tx.len!=0x6f8 || rx.len!=0x6f8 ||
       tx.at!=0x5d8+56*n || rx.at!=0x368+40*n)return false;
    unsigned a=tx.at,b=rx.at;
    if(rd(tx.base)!=a || rd(tx.base+4)!=a || rd(rx.base)!=b || rd(rx.base+4)!=b)return false;
    unsigned ntx=0,nrx=0;
    for(tx.at=0;tx.at+56<=0x5d8;tx.at+=8){
        if(gta_word(tx,0)!=0x10009)continue;
        if(ntx>=20 || gta_word(tx,24)!=ntx+1)return false;
        for(unsigned j=0;j<14;j++)gta_boot_log[ntx].tx[j]=gta_word(tx,4*j);
        ntx++;
        tx.at+=48;
    }
    for(rx.at=0;rx.at+40<=0x368;rx.at+=8){
        if(gta_word(rx,0)!=0x20009)continue;
        if(nrx>=20 || !gta_ack(rx,nrx+1))return false;
        for(unsigned j=0;j<10;j++)gta_boot_log[nrx].rx[j]=gta_word(rx,4*j);
        nrx++;
        rx.at+=32;
    }
    if(ntx!=20 || nrx!=20)return false;
    struct rpm_capture capture={gta_boot_log,20,1,20,0,true,true,true};
    struct power_history pending;
    if(!history_begin(&pending,(uint64_t)tx.base,&capture))return false;
    for(unsigned i=0;i<n;i++){
        tx.at=0x5d8+56*i;rx.at=0x368+40*i;
        struct cx_exchange e;
        for(unsigned j=0;j<14;j++)e.tx[j]=gta_word(tx,4*j);
        for(unsigned j=0;j<10;j++)e.rx[j]=gta_word(rx,4*j);
        if(!history_display(&pending,(uint64_t)tx.base,&e,true,true))return false;
    }
    if(rd(tx.base)!=a || rd(tx.base+4)!=a || rd(rx.base)!=b || rd(rx.base+4)!=b)return false;
    gta_supply=pending;
    return true;
}

static bool gta_capture_votes(struct gta_ring tx,struct gta_ring rx,unsigned overwritten,unsigned n){
    gta_supply.valid=false;
    if(overwritten || n>4 || (n&1) || tx.len!=0x6f8 || rx.len!=0x6f8 ||
       tx.at!=0x5d8+56*n || rx.at!=0x368+40*n)return false;
    unsigned a=tx.at,b=rx.at;
    if(rd(tx.base)!=a || rd(tx.base+4)!=a || rd(rx.base)!=b || rd(rx.base+4)!=b)return false;
    if(gta_capture_fixed(tx,rx,overwritten,n))return true;
    tx.at=rx.at=0;
    for(unsigned i=0;i<0x5d8/4;i++)gta_cold_tx[i]=gta_word(tx,4*i);
    for(unsigned i=0;i<0x368/4;i++)gta_cold_rx[i]=gta_word(rx,4*i);
    size_t ti=0,ri=0;
    struct cx_fields supply={0};
    for(unsigned id=1;id<=20;id++){
        while(ti<0x5d8/4 && gta_cold_tx[ti]!=0x10009)ti+=2;
        while(ri<0x368/4 && gta_cold_rx[ri]!=0x20009)ri+=2;
        if(ti>=0x5d8/4 || ri>=0x368/4)return false;
        size_t consumed=0;
        struct cx_fields f={0};
        enum packet_status rc=inspect_packet(gta_cold_tx+ti,0x5d8/4-ti,
            gta_cold_rx+ri,0x368/4-ri,id,&f,&consumed);
        if(rc!=PKT_OK){
            hakios_tl("r18-rpm: rejected id=%u tx=%u rx=%u reason=%u\n",id,(unsigned)ti,(unsigned)ri,(unsigned)rc);
            return false;
        }
        if(f.seen&1){if(id!=1 || f.limit!=UINT32_MAX)return false;supply.limit=f.limit;}
        if(f.seen&2)supply.enable=f.enable;
        if(f.seen&4)supply.level=f.level;
        supply.seen|=f.seen;
        ti+=consumed;ri+=10;
    }
    /* Variable packets are observational. Never grant new rail ownership. */
    if(ti!=0x5d8/4 || ri!=0x368/4 || supply.seen!=1)return false;
    struct power_history pending={.valid=true,.epoch=(uint64_t)tx.base,.last=20,
        .cx={.kind=CX_LIMIT_ONLY,.have_max=true,.max=supply.limit}};
    for(unsigned i=0;i<n;i++){
        tx.at=0x5d8+56*i;rx.at=0x368+40*i;
        struct cx_exchange e;
        for(unsigned j=0;j<14;j++)e.tx[j]=gta_word(tx,4*j);
        for(unsigned j=0;j<10;j++)e.rx[j]=gta_word(rx,4*j);
        if(!history_display(&pending,(uint64_t)tx.base,&e,true,true))return false;
    }
    if(rd(tx.base)!=a || rd(tx.base+4)!=a || rd(rx.base)!=b || rd(rx.base+4)!=b)return false;
    gta_supply=pending;
    return true;
}
