#include "a610_submit.h"

static uint32_t type7(unsigned opcode, unsigned count)
{
    return 0x70000000u | (opcode << 16) |
           ((unsigned)!__builtin_parity(opcode) << 23) |
           ((unsigned)!__builtin_parity(count) << 15) | count;
}

static bool mapped_ib(const struct a610_pt *pt, const struct a610_va *va,
                      uint64_t address, uint64_t bytes)
{
    if (!pt || !pt->root || !va || !bytes ||
        !a610_va_contains(va, address, bytes) ||
        address < pt->base || bytes > pt->size - (address - pt->base))
        return false;
    uint64_t first = address & ~(uint64_t)(A610_PT_PAGE - 1);
    uint64_t last = (address + bytes - 1) & ~(uint64_t)(A610_PT_PAGE - 1);
    for (uint64_t page = first; page <= last; page += A610_PT_PAGE) {
        unsigned ti = (unsigned)((page - pt->base) / A610_PT_SPAN);
        unsigned li = (unsigned)((page % A610_PT_SPAN) / A610_PT_PAGE);
        if (ti >= pt->count || !pt->table[ti] ||
            pt->root[page / A610_PT_SPAN] != (pt->table_phys[ti] | 3u) ||
            !(pt->table[ti][li] & 1u)) return false;
    }
    return true;
}

bool a610_submit_plan(const struct a610_pt *pt, const struct a610_va *va,
                      const uint64_t *addresses, const uint32_t *words,
                      unsigned count, uint64_t scratch_va, uint32_t fence,
                      uint32_t *out, unsigned capacity, unsigned *used)
{
    if (!pt || !pt->root || !pt->table[0] || !va || !addresses ||
        !words || !out || !used || !count ||
        count > A610_SUBMIT_MAX_IBS || capacity < 4u * count + 6u ||
        !fence || scratch_va != pt->base ||
        pt->root[scratch_va / A610_PT_SPAN] !=
            (pt->table_phys[0] | 3u) ||
        (pt->table[0][0] & 0xfffu) != 0xe43u) return false;
    for (unsigned i = 0; i < count; ++i) {
        if (!words[i] || words[i] > 0xfffffu || (addresses[i] & 3u) ||
            !mapped_ib(pt, va, addresses[i], (uint64_t)words[i] * 4u))
            return false;
    }
    unsigned n = 0;
    for (unsigned i = 0; i < count; ++i) {
        out[n++] = type7(0x3f, 3);
        out[n++] = (uint32_t)addresses[i];
        out[n++] = (uint32_t)(addresses[i] >> 32);
        out[n++] = words[i];
    }
    out[n++] = type7(0x26, 0);
    out[n++] = type7(0x46, 4);
    out[n++] = 0x1d;
    out[n++] = (uint32_t)scratch_va;
    out[n++] = 0;
    out[n++] = fence;
    *used = n;
    return true;
}
