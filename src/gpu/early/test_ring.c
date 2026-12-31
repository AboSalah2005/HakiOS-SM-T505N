#include "gta_gpu_ring.h"
#include <assert.h>
#include <stdio.h>

static uint32_t words[GTA_GPU_RING_WORDS];
static uint32_t oversized_packet[8186];

int main(void) {
    struct gta_gpu_ring ring = {0};
    uint32_t packet[4] = {0x70bf8003, 0x20000000, 0, 16};
    unsigned tail = 0;
    assert(!gta_gpu_ring_attach(&ring, words, 19, 19, false));
    assert(!gta_gpu_ring_attach(&ring, words, 19, 20, true));
    assert(gta_gpu_ring_attach(&ring, words, 19, 19, true));
    assert(gta_gpu_ring_queue(&ring, 19, packet, 4, &tail));
    assert(tail == 23 && words[19] == packet[0] && words[22] == packet[3]);
    assert(!gta_gpu_ring_queue(&ring, GTA_GPU_RING_WORDS, packet, 4, &tail));

    assert(gta_gpu_ring_attach(&ring, words, 8190, 8190, true));
    words[8190] = words[8191] = 0;
    assert(!gta_gpu_ring_queue(&ring, 8191, packet, 4, &tail));
    assert(words[8190] == 0 && words[8191] == 0 && ring.tail == 8190);
    assert(gta_gpu_ring_queue(&ring, 8190, packet, 4, &tail));
    assert(tail == 4 && words[8190] == 0x70108000u &&
           words[8191] == 0x70108000u && words[0] == packet[0] &&
           words[3] == packet[3]);
    assert(!gta_gpu_ring_queue(&ring, 8190, oversized_packet, 8186, &tail));
    assert(ring.tail == 4 && words[0] == packet[0]);
    puts("PASS A610 8192-word ring ownership, boundary padding, atomic rejection and wrap");
    return 0;
}
