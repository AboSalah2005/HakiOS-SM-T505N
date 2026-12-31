#ifndef HAKIOS_GTA4L_A610_MAP_LIVE_H
#define HAKIOS_GTA4L_A610_MAP_LIVE_H

#include "a610_pt.h"

enum a610_map_live_result {
    A610_MAP_DENIED,
    A610_MAP_READY,
    A610_MAP_POISONED
};

/* The caller serializes mappings with the ring and VA allocator. `owned_idle`
 * must prove that no GPU command can reference these leaves. Once mutation
 * starts, a failed TLB sync poisons the mapping; it must not be reused. */
struct a610_map_live_ops {
    void *ctx;
    bool (*owned_idle)(void *);
    bool (*fault_free)(void *);
    /* Attest each pinned physical page against this VA's buffer owner and
     * board bank, not merely against the set of all pinned pages. */
    bool (*phys_owned)(void *, uint64_t, uint64_t);
    void (*clean)(void *, const void *, size_t);
    void (*barrier)(void *);
    bool (*tlb_sync)(void *);
    bool (*fence_done)(void *, uint64_t, uint64_t);
};

enum a610_map_live_result a610_map_live(
    struct a610_pt *pt, const struct a610_va *va, uint64_t address,
    const uint64_t *phys, unsigned pages, uint64_t flags,
    const struct a610_map_live_ops *ops);

/* On READY, the caller may release the VA only when all of its leaves are
 * unmapped and its own fence check passes. This routine never frees the VA.
 * On POISONED, neither the pages nor their VA may be reused. */
enum a610_map_live_result a610_unmap_live(
    struct a610_pt *pt, const struct a610_va *va, uint64_t address,
    unsigned pages, const struct a610_map_live_ops *ops);

#endif
