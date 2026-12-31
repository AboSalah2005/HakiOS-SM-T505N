#include "a610_pt_pool.h"

bool a610_pt_pool_attest(void *memory, unsigned tables,
                         a610_pt_phys_fn translate, void *context,
                         uint64_t bank_lo, uint64_t bank_hi,
                         uint64_t carveout, uint64_t carveout_size,
                         const uint64_t *forbidden, unsigned forbidden_count,
                         uint64_t **table_out, uint64_t *phys_out)
{
    if (!memory || ((uintptr_t)memory & 16383) || !tables ||
        tables > A610_PT_MAX_TABLES || !translate || !table_out || !phys_out ||
        bank_hi <= bank_lo || bank_hi > (1ull << 32) ||
        (forbidden_count && !forbidden) ||
        carveout_size > UINT64_MAX - carveout) return false;

    for (unsigned i = 0; i < tables; ++i) {
        uintptr_t virt = (uintptr_t)memory + (uintptr_t)i * A610_PT_PAGE;
        if (virt < (uintptr_t)memory) return false;
        uint64_t pa = translate(context, virt);
        if (!pa || (pa & 4095) || pa < bank_lo ||
            pa >= bank_hi || A610_PT_PAGE > bank_hi - pa ||
            pa >= (1ull << 32) ||
            (pa < carveout + carveout_size &&
             pa + A610_PT_PAGE > carveout)) return false;
        if ((i & 3u) && pa != phys_out[i - 1] + A610_PT_PAGE)
            return false;
        if ((i & 3u) == 0 && (pa & 16383)) return false;
        for (unsigned j = 0; j < forbidden_count; ++j)
            if (pa == forbidden[j]) return false;
        for (unsigned j = 0; j < i; ++j)
            if (pa == phys_out[j]) return false;
        const uint64_t *words = (const uint64_t *)virt;
        for (unsigned j = 0; j < A610_PT_ENTRIES; ++j)
            if (words[j]) return false;
        table_out[i] = (uint64_t *)virt;
        phys_out[i] = pa;
    }
    return true;
}
