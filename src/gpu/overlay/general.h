#pragma once
/* RAM-only staging of a general A610 address space. This does not start the
 * HakiosGPU service or accept userland commands. The installed R31 stream
 * remains the owner of the CP ring until a separate hardware readback test. */
#include "a610_va.h"
#include "a610_pt.h"
#include "a610_pt_pool.h"
#include "a610_pt_live.h"

struct a610_general_boot {
 vm_offset_t pool;
 struct a610_va va;
 struct a610_pt pt;
 uint64_t *table[A610_PT_MAX_TABLES];
 uint64_t phys[A610_PT_MAX_TABLES];
 unsigned tables_ready,poisoned;
};
static struct a610_general_boot general_boot;

static uint64_t general_phys(void *unused,uintptr_t address){
 (void)unused;return kvtophys(address);
}
static bool general_owned_idle(void *ctx){
 struct vctx *v=ctx;
 return v&&r31.v==v&&!r31.stream.quarantined&&
        r31_live(v,v->s->epoch,r31.stream.mem)&&
        bank_held(v)&&v->gpu[0x808]==1&&
        !(v->gpu[0x210]&~1u)&&
        v->gpu[0x806]==r31.stream.head&&
        v->gpu[0x807]==r31.stream.head;
}
static int general_idle_io(void *ctx){return general_owned_idle(ctx)?1:0;}
static bool general_fault_free(void *ctx){
 struct vctx *v=ctx;
 return v&&!v->bind.unsafe&&
        !v->mmu[0x48/4]&&!(v->cb[0x58/4]&BANK_FSR_STATUS)&&
        !v->gpu[0x821]&&!v->gpu[0x201];
}
static void general_clean(void *ctx,const void *address,size_t bytes){
 (void)ctx;hakios_cache_flush((uintptr_t)address,(uintptr_t)address+bytes);
}
static void general_barrier(void *ctx){(void)ctx;hakios_barrier();}
static bool general_tlb_sync(void *ctx){
 struct vctx *v=ctx;
 const struct bind_io io={v,general_idle_io,
                          d_read,d_write,d_delay,bank_held,0};
 return d_sync(&io)!=0;
}
static void a610_general_prepare(struct vctx *v){
 /* v6M matches the proven UI command line exactly; the isolated kernel
  * build selects this RAM-only table staging path. */
 struct a610_general_boot *g=&general_boot;
 if(!v||g->pool||!v->dma.base||!v->bind.retained||
    __atomic_exchange_n(&r31.busy,1,__ATOMIC_ACQUIRE))return;
 enum a610_pt_live_result result=A610_PT_DENIED;
 const vm_size_t bytes=A610_PT_MAX_TABLES*A610_PT_PAGE;
 const struct a610_pt_live_ops ops={v,general_owned_idle,general_clean,
                                    general_barrier,general_tlb_sync,
                                    general_fault_free};
 if(!general_owned_idle(v)||
    kmem_alloc(kernel_map,&g->pool,bytes,KMA_KOBJECT|KMA_ZERO|KMA_DATA,
               VM_KERN_MEMORY_IOKIT)!=KERN_SUCCESS || !g->pool)
  goto out;
 if(!a610_pt_pool_attest((void*)g->pool,A610_PT_MAX_TABLES,
                         general_phys,0,v->memory.lo,v->memory.hi,
                         gta4l_a610.carveout,gta4l_a610.carveout_size,
                         v->memory.p,UI_ALLOC,g->table,g->phys))
  goto out;
 struct ui_space *m=(struct ui_space*)v->dma.base;
 if(!a610_va_init(&g->va,0x20010000,
                   A610_VA_MAX_SIZE-A610_VA_GRANULE)||
    !a610_pt_init(&g->pt,m->base.table[1],g->table,g->phys,
                   A610_PT_MAX_TABLES,0x20000000,A610_VA_MAX_SIZE)||
    !a610_pt_map_scratch(&g->pt,v->memory.p[UI_N]))
  goto out;
 result=a610_pt_publish_live(&g->pt,&ops);
 if(result==A610_PT_READY)g->tables_ready=1;
 else if(result==A610_PT_POISONED)g->poisoned=1;
out:
 hakios_tl("a610-general: stage=%d tables_ready=%u poisoned=%u pool=%p\n",
            (int)result,g->tables_ready,g->poisoned,(void*)g->pool);
 if(result==A610_PT_DENIED&&g->pool){
  kmem_free(kernel_map,g->pool,bytes);
  memset(g,0,sizeof *g);
 }
 __atomic_store_n(&r31.busy,0,__ATOMIC_RELEASE);
}
