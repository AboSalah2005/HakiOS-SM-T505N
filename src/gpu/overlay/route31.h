#pragma once
#include <stdint.h>

/* Preserve the board's observed bit 27 verbatim. The ARM SMMUv2
 * routing fields changed here are PRIVCFG[25:24], TYPE[17:16], and
 * CBNDX[7:0]. Accept only the two exact cold FAULT snapshots seen in
 * the model and on gta4l; never turn a different route into a match. */
static inline int r31_cold_route(uint32_t old) {
 uint32_t fixed=old&~0x03000000u;
 return fixed==0x200263ffu||fixed==0x280263ffu;
}

static inline uint32_t r31_cb0_route(uint32_t old) {
 return (old&0x08000000u)|0x20006300u;
}
