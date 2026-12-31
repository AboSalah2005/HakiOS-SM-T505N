#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef uintptr_t vm_offset_t;
static uint32_t mem[4096];
static unsigned light;
static int PE_parse_boot_argn(const char *k, uint64_t *p,unsigned sz){assert(!strcmp(k,"battery_shared_pa") && sz==8);*p=0xa1017000;return 1;}
static vm_offset_t ml_io_map(uint64_t a,unsigned n){assert(a==0xa1014000 && n==16384);return (uintptr_t)mem;}
#define hakios_tl printf
#include "budget.h"
void gta_budget_light(uint32_t l){light=l;}
int main(void){
 uint32_t *a=mem+3072;
 gta_budget_map();assert(!gta_word);
 a[0]=0x42574452;a[1]=0x21545441;a[2]=1;a[3]=56;
 gta_budget_map();assert(gta_word==a+13);
 a[13]=0x47544103;gta_budget_read();assert(!light);
 a[13]=0x47544101;gta_budget_read();assert(light==165);
 a[13]=0x47544102;gta_budget_read();assert(light==115);
 a[13]=0x47544100;gta_budget_read();assert(light==1000);
 puts("PASS loader cache layout and XNU cap transitions");
}
