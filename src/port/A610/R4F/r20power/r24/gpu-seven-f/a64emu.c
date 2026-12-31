/*
 * The instructions of arm64e user code that the target Cortex-A73/A53 (ARMv8-A) does not have, done
 * here when one of them traps (undefined instruction from EL0).
 *
 * Darwin 26 user space is arm64e only. arch/arm64/tools/pacstrip rewrites the code sections of the dyld
 * shared cache and of the programs we ship so that pointer authentication is the identity: a
 * signature is never made and never checked (RETAB -> RET, BLRAA -> BLR, PACIA/AUTIA -> NOP,
 * PACGA -> EOR, ...). What it could not rewrite, or does not know about (code outside the sections
 * it walks, code generated at run time), arrives here, and gets the same meaning:
 *
 *   RETAA/RETAB                        return through x30
 *   BRAA/BRAB/BRAAZ/BRABZ              branch to Xn
 *   BLRAA/BLRAB/BLRAAZ/BLRABZ          call Xn
 *   PAC* / AUT* (register forms), XPACI/XPACD    nothing (the pointer stays as it is)
 *   PACGA Xd, Xn, Xm                   Xd = Xn ^ Xm (register 31 the zero register, as pacstrip's EOR)
 *   LDRAA/LDRAB                        LDR of 64 bits, with the pre-index writeback
 *   LDAPUR, LDAPURS, STLUR (RCPC2)     the access, with a barrier for the acquire or release order
 *   FJCVTZS (JSCVT)                    JavaScript's double -> int32, Z when exact
 *   SB                                 nothing (the exception return is a context synchronization)
 *
 * Anything else stays an undefined instruction (EXC_BAD_INSTRUCTION), as before. The first few
 * emulations of each kind are logged with the process and the address.
 */
#include <mach/mach_types.h>
#include <mach/arm/thread_status.h>
#include <kern/locks.h>
#include <kern/task.h>
#include <kern/misc_protos.h>
#include <arm64/proc_reg.h>
#include <machine/atomic.h>

#include "row.h"
#include "half.h"
#include "render.h"
#include "select.h"
#include "pref.h"
#include "fcsel.h"
#include "fneg.h"
struct proc;
extern char *proc_name_address(struct proc *p);
bool hakios_a64emu(arm_context_t *context);

enum {
	EMU_RET, EMU_BR, EMU_BLR, EMU_PAC, EMU_PACGA, EMU_LDRA, EMU_RCPC, EMU_RCPC2, EMU_LSE_RMW, EMU_LSE_CAS, EMU_LSE_CASP,
	EMU_FJCVTZS, EMU_SB, EMU_FMOV_H, EMU_FCMP_HZ, EMU_ICON_RB, EMU_FNEG_VECTOR, EMU_PREF_COMPARE, EMU_SB_CG, EMU_KINDS
};
static const char *const emu_names[EMU_KINDS] = {
	"RETAA/RETAB", "BRAA*", "BLRAA*", "PAC/AUT", "PACGA", "LDRAA/LDRAB", "LDAPR", "LDAPUR/STLUR", "LSE-RMW",
	"LSE-CAS", "LSE-CASP", "FJCVTZS", "SB", "FMOV-H-bits", "FCMP-H-zero", "IconServices-RenderBox", "FNEG-H-vector", "FP16-UIShared", "SB-CG-half"
};

struct __attribute__((aligned(128))) gta_bucket {uint64_t hits[EMU_KINDS];};
static struct gta_bucket gta_counts[32];
static inline uint64_t gta_total(unsigned kind) {
    uint64_t n=0;
    for(unsigned i=0;i<32;i++) n+=os_atomic_load(&gta_counts[i].hits[kind], relaxed);
    return n;
}

