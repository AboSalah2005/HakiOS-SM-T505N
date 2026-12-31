#pragma once
/* RAM-only staging of a general A610 address space. This does not start the
 * HakiosGPU service or accept userland commands. The installed R31 stream
 * remains the owner of the CP ring until a separate hardware readback test. */
#include "a610_va.h"
#include "a610_pt.h"
#include "a610_pt_pool.h"
#include "a610_pt_live.h"
#include "a610_map_live.h"
#include "a610_buffer_batch.h"
#include "a610_submit.h"
#include "a610_service.h"
#include "a610_ring.h"

struct a610_general_boot {
 vm_offset_t pool;
 struct a610_va va;
 struct a610_pt pt;
 uint64_t *table[A610_PT_MAX_TABLES];
 uint64_t phys[A610_PT_MAX_TABLES];
 unsigned tables_ready,poisoned,submitted,completed,step;
 uint64_t ib_va;
 vm_offset_t dynamic_page;
 uint64_t dynamic_phys,dynamic_va;
 unsigned dynamic_mapped,dynamic_completed,dynamic_step;
 struct a610_service service;
 struct a610_service_buffer service_ib;
 struct a610_map_live_ops service_map_ops;
 struct a610_service_ops service_hw_ops;
 unsigned service_submitted,service_completed;
 struct vctx *owner;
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
/* One fixed, pinned no-op IB tests the general VA without exposing it to
 * userland. The established private stream keeps exclusive ownership. */
static bool general_run_ib(struct vctx *v,struct a610_general_boot *g,
                           uint64_t address,uint32_t *ib,uint32_t token){
 struct ui_space *m=(struct ui_space*)v->dma.base;
 const unsigned from=r31.stream.head;
 if(!g->tables_ready||!general_owned_idle(v)||from+16>A610_RING_WORDS||
    v->gpu[0x806]!=from||v->gpu[0x807]!=from)return false;
 uint32_t *fence=m->pad;
 if(ib[0]||ib[1])return false;
 *fence=0;
 ib[0]=a610_type7(0x10,1); ib[1]=0;
 const uint32_t words=2;
 uint32_t plan[16]={0};
 unsigned used=0;
 if(!a610_submit_plan(&g->pt,&g->va,&address,&words,1,
                      g->pt.base,token,plan,16,&used)||used!=10)return false;
 plan[10]=a610_type7(0x10,5);
 memcpy(m->ring+from,plan,sizeof plan);
 hakios_cache_flush((uintptr_t)ib,(uintptr_t)ib+8);
 hakios_cache_flush((uintptr_t)fence,(uintptr_t)fence+64);
 hakios_cache_flush((uintptr_t)(m->ring+from),
                    (uintptr_t)(m->ring+from+16));
 hakios_barrier();
 if(!general_owned_idle(v))return false;
 const unsigned end=(from+16)%A610_RING_WORDS;
 v->gpu[0x807]=end;
 hakios_barrier();
 g->submitted++;
 bool completed=false;
 for(unsigned poll=0;poll<4096;poll++){
  if(!r31_live(v,v->s->epoch,r31.stream.mem)||
     v->gpu[0x821]||v->gpu[0x201]||v->gpu[0x807]!=end)break;
  if(v->gpu[0x806]==end&&!(v->gpu[0x210]&~1u)){
   hakios_cache_flush((uintptr_t)fence,(uintptr_t)fence+64);
   hakios_barrier();
   if(*fence==token){completed=true;r31.stream.head=end;}
   break;
  }
  delay(1);
 }
 if(!completed){
  g->poisoned=1;
  r31.stream.quarantined=1;
  __atomic_store_n(&r31.ready,0,__ATOMIC_RELEASE);
 }
 hakios_tl("a610-general: ib va=%llx submitted=%u completed=%u from=%u end=%u rp=%u wp=%u fence=%x gpu=%x/%x gfsr=%x fsr=%x far=%x:%x syn=%x\n",
           address,g->submitted,completed,from,end,v->gpu[0x806],v->gpu[0x807],
           *fence,v->gpu[0x821],v->gpu[0x201],v->mmu[0x48/4],
           v->cb[0x58/4],v->cb[0x64/4],v->cb[0x60/4],v->cb[0x68/4]);
 return completed;
}
/* The service callback owns r31.busy before entry. A failed publication is
 * ambiguous, so the caller must quarantine all mappings and pinned pages. */
static bool general_service_ring(struct vctx *v,const uint32_t *plan,
                                  unsigned used,uint32_t token){
 if(!v||!plan||!token||!used||used>A610_SUBMIT_MAX_WORDS||
    !general_owned_idle(v))return false;
 struct ui_space *m=(struct ui_space*)v->dma.base;
 unsigned from=r31.stream.head;
 if(from>=A610_RING_WORDS||v->gpu[0x806]!=from||
    v->gpu[0x807]!=from)return false;
 unsigned end;
 volatile uint32_t *fence=m->pad;
 *fence=0;
 if(!a610_ring_stage(m->ring,A610_RING_WORDS,from,plan,used,&end))
  return false;
 if(used>A610_RING_WORDS-from){
  hakios_cache_flush((uintptr_t)(m->ring+from),
                     (uintptr_t)(m->ring+A610_RING_WORDS));
  hakios_cache_flush((uintptr_t)m->ring,
                     (uintptr_t)(m->ring+used));
 }else{
  hakios_cache_flush((uintptr_t)(m->ring+from),
                     (uintptr_t)(m->ring+from+used));
 }
 hakios_cache_flush((uintptr_t)fence,(uintptr_t)(fence+16));
 hakios_barrier();
 if(!general_owned_idle(v))return false;
 v->gpu[0x807]=end;
 hakios_barrier();
 for(unsigned poll=0;poll<20000;poll++){
  if(!r31_live(v,v->s->epoch,r31.stream.mem)||
     v->gpu[0x821]||v->gpu[0x201]||v->mmu[0x48/4]||
     (v->cb[0x58/4]&BANK_FSR_STATUS)||v->gpu[0x807]!=end)break;
  if(v->gpu[0x806]==end&&!(v->gpu[0x210]&~1u)){
   hakios_cache_flush((uintptr_t)fence,(uintptr_t)(fence+16));
   hakios_barrier();
   if(*fence==token){r31.stream.head=end;return true;}
   break;
  }
  delay(1);
 }
 r31.stream.quarantined=1;
 __atomic_store_n(&r31.ready,0,__ATOMIC_RELEASE);
 hakios_tl("a610-service: ring fence=%x from=%u end=%u rp=%u wp=%u actual=%x fault=%x/%x\n",
           token,from,end,v->gpu[0x806],v->gpu[0x807],*fence,
           v->gpu[0x821],v->gpu[0x201]);
 hakios_tl("a610-service: execution ib1=%llx rem=%u ib2=%llx rem=%u status=%x cp=%x/%x smmu=%x/%x far=%x:%x syn=%x\n",
           ((uint64_t)v->gpu[0x929]<<32)|v->gpu[0x928],v->gpu[0x92a],
           ((uint64_t)v->gpu[0x92c]<<32)|v->gpu[0x92b],v->gpu[0x92d],
           v->gpu[0x210],v->gpu[0x821],v->gpu[0x823],
           v->mmu[0x48/4],v->cb[0x58/4],v->cb[0x64/4],
           v->cb[0x60/4],v->cb[0x68/4]);
 return false;
}
static bool general_service_owned(void *ctx,uint64_t address,uint64_t phys){
 (void)ctx;(void)address;(void)phys;
 return false; /* the proof accepts no new pages from a client */
}
static bool general_service_idle(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_owned_idle(g->owner);
}
static bool general_service_fault_free(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_fault_free(g->owner);
}
static bool general_service_sync(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_tlb_sync(g->owner);
}
static bool general_service_fence_done(void *ctx,uint64_t address,uint64_t bytes){
 struct a610_general_boot *g=ctx;
 return g&&address==g->service_ib.address&&bytes==g->service_ib.size&&
        (!g->service_ib.last_fence||
         a610_service_done(&g->service,g->service_ib.last_fence));
}
static bool general_service_submit(void *ctx,const uint32_t *plan,
                                    unsigned used,uint32_t fence){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_service_ring(g->owner,plan,used,fence);
}
static bool general_service_done(void *ctx,uint32_t fence){
 struct a610_general_boot *g=ctx;
 if(!g||!g->owner||!fence||!r31_live(g->owner,g->owner->s->epoch,
                                    r31.stream.mem))return false;
 uint32_t *word=((struct ui_space*)g->owner->dma.base)->pad;
 hakios_cache_flush((uintptr_t)word,(uintptr_t)(word+16));
 hakios_barrier();
 return (int32_t)(*word-fence)>=0;
}
static void general_service_first(struct a610_general_boot *g){
 if(!g||!g->owner||!g->completed||!g->dynamic_completed||g->poisoned)return;
 g->service_map_ops=(struct a610_map_live_ops){g,general_service_idle,
   general_service_fault_free,general_service_owned,general_clean,
   general_barrier,general_service_sync,general_service_fence_done};
 g->service_hw_ops=(struct a610_service_ops){g,general_service_submit,
                                  general_service_done};
 if(!a610_service_init(&g->service,&g->pt,&g->va,
                       &g->service_map_ops,&g->service_hw_ops,g->pt.base))return;
 g->service_ib=(struct a610_service_buffer){g->ib_va,4096,0,true,false};
 struct a610_service_buffer *bos[]={&g->service_ib};
 uint64_t address=g->ib_va;
 uint32_t words=2;
 g->service_submitted=a610_service_submit(&g->service,&address,&words,1,bos,1);
 g->service_completed=g->service_submitted&&
   a610_service_done(&g->service,g->service_submitted);
 hakios_tl("a610-service: bridge submitted=%u completed=%u poisoned=%u\n",
           g->service_submitted,g->service_completed,g->service.poisoned);
}
static bool general_dynamic_idle(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_owned_idle(g->owner);
}
static bool general_dynamic_fault_free(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_fault_free(g->owner);
}
static bool general_dynamic_owned(void *ctx,uint64_t address,uint64_t phys){
 struct a610_general_boot *g=ctx;
 return g&&g->dynamic_page&&address==g->dynamic_va&&phys==g->dynamic_phys&&
        kvtophys(g->dynamic_page)==phys;
}
static bool general_dynamic_sync(void *ctx){
 struct a610_general_boot *g=ctx;
 return g&&g->owner&&general_tlb_sync(g->owner);
}
static void general_dynamic_ib(struct vctx *v,struct a610_general_boot *g){
 if(!g->completed||!general_owned_idle(v)||
    kmem_alloc(kernel_map,&g->dynamic_page,16384,
               KMA_KOBJECT|KMA_ZERO|KMA_DATA,
               VM_KERN_MEMORY_IOKIT)!=KERN_SUCCESS||!g->dynamic_page)return;
 g->dynamic_step=1;
 g->dynamic_phys=kvtophys(g->dynamic_page);
 if(!g->dynamic_phys||(g->dynamic_phys&16383)||
    g->dynamic_phys<v->memory.lo||g->dynamic_phys+4096>v->memory.hi||
    (g->dynamic_phys<gta4l_a610.carveout+gta4l_a610.carveout_size&&
     g->dynamic_phys+4096>gta4l_a610.carveout))return;
 for(unsigned i=0;i<UI_ALLOC;i++)if(g->dynamic_phys==v->memory.p[i])return;
 for(unsigned i=0;i<A610_PT_MAX_TABLES;i++)if(g->dynamic_phys==g->phys[i])return;
 g->dynamic_step=2;
 g->dynamic_va=a610_va_alloc(&g->va,4096);
 if(g->dynamic_va!=0x20020000)return;
 g->dynamic_step=3;
 const struct a610_map_live_ops ops={g,general_dynamic_idle,
   general_dynamic_fault_free,general_dynamic_owned,general_clean,
   general_barrier,general_dynamic_sync,0};
 struct a610_buffer_batch batch;
 if(!a610_buffer_batch_begin(&batch,&g->pt,&g->va,&ops,
                             g->dynamic_va,&g->dynamic_phys,1,true)||
    !a610_buffer_batch_add(&batch,g->dynamic_va,g->dynamic_phys))return;
 enum a610_map_live_result result=a610_buffer_batch_commit(&batch);
 g->dynamic_step=4;
 if(result==A610_MAP_POISONED){
  g->poisoned=1;r31.stream.quarantined=1;
  __atomic_store_n(&r31.ready,0,__ATOMIC_RELEASE);
 }
 if(result!=A610_MAP_READY)return;
 g->dynamic_mapped=1;
 g->dynamic_step=5;
 g->dynamic_completed=general_run_ib(v,g,g->dynamic_va,
                                      (uint32_t*)g->dynamic_page,0x61021002);
 hakios_tl("a610-general: dynamic mapped=%u completed=%u va=%llx pa=%llx\n",
           g->dynamic_mapped,g->dynamic_completed,g->dynamic_va,g->dynamic_phys);
}
static void general_first_ib(struct vctx *v,struct a610_general_boot *g){
 struct ui_space *m=(struct ui_space*)v->dma.base;
 g->completed=general_run_ib(v,g,g->ib_va,m->pad+1024,0x61021001);
 if(g->completed)general_dynamic_ib(v,g);
 if(g->dynamic_completed)general_service_first(g);
}
static void a610_general_prepare(struct vctx *v){
 /* This isolated kernel is itself the experiment selector. v6M's signed
  * UI handoff requires the original command line byte for byte. */
 struct a610_general_boot *g=&general_boot;
 if(!v||g->pool||!v->dma.base||!v->bind.retained||
    __atomic_exchange_n(&r31.busy,1,__ATOMIC_ACQUIRE))return;
 g->owner=v;
 enum a610_pt_live_result result=A610_PT_DENIED;
 const vm_size_t bytes=A610_PT_MAX_TABLES*A610_PT_PAGE;
 const struct a610_pt_live_ops ops={v,general_owned_idle,general_clean,
                                    general_barrier,general_tlb_sync,
                                    general_fault_free};
 if(!general_owned_idle(v)||
    kmem_alloc(kernel_map,&g->pool,bytes,KMA_KOBJECT|KMA_ZERO|KMA_DATA,
               VM_KERN_MEMORY_IOKIT)!=KERN_SUCCESS || !g->pool)
  goto out;
 g->step=1;
 if(!a610_pt_pool_attest((void*)g->pool,A610_PT_MAX_TABLES,
                         general_phys,0,v->memory.lo,v->memory.hi,
                         gta4l_a610.carveout,gta4l_a610.carveout_size,
                         v->memory.p,UI_ALLOC,g->table,g->phys))
  goto out;
 g->step=2;
 struct ui_space *m=(struct ui_space*)v->dma.base;
 if(!a610_va_init(&g->va,0x20010000,
                   A610_VA_MAX_SIZE-A610_VA_GRANULE))goto out;
 g->step=3;
 if(!a610_pt_init(&g->pt,m->base.table[1],g->table,g->phys,
                   A610_PT_MAX_TABLES,0x20000000,A610_VA_MAX_SIZE))goto out;
 g->step=4;
 if(!a610_pt_map_scratch(&g->pt,v->memory.p[UI_N]))goto out;
 g->step=5;
 g->ib_va=a610_va_alloc(&g->va,4096);
 if(g->ib_va!=0x20010000||
    !a610_pt_map(&g->pt,&g->va,g->ib_va,v->memory.p[UI_N+1],0xec3u))
  goto out;
 g->step=6;
 result=a610_pt_publish_live(&g->pt,&ops);
 if(result==A610_PT_READY){g->step=7;g->tables_ready=1;general_first_ib(v,g);}
 else if(result==A610_PT_POISONED)g->poisoned=1;
out:
 hakios_tl("a610-general: stage=%d step=%u tables_ready=%u poisoned=%u dynamic=%u/%u/%u va=%llx pa=%llx pool=%p bank=%llx..%llx idle=%u fault_free=%u\n",
            (int)result,g->step,g->tables_ready,g->poisoned,
            g->dynamic_step,g->dynamic_mapped,g->dynamic_completed,
            g->dynamic_va,g->dynamic_phys,(void*)g->pool,v->memory.lo,v->memory.hi,
            general_owned_idle(v),general_fault_free(v));
 if(result==A610_PT_DENIED&&g->pool){
  kmem_free(kernel_map,g->pool,bytes);
  memset(g,0,sizeof *g);
 }
 __atomic_store_n(&r31.busy,0,__ATOMIC_RELEASE);
}
