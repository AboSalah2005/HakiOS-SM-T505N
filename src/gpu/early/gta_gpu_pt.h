/* A610 service L3 page-table builder. No MMIO, firmware calls or TLB writes.
 * The callback owner supplies wired, zeroed 4 KiB tables and performs the
 * device-specific cache publication and context TLB synchronization. */
#ifndef GTA_GPU_PT_H
#define GTA_GPU_PT_H

#include "gta_gpu_va.h"
#include <stddef.h>

enum { GTA_GPU_PT_TABLES = GTA_GPU_VA_SIZE >> 21 };

struct gta_gpu_pt_ops {
    void *ctx;
    bool (*new_table)(void *ctx, uint64_t **virtual_page, uint64_t *physical);
    void (*publish)(void *ctx, const void *address, size_t bytes);
    bool (*tlb_sync)(void *ctx);
};

struct gta_gpu_pt {
    uint64_t *l2;
    uint64_t *tables[GTA_GPU_PT_TABLES];
    uint64_t excluded_lo, excluded_hi;
    struct gta_gpu_pt_ops ops;
};

static inline bool gta_gpu_pt_init(struct gta_gpu_pt *pt, uint64_t *l2,
                                   uint64_t excluded_lo, uint64_t excluded_hi,
                                   struct gta_gpu_pt_ops ops) {
    if (!pt || !l2 || ((uintptr_t)l2 & 4095u) || !ops.new_table ||
        !ops.publish || !ops.tlb_sync ||
        excluded_hi < excluded_lo) return false;
    for (unsigned i = 0; i < GTA_GPU_PT_TABLES; ++i)
        if (l2[256u + i]) return false;
    pt->l2 = l2;
    pt->excluded_lo = excluded_lo;
    pt->excluded_hi = excluded_hi;
    pt->ops = ops;
    for (unsigned i = 0; i < GTA_GPU_PT_TABLES; ++i) pt->tables[i] = NULL;
    return true;
}

static inline uint64_t *gta_gpu_pt_leaf(struct gta_gpu_pt *pt,
                                         uint64_t address, bool create) {
    if (!pt || !pt->l2 || address < GTA_GPU_VA_BASE ||
        address >= (uint64_t)GTA_GPU_VA_BASE + GTA_GPU_VA_SIZE) return NULL;
    unsigned index = (unsigned)((address - GTA_GPU_VA_BASE) >> 21);
    if (!pt->tables[index] && create) {
        uint64_t *table = NULL, physical = 0;
        if (!pt->ops.new_table(pt->ops.ctx, &table, &physical) || !table ||
            ((uintptr_t)table & 4095u) || !physical || (physical & 4095u) ||
            physical >= 0x100000000ull) return NULL;
        for (unsigned i = 0; i < 512; ++i)
            if (table[i]) return NULL;
        pt->ops.publish(pt->ops.ctx, table, 4096);
        pt->tables[index] = table;
        pt->l2[256u + index] = physical | 3u;
        pt->ops.publish(pt->ops.ctx, &pt->l2[256u + index], 8);
    }
    return pt->tables[index] ? &pt->tables[index][(address >> 12) & 511u] : NULL;
}

static inline bool gta_gpu_pt_map(struct gta_gpu_pt *pt,
                                  struct gta_gpu_va_pool *pool,
                                  uint64_t address, uint64_t physical,
                                  bool read_only) {
    int owner = gta_gpu_va_owner(pool, address, 4096);
    if (!pt || !pt->l2 || owner < 0 || (address & 4095u) || !physical ||
        (physical & 4095u) || physical >= 0x100000000ull ||
        (physical < pt->excluded_hi && physical + 4096 > pt->excluded_lo))
        return false;
    uint64_t *leaf = gta_gpu_pt_leaf(pt, address, true);
    if (!leaf || *leaf) return false;
    *leaf = physical | 0xe43u | (read_only ? 0x80u : 0u);
    pt->ops.publish(pt->ops.ctx, leaf, 8);
    pool->slots[owner].mapped = true;
    return true;
}

static inline bool gta_gpu_pt_mapped(struct gta_gpu_pt *pt) {
    return pt && pt->l2 && pt->ops.tlb_sync(pt->ops.ctx);
}

/* Keep the VA reserved after a TLB failure, so DMA cannot target reused pages. */
static inline bool gta_gpu_pt_unmap(struct gta_gpu_pt *pt,
                                    struct gta_gpu_va_pool *pool,
                                    uint64_t address, uint64_t bytes) {
    int owner = gta_gpu_va_owner(pool, address, bytes);
    if (!pt || !pt->l2 || owner < 0 ||
        pool->slots[owner].base != address || pool->slots[owner].bytes != bytes)
        return false;
    for (uint64_t offset = 0; offset < bytes; offset += 4096) {
        uint64_t *leaf = gta_gpu_pt_leaf(pt, address + offset, false);
        if (!leaf || !*leaf) continue;
        *leaf = 0;
        pt->ops.publish(pt->ops.ctx, leaf, 8);
    }
    if (!pt->ops.tlb_sync(pt->ops.ctx)) return false;
    pool->slots[owner].mapped = false;
    return true;
}

#endif
