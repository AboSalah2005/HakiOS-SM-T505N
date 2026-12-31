#ifndef HAKIOS_GTA4L_A610_SERVICE_H
#define HAKIOS_GTA4L_A610_SERVICE_H

#include "a610_buffer_batch.h"
#include "a610_submit.h"

/* Hardware owner must hold one lock across every call here and all private
 * stream submissions. It supplies the existing, attested live SMMU hooks. */
struct a610_service_ops {
    void *ctx;
    bool (*submit)(void *ctx, const uint32_t *ring, unsigned count,
                   uint32_t fence);
    bool (*done)(void *ctx, uint32_t fence);
};

struct a610_service {
    struct a610_pt *pt;
    struct a610_va *va;
    const struct a610_map_live_ops *map;
    const struct a610_service_ops *hw;
    uint64_t scratch_va;
    uint32_t last_fence;
    bool poisoned;
};

struct a610_service_buffer {
    uint64_t address, size;
    uint32_t last_fence;
    bool mapped, poisoned;
};

bool a610_service_init(struct a610_service *s, struct a610_pt *pt,
                       struct a610_va *va,
                       const struct a610_map_live_ops *map,
                       const struct a610_service_ops *hw,
                       uint64_t scratch_va);
bool a610_service_reserve(struct a610_service *s,
                          struct a610_service_buffer *b, uint64_t size);
enum a610_map_live_result a610_service_map(struct a610_service *s,
    struct a610_service_buffer *b, uint64_t *phys, unsigned pages,
    bool read_only, bool (*owner)(void *, uint64_t, uint64_t),
    void *owner_ctx);
bool a610_service_note(struct a610_service *s,
                       struct a610_service_buffer *b, uint32_t fence);
/* If this fails after a published mapping, caller must keep the wired pages
 * and VA. Neither may be returned to BoardGPU's allocator. */
enum a610_map_live_result a610_service_release(struct a610_service *s,
    struct a610_service_buffer *b);
/* Every BO referenced by a submission must be listed, including render
 * targets that are not command buffers. Their fences are recorded before
 * hardware publication. A failed submit callback is ambiguous: the service
 * is quarantined and all pinned pages remain held. */
uint32_t a610_service_submit(struct a610_service *s,
    const uint64_t *addresses, const uint32_t *words, unsigned count,
    struct a610_service_buffer *const *buffers, unsigned buffer_count);
bool a610_service_done(const struct a610_service *s, uint32_t fence);

#endif
