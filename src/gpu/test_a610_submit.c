#include "a610_submit.h"

#include <assert.h>
#include <stdio.h>

static uint64_t root[512] __attribute__((aligned(4096)));
static uint64_t l3a[512] __attribute__((aligned(4096)));
static uint64_t l3b[512] __attribute__((aligned(4096)));

int main(void)
{
    struct a610_va va;
    struct a610_pt pt;
    uint64_t *tables[] = { l3a, l3b };
    const uint64_t phys[] = { 0xa1000000, 0xa1001000 };
    uint32_t packet[A610_SUBMIT_MAX_WORDS] = {0};
    unsigned used = 0;
    assert(a610_va_init(&va, 0x20010000,
                        2 * A610_PT_SPAN - A610_VA_GRANULE));
    assert(a610_pt_init(&pt, root, tables, phys, 2, 0x20000000,
                        2 * A610_PT_SPAN));
    assert(a610_pt_publish_root(&pt));
    assert(a610_pt_map_scratch(&pt, 0xa4000000));
    uint64_t a = a610_va_alloc(&va, 0x201000);
    assert(a == 0x20010000);
    uint64_t ib[] = { a + 0x1ef000 };
    uint32_t words[] = { 2048 };
    assert(a610_pt_map(&pt, &va, ib[0], 0xa2000000, 0xec3));
    assert(!a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                             packet, A610_SUBMIT_MAX_WORDS, &used));
    assert(a610_pt_map(&pt, &va, ib[0] + 4096, 0xa3000000, 0xec3));
    l3a[0] = 0xa4000000ull | 0xec3;
    assert(!a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                             packet, A610_SUBMIT_MAX_WORDS, &used));
    l3a[0] = 0xa4000000ull | 0xe43;
    assert(a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                            packet, A610_SUBMIT_MAX_WORDS, &used));
    assert(used == 10 && packet[0] == 0x70bf8003 &&
           packet[1] == (uint32_t)ib[0] && packet[3] == 2048 &&
           packet[4] == 0x70268000 && packet[5] == 0x70460004 &&
           packet[6] == 0x1d && packet[7] == 0x20000000 &&
           packet[8] == 0 && packet[9] == 9);
    assert(!a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                             packet, 9, &used));
    words[0] = 0x100000;
    assert(!a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                             packet, A610_SUBMIT_MAX_WORDS, &used));
    words[0] = 2048;
    ib[0] = a + 0x201000;
    assert(!a610_submit_plan(&pt, &va, ib, words, 1, 0x20000000, 9,
                             packet, A610_SUBMIT_MAX_WORDS, &used));
    puts("PASS a610_submit: mapped cross-table IB, fence packet, bounds");
    return 0;
}
