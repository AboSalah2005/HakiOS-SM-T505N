#include "a610_map_live.h"

static bool range_ok(const struct a610_pt *pt, const struct a610_va *va,
                     uint64_t address, unsigned pages)
{
    if (!pt || !pt->root || !va || !pages ||
        pages > A610_VA_MAX_SIZE / A610_PT_PAGE ||
        (address & (A610_PT_PAGE - 1))) return false;
    uint64_t bytes = (uint64_t)pages * A610_PT_PAGE;
    if (address < pt->base || bytes > pt->size ||
        address - pt->base > pt->size - bytes ||
        !a610_va_contains(va, address, bytes)) return false;
    return true;
}

static bool hooks_ok(const struct a610_map_live_ops *ops)
{
    return ops && ops->owned_idle && ops->fault_free && ops->clean &&
        ops->barrier && ops->tlb_sync;
}

static uint64_t *leaf(const struct a610_pt *pt, uint64_t address)
{
    uint64_t offset = address - pt->base;
    unsigned table = (unsigned)(offset / A610_PT_SPAN);
    unsigned index = (unsigned)((offset % A610_PT_SPAN) / A610_PT_PAGE);
    if (table >= pt->count || !pt->table[table] ||
        pt->root[pt->base / A610_PT_SPAN + table] !=
            (pt->table_phys[table] | 3u)) return NULL;
    return &pt->table[table][index];
}

static void clean_tables(const struct a610_pt *pt, uint64_t address,
                         unsigned pages, const struct a610_map_live_ops *ops)
{
    unsigned first = (unsigned)((address - pt->base) / A610_PT_SPAN);
    unsigned last = (unsigned)((address - pt->base +
                      (uint64_t)pages * A610_PT_PAGE - 1) / A610_PT_SPAN);
    for (unsigned i = first; i <= last; ++i)
        ops->clean(ops->ctx, pt->table[i], A610_PT_PAGE);
    ops->barrier(ops->ctx);
}

enum a610_map_live_result a610_map_live(
    struct a610_pt *pt, const struct a610_va *va, uint64_t address,
    const uint64_t *phys, unsigned pages, uint64_t flags,
    const struct a610_map_live_ops *ops)
{
    if (!range_ok(pt, va, address, pages) || !phys || !hooks_ok(ops) ||
        !ops->phys_owned ||
        (flags != 0xe43u && flags != 0xec3u) ||
        !ops->owned_idle(ops->ctx) || !ops->fault_free(ops->ctx))
        return A610_MAP_DENIED;
    for (unsigned i = 0; i < pages; ++i) {
        uint64_t *p = leaf(pt, address + (uint64_t)i * A610_PT_PAGE);
        if (!p || *p || !phys[i] || (phys[i] & (A610_PT_PAGE - 1)) ||
            phys[i] >= (1ull << 32) ||
            !ops->phys_owned(ops->ctx,
                             address + (uint64_t)i * A610_PT_PAGE,
                             phys[i])) return A610_MAP_DENIED;
    }
    if (!ops->owned_idle(ops->ctx) || !ops->fault_free(ops->ctx))
        return A610_MAP_DENIED;
    for (unsigned i = 0; i < pages; ++i)
        *leaf(pt, address + (uint64_t)i * A610_PT_PAGE) = phys[i] | flags;
    clean_tables(pt, address, pages, ops);
    if (!ops->owned_idle(ops->ctx) || !ops->tlb_sync(ops->ctx) ||
        !ops->fault_free(ops->ctx)) return A610_MAP_POISONED;
    return A610_MAP_READY;
}

enum a610_map_live_result a610_unmap_live(
    struct a610_pt *pt, const struct a610_va *va, uint64_t address,
    unsigned pages, const struct a610_map_live_ops *ops)
{
    if (!range_ok(pt, va, address, pages) || !hooks_ok(ops) ||
        !ops->fence_done || !ops->owned_idle(ops->ctx) ||
        !ops->fault_free(ops->ctx) ||
        !ops->fence_done(ops->ctx, address, (uint64_t)pages * A610_PT_PAGE))
        return A610_MAP_DENIED;
    for (unsigned i = 0; i < pages; ++i) {
        uint64_t *p = leaf(pt, address + (uint64_t)i * A610_PT_PAGE);
        if (!p || !*p) return A610_MAP_DENIED;
    }
    if (!ops->owned_idle(ops->ctx) || !ops->fault_free(ops->ctx))
        return A610_MAP_DENIED;
    for (unsigned i = 0; i < pages; ++i)
        *leaf(pt, address + (uint64_t)i * A610_PT_PAGE) = 0;
    clean_tables(pt, address, pages, ops);
    if (!ops->owned_idle(ops->ctx) || !ops->tlb_sync(ops->ctx) ||
        !ops->fault_free(ops->ctx)) return A610_MAP_POISONED;
    return A610_MAP_READY;
}
