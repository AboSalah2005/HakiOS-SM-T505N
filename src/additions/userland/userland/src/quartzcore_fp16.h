#ifndef HAKIOS_QUARTZCORE_FP16_H
#define HAKIOS_QUARTZCORE_FP16_H

#include <stdbool.h>
#include <stdint.h>

/* A64 VFPExpandImm for a binary16 destination. */
static inline uint16_t
quartzcore_fp16_immediate(uint32_t word)
{
	uint32_t imm = (word >> 13) & 0xff;
	return ((imm & 0x80) << 8) | ((imm & 0x40) ? 0x3000 : 0x4000) |
	    ((imm & 0x3f) << 6);
}

static inline bool
quartzcore_fp16_nan(uint16_t bits)
{
	return (bits & 0x7fff) > 0x7c00;
}

/* Return the architectural NZCV for FCMP and its cumulative invalid flag. */
static inline uint32_t
quartzcore_fp16_compare(uint16_t lhs, uint16_t rhs, uint32_t *fpsr)
{
	bool lhs_nan = quartzcore_fp16_nan(lhs), rhs_nan = quartzcore_fp16_nan(rhs);
	if (lhs_nan || rhs_nan) {
		if ((lhs_nan && !(lhs & 0x0200)) || (rhs_nan && !(rhs & 0x0200))) {
			*fpsr |= 1u;
		}
		return 0x30000000u;
	}
	uint16_t lhs_mag = lhs & 0x7fff, rhs_mag = rhs & 0x7fff;
	if (lhs == rhs || (lhs_mag == 0 && rhs_mag == 0)) {
		return 0x60000000u;
	}
	bool lhs_negative = lhs >> 15, rhs_negative = rhs >> 15;
	bool less = lhs_negative != rhs_negative ? lhs_negative :
	    (lhs_negative ? lhs_mag > rhs_mag : lhs_mag < rhs_mag);
	return less ? 0x80000000u : 0x20000000u;
}

#endif
