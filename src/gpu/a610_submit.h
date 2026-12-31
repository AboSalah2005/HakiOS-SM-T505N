#ifndef HAKIOS_GTA4L_A610_SUBMIT_H
#define HAKIOS_GTA4L_A610_SUBMIT_H

#include "a610_pt.h"

#define A610_SUBMIT_MAX_IBS 128u
#define A610_SUBMIT_MAX_WORDS (4u * A610_SUBMIT_MAX_IBS + 6u)

/* Produces the A610 CP words only. The caller owns synchronization,
 * ring-room checks, cache clean, MMIO publication and fence retirement.
 * `scratch_va` must be a separately owned, already mapped fence page. */
bool a610_submit_plan(const struct a610_pt *pt, const struct a610_va *va,
                      const uint64_t *addresses, const uint32_t *words,
                      unsigned count, uint64_t scratch_va, uint32_t fence,
                      uint32_t *out, unsigned capacity, unsigned *used);

#endif