extern int gta_exchange(user_addr_t addr, uint64_t a,uint64_t b,uint64_t *old,unsigned op,uint64_t hi,uint64_t newhi,unsigned bytes);
extern void hakios_tl(const char *, ...) __printflike(1,2);
#include <kern/thread.h>
#include <machine/cpu_capabilities.h>
#include <machine/machine_routines.h>
#include "attribution.h"
#include "timing.h"
void gta_lse_sample(void);
void gta_lse_sample(void) {
    r6_drain();
    dump_time();
    for(unsigned k=0;k<EMU_KINDS;k+=4){
        unsigned long long v[4]={0};
        for(unsigned j=0;j<4 && k+j<EMU_KINDS;j++)v[j]=gta_total(k+j);
        hakios_tl("gta-emu: first=%u totals=%llu,%llu,%llu,%llu\n",k,v[0],v[1],v[2],v[3]);
    }
    hakios_tl("lse totals rmw=%llu cas=%llu pair=%llu rcpc=%llu icon=%llu neg=%llu sbcg=%llu\n",
        (unsigned long long)gta_total(EMU_LSE_RMW),
        (unsigned long long)gta_total(EMU_LSE_CAS),
        (unsigned long long)gta_total(EMU_LSE_CASP),
        (unsigned long long)gta_total(EMU_RCPC),
        (unsigned long long)gta_total(EMU_ICON_RB),
        (unsigned long long)gta_total(EMU_FNEG_VECTOR),(unsigned long long)gta_total(EMU_SB_CG));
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

/*
 * The emulated loads and stores. An access of 4 or 8 bytes at an address that is a multiple of its size is one
 * access, as the instruction's own would be: copyin() and copyout() go a byte at a time under 16 bytes, and another
 * thread would see, or make, a value half old and half new -- a pointer or a counter of a lock-free structure torn.
 * (A load of 2 bytes reads the word they are in; a store of 2 bytes, or anything not so aligned, is a plain copy.)
 */
static int
user_load(user_addr_t address, uint64_t *value, unsigned size)
{
	uint32_t word;
	int error;

	if (size == 8 && (address & 7) == 0) {
		return copyin_atomic64(address, value);
	}
	if ((size == 4 && (address & 3) == 0) || (size == 2 && (address & 1) == 0)) {
		error = copyin_atomic32(address & ~(user_addr_t)3, &word);
		if (error == 0) {
			*value = size == 4 ? word : (word >> ((address & 2) * 8)) & 0xffff;
		}
		return error;
	}
	return copyin(address, value, size);
}

static int
user_store(user_addr_t address, uint64_t value, unsigned size)
{
	if (size == 8 && (address & 7) == 0) {
		return copyout_atomic64(value, address);
	}
	if (size == 4 && (address & 3) == 0) {
		return copyout_atomic32((uint32_t)value, address);
	}
	return copyout(&value, address, size);
}

/* JavaScript's ToInt32 of a double, as FJCVTZS: the result modulo 2^32, and whether it was exact */
static uint32_t
js_int32(uint64_t bits, bool *exact)
{
	bool negative = (bits >> 63) != 0;
	int exponent = (int)((bits >> 52) & 0x7ff);
	uint64_t fraction = bits & ((1ULL << 52) - 1);
	uint64_t mantissa = fraction | (1ULL << 52), integer;
	uint32_t result;
	bool inexact, overflow;

	if (exponent == 0x7ff) {                        /* infinity, NaN */
		*exact = false;
		return 0;
	}
	if (exponent == 0) {                            /* zero, subnormal */
		*exact = fraction == 0 && !negative;    /* (-0 is not exact) */
		return 0;
	}
	int shift = exponent - 1075;
	if (shift >= 0) {                               /* |value| >= 2^52: an integer, out of range */
		result = shift < 32 ? (uint32_t)(mantissa << shift) : 0;
		*exact = false;
		return negative ? (uint32_t)-result : result;
	}
	if (-shift >= 64) {
		integer = 0;
		inexact = true;
	} else {
		integer = mantissa >> -shift;
		inexact = (mantissa & ((1ULL << -shift) - 1)) != 0;
	}
	overflow = integer > (negative ? 0x80000000ULL : 0x7fffffffULL);
	result = (uint32_t)integer;
	*exact = !inexact && !overflow && !(negative && integer == 0);
	return negative ? (uint32_t)-result : result;
}

#include "move.h"
#include "shared.h"
#include "cg.h"
/* Use guarded acquire/release exclusive operations for all LSE updates. */
static bool
emulate_lse_rmw(arm_context_t *context, uint32_t instr, unsigned *kind)
{
	arm_saved_state_t *ss = &context->ss;
	unsigned size = 1U << (instr >> 30), op = (instr >> 12) & 0xf;
	unsigned rs = (instr >> 16) & 31, rn = (instr >> 5) & 31, rt = instr & 31;
	uint64_t address = xreg(ss, rn, true), mask = size_mask(size), old_value = 0;
	uint64_t operand = xreg(ss, rs, false) & mask;
    if (op>8 || (address & (size-1))) return false;
    *kind=EMU_LSE_RMW;
    if(gta_exchange(address,operand,0,&old_value,op,0,0,size)) return false;
    set_xreg(ss,rt,old_value,false);
    set_saved_state_pc(ss,get_saved_state_pc(ss)+4);
    return true;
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
static bool
emulate(arm_context_t *context, uint32_t instr, unsigned *kind)
{
	arm_saved_state_t *ss = &context->ss;
	uint64_t pc = get_saved_state_pc(ss);
	unsigned rd = instr & 31, rn = (instr >> 5) & 31, rm = (instr >> 16) & 31;

	if ((instr & 0x3fa07c00U) == 0x08a07c00U) {                     /* CAS */
		return ui_cas(ss,instr,kind,pc);
	}
	if ((instr & 0x3fa07c00U) == 0x08207c00U) {                     /* CASP */
		return emulate_lse_cas(context, instr, kind, true);
	}
	if ((instr & 0xfffffbffU) == 0xd65f0bffU) {                     /* RETAA, RETAB */
		*kind = EMU_RET;
		set_saved_state_pc(ss, get_saved_state_reg(ss, 30));
		return true;
	}
	if ((instr & 0xfffff800U) == 0xd71f0800U || (instr & 0xfffff81fU) == 0xd61f081fU) {     /* BRAA/BRAB, BRAAZ/BRABZ */
		*kind = EMU_BR;
		set_saved_state_pc(ss, xreg(ss, rn, false));
		return true;
	}
	if ((instr & 0xfffff800U) == 0xd73f0800U || (instr & 0xfffff81fU) == 0xd63f081fU) {     /* BLRAA/BLRAB, BLRAAZ/BLRABZ */
		uint64_t target = xreg(ss, rn, false);

		*kind = EMU_BLR;
		set_saved_state_lr(ss, pc + 4);
		set_saved_state_pc(ss, target);
		return true;
	}
	/* (PACIZA..AUTDZB, opcode 8 to 15, only with Rn 31: with another register they are unallocated, as pacstrip has them) */
	if (((instr & 0xffffc000U) == 0xdac10000U && ((instr & (1U << 13)) == 0 || rn == 31)) ||
	    (instr & 0xfffffbe0U) == 0xdac143e0U) {                     /* PAC*, AUT*, XPACI/XPACD */
		*kind = EMU_PAC;
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if ((instr & 0xffe0fc00U) == 0x9ac03000U) {                     /* PACGA */
		*kind = EMU_PACGA;
		set_xreg(ss, rd, xreg(ss, rn, false) ^ xreg(ss, rm, false), false);
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if ((instr & 0xff200400U) == 0xf8200400U) {                     /* LDRAA, LDRAB */
		int64_t offset = (int64_t)((uint64_t)(((instr >> 12) & 0x1ff) | ((instr >> 13) & 0x200)) << 54) >> 51;
		uint64_t address = xreg(ss, rn, true) + (uint64_t)offset, value;

		*kind = EMU_LDRA;
		if (user_load((user_addr_t)address, &value, sizeof(value)) != 0) {
			return false;                   /* (a bad address: the undefined instruction stands) */
		}
		if (instr & (1U << 11)) {
			set_xreg(ss, rn, address, true);
		}
		set_xreg(ss, rd, value, false);
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if ((instr & 0x3ffffc00U) == 0x38bfc000U) {                     /* LDAPR{B,H}, LDAPR W/X */
		unsigned size = 1U << (instr >> 30), rn = (instr >> 5) & 31, rt = instr & 31;
		uint64_t address = xreg(ss, rn, true), value = 0;

		*kind = EMU_RCPC;
		if (user_load((user_addr_t)address, &value, size) != 0) {
			return false;
		}
		__builtin_arm_dmb(0x9);                     /* DMB ISHLD: LDAPR acquire ordering */
		set_xreg(ss, rt, value, false);
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if ((instr & 0x3f200c00U) == 0x19000000U) {                     /* LDAPUR*, STLUR* */
		unsigned size = 1U << (instr >> 30), opc = (instr >> 22) & 3;
		int64_t offset = (int64_t)((uint64_t)((instr >> 12) & 0x1ff) << 55) >> 55;
		uint64_t address = xreg(ss, rn, true) + (uint64_t)offset, value = 0;

		*kind = EMU_RCPC2;
		if (opc == 0) {                                         /* STLUR: release, then the store */
			value = xreg(ss, rd, false);
			__builtin_arm_dmb(0xb);                         /* DMB ISH */
			if (user_store((user_addr_t)address, value, size) != 0) {
				return false;
			}
		} else {
			if ((size == 8 && opc != 1) || (size == 4 && opc == 3)) {
				return false;                           /* (unallocated) */
			}
			if (user_load((user_addr_t)address, &value, size) != 0) {
				return false;
			}
			__builtin_arm_dmb(0x9);                         /* DMB ISHLD: acquire */
			if (opc >= 2 && size < 8) {                     /* LDAPURS*: sign-extended */
				unsigned bits = size * 8;

				value = (uint64_t)((int64_t)(value << (64 - bits)) >> (64 - bits));
				if (opc == 3) {
					value &= 0xffffffffULL;         /* (to a W register) */
				}
			}
			set_xreg(ss, rd, value, false);
		}
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if ((instr & 0x3f200c00U) == 0x38200000U) {                     /* LD{ADD,CLR,EOR,SET,SMAX,SMIN,UMAX,UMIN}, SWP */
		return emulate_lse_rmw(context, instr, kind);
	}
    if ((instr & 0xfffffc1fu) == 0x1ee02008u) {
        if (!is_neon_saved_state64(&context->ns)) return false;
        uint16_t h;
        uint32_t flags;
        arm_neon_saved_state64_t *v = &context->ns.ns_64;
        __builtin_memcpy(&h, &v->v.q[rn], sizeof(h));
        if (!gta_cmp_zero(h, v->fpcr, &v->fpsr, &flags)) return false;
        set_saved_state_cpsr(ss, (get_saved_state_cpsr(ss) & 0x0fffffffu) | flags);
        *kind = EMU_FCMP_HZ;
        set_saved_state_pc(ss, pc + 4);
        return true;
    }
    uint64_t half_q[2];
    if (gta_half_imm(instr, half_q)) {
        if (!is_neon_saved_state64(&context->ns)) return false;
        unsigned char *qptr = (unsigned char *)&context->ns.ns_64.v.q[rd];
        __builtin_memcpy(qptr, &half_q[0], 8);
        __asm__ volatile("" ::: "memory");
        __builtin_memcpy(qptr + 8, &half_q[1], 8);
        *kind = EMU_FMOV_H;
        set_saved_state_pc(ss, pc + 4);
        return true;
    }
	if ((instr & 0xfffffc00U) == 0x1e7e0000U) {                     /* FJCVTZS Wd, Dn */
		uint64_t bits;
		bool exact;
		uint32_t result;

		*kind = EMU_FJCVTZS;
		__builtin_memcpy(&bits, &context->ns.ns_64.v.q[rn], sizeof(bits));
		result = js_int32(bits, &exact);
		set_xreg(ss, rd, result, false);
		set_saved_state_cpsr(ss, (get_saved_state_cpsr(ss) & ~0xf0000000U) | (exact ? 0x40000000U : 0));
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
	if (instr == 0xd50330ffU) {                                     /* SB */
		*kind = EMU_SB;
		set_saved_state_pc(ss, pc + 4);
		return true;
	}
    if ((instr & 0xbffffc00u) == 0x2ef8f800u && is_neon_saved_state64(&context->ns) &&
        gta_fneg_h(instr, &context->ns.ns_64.v.q[0])) {
        *kind = EMU_FNEG_VECTOR;
        set_saved_state_pc(ss, pc + 4);
        return true;
    }
    /* Process-local fast path after the R4 decoders. p_comm has 16 characters. */
    if ((instr & 0x8e000000u) == 0x0e000000u && is_neon_saved_state64(&context->ns)) {
        struct proc *proc = get_bsdtask_info(current_task());
        /* The matched 24B119 backboardd library starts a checked row at
         * these two FCMPs. Let its existing exception handler see the
         * original PC/flags instead of resuming one instruction too late. */
        if ((instr == 0x1efa2320u || instr == 0x1ee720a0u) && proc &&
            __builtin_strncmp(proc_name_address(proc), "backboardd", 11)==0 &&
            row_entry(pc, current_task()->task_shared_region_slide, instr)) {
            static unsigned rows;
            unsigned n=__atomic_add_fetch(&rows,1,__ATOMIC_RELAXED);
            if ((n & (n-1))==0) printf("r17-row: handoff=%u word=%x\n",n,instr);
            return false;
        }
        /* Shared QuartzCore and RenderBox paths also run in WebKit and
         * wallpaper extensions. Retain the backboardd handler above. */
        arm_neon_saved_state64_t *vec=&context->ns.ns_64;
        if (transfer_half(instr,ss,&vec->v.q[0])) {
            *kind=EMU_FMOV_H;
            set_saved_state_pc(ss,pc+4);
            return true;
        }
        /* RenderBox and QuartzCore are shared by wallpaper extensions,
         * applications and their workers. Keep the pre-existing exact
         * backboardd row handoff above. Only dispatch in pinned text ranges. */
        uint64_t cache_slide=current_task()->task_shared_region_slide;
        if (ui_lib_pc(pc,cache_slide) || cg_add_pc(pc,cache_slide,instr)) {
            uint32_t flags=get_saved_state_cpsr(ss);
            if (ui_half(instr,vec->fpcr,&vec->fpsr,&flags,&vec->v.q[0])) {
                if (flags!=get_saved_state_cpsr(ss)) set_saved_state_cpsr(ss,flags);
                set_saved_state_pc(ss,pc+4);
                *kind=EMU_PREF_COMPARE;
                return true;
            }
        }
        bool settings=proc && __builtin_strncmp(proc_name_address(proc),"Preferences",12)==0;
        if ((instr & 0xffe0fc1fu)==0x1ee02000u || half_cond_compare(instr) || settings) {
            uint32_t nz=get_saved_state_cpsr(ss);
            if ((settings && gta_fcsel_h(instr,nz,&vec->v.q[0])) ||
                (settings && prefs_render_math(instr) &&
                 rb_step(instr,vec->fpcr,&vec->fpsr,&nz,&vec->v.q[0])) ||
                pref_compare(instr,vec->fpcr,&vec->fpsr,&nz,&vec->v.q[0])) {
                if(nz!=get_saved_state_cpsr(ss))set_saved_state_cpsr(ss,nz);
                set_saved_state_pc(ss,pc+4);
                *kind=EMU_PREF_COMPARE;
                return true;
            }
        }
        bool cg=proc && sb_coregraphics(instr) && __builtin_strncmp(proc_name_address(proc),"SpringBoard",12)==0;
        if (cg || (proc && __builtin_strncmp(proc_name_address(proc), "iconservicesagen", 17) == 0)) {
            uint32_t nz = get_saved_state_cpsr(ss);
            arm_neon_saved_state64_t *vec = &context->ns.ns_64;
            if (rb_step(instr, vec->fpcr, &vec->fpsr, &nz, &vec->v.q[0])) {
                if (nz != get_saved_state_cpsr(ss)) set_saved_state_cpsr(ss, nz);
                set_saved_state_pc(ss, pc + 4);
                *kind = cg?EMU_SB_CG:EMU_ICON_RB;
                return true;
            }
        }
    }

	return false;
}

bool
hakios_a64emu(arm_context_t *context)
{
	arm_saved_state_t *ss = &context->ss;
	uint64_t pc;
	uint32_t instr;
	unsigned kind = EMU_KINDS;

	if (!PSR64_IS_USER64(get_saved_state_cpsr(ss))) {
		return false;
	}
    unsigned bucket=(unsigned)cpu_number() & 31u;
    struct time_shard *tm=&timing[bucket];
    bool measured=pick_sample(tm,bucket);
    uint64_t t0=0,t1=0;
    if(measured){t0=stamp();t1=stamp();}
    pc = get_saved_state_pc(ss);
    if (copyin_atomic32((user_addr_t)pc, &instr) != 0 || !emulate(context, instr, &kind)) {
		return false;
	}
	if (kind < EMU_KINDS) {
		
        if(measured){
            uint64_t t2=stamp(),ns=0;
            if(t2>=t1 && t1>=t0){
                absolutetime_to_nanoseconds(t2-t1,&ns);
                if(ns>10000) (void)os_atomic_inc_orig(&tm->slow[kind],relaxed);
                (void)os_atomic_add_orig(&tm->ticks[kind],t2-t1,relaxed);
                (void)os_atomic_add_orig(&tm->blank[kind],t1-t0,relaxed);
                (void)os_atomic_inc_orig(&tm->samples[kind],relaxed);
            }
        }
        /* A migrating caller may update its old CPU's shard. Keep atomicity. */

        uint64_t n = os_atomic_inc_orig(&gta_counts[bucket].hits[kind], relaxed);

		if((n&2047)==1023){
            unsigned group=kind==EMU_LSE_CAS?0:kind==EMU_ICON_RB?1:2;
            r6_record(group,task_pid(current_task()),thread_tid(current_thread()));
        }
        if (n < 3 || n == 1000 || n == 1000000) { if (n < 3 && gta_total(kind)>3) return true; if (n>=1000 && bucket!=0) return true;
			printf("a64emu: pid %d: %s (%#x) at %#llx, %llu on counter shard\n", task_pid(current_task()), emu_names[kind], instr,
			    (unsigned long long)pc, (unsigned long long)n + 1);
		}
	}
	return true;
}
