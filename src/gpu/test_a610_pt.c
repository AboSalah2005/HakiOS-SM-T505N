#include "a610_pt.h"

#include <assert.h>
#include <stdio.h>

static uint64_t root[512] __attribute__((aligned(4096)));
static uint64_t table0[512] __attribute__((aligned(4096)));
static uint64_t table1[512] __attribute__((aligned(4096)));

int main(void)
{
    struct a610_va va;
    struct a610_pt pt;
    uint64_t *tables[] = { table0, table1 };
    const uint64_t phys[] = { 0xa1000000, 0xa1001000 };
    root[8] = 0xa0000003;
    root[9] = 0xa0001003;
    assert(a610_va_init(&va, 0x20010000,
                        2 * A610_PT_SPAN - A610_VA_GRANULE));
    assert(!a610_pt_init(&pt, root, tables, phys, 2, 0x20001000,
                         2 * A610_PT_SPAN));
    assert(a610_pt_init(&pt, root, tables, phys, 2, 0x20000000,
                        2 * A610_PT_SPAN));
    assert(a610_pt_map_scratch(&pt, 0xa4000000));
    assert(a610_pt_publish_root(&pt));
    assert(root[256] == (phys[0] | 3u));
    assert(root[257] == (phys[1] | 3u));
    assert(root[8] == 0xa0000003 && root[9] == 0xa0001003);
    assert(!a610_pt_publish_root(&pt));
    assert(table0[0] == (0xa4000000ull | 0xe43));
    assert(!a610_pt_map_scratch(&pt, 0xa4000000));
    uint64_t a = a610_va_alloc(&va, 0x210000);
    assert(a == 0x20010000);
    assert(a610_pt_map(&pt, &va, a, 0xa2000000, 0xec3));
    assert(table0[16] == (0xa2000000ull | 0xec3));
    assert(a610_pt_map(&pt, &va, a + A610_PT_SPAN, 0xa2200000, 0xe43));
    assert(table1[16] == (0xa2200000ull | 0xe43));
    assert(!a610_pt_map(&pt, &va, a, 0xa2000000, 0xec3));
    assert(!a610_pt_map(&pt, &va, a + 0x210000, 0xa2400000, 0xec3));
    assert(!a610_pt_map(&pt, &va, a + 4096, 0xa2000001, 0xec3));
    assert(!a610_pt_map(&pt, &va, a + 4096, 0xa2001000, 3));
    assert(!a610_pt_unmap(&pt, &va, a, 0x220000));
    assert(a610_pt_unmap(&pt, &va, a, 0x210000));
    assert(a610_pt_is_empty(&pt, a, 0x210000));
    assert(table0[0] == (0xa4000000ull | 0xe43));
    assert(!a610_pt_is_empty(&pt, a, 0x410000));
    assert(a610_va_release(&va, a, 0x210000, 0, true));
    puts("PASS a610_pt: bounds, ownership, cross-table map, unmap");
    return 0;
}
