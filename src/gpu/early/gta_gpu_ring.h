/* A610 command ring staging only. Caller serializes producers, publishes the
 * CPU cache lines, checks the live CP/SMMU state, then writes the doorbell. */
#ifndef GTA_GPU_RING_H
#define GTA_GPU_RING_H

#include <stdbool.h>
#include <stdint.h>

enum { GTA_GPU_RING_WORDS = 8192u };

struct gta_gpu_ring {
    uint32_t *words;
    unsigned tail;
    bool attached;
};

static inline bool gta_gpu_ring_attach(struct gta_gpu_ring *ring,
                                        uint32_t *words, unsigned head,
                                        unsigned tail, bool mini_driver_retired) {
    if (!ring || !words || !mini_driver_retired || head >= GTA_GPU_RING_WORDS ||
        tail >= GTA_GPU_RING_WORDS || head != tail) return false;
    *ring = (struct gta_gpu_ring){words, tail, true};
    return true;
}

/* Returns a new tail but never writes MMIO; a failed queue changes no words. */
static inline bool gta_gpu_ring_queue(struct gta_gpu_ring *ring, unsigned head,
                                       const uint32_t *commands, unsigned count,
                                       unsigned *new_tail) {
    if (!ring || !ring->attached || !ring->words || !commands || !new_tail ||
        head >= GTA_GPU_RING_WORDS || !count || count >= GTA_GPU_RING_WORDS ||
        ring->tail >= GTA_GPU_RING_WORDS) return false;
    unsigned pad = ring->tail + count > GTA_GPU_RING_WORDS ?
                   GTA_GPU_RING_WORDS - ring->tail : 0;
    unsigned room = (head + GTA_GPU_RING_WORDS - ring->tail - 1u) &
                    (GTA_GPU_RING_WORDS - 1u);
    if (pad + count > room) return false;
    unsigned tail = ring->tail;
    for (unsigned i = 0; i < pad; ++i)
        ring->words[tail++] = 0x70108000u; /* CP_NOP, no payload */
    tail &= GTA_GPU_RING_WORDS - 1u;
    for (unsigned i = 0; i < count; ++i) {
        ring->words[tail] = commands[i];
        tail = (tail + 1u) & (GTA_GPU_RING_WORDS - 1u);
    }
    ring->tail = tail;
    *new_tail = tail;
    return true;
}

#endif
