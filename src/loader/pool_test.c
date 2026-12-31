#define main test_maps
#include "mapping_test.c"
#undef main
static uint64_t grant_zap,win_base,win_size,low_dma;
enum {EfiLoaderData=2,EfiConventionalMemory=7,AllocateAddress=2};
static int owned,fail,flushes,nalloc,reads;
static int getmap(uint64_t *sz,void *buf,uint64_t *key,uint64_t *step,uint32_t *ver){
 assert(*sz>=sizeof desc);memset(desc,0,sizeof desc);
 for(unsigned i=0;i<105;i++)entry(i,0x40000000+i*4096,1,7,8);
 entry(2,0x55615000,2,5,1ULL<<63); /* actual R27 conflict */
 entry(3,0x80000000,0x18f00,7,8);
 entry(4,0x98f00000,256,owned?2:7,8);
 entry(5,0x99000000,0x8000,2,8);
 if(fail==1|| (fail==2&&owned))entry(4,0x98f00000,256,5,8);
 if(fail==3&&owned)entry(8,0x98ff0000,1,5,8);
 memcpy(buf,desc,sizeof desc);*sz=sizeof desc;*step=48;*ver=1;*key=10;return fail==4;
}
static int alloc(int mode,int type,uint64_t n,uint64_t *addr){
 assert(!owned&&mode==2&&type==2&&n==256&&*addr==0x98f00000);
 nalloc++;if(fail==5)return 1;
 if(fail==6)*addr=0x55615000;
 owned=1;return 0;
}
static struct {__typeof__(&getmap) get_memory_map;__typeof__(&alloc) allocate_pages;} bs={getmap,alloc};
#define BS (&bs)
static uint64_t gta_translate(uint64_t a){
 assert(owned);reads++;
 if(reads==256){
  if(fail==7)return 1;
  if(fail==8)return a;
  if(fail==9)return (0xffULL<<56)|(a+4096);
 }
 return (0xffULL<<56)|a;
}
static void flush_dcache(uint64_t a,uint64_t e){assert(owned&&reads==256&&a==0x98f00000&&e==low_dma);flushes++;}
#include "private_pool.h"
int main(void){
 for(fail=0;fail<14;fail++){
  win_base=0xa2000000;win_size=0x5e000000;low_dma=0x99000000;grant_zap=0;
  nalloc=flushes=owned=reads=0;
  if(fail==10)low_dma=0;
  if(fail==11)win_base=0x80000000;
  if(fail==12)low_dma=0x80000000;
  if(fail==13)win_size=0;
  assert(reserve_zap()==(fail==0));
  assert(flushes==!fail&&grant_zap==(fail?0:0x98f00000));
  if(!fail)assert(!reserve_zap()&&nalloc==1);
 }
 puts("PASS 14 actual allocator paths, legacy runtime veto, cache handoff, 256 translations, single claim");
 return 0;
}
