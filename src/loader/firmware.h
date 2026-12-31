#include "mark.h"
#include "mapping.h"
/* On this tablet the active loader runs at EL1. Do not change mappings.
 * Keep save / translate / inspect / restore in one asm block. */
static uint64_t gta_translate(uint64_t addr){
 uint64_t par,saved;
 __asm__ volatile("mrs %0,par_el1; at s1e1r,%2; isb; mrs %1,par_el1;"
                  "msr par_el1,%0; isb"
                  :"=&r"(saved),"=&r"(par):"r"(addr):"memory");
 return par;
}
static int fw_mark(struct rpm_mark *m){
 static uint64_t buf[8192];
 uint64_t size=sizeof(buf),key,step=0;
 uint32_t ver=0;
 if(!m||!PLAT||!str_eq(PLAT->name,"gta4l")||running_live||
    SCREEN.base!=0x5c000000ULL||SCREEN.width!=1200||SCREEN.height!=2000||
    READ_SYSREG(CurrentEL)!=4 || READ_SYSREG(MIDR_EL1)!=0x51af8014ULL ||
    !(READ_SYSREG(SCTLR_EL1)&1)){
  LEASE_FAIL("rpm-platform",READ_SYSREG(MIDR_EL1),READ_SYSREG(CurrentEL));return 0;
 }
 efi_status rc=BS->get_memory_map(&size,buf,&key,&step,&ver);
 if(rc){LEASE_FAIL("rpm-map",rc,size);return 0;}
 if(!gta_apertures(buf,size,step,ver,gta_translate))return 0;
 const volatile uint32_t *rpm=(const volatile uint32_t *)(uintptr_t)RPM_SRAM_BASE;
 if(!read_display_mark(rpm,m)){
  LEASE_FAIL("rpm-content",rpm[0x200/4],rpm[0x900/4]);return 0;
 }
 return 1;
}
