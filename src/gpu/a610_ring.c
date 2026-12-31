#include "a610_ring.h"
#include <string.h>

static uint32_t nop(unsigned count)
{
    unsigned opcode = 0x10;
    return 0x70000000u | (opcode << 16) |
           ((unsigned)!__builtin_parity(opcode) << 23) |
           ((unsigned)!__builtin_parity(count) << 15) | count;
}

bool a610_ring_stage(uint32_t *ring, unsigned capacity, unsigned from,
                     const uint32_t *plan, unsigned used, unsigned *end)
{
    if (!ring || !plan || !end || capacity < 2 || from >= capacity ||
        !used || used >= capacity || used > 0x7fffu) return false;
    unsigned tail = capacity - from;
    if (used > tail) {
        if (tail > 0x8000u) return false;
        ring[from] = nop(tail - 1);
        memset(ring + from + 1, 0, (tail - 1) * sizeof *ring);
        memcpy(ring, plan, used * sizeof *ring);
        *end = used;
    } else {
        memcpy(ring + from, plan, used * sizeof *ring);
        *end = (from + used) % capacity;
    }
    return true;
}
