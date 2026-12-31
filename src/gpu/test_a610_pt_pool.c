#include "a610_pt_pool.h"

#include <assert.h>
#include <stdio.h>

static unsigned char pool[8 * A610_PT_PAGE] __attribute__((aligned(16384)));

static uint64_t mock_phys(void *ctx, uintptr_t address)
{
    uintptr_t base = (uintptr_t)ctx;
    uintptr_t offset = address - base;
    /* Two distinct 16 KiB XNU pages, each with four contiguous subpages. */
    return (offset < 16384 ? 0xa2000000ull : 0xa3000000ull) +
           (offset & 16383);
}

int main(void)
{
    uint64_t *table[8] = {0};
    uint64_t phys[8] = {0};
    assert(a610_pt_pool_attest(pool, 8, mock_phys, pool,
                               0xa0000000, 0xa4000000,
                               0xa1000000, 0x100000,
                               NULL, 0, table, phys));
    assert(table[0] == (uint64_t *)pool);
    assert(table[4] == (uint64_t *)(pool + 16384));
    assert(phys[3] == 0xa2003000 && phys[4] == 0xa3000000);
    uint64_t forbidden[] = { 0xa3001000 };
    assert(!a610_pt_pool_attest(pool, 8, mock_phys, pool,
                                0xa0000000, 0xa4000000,
                                0xa1000000, 0x100000,
                                forbidden, 1, table, phys));
    assert(!a610_pt_pool_attest(pool, 8, mock_phys, pool,
                                0xa0000000, 0xa4000000,
                                0xa2000000, 0x100000,
                                NULL, 0, table, phys));
    assert(!a610_pt_pool_attest(pool, 8, mock_phys, pool,
                                0xa0000000, 0xa3000000,
                                0, 0, NULL, 0, table, phys));
    puts("PASS a610_pt_pool: pinned-page geometry, exclusions, bank bounds");
    return 0;
}
