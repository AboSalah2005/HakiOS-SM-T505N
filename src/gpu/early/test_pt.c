#include "gta_gpu_pt.h"
#include <assert.h>
#include <stdio.h>

static struct gta_gpu_va_pool pool;
static struct gta_gpu_pt pt;
static uint64_t l2[512] __attribute__((aligned(4096)));
static uint64_t tables[4][512] __attribute__((aligned(4096)));
static unsigned next_table, publications, syncs;
static bool sync_ok = true;

static bool new_table(void *ctx, uint64_t **virtual_page, uint64_t *physical) {
    (void)ctx;
    if (next_table >= 4) return false;
    *virtual_page = tables[next_table];
    *physical = 0x10000000u + (uint64_t)next_table * 4096u;
    ++next_table;
    return true;
}
static void publish(void *ctx, const void *address, size_t bytes) {
    (void)ctx;
    assert(address && bytes);
    ++publications;
}
static bool sync(void *ctx) {
    (void)ctx;
    ++syncs;
    return sync_ok;
}

int main(void) {
    struct gta_gpu_pt_ops ops = {NULL, new_table, publish, sync};
    l2[256] = 1;
    assert(!gta_gpu_pt_init(&pt, l2, 0x55615000, 0x55617000, ops));
    l2[256] = 0;
    assert(gta_gpu_pt_init(&pt, l2, 0x55615000, 0x55617000, ops));
    uint64_t va = gta_gpu_va_reserve(&pool, 3u << 20);
    assert(va == GTA_GPU_VA_BASE);
    assert(!gta_gpu_pt_map(&pt, &pool, va, 0x55615000, false));
    assert(!gta_gpu_pt_map(&pt, &pool, va, 0x100000001ull, false));
    assert(gta_gpu_pt_map(&pt, &pool, va, 0x12000000, false));
    assert(l2[256] == 0x10000003u);
    assert(tables[0][0] == 0x12000e43u);
    assert(!gta_gpu_va_release(&pool, va, 3u << 20));
    assert(!gta_gpu_pt_map(&pt, &pool, va, 0x12001000, true));
    assert(gta_gpu_pt_map(&pt, &pool, va + (2u << 20), 0x12001000, true));
    assert(l2[257] == 0x10001003u);
    assert(tables[1][0] == 0x12001ec3u);
    assert(gta_gpu_pt_mapped(&pt));
    assert(syncs == 1 && publications >= 6);
    sync_ok = false;
    assert(!gta_gpu_pt_unmap(&pt, &pool, va, 3u << 20));
    assert(!gta_gpu_va_release(&pool, va, 3u << 20));
    sync_ok = true;
    assert(gta_gpu_pt_unmap(&pt, &pool, va, 3u << 20));
    assert(gta_gpu_va_release(&pool, va, 3u << 20));
    assert(!tables[0][0] && !tables[1][0]);
    assert(gta_gpu_va_reserve(&pool, 3u << 20) == va);
    puts("PASS A610 GPU SMMU isolated L2 window, PTE flags, publication and retained VA on TLB failure");
    return 0;
}
