#include "a610_service.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t root[512] __attribute__((aligned(4096)));
static uint64_t table[512] __attribute__((aligned(4096)));

struct mock {
    bool idle, fault_free, sync, complete, owner, submit_ok;
    unsigned published, syncs;
    uint32_t last_packet[10];
    struct a610_service_buffer *published_buffer;
    struct a610_service_buffer *published_target;
};
static bool idle(void *p) { return ((struct mock *)p)->idle; }
static bool fault_free(void *p) { return ((struct mock *)p)->fault_free; }
static bool owned(void *p, uint64_t va, uint64_t pa)
{
    return ((struct mock *)p)->owner &&
        ((va >= 0x20010000 && va < 0x20012000 &&
          pa == 0x99000000 + va - 0x20010000) ||
         (va == 0x20020000 && pa == 0x99002000));
}
static void clean(void *p, const void *a, size_t n)
{ (void)p; assert(a && n == 4096); }
static void barrier(void *p) { (void)p; }
static bool sync_tlb(void *p)
{ struct mock *m = p; ++m->syncs; return m->sync; }
static bool fence_done(void *p, uint64_t va, uint64_t bytes)
{ return ((struct mock *)p)->complete &&
    ((va == 0x20010000 && bytes == 8192) ||
     (va == 0x20020000 && bytes == 4096)); }
static bool submit(void *p, const uint32_t *ring, unsigned n, uint32_t fence)
{
    struct mock *m = p;
    assert(n == 10 && fence == 1);
    assert(m->published_buffer && m->published_buffer->last_fence == fence);
    assert(m->published_target && m->published_target->last_fence == fence);
    memcpy(m->last_packet, ring, sizeof m->last_packet);
    ++m->published;
    return m->submit_ok;
}
static bool done(void *p, uint32_t fence)
{ return ((struct mock *)p)->complete && fence == 1; }

int main(void)
{
    struct a610_pt pt;
    struct a610_va va;
    struct a610_service service;
    struct a610_service_buffer buffer = {0};
    uint64_t *tables[] = {table};
    uint64_t table_phys[] = {0xa1000000};
    uint64_t pages[] = {0x99000000, 0x99001000};
    struct mock m = {.idle=true, .fault_free=true, .sync=true,
                     .owner=true, .submit_ok=true};
    const struct a610_map_live_ops map = {
        &m, idle, fault_free, owned, clean, barrier, sync_tlb, fence_done};
    const struct a610_service_ops hw = {&m, submit, done};
    assert(a610_pt_init(&pt, root, tables, table_phys, 1,
                        0x20000000, A610_PT_SPAN));
    assert(a610_pt_publish_root(&pt));
    assert(a610_pt_map_scratch(&pt, 0xa4000000));
    assert(a610_va_init(&va, 0x20010000,
                        A610_PT_SPAN - A610_VA_GRANULE));
    assert(a610_service_init(&service, &pt, &va, &map, &hw, 0x20000000));
    assert(a610_service_reserve(&service, &buffer, 8192));
    uint64_t first_address = buffer.address;
    assert(!a610_service_reserve(&service, &buffer, 8192));
    assert(buffer.address == first_address);
    m.owner = false;
    assert(a610_service_map(&service, &buffer, pages, 2, false,
                            owned, &m) ==
           A610_MAP_DENIED && table[16] == 0);
    m.owner = true;
    assert(a610_service_map(&service, &buffer, pages, 2, false,
                            owned, &m) ==
           A610_MAP_READY && table[16] == (pages[0] | 0xe43));
    struct a610_service_buffer target = {0};
    uint64_t target_page[] = {0x99002000};
    assert(a610_service_reserve(&service, &target, 4096));
    assert(target.address == 0x20020000);
    assert(a610_service_map(&service, &target, target_page, 1, false,
                            owned, &m) == A610_MAP_READY);
    uint64_t ib = buffer.address;
    uint32_t words = 2;
    struct a610_service_buffer *bos[] = {&buffer, &target};
    m.published_buffer = &buffer;
    m.published_target = &target;
    assert(a610_service_submit(&service, &ib, &words, 1, NULL, 0) == 0);
    assert(a610_service_submit(&service, &ib, &words, 1, bos, 2) == 1);
    assert(m.published == 1 && m.last_packet[1] == ib &&
           m.last_packet[9] == 1);
    assert(!a610_service_done(&service, 1));
    assert(a610_service_release(&service, &buffer) == A610_MAP_DENIED);
    assert(a610_service_release(&service, &target) == A610_MAP_DENIED);
    assert(table[16] != 0);
    m.complete = true;
    assert(a610_service_done(&service, 1));
    assert(a610_service_release(&service, &buffer) == A610_MAP_READY);
    assert(a610_service_release(&service, &target) == A610_MAP_READY);
    assert(!buffer.address && !target.address && table[16] == 0 && m.syncs == 4);
    assert(a610_service_reserve(&service, &buffer, 8192));
    struct a610_service_buffer never_published = {0};
    assert(a610_service_reserve(&service, &never_published, 4096));
    m.complete = false;
    m.sync = false;
    assert(a610_service_map(&service, &buffer, pages, 2, true,
                            owned, &m) ==
           A610_MAP_POISONED);
    assert(service.poisoned && buffer.poisoned && table[16] != 0);
    assert(a610_service_release(&service, &buffer) == A610_MAP_DENIED);
    assert(a610_service_release(&service, &never_published) == A610_MAP_READY);
    puts("PASS a610_service: owned buffer, real fence gate, SMMU quarantine");
    return 0;
}
