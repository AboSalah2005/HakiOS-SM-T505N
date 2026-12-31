static __attribute__((noinline,target("pauth"))) long round_us(unsigned variant) {
    struct timeval a={0},b={0};
    unsigned count=32768;
    if(gettimeofday(&a,NULL)) return -1;
    switch(variant){
#define LOOP_OP(op) __asm__ volatile("1: " op "\n subs %w0,%w0,#1\n b.ne 1b" : "+r"(count) :: "v0","cc","memory")
    case 0: LOOP_OP("fmov s0,#1.0");break;
    case 1: LOOP_OP(".long 0x1eee1000");break;
#define LOOP_CALL(prologue,epilogue) __asm__ volatile("1: bl 2f\n subs %w0,%w0,#1\n b.ne 1b\n b 3f\n2: " prologue "\n" epilogue "\n3:" : "+r"(count) :: "x30","cc","memory")
    case 2: LOOP_CALL("nop","ret");break;
    case 3: LOOP_CALL("pacibsp","retab");break;
    }
    if(gettimeofday(&b,NULL)) return -1;
    return (b.tv_sec-a.tv_sec)*1000000L+b.tv_usec-a.tv_usec;
}
static void round_test(void) {
    long v[4];
    for(unsigned r=0;r<12;r++){
        for(unsigned i=0;i<4;i++){unsigned k=(i+r)%4;v[k]=round_us(k);}
        printf("round8 %d %ld %ld %ld %ld\n",(int)r,v[0],v[1],v[2],v[3]);
    }
}

