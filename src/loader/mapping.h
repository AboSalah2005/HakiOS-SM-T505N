#pragma once
/* SM6115 addresses fixed by the board, never from the USB payload.
 * GetMemoryMap describes RAM allocations and runtime MMIO. Some
 * firmware omits all non-runtime MMIO. Treat RAM overlap as a veto.
 * Require read translations and device attributes even for type 11. */
#define RPM_SRAM_BASE 0x045f0000ULL
#define RPM_SRAM_SIZE 0x7000ULL
#define GPU_CC_BASE   0x05990000ULL
#define GPU_CC_READ_SIZE 0x2000ULL
#define GTA_PAGE 4096ULL
static int mm_overlap(uint64_t first,uint64_t end,uint64_t b,uint64_t n){
 return first<b+n && end>b;
}
static int gta_map_clear(const uint64_t *buf,uint64_t size,uint64_t step,uint32_t version){
 if(!buf||!size||size>65536||version!=1||step<sizeof(efi_memory_descriptor)||
    step>size||step%8||size%step){
  LEASE_FAIL("rpm-map-shape",size,step);return 0;
 }
 for(uint64_t pos=0;pos<size;pos+=step){
  efi_memory_descriptor d;
  __builtin_memcpy(&d,(const uint8_t *)buf+pos,sizeof d);
  if(!d.pages||(d.phys_start&4095)||d.pages>((~(uint64_t)0-d.phys_start)>>12)){
   LEASE_FAIL("rpm-map-entry",pos,d.phys_start);return 0;
  }
  uint64_t end=d.phys_start+(d.pages<<12);
  if(!mm_overlap(d.phys_start,end,RPM_SRAM_BASE,RPM_SRAM_SIZE)&&
     !mm_overlap(d.phys_start,end,GPU_CC_BASE,GPU_CC_READ_SIZE))continue;
  /* Never reinterpret another firmware allocation or read-protected resource. */
  if(d.type!=11||(d.attribute&0x2000ULL)){
   LEASE_FAIL("rpm-map-conflict",d.phys_start,d.type);return 0;
  }
 }
 return 1;
}
static int gta_device_pages(uint64_t base,uint64_t length,uint64_t (*translate)(uint64_t)){
 for(uint64_t a=base;a<base+length;a+=GTA_PAGE){
  const uint64_t par=translate(a);
  if((par&1)||(par&0x000ffffffffff000ULL)!=a){
   LEASE_FAIL("rpm-translation",a,par);return 0;
  }
  /* PAR_EL1.ATTR: Device-nGnRnE or Device-nGnRE only. Do not read
   * cacheable RAM, even if the firmware has no matching descriptor. */
  unsigned attr=(unsigned)(par>>56);
  if(attr!=0 && attr!=4){LEASE_FAIL("rpm-attributes",a,attr);return 0;}
 }
 return 1;
}
static int gta_apertures(const uint64_t *buf,uint64_t size,uint64_t step,uint32_t version,
                         uint64_t (*translate)(uint64_t)){
 return translate && gta_map_clear(buf,size,step,version) &&
  gta_device_pages(RPM_SRAM_BASE,RPM_SRAM_SIZE,translate) &&
  gta_device_pages(GPU_CC_BASE,GPU_CC_READ_SIZE,translate);
}

/* The Samsung 0x55615000 no-map pool overlaps EFI type 5. Its absence
 * from the firmware log (threshold 1 MiB) does not make it available.
 * Only one independent EFI allocation in the high conventional RAM
 * band is accepted. Neither an omitted span nor split ownership works. */
#define ZAP_LEN 0x100000ULL
static int zap_span(const uint64_t *buf,uint64_t size,uint64_t step,uint32_t ver,
                    uint64_t pa,unsigned type){
 if((type!=7&&type!=2)||pa<0x80000000ULL||pa>=0x99000000ULL||
    (pa&(ZAP_LEN-1))||!gta_map_clear(buf,size,step,ver))return 0;
 unsigned matches=0;
 for(uint64_t pos=0;pos<size;pos+=step){
  efi_memory_descriptor d;
  __builtin_memcpy(&d,(const uint8_t*)buf+pos,sizeof d);
  uint64_t end=d.phys_start+(d.pages<<12);
  if(!mm_overlap(d.phys_start,end,pa,ZAP_LEN))continue;
  if(d.type!=type||d.virt_start||d.phys_start>pa||end<pa+ZAP_LEN||
     (d.attribute&0x8000000000023000ULL)||!(d.attribute&8ULL))return 0;
  matches++;
 }
 return matches==1;
}
