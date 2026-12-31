#include "a610_va.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct a610_va va;
    assert(!a610_va_init(&va, 0, A610_VA_MAX_SIZE));
    assert(!a610_va_init(&va, 0x20001000, A610_VA_MAX_SIZE));
    assert(!a610_va_init(&va, 0xe0010000, A610_VA_MAX_SIZE));
    assert(a610_va_init(&va, 0x20000000, A610_VA_MAX_SIZE));

    uint64_t a = a610_va_alloc(&va, 0x1000);
    uint64_t b = a610_va_alloc(&va, 0x21000);
    assert(a == 0x20000000 && b == 0x20010000);
    assert(a610_va_contains(&va, a, 0x1000));
    assert(!a610_va_contains(&va, a, 0x1001));
    assert(!a610_va_contains(&va, a + 0x1000, 1));
    assert(!a610_va_contains(&va, a + 0x1000, 0x1000));
    assert(!a610_va_contains(&va, b - 1, 2));
    assert(!a610_va_alloc(&va, 0x1001));
    assert(a610_va_note_fence(&va, b + 0x20000, 7));
    assert(!a610_va_note_fence(&va, b, 6));
    assert(!a610_va_release(&va, b, 0x21000, 7, false));
    assert(!a610_va_release(&va, b, 0x21000, 6, true));
    assert(!a610_va_release(&va, b, 0x20000, 7, true));
    assert(a610_va_release(&va, b, 0x21000, 7, true));
    assert(!a610_va_release(&va, b, 0x21000, 7, true));
    assert(a610_va_alloc(&va, 0x21000) == b);

    /* Fill all 512 MiB with 1 MiB objects and verify exhaustion and reuse. */
    assert(a610_va_init(&va, 0x20000000, A610_VA_MAX_SIZE));
    uint64_t items[512];
    for (unsigned i = 0; i < 512; ++i) {
        items[i] = a610_va_alloc(&va, 1u << 20);
        assert(items[i] == 0x20000000ull + ((uint64_t)i << 20));
    }
    assert(a610_va_alloc(&va, 4096) == 0);
    for (unsigned i = 0; i < 512; i += 2)
        assert(a610_va_release(&va, items[i], 1u << 20, 0, true));
    for (unsigned i = 0; i < 512; i += 2)
        assert(a610_va_alloc(&va, 1u << 20) == items[i]);
    assert(a610_va_alloc(&va, 4096) == 0);

    puts("PASS a610_va: range, ownership, fence, exhaustion, reuse");
    return 0;
}
