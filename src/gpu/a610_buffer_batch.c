#include "a610_buffer_batch.h"
#include <string.h>

bool a610_buffer_batch_begin(struct a610_buffer_batch *b,
    struct a610_pt *pt, const struct a610_va *va,
    const struct a610_map_live_ops *ops, uint64_t address,
    uint64_t *phys, unsigned capacity, bool read_only)
{
    if (!b || !pt || !va || !ops || !phys || !capacity ||
        capacity > A610_VA_MAX_SIZE / A610_PT_PAGE ||
        (address & (A610_PT_PAGE - 1)) ||
        !a610_va_contains(va, address, (uint64_t)capacity * A610_PT_PAGE))
        return false;
    memset(b, 0, sizeof(*b));
    b->pt = pt;
    b->va = va;
    b->ops = ops;
    b->address = address;
    b->phys = phys;
    b->capacity = capacity;
    /* A610 stage-1 AP: 0xec3 is read-only, 0xe43 is writable.
     * GPU render targets must be writable; source/IB pages may be RO. */
    b->flags = read_only ? 0xec3u : 0xe43u;
    return true;
}

bool a610_buffer_batch_add(struct a610_buffer_batch *b,
    uint64_t address, uint64_t physical)
{
    if (!b || b->failed || b->committed || b->poisoned ||
        b->count >= b->capacity ||
        address != b->address + (uint64_t)b->count * A610_PT_PAGE ||
        !physical || (physical & (A610_PT_PAGE - 1)) ||
        physical >= (1ull << 32)) {
        if (b) b->failed = true;
        return false;
    }
    b->phys[b->count++] = physical;
    return true;
}

enum a610_map_live_result a610_buffer_batch_commit(struct a610_buffer_batch *b)
{
    if (!b || b->failed || b->committed || b->poisoned ||
        b->count != b->capacity) return A610_MAP_DENIED;
    enum a610_map_live_result result = a610_map_live(
        b->pt, b->va, b->address, b->phys, b->count, b->flags, b->ops);
    if (result == A610_MAP_READY) b->committed = true;
    if (result == A610_MAP_POISONED) b->poisoned = true;
    return result;
}
