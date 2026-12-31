#include "a610_pt_live.h"

enum a610_pt_live_result a610_pt_publish_live(
    struct a610_pt *pt, const struct a610_pt_live_ops *ops)
{
    if (!pt || !pt->root || !pt->count || !ops || !ops->owned_idle ||
        !ops->clean || !ops->barrier || !ops->tlb_sync ||
        !ops->fault_free) return A610_PT_DENIED;
    unsigned first = (unsigned)(pt->base / A610_PT_SPAN);
    if (first + pt->count > A610_PT_ENTRIES) return A610_PT_DENIED;
    for (unsigned i = 0; i < pt->count; ++i)
        if (!pt->table[i] || !pt->table_phys[i] ||
            pt->root[first + i]) return A610_PT_DENIED;
    if (!ops->owned_idle(ops->ctx) || !ops->fault_free(ops->ctx))
        return A610_PT_DENIED;

    /* Child tables become visible to the SMMU before their parent entries. */
    for (unsigned i = 0; i < pt->count; ++i)
        ops->clean(ops->ctx, pt->table[i], A610_PT_PAGE);
    ops->barrier(ops->ctx);
    if (!ops->owned_idle(ops->ctx) || !ops->fault_free(ops->ctx))
        return A610_PT_DENIED;

    for (unsigned i = 0; i < pt->count; ++i)
        pt->root[first + i] = pt->table_phys[i] | 3u;
    ops->clean(ops->ctx, pt->root + first,
               (size_t)pt->count * sizeof(uint64_t));
    ops->barrier(ops->ctx);
    if (!ops->owned_idle(ops->ctx) || !ops->tlb_sync(ops->ctx) ||
        !ops->fault_free(ops->ctx))
        return A610_PT_POISONED;
    return A610_PT_READY;
}
