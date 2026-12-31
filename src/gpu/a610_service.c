#include "a610_service.h"
#include <string.h>

struct service_map_call {
    const struct a610_map_live_ops *base;
    bool (*owner)(void *, uint64_t, uint64_t);
    void *owner_ctx;
};
static bool map_idle(void *p)
{
    struct service_map_call *c = p;
    return c->base->owned_idle(c->base->ctx);
}
static bool map_fault_free(void *p)
{
    struct service_map_call *c = p;
    return c->base->fault_free(c->base->ctx);
}
static bool map_owner(void *p, uint64_t va, uint64_t pa)
{
    struct service_map_call *c = p;
    return c->owner(c->owner_ctx, va, pa);
}
static void map_clean(void *p, const void *address, size_t bytes)
{
    struct service_map_call *c = p;
    c->base->clean(c->base->ctx, address, bytes);
}
static void map_barrier(void *p)
{
    struct service_map_call *c = p;
    c->base->barrier(c->base->ctx);
}
static bool map_sync(void *p)
{
    struct service_map_call *c = p;
    return c->base->tlb_sync(c->base->ctx);
}

bool a610_service_init(struct a610_service *s, struct a610_pt *pt,
                       struct a610_va *va,
                       const struct a610_map_live_ops *map,
                       const struct a610_service_ops *hw,
                       uint64_t scratch_va)
{
    if (!s || !pt || !va || !map || !map->fence_done ||
        !map->owned_idle || !map->fault_free || !map->phys_owned || !map->clean ||
        !map->barrier || !map->tlb_sync || !hw || !hw->submit || !hw->done ||
        scratch_va != pt->base || !pt->root)
        return false;
    *s = (struct a610_service){pt, va, map, hw, scratch_va, 0, false};
    return true;
}

bool a610_service_reserve(struct a610_service *s,
                          struct a610_service_buffer *b, uint64_t size)
{
    if (!s || !b || s->poisoned || b->address || !size ||
        (size & (A610_PT_PAGE - 1)))
        return false;
    uint64_t address = a610_va_alloc(s->va, size);
    if (!address) return false;
    *b = (struct a610_service_buffer){address, size, 0, false, false};
    return true;
}

enum a610_map_live_result a610_service_map(struct a610_service *s,
    struct a610_service_buffer *b, uint64_t *phys, unsigned pages,
    bool read_only, bool (*owner)(void *, uint64_t, uint64_t),
    void *owner_ctx)
{
    if (!s || !b || !phys || !owner || s->poisoned || b->mapped || b->poisoned ||
        !b->address || !pages || (uint64_t)pages * A610_PT_PAGE != b->size)
        return A610_MAP_DENIED;
    /* The batch stores a temporary page list, while the owner remains wired.
     * No leaf is visible before the whole range and owner have been checked. */
    struct a610_buffer_batch batch;
    struct service_map_call call = {s->map, owner, owner_ctx};
    const struct a610_map_live_ops ops = {
        &call, map_idle, map_fault_free, map_owner, map_clean,
        map_barrier, map_sync, 0};
    if (!a610_buffer_batch_begin(&batch, s->pt, s->va, &ops,
                                  b->address, phys, pages, read_only))
        return A610_MAP_DENIED;
    for (unsigned i = 0; i < pages; ++i)
        if (!a610_buffer_batch_add(&batch,
              b->address + (uint64_t)i * A610_PT_PAGE, phys[i]))
            return A610_MAP_DENIED;
    enum a610_map_live_result result = a610_buffer_batch_commit(&batch);
    if (result == A610_MAP_READY) b->mapped = true;
    if (result == A610_MAP_POISONED) s->poisoned = b->poisoned = true;
    return result;
}

bool a610_service_note(struct a610_service *s,
                       struct a610_service_buffer *b, uint32_t fence)
{
    if (!s || !b || !b->mapped || b->poisoned || s->poisoned) return false;
    if (!fence || fence > s->last_fence ||
        !a610_va_note_fence(s->va, b->address, fence)) {
        s->poisoned = b->poisoned = true;
        return false;
    }
    b->last_fence = fence;
    return true;
}

enum a610_map_live_result a610_service_release(struct a610_service *s,
    struct a610_service_buffer *b)
{
    if (!s || !b || !b->address || b->poisoned)
        return A610_MAP_DENIED;
    /* A distinct reserved buffer with no published leaf can be returned
     * even when another mapping poisoned the service. Keeping it wired
     * would not protect any translation, because none was installed. */
    if (s->poisoned && b->mapped)
        return A610_MAP_DENIED;
    if (b->mapped) {
        if (b->last_fence && !a610_service_done(s, b->last_fence))
            return A610_MAP_DENIED;
        enum a610_map_live_result result = a610_unmap_live(s->pt, s->va,
            b->address, (unsigned)(b->size / A610_PT_PAGE), s->map);
        if (result == A610_MAP_POISONED) s->poisoned = b->poisoned = true;
        if (result != A610_MAP_READY) return result;
        b->mapped = false;
    }
    if (!a610_va_release(s->va, b->address, b->size, b->last_fence, true))
        return A610_MAP_DENIED;
    memset(b, 0, sizeof(*b));
    return A610_MAP_READY;
}

uint32_t a610_service_submit(struct a610_service *s,
    const uint64_t *addresses, const uint32_t *words, unsigned count,
    struct a610_service_buffer *const *buffers, unsigned buffer_count)
{
    if (!s || s->poisoned || !buffers || !buffer_count ||
        buffer_count > A610_VA_MAX_OBJECTS ||
        !s->map->fault_free(s->map->ctx) ||
        !s->map->owned_idle(s->map->ctx) || s->last_fence == UINT32_MAX)
        return 0;
    /* Validate the complete BO set before changing any fence. BoardGPU
     * supplies all BOs from the submit request, not only its indirect IBs. */
    for (unsigned i = 0; i < buffer_count; ++i) {
        const struct a610_service_buffer *b = buffers[i];
        if (!b || !b->mapped || b->poisoned || !b->address ||
            !a610_va_contains(s->va, b->address, b->size)) return 0;
        for (unsigned j = 0; j < i; ++j)
            if (buffers[j] == b || buffers[j]->address == b->address)
                return 0;
    }
    uint32_t fence = s->last_fence + 1;
    uint32_t ring[A610_SUBMIT_MAX_WORDS];
    unsigned used = 0;
    if (!a610_submit_plan(s->pt, s->va, addresses, words, count,
                          s->scratch_va, fence, ring,
                          A610_SUBMIT_MAX_WORDS, &used))
        return 0;
    /* From this point forward a failed publication may still have reached
     * hardware. Pin every BO to the new fence before ringing the doorbell. */
    s->last_fence = fence;
    for (unsigned i = 0; i < buffer_count; ++i)
        if (!a610_service_note(s, buffers[i], fence)) {
            s->poisoned = true;
            return 0;
        }
    if (!s->hw->submit(s->hw->ctx, ring, used, fence)) {
        s->poisoned = true;
        return 0;
    }
    return fence;
}

bool a610_service_done(const struct a610_service *s, uint32_t fence)
{
    return s && !s->poisoned && fence && fence <= s->last_fence &&
        s->hw->done(s->hw->ctx, fence);
}
