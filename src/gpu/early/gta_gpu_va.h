/* A610 user-buffer IOVA reservations, disjoint from R31's low private window.
 * Layout follows the tested ios-spes backend's 512 MiB / 64 KiB granularity.
 * This module manages addresses only; it never maps pages or touches MMIO. */
#ifndef GTA_GPU_VA_H
#define GTA_GPU_VA_H

#include <stdbool.h>
#include <stdint.h>

enum {
    GTA_GPU_VA_BASE = 0x20000000u,
    GTA_GPU_VA_SIZE = 0x20000000u,
    GTA_GPU_VA_GRANULE = 0x10000u,
    GTA_GPU_VA_COUNT = GTA_GPU_VA_SIZE / GTA_GPU_VA_GRANULE,
    GTA_GPU_VA_HANDLES = 2048u
};

struct gta_gpu_va_slot {
    uint64_t base, bytes, span;
    bool mapped;
};

struct gta_gpu_va_pool {
    uint8_t used[GTA_GPU_VA_COUNT];
    struct gta_gpu_va_slot slots[GTA_GPU_VA_HANDLES];
};

static inline int gta_gpu_va_owner(const struct gta_gpu_va_pool *pool,
                                    uint64_t address, uint64_t bytes) {
    if (!pool || !bytes || address < GTA_GPU_VA_BASE ||
        address >= (uint64_t)GTA_GPU_VA_BASE + GTA_GPU_VA_SIZE ||
        bytes > (uint64_t)GTA_GPU_VA_BASE + GTA_GPU_VA_SIZE - address)
        return -1;
    for (unsigned i = 0; i < GTA_GPU_VA_HANDLES; ++i) {
        const struct gta_gpu_va_slot *slot = &pool->slots[i];
        if (slot->base && address >= slot->base &&
            address - slot->base < slot->bytes &&
            bytes <= slot->bytes - (address - slot->base))
            return (int)i;
    }
    return -1;
}

static inline uint64_t gta_gpu_va_reserve(struct gta_gpu_va_pool *pool,
                                          uint64_t bytes) {
    if (!pool || !bytes || (bytes & 4095u) || bytes > GTA_GPU_VA_SIZE)
        return 0;
    uint64_t span = (bytes + GTA_GPU_VA_GRANULE - 1u) &
                    ~(uint64_t)(GTA_GPU_VA_GRANULE - 1u);
    unsigned handle = GTA_GPU_VA_HANDLES;
    for (unsigned i = 0; i < GTA_GPU_VA_HANDLES; ++i)
        if (!pool->slots[i].base) { handle = i; break; }
    if (handle == GTA_GPU_VA_HANDLES) return 0;
    unsigned needed = (unsigned)(span / GTA_GPU_VA_GRANULE);
    unsigned run = 0;
    for (unsigned i = 0; i < GTA_GPU_VA_COUNT; ++i) {
        run = pool->used[i] ? 0 : run + 1;
        if (run != needed) continue;
        unsigned first = i + 1 - needed;
        for (unsigned j = first; j <= i; ++j) pool->used[j] = 1;
        pool->slots[handle] = (struct gta_gpu_va_slot){
            .base = (uint64_t)GTA_GPU_VA_BASE +
                    (uint64_t)first * GTA_GPU_VA_GRANULE,
            .bytes = bytes, .span = span, .mapped = false
        };
        return pool->slots[handle].base;
    }
    return 0;
}

/* The SMMU must be unmapped and its TLB invalidated before this call. */
static inline bool gta_gpu_va_release(struct gta_gpu_va_pool *pool,
                                       uint64_t address, uint64_t bytes) {
    int owner = gta_gpu_va_owner(pool, address, bytes);
    if (owner < 0 || pool->slots[owner].base != address ||
        pool->slots[owner].bytes != bytes || pool->slots[owner].mapped)
        return false;
    unsigned first = (unsigned)((address - GTA_GPU_VA_BASE) / GTA_GPU_VA_GRANULE);
    unsigned count = (unsigned)(pool->slots[owner].span / GTA_GPU_VA_GRANULE);
    for (unsigned i = first; i < first + count; ++i) pool->used[i] = 0;
    pool->slots[owner] = (struct gta_gpu_va_slot){0};
    return true;
}

#endif
