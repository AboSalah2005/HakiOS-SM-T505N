static uint64_t zap_map[8192];
static int zap_check_alloc(uint64_t pa,unsigned type){
 uint64_t sz=sizeof zap_map,k=0,step=0;uint32_t ver=0;
 if(BS->get_memory_map(&sz,zap_map,&k,&step,&ver))return 0;
 return zap_span(zap_map,sz,step,ver,pa,type);
}
static int reserve_zap(void){
 if(grant_zap||!win_base||win_base<0x99000000ULL||!win_size||
    !low_dma||low_dma<0x80000000ULL||low_dma>0xffffffffULL)return 0;
 /* choose_window has already claimed low DMA and the XNU window.
  * The posted lease is never recycled during this UEFI session. */
 uint64_t addr=(low_dma<0x99000000ULL?low_dma:0x99000000ULL)&~(ZAP_LEN-1);
 if(addr<0x80000000ULL+ZAP_LEN)return 0;
 addr-=ZAP_LEN;
 uint64_t requested=addr;
 if(!zap_check_alloc(addr,EfiConventionalMemory))return 0;
 if(BS->allocate_pages(AllocateAddress,EfiLoaderData,ZAP_LEN>>12,&addr))return 0;
 if(addr!=requested||!zap_check_alloc(addr,EfiLoaderData))return 0;
 /* No alias with stale UEFI data when XNU temporarily maps the PAS segment.
  * The pool remains allocated until firmware reset. No writes to the image. */
 for(uint64_t q=addr;q<addr+ZAP_LEN;q+=4096){
  uint64_t par=gta_translate(q);
  if((par&1)||(par&0x000ffffffffff000ULL)!=q||(par>>56)<0x10)return 0;
 }
 flush_dcache(addr,addr+ZAP_LEN);
 grant_zap=addr;
 return 1;
}
