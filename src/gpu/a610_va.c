#include "a610_va.h"

#ifdef KERNEL
#include <libkern/libkern.h>
#else
#include <string.h>
#endif

static struct a610_va_object *find_object(struct a610_va *va, uint64_t address,
                                           uint64_t size)
{
    if (!va || !size) return NULL;
    for (unsigned i = 0; i < A610_VA_MAX_OBJECTS; ++i) {
        struct a610_va_object *obj = &va->object[i];
        if (!obj->base || address < obj->base || address - obj->base >= obj->size)
            continue;
        if (size <= obj->size - (address - obj->base)) return obj;
    }
    return NULL;
}

bool a610_va_init(struct a610_va *va, uint64_t base, uint64_t size)
{
    if (!va || !base || (base & (A610_VA_GRANULE - 1)) || !size ||
        (size & (A610_VA_GRANULE - 1)) || size > A610_VA_MAX_SIZE ||
        base >= (1ull << 32) || size > (1ull << 32) - base)
        return false;
    memset(va, 0, sizeof(*va));
    va->base = base;
    va->size = size;
    va->count = (uint32_t)(size / A610_VA_GRANULE);
    return true;
}

uint64_t a610_va_alloc(struct a610_va *va, uint64_t size)
{
    if (!va || !va->count || !size || (size & 4095) || size > va->size)
        return 0;
    uint64_t rounded = (size + A610_VA_GRANULE - 1) &
                       ~(uint64_t)(A610_VA_GRANULE - 1);
    unsigned need = (unsigned)(rounded / A610_VA_GRANULE);
    unsigned slot = A610_VA_MAX_OBJECTS;
    for (unsigned i = 0; i < A610_VA_MAX_OBJECTS; ++i)
        if (!va->object[i].base) { slot = i; break; }
    if (slot == A610_VA_MAX_OBJECTS) return 0;
    unsigned run = 0;
    for (unsigned i = 0; i < va->count; ++i) {
        run = va->occupied[i] ? 0 : run + 1;
        if (run != need) continue;
        unsigned first = i + 1 - need;
        for (unsigned j = first; j <= i; ++j) va->occupied[j] = 1;
        struct a610_va_object *obj = &va->object[slot];
        obj->base = va->base + (uint64_t)first * A610_VA_GRANULE;
        obj->size = size;
        obj->runs = need;
        obj->last_fence = 0;
        return obj->base;
    }
    return 0;
}

bool a610_va_contains(const struct a610_va *va, uint64_t address, uint64_t size)
{
    return find_object((struct a610_va *)va, address, size) != NULL;
}

bool a610_va_note_fence(struct a610_va *va, uint64_t address, uint32_t fence)
{
    struct a610_va_object *obj = find_object(va, address, 1);
    if (!obj || !fence || fence < obj->last_fence) return false;
    obj->last_fence = fence;
    return true;
}

bool a610_va_release(struct a610_va *va, uint64_t address, uint64_t size,
                     uint32_t completed_fence, bool tlb_synced)
{
    struct a610_va_object *obj = find_object(va, address, size);
    if (!obj || obj->base != address || obj->size != size || !tlb_synced ||
        completed_fence < obj->last_fence)
        return false;
    unsigned first = (unsigned)((address - va->base) / A610_VA_GRANULE);
    for (unsigned i = first; i < first + obj->runs; ++i)
        va->occupied[i] = 0;
    memset(obj, 0, sizeof(*obj));
    return true;
}
