/* Called on initial channel handoff only, before display starts sending.
 * A partial history must never be treated as a zero CX request. */
#include "../r10/history.h"
static struct power_history gta_supply;
static struct cx_exchange gta_boot_log[20];
static bool gta_capture_votes(struct gta_ring tx,struct gta_ring rx,unsigned overwritten,unsigned n){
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
