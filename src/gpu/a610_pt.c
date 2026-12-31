#include "a610_pt.h"

#ifdef KERNEL
#include <libkern/libkern.h>
#else
#include <string.h>
#endif

static bool slot(const struct a610_pt *pt, uint64_t address,
                 unsigned *table, unsigned *leaf)
{
    if (!pt || !pt->root || address < pt->base ||
        address - pt->base >= pt->size || (address & 4095)) return false;
    uint64_t offset = address - pt->base;
    *table = (unsigned)(offset / A610_PT_SPAN);
    *leaf = (unsigned)((offset % A610_PT_SPAN) / A610_PT_PAGE);
    return *table < pt->count && pt->table[*table] != NULL;
}

bool a610_pt_init(struct a610_pt *pt, uint64_t *root,
                  uint64_t *const *tables, const uint64_t *table_phys,
                  unsigned count, uint64_t base, uint64_t size)
{
    if (!pt || !root || !tables || !table_phys || !count ||
        count > A610_PT_MAX_TABLES || !base ||
        (base & (A610_PT_SPAN - 1)) || !size ||
        size != (uint64_t)count * A610_PT_SPAN ||
        base >= (1ull << 30) || size > (1ull << 30) - base ||
        ((uintptr_t)root & 4095)) return false;

    unsigned first = (unsigned)(base / A610_PT_SPAN);
    if (first + count > A610_PT_ENTRIES) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (!tables[i] || tables[i] == root ||
            ((uintptr_t)tables[i] & 4095) ||
            !table_phys[i] || (table_phys[i] & 4095) ||
            table_phys[i] >= (1ull << 32) || root[first + i]) return false;
        for (unsigned j = 0; j < A610_PT_ENTRIES; ++j)
            if (tables[i][j]) return false;
        for (unsigned j = 0; j < i; ++j)
            if (tables[i] == tables[j] || table_phys[i] == table_phys[j])
                return false;
    }
    memset(pt, 0, sizeof(*pt));
    pt->root = root;
    pt->base = base;
    pt->size = size;
    pt->count = count;
    for (unsigned i = 0; i < count; ++i) {
        pt->table[i] = tables[i];
        pt->table_phys[i] = table_phys[i];
    }
    return true;
}

bool a610_pt_publish_root(struct a610_pt *pt)
{
    if (!pt || !pt->root || !pt->count) return false;
    unsigned first = (unsigned)(pt->base / A610_PT_SPAN);
    for (unsigned i = 0; i < pt->count; ++i)
        if (pt->root[first + i] || !pt->table[i] ||
            !pt->table_phys[i]) return false;
    for (unsigned i = 0; i < pt->count; ++i)
        pt->root[first + i] = pt->table_phys[i] | 3u;
    return true;
}

bool a610_pt_map_scratch(struct a610_pt *pt, uint64_t phys)
{
    if (!pt || !pt->root || !pt->count || !pt->table[0] ||
        (pt->root[pt->base / A610_PT_SPAN] &&
         pt->root[pt->base / A610_PT_SPAN] !=
             (pt->table_phys[0] | 3u)) ||
        pt->table[0][0] || !phys || (phys & 4095) ||
        phys >= (1ull << 32)) return false;
    /* CP_EVENT_WRITE writes the fence here. Match the proven private
     * scratch leaf (0xe43); 0xec3 is read-only and faults on the write. */
    pt->table[0][0] = phys | 0xe43u;
    return true;
}

bool a610_pt_map(struct a610_pt *pt, const struct a610_va *va,
                 uint64_t address, uint64_t phys, uint64_t flags)
{
    unsigned table, leaf;
    if (!slot(pt, address, &table, &leaf) || !va ||
        !a610_va_contains(va, address, A610_PT_PAGE) || !phys ||
        (phys & 4095) || phys >= (1ull << 32) ||
        (flags != 0xe43 && flags != 0xec3) ||
        pt->table[table][leaf]) return false;
    pt->table[table][leaf] = phys | flags;
    return true;
}

bool a610_pt_unmap(struct a610_pt *pt, const struct a610_va *va,
                   uint64_t address, uint64_t size)
{
    if (!pt || !size || (size & 4095) || !va ||
        !a610_va_contains(va, address, size) ||
        address < pt->base || size > pt->size - (address - pt->base))
        return false;
    for (uint64_t offset = 0; offset < size; offset += A610_PT_PAGE) {
        unsigned table, leaf;
        if (!slot(pt, address + offset, &table, &leaf)) return false;
    }
    for (uint64_t offset = 0; offset < size; offset += A610_PT_PAGE) {
        unsigned table, leaf;
        (void)slot(pt, address + offset, &table, &leaf);
        pt->table[table][leaf] = 0;
    }
    return true;
}

bool a610_pt_is_empty(const struct a610_pt *pt, uint64_t address,
                      uint64_t size)
{
    if (!pt || !size || (size & 4095)) return false;
    for (uint64_t offset = 0; offset < size; offset += A610_PT_PAGE) {
        unsigned table, leaf;
        if (!slot(pt, address + offset, &table, &leaf) ||
            pt->table[table][leaf]) return false;
    }
    return true;
}
