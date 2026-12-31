#include "a610_map_live.h"
#include "a610_buffer_batch.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t root[512] __attribute__((aligned(4096)));
static uint64_t l3a[512] __attribute__((aligned(4096)));
static uint64_t l3b[512] __attribute__((aligned(4096)));
static struct a610_va va;
struct mock { unsigned cleans, barriers, syncs; bool idle, fault, sync, done, wrong_pair; uint64_t excluded; };
static bool idle(void *p) { return ((struct mock *)p)->idle; }
static bool fault(void *p) { return ((struct mock *)p)->fault; }
static bool phys_owned(void *p, uint64_t va_address, uint64_t phys_address)
{ return va_address >= 0x201f0000 && va_address < 0x20210000 &&
         phys_address >= 0x99000000 && phys_address < 0x99020000 &&
         phys_address != ((struct mock *)p)->excluded &&
         !(((struct mock *)p)->wrong_pair && va_address == 0x201ff000); }
static void clean(void *p, const void *a, size_t n)
{ assert(a && n == 4096); ++((struct mock *)p)->cleans; }
static void barrier(void *p) { ++((struct mock *)p)->barriers; }
static bool sync(void *p)
{ ++((struct mock *)p)->syncs; return ((struct mock *)p)->sync; }
static bool done(void *p, uint64_t a, uint64_t n)
{ assert(a == 0x201f0000 && n == 128 * 1024); return ((struct mock *)p)->done; }

int main(void)
{
    struct a610_pt pt;
    uint64_t *tables[] = { l3a, l3b };
    const uint64_t table_phys[] = { 0xa1000000, 0xa1001000 };
    uint64_t phys[32];
    for (unsigned i = 0; i < 32; ++i) phys[i] = 0x99000000 + 4096ull * i;
    struct mock m = { .idle = true, .fault = true, .sync = true };
    const struct a610_map_live_ops ops = { &m, idle, fault, phys_owned,
                                           clean, barrier, sync, done };
    assert(a610_pt_init(&pt, root, tables, table_phys, 2, 0x20000000,
                        2 * A610_PT_SPAN));
    assert(a610_pt_publish_root(&pt)); /* inactive-root setup for host test */
    assert(a610_va_init(&va, 0x201f0000, 128 * 1024));
    assert(a610_va_alloc(&va, 128 * 1024) == 0x201f0000);
    m.idle = false;
    assert(a610_map_live(&pt, &va, 0x201f0000, phys, 32, 0xec3, &ops)
           == A610_MAP_DENIED);
    assert(l3a[496] == 0 && m.cleans == 0);
    m.idle = true;
    phys[31] = 0; /* whole-range preflight must prevent partial publication */
    assert(a610_map_live(&pt, &va, 0x201f0000, phys, 32, 0xec3, &ops)
           == A610_MAP_DENIED);
    assert(l3a[496] == 0 && l3b[15] == 0);
    phys[31] = 0x9901f000;
    m.excluded = phys[31]; /* a valid numeric address may not be owned */
    assert(a610_map_live(&pt, &va, 0x201f0000, phys, 32, 0xec3, &ops)
           == A610_MAP_DENIED);
    assert(l3a[496] == 0 && l3b[15] == 0);
    m.excluded = 0;
    m.wrong_pair = true;
    assert(a610_map_live(&pt, &va, 0x201f0000, phys, 32, 0xec3, &ops)
           == A610_MAP_DENIED);
    assert(l3a[496] == 0 && l3b[15] == 0);
    m.wrong_pair = false;
    assert(a610_map_live(&pt, &va, 0x201f0000, phys, 32, 0xec3, &ops)
           == A610_MAP_READY);
    assert(l3a[496] == (phys[0] | 0xec3) &&
           l3b[15] == (phys[31] | 0xec3));
    assert(m.cleans == 2 && m.barriers == 1 && m.syncs == 1);
    assert(a610_unmap_live(&pt, &va, 0x201f0000, 32, &ops)
           == A610_MAP_DENIED);
    assert(l3a[496] != 0);
    m.done = true;
    assert(a610_unmap_live(&pt, &va, 0x201f0000, 32, &ops)
           == A610_MAP_READY);
    assert(l3a[496] == 0 && l3b[15] == 0);
    assert(m.cleans == 4 && m.barriers == 2 && m.syncs == 2);
    /* BoardGPU's page-at-a-time ABI must not publish partial buffers. */
    struct a610_buffer_batch batch;
    uint64_t staged[32] = {0};
    assert(a610_buffer_batch_begin(&batch, &pt, &va, &ops,
                                   0x201f0000, staged, 32, true));
    assert(batch.flags == 0xec3u);
    struct a610_buffer_batch writable_probe;
    assert(a610_buffer_batch_begin(&writable_probe, &pt, &va, &ops,
                                   0x201f0000, staged, 32, false));
    assert(writable_probe.flags == 0xe43u);
    assert(!a610_buffer_batch_add(&batch, 0x201f1000, phys[0]));
    assert(a610_buffer_batch_commit(&batch) == A610_MAP_DENIED);
    assert(m.syncs == 2 && l3a[496] == 0);
    assert(a610_buffer_batch_begin(&batch, &pt, &va, &ops,
                                   0x201f0000, staged, 32, true));
    for (unsigned i = 0; i < 31; ++i)
        assert(a610_buffer_batch_add(&batch, 0x201f0000 + 4096ull * i, phys[i]));
    assert(a610_buffer_batch_commit(&batch) == A610_MAP_DENIED);
    assert(m.syncs == 2 && l3a[496] == 0);
    assert(a610_buffer_batch_add(&batch, 0x2020f000, phys[31]));
    assert(a610_buffer_batch_commit(&batch) == A610_MAP_READY);
    assert(batch.committed && m.syncs == 3 && l3a[496] == (phys[0] | 0xec3));
    assert(!a610_buffer_batch_add(&batch, 0x20200000, 0x99000000));
    assert(a610_unmap_live(&pt, &va, 0x201f0000, 32, &ops)
           == A610_MAP_READY);
    m.sync = false;
    assert(a610_buffer_batch_begin(&batch, &pt, &va, &ops,
                                   0x201f0000, staged, 32, true));
    for (unsigned i = 0; i < 32; ++i)
        assert(a610_buffer_batch_add(&batch, 0x201f0000 + 4096ull * i, phys[i]));
    assert(a610_buffer_batch_commit(&batch)
           == A610_MAP_POISONED);
    assert(batch.poisoned && !batch.committed);
    assert(a610_buffer_batch_commit(&batch) == A610_MAP_DENIED);
    assert(l3a[496] == (phys[0] | 0xec3) && m.syncs == 5);
    puts("PASS a610_map_live: cross-table, atomic batch, denial, fence, poisoned retention");
    return 0;
}
