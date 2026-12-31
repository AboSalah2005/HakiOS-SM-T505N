#include "a610.h"
/* gta4l-live.dts. These addresses describe resources, not permissions to map them.
 * GMEM and VA limit from msm/adreno/a6xx_catalog.c, SM6115. */
const struct a610_board gta4l_a610 = {
    0x06010000, 132u*1024, 14, 177,
    0x05900000, 0x90000, 0x05990000, 0x9000, 0x059a0000, 0x10000,
    0x55615000, 0x2000
};
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
/* Validate layout before using the prechecked T505NDXS7CXG1 blobs.
 * Does not authenticate. Platform authentication remains mandatory. */
bool a610_bind_fw(uint32_t chip, struct a610_blob sqe, struct a610_blob mdt,
                  struct a610_blob zap, struct a610_fw *out) {
    if (!out) return false;
    *out=(struct a610_fw){0};
    if (chip!=gta4l_a610.chip || !sqe.data || !mdt.data || !zap.data ||
        sqe.size!=32264 || mdt.size!=6860 || zap.size!=2096) return false;
    const uint8_t *p=mdt.data;
    if (le32(p)!=0x464c457f || p[4]!=1 || p[5]!=1 || le32(p+28)!=52 ||
        le32(p+42)!=0x00030020 || le32(p+68)!=148 || le32(p+100)!=6712 ||
        le32(p+116)!=1 || le32(p+132)!=zap.size || le32(p+136)!=zap.size ||
        zap.size>gta4l_a610.carveout_size || le32(sqe.data)!=0) return false;
    out->sqe=(struct a610_blob){sqe.data+4,sqe.size-4};
    out->mdt=mdt; out->zap=zap;
    return true;
}
/* Only immutable MSM properties. Do not inherit A660 compression flags. */
bool a610_param(uint32_t chip, uint32_t key, uint64_t *out) {
    if (!out || chip!=gta4l_a610.chip) return false;
    switch(key) {
    case 1: *out=610; break;
    case 2: *out=gta4l_a610.gmem; break;
    case 3: *out=chip; break;
    case 0x10: *out=gta4l_a610.highest_bank_bit; break;
    default: return false;
    }
    return true;
}
bool a610_iova_valid(uint64_t base, uint64_t length) {
    return base>=4096 && base<(1ULL<<32) && length && !(base&4095) &&
           !(length&4095) && length<=(1ULL<<32)-base;
}
/* Only for an already mapped private scratch page. Builds CPU words, no MMIO. */
bool a610_scratch_packet(uint64_t page, uint32_t nonce, uint32_t packet[4]) {
    if (!packet || !nonce || !a610_iova_valid(page,4096)) return false;
    /* Type 7 CP_MEM_WRITE, opcode 0x3d has odd parity, count 3 even. */
    packet[0]=0x703d8003u; packet[1]=(uint32_t)page; packet[2]=0; packet[3]=nonce;
    return true;
}

/* Generated from qcom,gpu-pwrlevel-bins and gpu-opp-table. These are
 * RPM corner indices, not literal microvolts. Never guess a fuse bin. */
static const struct a610_opp boot_opp[] = {
#include "bins.inc"
};
const struct a610_opp *a610_boot_opp(uint32_t speed_bin) {
    for (unsigned i=0;i<sizeof boot_opp / sizeof boot_opp[0];++i)
        if (boot_opp[i].speed_bin==speed_bin) return &boot_opp[i];
    return NULL;
}
/* Construct only the private bootstrap mapping in detached, zeroed memory.
 * Caller owns all DMA pages and must flush the tables prior to installation.
 * pa: root, L2, two L3 tables, eight ring pages, eight SQE pages and scratch.
 * All entries refer to 4K subpages, even when XNU uses 16K pages.
 * Three levels and PTE attributes follow bsd/dev/board/adreno.c:space_map.
 * Do not put user surfaces or the signed firmware carveout into this map. */
