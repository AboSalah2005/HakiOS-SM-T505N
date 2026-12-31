#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
 uint32_t type,pad;
 uint64_t phys_start,virt_start,pages,attribute;
} efi_memory_descriptor;
static const char *reason;
#define LEASE_FAIL(why,a,b) do{reason=(why);}while(0)
#include "mapping.h"
static uint64_t desc[630],alter;
static int bad,seen;
static void entry(unsigned index,uint64_t start,uint64_t count,unsigned type,uint64_t attr){
 efi_memory_descriptor d={type,0,start,0,count,attr};
 memcpy(desc+6*index,&d,sizeof d);
}
static uint64_t simulate(uint64_t a){
 assert(seen<9);
 assert(a==(seen<7?RPM_SRAM_BASE+4096*seen:GPU_CC_BASE+4096*(seen-7)));
 uint64_t par=a|((seen%2)?4ULL<<56:0);
 if(seen==bad)par^=alter;
 seen++;
 return par;
}
static int valid(void){
 reason=NULL; seen=0;
 return gta_apertures(desc,0x13b0,0x30,1,simulate);
}
int main(void){
 /* 0x13b0 / 0x30 = 105 entries, matching the captured rejection.
  * Synthetic map, not a dump of physical allocations. */
 for(int i=0;i<105;i++)entry(i,0x40000000+i*4096,1,7,0);
 bad=-1;
 assert(valid()&&seen==9&&!reason);

 entry(4,0x55615000,2,5,1ULL<<63);
 assert(valid());
 #define PROOF(a,t) zap_span(desc,sizeof desc,48,1,a,t)
 const uint64_t pa=0x98f00000;
 assert(!PROOF(0x55615000,5)&&!PROOF(0x55615000,7)&&!PROOF(pa,7));
 entry(5,0x80000000,0x19000,7,8);
 assert(PROOF(pa,7)&&!PROOF(pa,2)&&!PROOF(pa+4096,7)&&!PROOF(pa+0x100000,7));
 for(unsigned t=0;t<16;t++){
  entry(6,pa+4096,1,t,8);assert(!PROOF(pa,7));
  entry(6,0x58000000,1,7,8);
  entry(5,pa,256,t,8);assert(PROOF(pa,2)==(t==2));
  entry(5,pa,256,7,8);
 }
 entry(5,pa,255,2,8);assert(!PROOF(pa,2));
 entry(5,pa,256,2,8);assert(PROOF(pa,2)&&!PROOF(pa,7));
 const uint64_t deny[]={0x1000,0x2000,0x20000,1ULL<<63};
 for(unsigned j=0;j<4;j++){entry(5,pa,256,2,8|deny[j]);assert(!PROOF(pa,2));}
 entry(5,pa,256,2,0);assert(!PROOF(pa,2));
 entry(5,0x40005000,1,7,0);
 puts("PASS private relocation, type 5 legacy address excluded, missing/split/conflicting ownership rejected");
 for(int i=0;i<9;i++){
  uint64_t a=i<7?RPM_SRAM_BASE+4096*i:GPU_CC_BASE+4096*(i-7);
  entry(1,a,1,7,0);assert(!valid()&&!seen&&!strcmp(reason,"rpm-map-conflict"));
  entry(1,a,1,11,0x2000);assert(!valid()&&!seen);
  entry(1,a,1,11,0);assert(valid()&&seen==9);
  bad=i;
  alter=1;assert(!valid()&&seen==i+1&&!strcmp(reason,"rpm-translation"));
  alter=4096;assert(!valid()&&seen==i+1);
  for(uint64_t attr=0;attr<256;attr++){
   alter=(attr^((i%2)?4ULL:0))<<56;
   assert(valid()==(attr==0||attr==4));
   if(attr!=0&&attr!=4)assert(!strcmp(reason,"rpm-attributes"));
  }
  bad=-1;
 }
 entry(1,RPM_SRAM_BASE,3,11,0);entry(2,RPM_SRAM_BASE+3*4096,4,11,0);
 assert(valid());
 entry(3,RPM_SRAM_BASE-4096,2,0,0);assert(!valid()&&!seen);
 entry(3,RPM_SRAM_BASE-4096,1,7,0);assert(valid());
 entry(3,RPM_SRAM_BASE+RPM_SRAM_SIZE,1,7,0);assert(valid());
 entry(3,0xfffffffffffff000ULL,1,7,0);assert(!valid()&&!seen);
 entry(3,0x50000001,1,7,0);assert(!valid()&&!seen);
 entry(3,0x50000000,0,7,0);assert(!valid()&&!seen);
 assert(!gta_map_clear(desc,sizeof desc,48,2));
 assert(!gta_map_clear(desc,sizeof desc,0,1));
 assert(!gta_map_clear(desc,sizeof desc,24,1));
 assert(!gta_map_clear(desc,sizeof desc-1,48,1));
 assert(!gta_map_clear(desc,0,48,1));
 assert(!gta_map_clear(desc,65537,48,1));
 puts("PASS omitted and split MMIO, allocation collisions, malformed map, nine translations and 2304 attribute cases");
}
