#pragma once
/* Build only in an inactive, wired and zeroed private pool. No MMIO.
 * Every page address is supplied by the trusted allocator. A bank range
 * alone is never proof that the kernel owns those pages. The caller must
 * pin and attest the allocation and keep it live through final teardown. */
enum { UI_SRC_T=21, UI_DST_T=22, UI_IB=23, UI_SRC=24, UI_DST=UI_SRC+IN_PAGES,
 UI_N=UI_DST+OUT_PAGES, UI_ALLOC=(UI_N+3)&~3, UI_IB_VA=0x1300000 };
_Static_assert(UI_N==229&&UI_ALLOC==232,"16K allocation with three unmapped 4K subpages");
_Static_assert(A610_PAGES==21&&SRC_SLOT==10<<21&&DST_SLOT==11<<21,"layout");
struct ui_space {
 struct a610_boot_space base;
 uint32_t ring[A610_RING_WORDS],sqe[8192],scratch[1024];
 uint64_t source_table[512],target_table[512];
 uint32_t indirect[1024],source[IN_PAGES*1024],target[OUT_PAGES*1024];
 uint32_t pad[3072];
};
_Static_assert(sizeof(struct ui_space)==UI_ALLOC*4096,"size");
_Static_assert(__builtin_offsetof(struct ui_space,indirect)==UI_IB*4096,"IB");
_Static_assert(__builtin_offsetof(struct ui_space,target)==UI_DST*4096,"output");
struct ui_reservation {
 uint64_t epoch,lo,hi,zap;
 uint32_t abi,chip,count;
 uint64_t p[UI_ALLOC];
};
static int allocation_ok(const struct ui_reservation *r,uint64_t epoch){
 if(!r||!epoch||r->epoch!=epoch||r->abi!=6||r->chip!=0x06010000||r->count!=UI_ALLOC||
    r->zap<0x80000000ULL||r->zap>=0x99000000ULL||(r->zap&0xfffff)||
    r->lo<r->zap+0x100000ULL||r->hi>0x100000000ULL||r->hi<=r->lo||
    ((r->lo|r->hi)&4095)||r->hi-r->lo<UI_ALLOC*4096)return 0;
 for(unsigned i=0;i<UI_ALLOC;i++){
  uint64_t p=r->p[i];
  if(p<r->lo||p>=r->hi||(p&16383)!=(i&3)*4096||
     ((i&3)&&p!=r->p[i-1]+4096)||
     (p>=gta4l_a610.carveout&&p<gta4l_a610.carveout+gta4l_a610.carveout_size))return 0;
  if(!(i&3))for(unsigned j=0;j<i;j+=4)if(r->p[j]==p)return 0;
 }
 return 1;
}
static uint64_t ui_pte(const struct ui_space *s,unsigned t,unsigned i){
 return t<4?s->base.table[t][i]:t==4?s->source_table[i]:s->target_table[i];
}
static int audit_ui(const struct ui_space *s,const struct ui_reservation *r,uint64_t epoch){
 if(!s||((uintptr_t)s&16383)||!allocation_ok(r,epoch))return 0;
 for(unsigned t=0;t<6;t++)for(unsigned i=0;i<512;i++){
  unsigned p=0,flags=0xe43u;
  if(t<2)flags=3;
  if(!t&&!i)p=1;
  if(t==1&&i>=8&&i<12)p=i<10?i-6:i+11;
  if(t==2&&i<8)p=i+4;
  if(t==2&&i>=256&&i<264){p=i-244;flags=0xec3;}
  if(t==3&&!i)p=20;
  if(t==3&&i==256){p=UI_IB;flags=0xec3;}
  if(t==4&&i<IN_PAGES){p=UI_SRC+i;flags=0xec3;}
  if(t==5&&i<OUT_PAGES)p=UI_DST+i;
  if(ui_pte(s,t,i)!=(p?(r->p[p]|flags):0))return 0;
 }
 return 1;
}
static int make_ui(struct ui_space *s,const struct ui_reservation *r,uint64_t epoch){
 if(!s||((uintptr_t)s&16383)||!allocation_ok(r,epoch)||!separate(s,sizeof *s,r,sizeof *r))return 0;
 for(unsigned t=0;t<6;t++)for(unsigned i=0;i<512;i++)if(ui_pte(s,t,i))return 0;
 if(!a610_build_space(&s->base,r->p,A610_PAGES))return 0;
 for(unsigned i=0;i<IN_PAGES;i++)s->source_table[i]=r->p[UI_SRC+i]|0xec3;
 for(unsigned i=0;i<OUT_PAGES;i++)s->target_table[i]=r->p[UI_DST+i]|0xe43;
 s->base.table[3][256]=r->p[UI_IB]|0xec3;
 s->base.table[1][10]=r->p[UI_SRC_T]|3;
 s->base.table[1][11]=r->p[UI_DST_T]|3;
 return audit_ui(s,r,epoch);
}
