#ifndef HAKIOS_GTA4L_A610_PT_POOL_H
#define HAKIOS_GTA4L_A610_PT_POOL_H

#include "a610_pt.h"

typedef uint64_t (*a610_pt_phys_fn)(void *ctx, uintptr_t address);

/* `memory` must be a newly allocated, pinned, zeroed, inactive XNU range.
 * The callback translates each 4 KiB subpage. Four subpages must belong
 * to the same XNU 16 KiB physical page; the whole 1 MiB need not be
 * physically contiguous. The caller retains the range until SMMU teardown.
 * Nothing in this function allocates memory or touches hardware. */
bool a610_pt_pool_attest(void *memory, unsigned tables,
                         a610_pt_phys_fn translate, void *context,
                         uint64_t bank_lo, uint64_t bank_hi,
                         uint64_t carveout, uint64_t carveout_size,
                         const uint64_t *forbidden, unsigned forbidden_count,
                         uint64_t **table_out, uint64_t *phys_out);

#endif