bool a610_build_space(struct a610_boot_space *s, const uint64_t *pa, size_t count) {
    if (!s || !pa || count!=A610_PAGES || ((uintptr_t)s & 4095)) return false;
    uint64_t p[A610_PAGES];
    for (unsigned i=0;i<A610_PAGES;++i) {
        p[i]=pa[i];
        if (!p[i] || (p[i]&4095) || (p[i]>>32) ||
            (p[i]>=gta4l_a610.carveout && p[i]<gta4l_a610.carveout+gta4l_a610.carveout_size)) return false;
        for (unsigned j=0;j<i;++j) if (p[j]==p[i]) return false;
    }
    for (unsigned t=0;t<A610_TABLES;++t)
        for (unsigned j=0;j<512;++j) if (s->table[t][j]) return false;
    const uint64_t leaf=3u|(1u<<6)|(2u<<8)|(1u<<10)|(1u<<11);
    for (unsigned i=0;i<8;i++) {
        s->table[2][i]=p[4+i]|leaf;
        s->table[2][256+i]=p[12+i]|leaf|(1u<<7);
    }
    s->table[3][0]=p[20]|leaf;
    s->table[1][8]=p[2]|3;
    s->table[1][9]=p[3]|3;
    s->table[0][0]=p[1]|3;
    return true;
}
#ifdef A610_XNU
#include "command.h"
#include <kern/clock.h>
#include <libkern/libkern.h>
#include <mach/mach_types.h>
#include <mach/vm_param.h>
#include <vm/vm_kern.h>
#include <vm/vm_kern_xnu.h>
#include "kernel.h"
#include "cache.h"
extern const uint8_t *hakios_image_file(const char *,const char *,uint64_t *,int *);
struct a610_dma {
    vm_offset_t base;
    uint64_t root;
    struct a610_fw firmware;
};
bool gta4l_a610_prepare_dma(struct a610_dma *dma,uint32_t chip);
void gta4l_a610_free_detached(struct a610_dma *dma);
static struct a610_blob a610_read(const char *name) {
    int disk=-1;
    uint64_t len=0;
    const uint8_t *p=hakios_image_file("fw",name,&len,&disk);
    if(disk!=1 || !p) return (struct a610_blob){0};
    return (struct a610_blob){p,len};
}
/* Only for owned memory which has not been installed in an active context. */
void gta4l_a610_free_detached(struct a610_dma *dma) {
    if (!dma || !dma->base) return;
    kmem_free(kernel_map,dma->base,round_page(A610_PAGES*4096));
    *dma=(struct a610_dma){0};
}
bool gta4l_a610_prepare_dma(struct a610_dma *dma,uint32_t chip) {
    if(!dma || dma->base || chip!=gta4l_a610.chip) return false;
    struct a610_fw fw;
    if(!a610_bind_fw(chip,a610_read("a630_sqe.fw"),a610_read("a610_zap.mdt"),
                     a610_read("a610_zap.b02"),&fw)) return false;
    vm_size_t bytes=round_page(A610_PAGES*4096);
    vm_offset_t base=0;
    if(kmem_alloc(kernel_map,&base,bytes,KMA_KOBJECT|KMA_ZERO|KMA_DATA,
                  VM_KERN_MEMORY_IOKIT)!=KERN_SUCCESS) return false;
    uint64_t pa[A610_PAGES];
    for (unsigned i=0;i<A610_PAGES;++i) pa[i]=kvtophys(base+i*4096);
    if(!a610_build_space((struct a610_boot_space *)base,pa,A610_PAGES)) {
        kmem_free(kernel_map,base,bytes);
        return false;
    }
    memcpy((void *)(base+12*4096),fw.sqe.data,fw.sqe.size);
    /* Build only the CP initialization in detached ring pages. No doorbell.
     * Scratch and fence packets belong after successful platform startup. */
    uint32_t *ring=(uint32_t *)(base+4*4096);
    if(!a610_init_packet(ring,A610_RING_WORDS)){
        kmem_free(kernel_map,base,bytes);return false;
    }
    hakios_cache_flush(base,base+bytes);
    hakios_barrier();
    *dma=(struct a610_dma){base,pa[0],fw};
    return true;
}
#endif
#ifdef A610_XNU
#include <pexpert/pexpert.h>
#include "board.h"
static volatile uint32_t *gate_regs;
static uint32_t gate_read(unsigned i){return gate_regs[i];}
static void gate_set(uint32_t v){gate_regs[5]=v; __asm__ volatile("dsb sy" ::: "memory");}
static void gate_wait(void){delay(1);}
#include "gate.h"
#include "linkcheck.h"
#include "handoff.h"
#include "prepare.h"
extern void hakios_tl(const char *format, ...) __printflike(1, 2);
extern bool gta4l_gpu_reserve(void);
extern bool gta4l_gpu_release(void);
#include "adapter.h"
#include "supply.h"
#include "consumer.h"
void gta4l_a610_prepare(void);
void gta4l_a610_prepare(void) {
    uint32_t asked=0;
    if(!PE_parse_boot_argn("a610_prepare",&asked,sizeof asked) || asked!=1) return;
    const struct hakios_board *b=hakios_board();
    if(!b || !b->name || !b->soc || strcmp(b->name,"gta4l") ||
       strcmp(b->soc,"sm6115") || b->clocks.gcc!=0x01400000) return;
    if(inspect_handoff())return;
    struct a610_dma d={0};
    if(!gta4l_a610_prepare_dma(&d,gta4l_a610.chip)){
        printf("A610: rejected firmware or DMA layout, retaining software rendering\n");
        return;
    }
    /* Use only the SoC's always-on GCC, never a gated GPU block.
     * gcc-sm6115.c gpu_cfg_ahb, gpu_memnoc_gfx and gpu_snoc_dvm_gfx. */
    vm_offset_t gcc=ml_io_map(b->clocks.gcc+0x34000,0x4000);
    if(gcc){
        volatile uint32_t *cfg=(volatile uint32_t *)(gcc+0x2000);
        uint32_t ahb=cfg[1], mem=cfg[3], snoc=cfg[6];
        printf("A610: detached DMA prepared, GCC cfg=%#x memnoc=%#x snoc=%#x\n",ahb,mem,snoc);
        uint32_t exercise=0;
        if(PE_parse_boot_argn("a610_bus",&exercise,sizeof exercise) && exercise==1){
            gate_regs=gate_base(cfg);
            struct gate_sample t={0};
            struct a610_link l={.route=-5};
            if((ahb&0x80000001u)==1)
                l.cc=(volatile uint32_t *)ml_io_map(gta4l_a610.cc,gta4l_a610.cc_size);
            struct borrowed_power p={.cc=l.cc};
            const struct domain_ops ops={&p,local_read,local_write,local_wait,local_reserve,local_release};
            struct domain_state ds={.ops=&ops};
            enum power_result state=DOM_NO_SUPPLY;
            /* No core commands or attached DMA in this boot-time probe. */
            bool clocks=l.cc && sm6115_configured(l.cc,gta4l_a610.chip,gta4l_a610.cc);
            hakios_tl("r20warm: parents configured=%u\n",clocks);
            if(l.cc && !a610_powered(&l) && clocks)
                state=domain_acquire(&ds);
            t.cfg=ahb; t.mem=mem; t.snoc=snoc;
            l.route=l.cc?-2:-1;
            unsigned rc=(state==DOM_RESTORE || (state!=DOM_OK && p.borrowed))?10:(l.cc?5:4);
            if(local_link_allowed(state==DOM_OK,p.borrowed,ds.owned,
                 SUPPLY|CX_VOTE|UNCLAMP|GX_VOTE|MMU_VOTE,
                 state==DOM_OK && sm6115_handoff(l.cc,gta4l_a610.chip,gta4l_a610.cc)) &&
                 supply_stage(l.cc,R21_CX) && supply_stage(l.cc,R21_GX))
                rc=a610_prepare_link(&t,&l);
            else if(l.cc && rc==5 && a610_powered(&l)){
                /* Live but not ours, or parents cannot be verified. */
                l.route=-4; rc=11;
            }
            bool restored=state==DOM_OK?domain_release(&ds):(!ds.owned&&!p.borrowed);
            hakios_tl("r19mc-power: state=%u restored=%u owned=%u\n",(unsigned)state,(unsigned)restored,ds.owned);
            hakios_tl("A610: link=%d cx=%x hw=%x gx=%x clamp=%x ahb=%x smmu=%x cb=%u match=%u\n",l.route,l.cx,l.cxhw,l.gx,l.clamp,l.ahb,l.smmu,l.user.bank,l.user.match);
            gate_regs=NULL;
            hakios_tl("A610: SNOC lease rc=%u cfg=%x mem0=%x before=%x active=%x mem=%x released=%x\n",rc,t.cfg,t.mem,t.snoc,t.active,t.active_mem,t.end);
        }
    }
    gta4l_a610_free_detached(&d);
}
#endif


