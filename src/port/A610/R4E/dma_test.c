#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
typedef uintptr_t vm_offset_t;
typedef size_t vm_size_t;
#define kernel_map 0
#define KMA_KOBJECT 1
#define KMA_ZERO 2
#define KMA_DATA 4
#define VM_KERN_MEMORY_IOKIT 0
#define KERN_SUCCESS 0
#define round_page(x) (((x)+16383)&~16383u)
static int bad,allocs,frees,flushes;
static uintptr_t base;
static int kmem_alloc(int map,uintptr_t *start,size_t size,int flags,int tag){
    assert(size==98304 && flags==7);
    if(bad==3) return 1;
    *start=base=(uintptr_t)aligned_alloc(16384,size);
    assert(base);
    memset((void *)base,0,size); ++allocs;
    return 0;
}
static __attribute__((noinline)) void kmem_free(int map,uintptr_t start,size_t n) {
    assert(start==base && n==98304);free((void *)start);base=0;++frees;
}
static uint64_t kvtophys(uintptr_t address) {
    uint64_t i=(address-base)/4096;
    if(bad==4 && i==20) return 0;
    return 0xa8000000+i*8192;
}
static void hakios_cache_flush(uintptr_t a,uintptr_t b) {
    assert(a==base && b-a==98304); ++flushes;
}
static void hakios_barrier(void) {}
static unsigned char data[3][33000];
const uint8_t *hakios_image_file(const char *dir,const char *name,uint64_t *len,int *disk) {
    assert(!strcmp(dir,"fw")); *disk=bad==1?0:1;
    unsigned idx=!strcmp(name,"a630_sqe.fw")?0:!strcmp(name,"a610_zap.mdt")?1:2;
    char path[256];snprintf(path,sizeof path,"%s/%s",dir,name);
    FILE *f=fopen(path,"rb"); assert(f);
    *len=fread(data[idx],1,sizeof data[idx],f);fclose(f);
    if(bad==2 && idx==2) --*len;
    if(bad==5 && idx==0) return NULL;
    return data[idx];
}
#include "host.inc"
int main(void){
    struct a610_dma dma={0};
    assert(!gta4l_a610_prepare_dma(&dma,0x06060010));
    for(bad=1;bad<=5;++bad){
        assert(!gta4l_a610_prepare_dma(&dma,0x06010000));
        assert(!dma.base && !base && allocs==frees && !flushes);
    }
    bad=0;
    assert(gta4l_a610_prepare_dma(&dma,0x06010000));
    assert(*(uint32_t *)(base+16384)==0x70c80008 && *(uint32_t *)(base+16388)==47);
    assert(dma.root==0xa8000000 && flushes==1 && base);
    assert(!memcmp((void *)(base+49152),data[0]+4,32260));
    assert(!gta4l_a610_prepare_dma(&dma,0x06010000));
    gta4l_a610_free_detached(&dma);gta4l_a610_free_detached(&dma);
    assert(!dma.base && allocs==frees && allocs==2);
    puts("PASS simulated XNU: wrong chip, wrong disk, truncated segment, allocation error, missing PA, missing SQE, copy and release");
}

