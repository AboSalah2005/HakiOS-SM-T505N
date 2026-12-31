#include "mark.h"
/* Never dereference an unadvertised aperture. Only the known SM-T505N
 * MMIO range with an identity translation, no fallback to guessed RAM. */
static int rpm_identity(uint64_t addr){
 uint64_t el,par,saved;
 __asm__ volatile("mrs %0,CurrentEL":"=r"(el));
 if(el!=4 && el!=8)return 0;
 __asm__ volatile("mrs %0,par_el1":"=r"(saved));
 if(el==4)__asm__ volatile("at s1e1r,%0"::"r"(addr):"memory");
 else __asm__ volatile("at s1e2r,%0"::"r"(addr):"memory");
 __asm__ volatile("isb; mrs %0,par_el1; msr par_el1,%1; isb":"=&r"(par):"r"(saved):"memory");
 return !(par&1) && (par&0x000ffffffffff000ULL)==addr;
}
static int fw_mark(struct rpm_mark *m){
 static uint64_t buf[8192];
 uint64_t size=sizeof(buf),key,step;
 uint32_t ver;
 if(!PLAT||!str_eq(PLAT->name,"gta4l")||running_live)return 0;
 if(BS->get_memory_map(&size,buf,&key,&step,&ver)||size>sizeof(buf)||
    step<sizeof(efi_memory_descriptor)||step>size||step%8||size%step)return 0;
 for(uint64_t i=0;i<size;i+=step){
  efi_memory_descriptor *d=(efi_memory_descriptor*)((uint8_t*)buf+i);
  if(d->type!=11||d->phys_start>0x45f0000||(d->phys_start&4095)||
     d->pages<(0x45f7000-d->phys_start)/4096)continue;
  for(uint64_t a=0x45f0000;a<0x45f7000;a+=4096)if(!rpm_identity(a))return 0;
  return read_display_mark((const volatile uint32_t *)(uintptr_t)0x045f0000,m);
 }
 return 0;
}
