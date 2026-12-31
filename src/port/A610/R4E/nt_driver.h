#include <kern/clock.h>
#include <kern/thread.h>
#include <kern/sched_prim.h>
#include <sys/systm.h>
#include "kernel.h"
#include "time.h"
#define HAKIOS_MMIO_SYNC
#include "mmio.h"
#define GENI_SPI_NAME "nt36523"
#define XO_HZ 19200000u
static vm_offset_t se, nt_gcc, nt_vote, nt_gpio;
static uint32_t se_source_hz, se_clock_select;
#include "geni_spi.h"
extern void hakios_tl(const char *, ...) __printflike(1,2);
extern void hakios_cputop_start(void);
static unsigned nt_cancel, nt_busy;
static bool nt_xfer(unsigned);
static void nt_wait(unsigned ms){IOSleep(ms);}
#include "nt_protocol.h"
static bool nt_xfer(unsigned n) {
    if (__atomic_load_n(&nt_cancel,__ATOMIC_ACQUIRE))return false;
    return n<=sizeof(tx) && geni_transfer(tx,rx,n);
}
static unsigned nt_added, nt_saved[4], nt_pins;
static int nt_bus(void){
    se=ml_io_map(0x4a80000,0x4000);
    nt_gcc=ml_io_map(0x141f000,0x1000);
    nt_vote=ml_io_map(0x1479000,0x1000);
    nt_gpio=ml_io_map(0x500000,0x4000);
    if(!se||!nt_gcc||!nt_vote||!nt_gpio)return 10;
    uint32_t prev=rd(nt_vote+12);
    nt_added=0x7c0u & ~prev;
    wr(nt_vote+12,prev|nt_added);
    unsigned i;
    for(i=0;i<100;i++){
        if(!((rd(nt_gcc+0x144)|rd(nt_gcc+0xc)|rd(nt_gcc+0x14))>>31))break;
        sleep_us(10);
    }
    if(i==100 || (rd(nt_vote+12)&0x7c0u)!=0x7c0u)return 11;
    for(unsigned off=4;off<=8;off+=4){
        uint32_t v=rd(nt_gcc+off);
        if((v>>31) && !(v&2) && (v&0x70000000)!=0x20000000)return 11;
    }
    if(rd(nt_gcc+0x15c)&1){
        for(unsigned l=0;l<8;l++){
            uint32_t h=rcg_rate(rd(nt_gcc+0x164+l*4),rd(nt_gcc+0x1a4+l*4),rd(nt_gcc+0x1e4+l*4));
            if(h>=9600000 && (!se_source_hz||h<se_source_hz)){se_source_hz=h;se_clock_select=l;}
        }
    }else{
        se_source_hz=rcg_rate(rd(nt_gcc+0x14c),rd(nt_gcc+0x150),rd(nt_gcc+0x154));
    }
    if(!se_source_hz||(rd(GENI_STATUS)&1))return 12;
    if(geni_spi_init(9600000))return 13;
    for(i=0;i<4;i++){
        nt_saved[i]=rd(nt_gpio+4096*i);
        wr(nt_gpio+4096*i,(nt_saved[i]&~0x3ffu)|0x84u);
        nt_pins++;
    }
    return 0;
}
static void nt_restore(void){
    while(nt_pins){unsigned i=--nt_pins;wr(nt_gpio+4096*i,nt_saved[i]);}
    if(nt_added){wr(nt_vote+12,rd(nt_vote+12)&~nt_added);nt_added=0;}
}
void nt_stop(void);
void nt_stop(void){
    __atomic_store_n(&nt_cancel,1,__ATOMIC_SEQ_CST);
    for(unsigned i=0;i<100 && __atomic_load_n(&nt_busy,__ATOMIC_ACQUIRE);i++) spin_us(1000);
}
#include "nt_stream.h"
static void nt_worker(void *unused __unused, wait_result_t w __unused){
    struct nt_frame f={0};
    struct nt_stream stream={0};
    thread_set_thread_name(current_thread(),"nt36523");
    __atomic_store_n(&nt_busy,1,__ATOMIC_SEQ_CST);
    if(!__atomic_load_n(&nt_cancel,__ATOMIC_SEQ_CST)){
        int rc=nt_bus();
        if(!rc)rc=nt_boot();
        hakios_tl("nt36523: startup=%d source=%u reset=0x%x\n",rc,se_source_hz,(unsigned)nt_reset_state);
        while(!rc && !__atomic_load_n(&nt_cancel,__ATOMIC_ACQUIRE)){
            int status=nt_frame_read(&f);
            unsigned delay=nt_next(&stream,&f,status);
            if(!delay)break;
            nt_wait(delay);
        }
        nt_release_all(&f);
        nt_restore();
    }
    __atomic_store_n(&nt_busy,0,__ATOMIC_RELEASE);
    thread_terminate(current_thread());
}
static bool nt_start(void){
    unsigned on=0; thread_t thread;
    const struct hakios_board *b=hakios_board();
    if(!b || strcmp(b->name,"gta4l") || !PE_parse_boot_argn("nt_txd_inx",&on,sizeof(on)) || on!=1)return false;
    if(kernel_thread_start(nt_worker,NULL,&thread)==KERN_SUCCESS)thread_deallocate(thread);
    else hakios_tl("nt36523: thread unavailable\n");
    return true;
}
