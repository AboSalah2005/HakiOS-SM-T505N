#include "a610_ring.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    uint32_t ring[32] = {0}, plan[] = {1, 2, 3, 4, 5, 6};
    unsigned end = 99;
    assert(a610_ring_stage(ring, 32, 3, plan, 6, &end));
    assert(end == 9 && ring[3] == 1 && ring[8] == 6);
    assert(a610_ring_stage(ring, 32, 29, plan, 6, &end));
    assert(end == 6 && ring[0] == 1 && ring[5] == 6);
    assert(((ring[29] >> 16) & 0x7fu) == 0x10 &&
           (ring[29] & 0x7fffu) == 2);
    assert(ring[30] == 0 && ring[31] == 0);
    assert(!a610_ring_stage(ring, 32, 32, plan, 6, &end));
    assert(!a610_ring_stage(ring, 32, 0, plan, 32, &end));
    puts("PASS a610_ring: contiguous and wrapped CP plans");
    return 0;
}
