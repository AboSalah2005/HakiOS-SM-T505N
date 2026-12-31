/* Both spans enter at their first half-precision compare. Dispatch only
 * identical row bodies. No modification of the shared cache or its mappings. */
typedef uint32_t gradient_fn(uint64_t *,pixel_vec *,unsigned,void *,uint64_t);
extern gradient_fn fast_a,fast_b;
static __attribute__((noinline)) unsigned gradient_row(mcontext_t m,uintptr_t pc,int second){
    static const uint32_t first[]={
#include "a.inc"
    },next[]={
#include "b.inc"
    };
    const uint32_t *body=second?next:first;
    unsigned len=second?sizeof(next):sizeof(first),offset=second?0x34:0x3c;
    const volatile uint32_t *code=(const volatile uint32_t *)(pc-offset);
    uint64_t *g=m->__ss.__x;
    uint64_t n=(uint32_t)g[1],d=g[2];
    uintptr_t sp=(uintptr_t)__darwin_arm_thread_state64_get_sp(m->__ss);
    uint32_t control=m->__ns.__fpcr;
    if(!n || n>16384 || !sp || (sp&15) || !d || (d&1) ||
       sp>UINTPTR_MAX-112 || d>UINTPTR_MAX-4*n ||
       (d<sp+112 && d+4*n>sp) || (control&~0x03000000u))return 0;
    for(unsigned j=0;j<len/4;j++)if(code[j]!=body[j])return 0;
    uint64_t state[14]={0};
    state[1]=n;state[2]=d;
    for(unsigned j=8;j<=12;j++)state[j]=g[j];
    uint32_t flags=(second?fast_b:fast_a)(state,m->__ns.__v,0,(void *)sp,control);
    g[1]=state[1];g[2]=state[2];
    for(unsigned j=10;j<=12;j++)g[j]=state[j];
    m->__ss.__cpsr=(m->__ss.__cpsr&0x0fffffffu)|(state[13]&0xf0000000u);
    m->__ns.__fpsr|=flags;
    return len-offset;
}
