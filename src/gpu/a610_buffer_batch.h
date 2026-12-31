#ifndef HAKIOS_GTA4L_A610_BUFFER_BATCH_H
#define HAKIOS_GTA4L_A610_BUFFER_BATCH_H

#include "a610_map_live.h"

/* One BoardGPU buffer is one transaction. The caller owns and keeps `phys`
 * pinned until unmap and fence completion. No SMMU leaf is written by add().
 * A failed commit must be reported to newBuffer(), never hidden by a void
 * hakios_gpu_mapped() callback. */
struct a610_buffer_batch {
    struct a610_pt *pt;
    const struct a610_va *va;
    const struct a610_map_live_ops *ops;
    uint64_t address;
    uint64_t *phys;
    unsigned capacity;
    unsigned count;
    uint64_t flags;
    bool failed;
    bool committed;
    bool poisoned;
};

bool a610_buffer_batch_begin(struct a610_buffer_batch *b,
    struct a610_pt *pt, const struct a610_va *va,
    const struct a610_map_live_ops *ops, uint64_t address,
    uint64_t *phys, unsigned capacity, bool read_only);
bool a610_buffer_batch_add(struct a610_buffer_batch *b,
    uint64_t address, uint64_t physical);
enum a610_map_live_result a610_buffer_batch_commit(struct a610_buffer_batch *b);

#endif
