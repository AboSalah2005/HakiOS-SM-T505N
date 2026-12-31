#pragma once
#include "ui_backend_api.h"
#include <kern/kalloc.h>
extern void HakiosGPUStart(void);
extern uint32_t gpu_va;
#ifndef A610_UI_RAM_TEST
#define A610_UI_RAM_TEST 0
#endif

/* One registry entry owns the temporary physical-page list used to publish
 * a BoardGPU buffer. The descriptor itself remains wired in BoardGPU. */
struct gta4l_ui_slot {
 struct a610_service_buffer b;
 uint64_t *phys;
 size_t phys_bytes;
 unsigned pages,filled;
 bool read_only;
};
static struct gta4l_ui_slot gta4l_ui_slots[A610_VA_MAX_OBJECTS];
/* VA allocations are 64 KiB runs. An index per run makes the per-4K
 * BoardGPU mapping path constant time instead of scanning 2048 objects. */
static uint16_t gta4l_ui_run_slot[A610_VA_MAX_RUNS];
static unsigned gta4l_ui_enabled,gta4l_ui_refused,gta4l_ui_submitted;

static struct gta4l_ui_slot *gta4l_ui_page(uint64_t address){
 const struct a610_va *va=&general_boot.va;
 if(address<va->base||address-va->base>=va->size)return NULL;
 unsigned run=(unsigned)((address-va->base)/A610_VA_GRANULE);
 unsigned entry=gta4l_ui_run_slot[run];
 if(!entry||entry>A610_VA_MAX_OBJECTS)return NULL;
 struct gta4l_ui_slot *s=&gta4l_ui_slots[entry-1];
 return s->b.address&&address>=s->b.address&&
        address-s->b.address<s->b.size?s:NULL;
}
static struct gta4l_ui_slot *gta4l_ui_exact(uint64_t address){
 struct gta4l_ui_slot *s=gta4l_ui_page(address);
 return s&&s->b.address==address?s:NULL;
}
static bool gta4l_ui_lock(void){
 for(unsigned n=0;n<10000;n++){
  if(!__atomic_exchange_n(&r31.busy,1,__ATOMIC_ACQUIRE))return true;
  delay(10);
 }
 return false;
}
static void gta4l_ui_unlock(void){
 __atomic_store_n(&r31.busy,0,__ATOMIC_RELEASE);
}
static bool gta4l_ui_fence_done(void *ctx,uint64_t address,uint64_t size){
 struct a610_general_boot *g=ctx;
 struct gta4l_ui_slot *slot=gta4l_ui_exact(address);
 return g&&slot&&slot->b.size==size&&
   (!slot->b.last_fence||a610_service_done(&g->service,slot->b.last_fence));
}
static void gta4l_ui_start(struct vctx *v){
 struct a610_general_boot *g=&general_boot;
 if(!v||g->owner!=v||!g->service_completed||g->service.poisoned||
    !A610_UI_RAM_TEST||
    !gta4l_ui_lock())return;
 if(!general_owned_idle(v)){gta4l_ui_unlock();return;}
 /* R31's private strip renderer and the user service share one CP ring.
  * Handoff its sole publisher before advertising HakiosGPU to clients. */
 __atomic_store_n(&r31.ready,0,__ATOMIC_RELEASE);
 g->service_map_ops.fence_done=gta4l_ui_fence_done;
 gta4l_ui_enabled=1;
 gta4l_ui_unlock();
 hakios_tl("a610-ui: service acquired ring head=%u, chip=%x\n",
           r31.stream.head,gta4l_a610.chip);
 HakiosGPUStart();
}
bool gta4l_ui_active(void){return gta4l_ui_enabled!=0;}
bool gta4l_ui_parameter(uint32_t key,uint64_t *value){
 if(!gta4l_ui_enabled||!value)return false;
 switch(key){
 /* MSM_PARAM_GMEM_BASE must match UCHE_GMEM_RANGE_MIN in backend.h. */
 case 0x06:*value=0x100000;return true;
 case 0x01:case 0x08:case 0x09:case 0x0a:case 0x11:*value=0;return true;
 case 0x02:*value=gta4l_a610.gmem;return true;
 case 0x03:*value=gta4l_a610.chip;return true;
 case 0x05:*value=mach_absolute_time();return true;
 case 0x07:*value=1;return true;
 case 0x0e:case 0x0f:
  if(!gpu_va)return false;
  *value=key==0x0e?general_boot.va.base:general_boot.va.size;
  return true;
 case 0x10:*value=gta4l_a610.highest_bank_bit;return true;
 default:return false; /* unknown A610 capabilities are not invented */
 }
}
uint64_t gta4l_ui_address(uint64_t size){
 if(!gta4l_ui_enabled||general_boot.service.poisoned||!size||
    (size&(A610_PT_PAGE-1))||size>A610_VA_MAX_SIZE)return 0;
 unsigned pages=(unsigned)(size/A610_PT_PAGE);
 if(pages>SIZE_MAX/sizeof(uint64_t))return 0;
 struct gta4l_ui_slot *slot=NULL;
 for(unsigned i=0;i<A610_VA_MAX_OBJECTS;i++)
  if(!gta4l_ui_slots[i].b.address){slot=&gta4l_ui_slots[i];break;}
 if(!slot){gta4l_ui_refused++;return 0;}
 size_t bytes=(size_t)pages*sizeof(uint64_t);
 uint64_t *phys=kalloc_data(bytes,Z_WAITOK|Z_ZERO);
 if(!phys){gta4l_ui_refused++;return 0;}
 if(!a610_service_reserve(&general_boot.service,&slot->b,size)){
  kfree_data(phys,bytes);gta4l_ui_refused++;return 0;
 }
 slot->phys=phys;slot->phys_bytes=bytes;slot->pages=pages;
 slot->filled=0;slot->read_only=false;
 unsigned first=(unsigned)((slot->b.address-general_boot.va.base)/A610_VA_GRANULE);
 unsigned runs=(unsigned)((size+A610_VA_GRANULE-1)/A610_VA_GRANULE);
 uint16_t entry=(uint16_t)(slot-gta4l_ui_slots+1);
 for(unsigned i=0;i<runs;i++)gta4l_ui_run_slot[first+i]=entry;
 return slot->b.address;
}
void gta4l_ui_address_free(uint64_t address,uint64_t size){
 /* BoardGPU calls unmap first. release() already returns the VA; a live
  * entry here means unmap failed and the wired pages must stay retained. */
 (void)size;
 if(gta4l_ui_exact(address))
  hakios_tl("a610-ui: address %#llx retained after failed unmap\n",address);
}
void gta4l_ui_space(uint64_t *used,uint32_t *live,uint64_t *largest,
                    unsigned *holes,unsigned *most,uint64_t *lost,
                    uint32_t *refused){
 *used=0;*live=0;*largest=0;*holes=0;*most=0;*lost=0;
 *refused=gta4l_ui_refused;
 for(unsigned i=0;i<A610_VA_MAX_OBJECTS;i++)if(gta4l_ui_slots[i].b.address){
  *used+=gta4l_ui_slots[i].b.size;(*live)++;
 }
 unsigned run=0;
 for(unsigned i=0;i<general_boot.va.count;i++){
  run=general_boot.va.occupied[i]?0:run+1;
  if((uint64_t)run*A610_VA_GRANULE>*largest)
   *largest=(uint64_t)run*A610_VA_GRANULE;
 }
}
bool gta4l_ui_map(uint64_t address,uint64_t phys,bool read_only){
 struct gta4l_ui_slot *slot=gta4l_ui_page(address);
 if(!slot||slot->b.mapped||slot->filled>=slot->pages||
    address!=slot->b.address+(uint64_t)slot->filled*A610_PT_PAGE||
    !phys||(phys&(A610_PT_PAGE-1))||phys>UINT32_MAX)return false;
 if(slot->filled&&slot->read_only!=read_only)return false;
 slot->read_only=read_only;
 slot->phys[slot->filled++]=phys;
 return true;
}
int gta4l_ui_mapped(uint64_t address,uint64_t size,
    bool (*owner)(void *,uint64_t,uint64_t),void *owner_ctx){
 struct gta4l_ui_slot *slot=gta4l_ui_exact(address);
 if(!slot||slot->b.size!=size||slot->filled!=slot->pages||!owner||
    !gta4l_ui_lock())return 0;
 enum a610_map_live_result result=a610_service_map(&general_boot.service,
   &slot->b,slot->phys,slot->pages,slot->read_only,owner,owner_ctx);
 gta4l_ui_unlock();
 return result==A610_MAP_READY?1:(result==A610_MAP_POISONED?-1:0);
}
bool gta4l_ui_unmap(uint64_t address,uint64_t size){
 struct gta4l_ui_slot *slot=gta4l_ui_exact(address);
 if(!slot||slot->b.size!=size)return false;
 /* No leaf was ever published for an incomplete or rejected batch. This
  * rollback must succeed even if the CP ring owner is currently busy. */
 bool locked=slot->b.mapped;
 if(locked&&!gta4l_ui_lock())return false;
 enum a610_map_live_result result=a610_service_release(&general_boot.service,&slot->b);
 if(result!=A610_MAP_READY){if(locked)gta4l_ui_unlock();return false;}
 unsigned first=(unsigned)((address-general_boot.va.base)/A610_VA_GRANULE);
 unsigned runs=(unsigned)((size+A610_VA_GRANULE-1)/A610_VA_GRANULE);
 for(unsigned i=0;i<runs;i++)gta4l_ui_run_slot[first+i]=0;
 kfree_data(slot->phys,slot->phys_bytes);
 memset(slot,0,sizeof *slot);
 if(locked)gta4l_ui_unlock();
 return true;
}
void gta4l_ui_to_memory(void *start,uint64_t size){
 if(start&&size&&size<=SIZE_MAX)
  hakios_cache_flush((uintptr_t)start,(uintptr_t)start+(size_t)size);
 hakios_barrier();
}
uint32_t gta4l_ui_submit(const uint64_t *addresses,const uint32_t *words,
    uint32_t count,uint64_t (*bo_address)(void *,uint32_t),
    void *bo_context,uint32_t bo_count){
 if(!gta4l_ui_enabled||!bo_address||!bo_count||
    bo_count>8192||!gta4l_ui_lock())return 0;
 unsigned capacity=bo_count<A610_VA_MAX_OBJECTS?bo_count:A610_VA_MAX_OBJECTS;
 size_t bytes=(size_t)capacity*sizeof(struct a610_service_buffer*);
 struct a610_service_buffer **bos=kalloc_data(bytes,Z_WAITOK|Z_ZERO);
 if(!bos){gta4l_ui_unlock();return 0;}
 unsigned unique=0;
 uint8_t seen[(A610_VA_MAX_OBJECTS+7)/8]={0};
 for(unsigned i=0;i<bo_count;i++){
  struct gta4l_ui_slot *slot=gta4l_ui_exact(bo_address(bo_context,i));
  if(!slot||!slot->b.mapped){unique=0;break;}
  unsigned index=(unsigned)(slot-gta4l_ui_slots);
  uint8_t bit=(uint8_t)(1u<<(index&7));
  if(!(seen[index>>3]&bit)){
   seen[index>>3]|=bit;
   bos[unique++]=&slot->b;
  }
 }
 uint32_t fence=unique?a610_service_submit(&general_boot.service,
   addresses,words,count,bos,unique):0;
 kfree_data(bos,bytes);
 gta4l_ui_unlock();
 if(fence)gta4l_ui_submitted++;
 return fence;
}
bool gta4l_ui_done(uint32_t fence){
 return gta4l_ui_enabled&&a610_service_done(&general_boot.service,fence);
}
uint32_t gta4l_ui_last(void){return general_boot.service.last_fence;}
void gta4l_ui_worked(uint64_t *microseconds,uint32_t *submissions,
                     uint32_t by[7]){
 *microseconds=0;*submissions=gta4l_ui_submitted;
 memset(by,0,7*sizeof *by);gta4l_ui_submitted=0;
}
void gta4l_ui_report(const char *why){
 hakios_tl("a610-ui: %s ready=%u poisoned=%u head=%u fence=%u\n",
           why?why:"report",gta4l_ui_enabled,general_boot.service.poisoned,
           r31.stream.head,general_boot.service.last_fence);
}
void gta4l_ui_ib(uint64_t ib[2]){
 ib[0]=ib[1]=0;
 if(!general_boot.owner)return;
 volatile uint32_t *g=general_boot.owner->gpu;
 if(g[0x92a])ib[0]=((uint64_t)g[0x929]<<32)|g[0x928];
 if(g[0x92d])ib[1]=((uint64_t)g[0x92c]<<32)|g[0x92b];
 hakios_tl("a610-ui: ib1=%llx rem=%u ib2=%llx rem=%u status=%x cp=%x/%x\n",
           ((uint64_t)g[0x929]<<32)|g[0x928],g[0x92a],
           ((uint64_t)g[0x92c]<<32)|g[0x92b],g[0x92d],
           g[0x210],g[0x821],g[0x823]);
}
bool gta4l_ui_recover(void){return false;}
void gta4l_ui_stop(void){general_boot.service.poisoned=true;}
