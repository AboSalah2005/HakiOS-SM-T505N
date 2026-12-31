#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
static unsigned regs[6],writes,ticks,mode;
static unsigned gate_read(unsigned n){assert(n==0||n==2||n==5);return regs[n];}
static void gate_set(unsigned v){
    assert((regs[5]^v)==1);writes++;regs[5]=v;
    if(v&1){if(mode==0||mode==3) regs[5]=1; if(mode==2) regs[5]=0xa0000001;}
    else if(mode!=3) regs[5]=0x80000000;
}
static void gate_wait(void){ticks++;}
#include "gate.h"
static unsigned calls; static void use(void *arg){assert(arg==regs && (regs[5]&1));calls++;}
int main(void){
    static uint32_t gcc[0x40000/4]; volatile uint32_t *p=gate_base(&gcc[0x36000/4]);assert(p==gcc+0x36004/4 && p+2==gcc+0x3600c/4 && p+5==gcc+0x36018/4); for(mode=0;mode<8;mode++){
        struct gate_sample s={0};writes=ticks=0;
        regs[0]=mode==4?0x80000001:9;regs[2]=mode==5?0:0x80004221;
        regs[5]=mode==6?1:mode==7?0:0x80000000;
        unsigned ret=gate_exercise(&s,use,regs);assert(calls==(mode==0||mode==2||mode==3));calls=0;
        assert(ret==(mode>=4?1:mode==1?2:mode==3?3:0));
        assert(writes==(mode>=4?0:2));assert(ticks==((mode==1||mode==3)?200:0));
        assert(regs[2]==s.mem && regs[0]==s.cfg && !((regs[5]^s.snoc)&1));
    }
    puts("PASS 8 GCC clock ownership / ACK / timeout cases");
}

