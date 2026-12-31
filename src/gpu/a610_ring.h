#ifndef HAKIOS_GTA4L_A610_RING_H
#define HAKIOS_GTA4L_A610_RING_H

#include <stdbool.h>
#include <stdint.h>

/* The caller owns and has sampled an idle CP ring. `plan` is disjoint from
 * `ring`; publication, cache maintenance and fault handling are separate. */
bool a610_ring_stage(uint32_t *ring, unsigned capacity, unsigned from,
                     const uint32_t *plan, unsigned used, unsigned *end);

#endif
