#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "render.h"
#include "cg.h"
extern void ref(uint64_t *,uint32_t *,unsigned);
int main(void) {
 const uint32_t ops[]={0x1ee02880,0x1ee228a0,0x1ee32821};
 const uint16_t rhs[]={0,0x8000,0x3c00,0xbc00,0x7c00,0xfc00,0x7c01,0x7e00,1,0x3ff,0x400,0x7bff};
 assert(cg_add_pc(0x18d672df0ULL,0x9a64000,ops[0]));
 assert(!cg_add_pc(0x183b17dbcULL,0,ops[0])&&!cg_add_pc(0x184082fb4ULL,0,ops[1]));
 assert(!cg_add_pc(0,8,ops[1])&&!cg_add_pc(0x183c0edf1ULL,0,ops[0]));
 for(unsigned j=0;j<32;j++)if((0xffe0fc00u>>j)&1)assert(!cg_add_pc(0x183c0edf0ULL,0,ops[0]^(1u<<j)));
 uint64_t out[32][2],expected[32][2];
 for(unsigned k=0;k<3;k++)for(unsigned i=0;i<65536;i++)for(unsigned j=0;j<13;j++){
   uint32_t op=ops[k],nz=0x90000000,actual=0x8000000,fp=actual;
   memset(out,0x59,sizeof out);
   out[(op>>5)&31][0]=i;
   out[(op>>16)&31][0]=j<12?rhs[j]:(uint16_t)(i*31337+37);
   memcpy(expected,out,sizeof out);
   ref(&expected[0][0],&fp,k);
   assert(rb_step(op,0,&actual,&nz,out));
   if(memcmp(expected,out,sizeof out)||fp!=actual||nz!=0x90000000){
    printf("mismatch op=%x i=%x j=%x got=%lx ref=%lx flags=%x/%x\n",op,i,j,out[op&31][0],expected[op&31][0],actual,fp);
    return 1;
   }
 }
 uint32_t f=0,n=0;
 assert(!rb_step(ops[0],1u<<19,&f,&n,out));
 puts("PASS 2555904 comparisons to AArch64 FADD H with full vector file, FPSR, NZCV");
}