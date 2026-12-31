#pragma once
#include <stdint.h>

/* Preserve the board's observed bit 27 and implementation-defined bit 12
 * verbatim. The 2026-12-25 warm-boot capture has the same invalid SMR and
 * FAULT type as the prior accepted boot, but S2CR0 = 0x210273ff. The
 * surrounding attach path still requires the exact SMMU IDs, idle bank,
 * invalid stream, successful PAS setup and byte-for-byte readback.
 * No unknown route word is admitted. The ARM SMMUv2
 * routing fields changed here are PRIVCFG[25:24], TYPE[17:16], and
 * CBNDX[7:0]. Accept only the two exact cold FAULT snapshots seen in
 * the model and on gta4l; never turn a different route into a match. */
static inline int r31_cold_route(uint32_t old) {
 uint32_t fixed=old&~0x03000000u;
 return fixed==0x200263ffu||fixed==0x280263ffu||fixed==0x200273ffu;
}

static inline uint32_t r31_cb0_route(uint32_t old) {
 return (old&(0x08000000u|0x00001000u))|0x20006300u;
}
