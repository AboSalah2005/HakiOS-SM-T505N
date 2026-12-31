/* 24B119 libBNNS only, loaded in audiomxd by the RAM image. */
#include "quartzcore_fp16.h"
#include <assert.h>
#ifdef HOST_TEST
int main(void) {
    unsigned flags=0;
    unsigned half=quartzcore_fp16_immediate(0x1ee11001);
    assert(half==0x4200);
    for(unsigned i=0;i<=65535;i++){
        flags=0;
        unsigned mag=i&32767;
        unsigned want=mag>0x7c00 ? 3 : i==half ? 6 : (i>=32768 || i<half) ? 8 : 2;
        assert(quartzcore_fp16_compare(i,half,&flags)==(want<<28));
        assert(flags==(mag>0x7c00 && mag<0x7e00));
    }
}
#else
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ucontext.h>
extern const void *_dyld_get_shared_cache_range(size_t *);
static uintptr_t start;
static struct sigaction original;
static void handle(int sig,siginfo_t *info,void *ctx) {
    ucontext_t *uc=ctx;
    mcontext_t m=uc ? uc->uc_mcontext : NULL;
    if(!m || !info || info->si_code<=0) goto pass;
    uintptr_t pc=__darwin_arm_thread_state64_get_pc(m->__ss);
    if(pc==start && *(const uint32_t*)pc==0x1ee11001 && !(m->__ns.__fpcr & 4u)) {
        m->__ns.__v[1]=quartzcore_fp16_immediate(0x1ee11001);
    } else if(pc==start+4 && *(const uint32_t*)pc==0x1ee12000 &&
              !(m->__ns.__fpcr & ((1u<<26)|(1u<<19)|(1u<<8)|3u))) {
        uint32_t flags=quartzcore_fp16_compare((uint16_t)m->__ns.__v[0],
            (uint16_t)m->__ns.__v[1],&m->__ns.__fpsr);
        m->__ss.__cpsr=(m->__ss.__cpsr&0x0fffffff)|flags;
    } else goto pass;
    __darwin_arm_thread_state64_set_pc_fptr(m->__ss,(void(*)(void))(pc+4));
    return;
pass:
    sigaction(sig,&original,NULL);
    raise(sig);
}
__attribute__((constructor)) static void install(void) {
    if(strcmp(getprogname(),"audiomxd"))return;
    size_t len=0;
    uintptr_t cache=(uintptr_t)_dyld_get_shared_cache_range(&len);
    const uintptr_t offset=0x248cdbc98ULL-0x180000000ULL;
    if(!cache || len<offset+8)return;
    start=cache+offset;
    if(sigaction(SIGILL,NULL,&original) || original.sa_handler!=SIG_DFL)return;
    struct sigaction action={0};
    action.sa_flags=SA_SIGINFO;
    action.sa_sigaction=handle;
    sigaction(SIGILL,&action,NULL);
}
#endif
