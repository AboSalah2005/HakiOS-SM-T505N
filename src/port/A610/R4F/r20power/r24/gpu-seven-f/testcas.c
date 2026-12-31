#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#define EMU_LSE_CAS 9
#define EMU_LSE_CASP 10
typedef struct { uint64_t regs[31],sp,pc; } arm_saved_state_t;
typedef struct { arm_saved_state_t ss; } arm_context_t;
#define get_saved_state_sp(s) ((s)->sp)
#define set_saved_state_sp(s,v) ((s)->sp=(v))
#define get_saved_state_reg(s,n) ((s)->regs[n])
#define set_saved_state_reg(s,n,v) ((s)->regs[n]=(v))
#define get_saved_state_pc(s) ((s)->pc)
#define set_saved_state_pc(s,v) ((s)->pc=(v))
static uint64_t seen[4],cell;
static unsigned fault;
static int gta_exchange(uint64_t addr,uint64_t a,uint64_t b,uint64_t *old,unsigned op,uint64_t hi,uint64_t nh,unsigned bytes){
 assert(op==9&&!hi&&!nh&&(bytes==1||bytes==2||bytes==4||bytes==8));
 seen[0]=addr;seen[1]=a;seen[2]=b;seen[3]=bytes;
 if(fault)return 1;
 old[0]=cell;if(cell==a)cell=b;return 0;
}
static uint64_t
size_mask(unsigned size)
{
	return size == 8 ? UINT64_MAX : (1ULL << (size * 8)) - 1;
}

static uint64_t
xreg(arm_saved_state_t *ss, unsigned n, bool sp)
{
	if (n == 31) {
		return sp ? get_saved_state_sp(ss) : 0;
	}
	return get_saved_state_reg(ss, n);
}

static void
set_xreg(arm_saved_state_t *ss, unsigned n, uint64_t value, bool sp)
{
	if (n == 31) {
		if (sp) {
			set_saved_state_sp(ss, value);
		}
		return;
	}
	set_saved_state_reg(ss, n, value);
}

static bool
emulate_lse_cas(arm_context_t *context, uint32_t instr, unsigned *kind, bool pair)
{
	arm_saved_state_t *ss = &context->ss;
	unsigned size_code = instr >> 30;
	unsigned size = pair ? (size_code <= 1 ? (4U << size_code) : 0) : (1U << size_code);
	unsigned rs = (instr >> 16) & 31;
	unsigned rn = (instr >> 5) & 31, rt = instr & 31;
	uint64_t address = xreg(ss, rn, true), mask = size ? size_mask(size) : 0;
	uint64_t expected[2] = { xreg(ss, rs, false) & mask, 0 };
	uint64_t desired[2] = { xreg(ss, rt, false) & mask, 0 };
	uint64_t old[2] = { 0, 0 };
	unsigned bytes=size*(pair?2:1);
    if (!size || (address & (bytes-1)) || (pair && ((rs|rt)&1))) return false;
    if (pair) {
        expected[1]=xreg(ss,rs+1,false)&mask;
        desired[1]=xreg(ss,rt+1,false)&mask;
        if(size==4){expected[0]|=expected[1]<<32;desired[0]|=desired[1]<<32;}
    }
    *kind=pair?EMU_LSE_CASP:EMU_LSE_CAS;
    if(gta_exchange(address,expected[0],desired[0],old,9,expected[1],desired[1],bytes)) return false;
    if(pair && size==4)old[1]=old[0]>>32;
	set_xreg(ss, rs, old[0] & mask, false);
	if (pair) {
		set_xreg(ss, (rs + 1) & 31, old[1] & mask, false);
	}
	set_saved_state_pc(ss, get_saved_state_pc(ss) + 4);
	return true;
}


#include "cas64.h"
int main(void){
 unsigned n=0;
 for(unsigned w=0;w<=3;w++)for(unsigned combo=0;combo<32768;combo++)for(unsigned mode=0;mode<4;mode++)for(unsigned order=0;order<4;order++){
  unsigned s=combo&31,t=(combo>>5)&31,r=combo>>10;
  uint32_t ins=0x08a07c00u|(w<<30)|(s<<16)|(r<<5)|t|((order&1)<<15)|((order>>1)<<22);
  assert((ins&0x3fa07c00u)==0x08a07c00u);
  arm_context_t x={0};
  for(int i=0;i<31;i++)x.ss.regs[i]=0x88ffe0000000ull+8*i;
  x.ss.sp=0x1000;x.ss.pc=0x7fffffff8;
  if(mode==2)set_xreg(&x.ss,r,5,true);
  arm_context_t y=x;
  fault=mode==3;
  uint64_t orig=(mode==1?~0ULL:xreg(&x.ss,s,false)) & size_mask(1U<<w);
  unsigned a=99,b=99;
  cell=orig;memset(seen,0,sizeof seen);
  bool p=emulate_lse_cas(&x,ins,&a,false);
  uint64_t result=cell,save[4];memcpy(save,seen,sizeof save);
  cell=orig;memset(seen,0,sizeof seen);
  bool q=ui_cas(&y.ss,ins,&b,y.ss.pc);
  assert(p==q&&a==b&&result==cell&&!memcmp(save,seen,sizeof seen)&&!memcmp(&x,&y,sizeof x));
  n++;
 }
 printf("PASS %u CAS8/16/32/64 state comparisons\n",n);
}