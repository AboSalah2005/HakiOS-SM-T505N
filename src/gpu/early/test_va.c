#include "gta_gpu_va.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static struct gta_gpu_va_pool pool;

int main(void) {
    uint64_t a = gta_gpu_va_reserve(&pool, 4096);
    uint64_t b = gta_gpu_va_reserve(&pool, 16u << 20);
    assert(a == GTA_GPU_VA_BASE);
    assert(b >= a + GTA_GPU_VA_GRANULE);
    assert(gta_gpu_va_owner(&pool, a + 4095, 1) >= 0);
    assert(gta_gpu_va_owner(&pool, a + 4095, 2) == -1);
    assert(gta_gpu_va_owner(&pool, 0x1300000, 4096) == -1);
    assert(gta_gpu_va_owner(&pool, GTA_GPU_VA_BASE + GTA_GPU_VA_SIZE, 1) == -1);
    assert(!gta_gpu_va_release(&pool, a, 8192));
    pool.slots[gta_gpu_va_owner(&pool, b, 1)].mapped = true;
    assert(!gta_gpu_va_release(&pool, b, 16u << 20));
    pool.slots[gta_gpu_va_owner(&pool, b, 1)].mapped = false;
    assert(gta_gpu_va_release(&pool, b, 16u << 20));
    assert(gta_gpu_va_release(&pool, a, 4096));

    uint64_t addresses[64] = {0}, sizes[64] = {0};
    unsigned seed = 0x61031u;
    for (unsigned step = 0; step < 10000; ++step) {
        seed = seed * 1664525u + 1013904223u;
        unsigned slot = seed % 64;
        if (addresses[slot]) {
            assert(gta_gpu_va_release(&pool, addresses[slot], sizes[slot]));
            addresses[slot] = sizes[slot] = 0;
        } else {
            sizes[slot] = ((seed >> 6) % 512u + 1u) * 4096u;
            addresses[slot] = gta_gpu_va_reserve(&pool, sizes[slot]);
            assert(addresses[slot]);
        }
        for (unsigned i = 0; i < 64; ++i) if (addresses[i]) {
            assert(gta_gpu_va_owner(&pool, addresses[i], sizes[i]) >= 0);
            for (unsigned j = i + 1; j < 64; ++j) if (addresses[j])
                assert(addresses[i] + sizes[i] <= addresses[j] ||
                       addresses[j] + sizes[j] <= addresses[i]);
        }
    }
    for (unsigned i = 0; i < 64; ++i)
        if (addresses[i]) assert(gta_gpu_va_release(&pool, addresses[i], sizes[i]));
    assert(gta_gpu_va_reserve(&pool, GTA_GPU_VA_SIZE) == GTA_GPU_VA_BASE);
    assert(!gta_gpu_va_reserve(&pool, 4096));
    assert(gta_gpu_va_release(&pool, GTA_GPU_VA_BASE, GTA_GPU_VA_SIZE));
    puts("PASS A610 GPU IOVA isolation, ownership, retained mapping, randomized overlap, reuse and exhaustion");
    return 0;
}
