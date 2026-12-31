#include "a610_pt_live.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t root[512] __attribute__((aligned(4096)));
static uint64_t l3a[512] __attribute__((aligned(4096)));
static uint64_t l3b[512] __attribute__((aligned(4096)));
struct mock { unsigned cleans, barriers, syncs; bool idle, sync, fault; };
static bool idle(void *p) { return ((struct mock *)p)->idle; }
static void clean(void *p, const void *a, size_t n)
{ assert(a && n); ++((struct mock *)p)->cleans; }
static void barrier(void *p) { ++((struct mock *)p)->barriers; }
static bool sync(void *p)
{ ++((struct mock *)p)->syncs; return ((struct mock *)p)->sync; }
static bool fault(void *p) { return ((struct mock *)p)->fault; }

int main(void)
{
    struct a610_pt pt;
    uint64_t *tables[] = { l3a, l3b };
    const uint64_t phys[] = { 0xa1000000, 0xa1001000 };
    struct mock m = { .idle = false, .sync = true, .fault = true };
    const struct a610_pt_live_ops ops = { &m, idle, clean, barrier, sync, fault };
    assert(a610_pt_init(&pt, root, tables, phys, 2, 0x20000000,
                        2 * A610_PT_SPAN));
    assert(a610_pt_publish_live(&pt, &ops) == A610_PT_DENIED);
    assert(root[256] == 0 && m.cleans == 0);
    m.idle = true;
    assert(a610_pt_publish_live(&pt, &ops) == A610_PT_READY);
    assert(root[256] == (phys[0] | 3u) &&
           root[257] == (phys[1] | 3u));
    assert(m.cleans == 3 && m.barriers == 2 && m.syncs == 1);
    assert(a610_pt_publish_live(&pt, &ops) == A610_PT_DENIED);

    memset(root, 0, sizeof root);
    memset(&m, 0, sizeof m);
    m.idle = true; m.fault = true; m.sync = false;
    assert(a610_pt_init(&pt, root, tables, phys, 2, 0x20000000,
                        2 * A610_PT_SPAN));
    assert(a610_pt_publish_live(&pt, &ops) == A610_PT_POISONED);
    assert(root[256] == (phys[0] | 3u) && m.syncs == 1);
    puts("PASS a610_pt_live: denial, publication order, poisoned retention");
    return 0;
}
