#ifndef GTA4L_ADRENO610_H
#define GTA4L_ADRENO610_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
struct a610_blob { const uint8_t *data; size_t size; };
struct a610_fw {
    struct a610_blob sqe, mdt, zap;
};
struct a610_board {
    uint32_t chip, gmem, highest_bank_bit, irq_spi;
    uint32_t gpu, gpu_size, cc, cc_size, smmu, smmu_size;
    uint32_t carveout, carveout_size;
};
extern const struct a610_board gta4l_a610;
bool a610_bind_fw(uint32_t chip, struct a610_blob sqe_file, struct a610_blob mdt,
                  struct a610_blob zap, struct a610_fw *out);
bool a610_param(uint32_t chip, uint32_t key, uint64_t *out);
bool a610_iova_valid(uint64_t base, uint64_t length);
bool a610_scratch_packet(uint64_t page, uint32_t nonce, uint32_t packet[4]);
struct a610_opp {
    uint32_t speed_bin, index, hz, rpm_level, bus, bus_min, bus_max;
};
const struct a610_opp *a610_boot_opp(uint32_t speed_bin);
enum { A610_PAGES=21, A610_TABLES=4 };
struct a610_boot_space {
    uint64_t table[A610_TABLES][512];
};
bool a610_build_space(struct a610_boot_space *space, const uint64_t *pa, size_t count);
#endif
