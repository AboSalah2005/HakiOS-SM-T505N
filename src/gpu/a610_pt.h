#ifndef HAKIOS_GTA4L_A610_PT_H
#define HAKIOS_GTA4L_A610_PT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "a610_va.h"

#define A610_PT_PAGE 4096u
#define A610_PT_ENTRIES 512u
#define A610_PT_SPAN (A610_PT_PAGE * A610_PT_ENTRIES)
#define A610_PT_MAX_TABLES (A610_VA_MAX_SIZE / A610_PT_SPAN)

/* Memory and physical addresses are supplied by an independently attested,
 * wired allocator. This module only builds private, inactive SMMU tables.
 * The caller owns cache cleaning, barriers, TLBI and final TLB sync. */
struct a610_pt {
    uint64_t *root;
    uint64_t *table[A610_PT_MAX_TABLES];
    uint64_t table_phys[A610_PT_MAX_TABLES];
    uint64_t base;
    uint64_t size;
    unsigned count;
};

bool a610_pt_init(struct a610_pt *pt, uint64_t *root,
                  uint64_t *const *tables, const uint64_t *table_phys,
                  unsigned count, uint64_t base, uint64_t size);
/* Root must still be inactive. The caller cleans tables/root and syncs the
 * SMMU before it makes this root visible to hardware. */
bool a610_pt_publish_root(struct a610_pt *pt);
/* Map one caller-attested private writable 4 KiB fence page at pt->base
 * while the child table is inactive. Reserve the first 64 KiB of VA. */
bool a610_pt_map_scratch(struct a610_pt *pt, uint64_t phys);
/* Leaf values are the verified board-specific flags 0xe43 or 0xec3. */
bool a610_pt_map(struct a610_pt *pt, const struct a610_va *va,
                 uint64_t address, uint64_t phys, uint64_t flags);
bool a610_pt_unmap(struct a610_pt *pt, const struct a610_va *va,
                   uint64_t address, uint64_t size);
bool a610_pt_is_empty(const struct a610_pt *pt, uint64_t address,
                      uint64_t size);

#endif
