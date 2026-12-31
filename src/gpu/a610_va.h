#ifndef HAKIOS_GTA4L_A610_VA_H
#define HAKIOS_GTA4L_A610_VA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* GPU SMMU uses 4 KiB leaves; 64 KiB runs limit allocator bookkeeping. */
#define A610_VA_GRANULE (64u * 1024u)
#define A610_VA_MAX_SIZE (512u * 1024u * 1024u)
#define A610_VA_MAX_RUNS (A610_VA_MAX_SIZE / A610_VA_GRANULE)
#define A610_VA_MAX_OBJECTS 2048u

struct a610_va_object {
    uint64_t base;
    uint64_t size;
    uint32_t runs;
    uint32_t last_fence;
};

struct a610_va {
    uint64_t base;
    uint64_t size;
    uint32_t count;
    uint8_t occupied[A610_VA_MAX_RUNS];
    struct a610_va_object object[A610_VA_MAX_OBJECTS];
};

bool a610_va_init(struct a610_va *va, uint64_t base, uint64_t size);
uint64_t a610_va_alloc(struct a610_va *va, uint64_t size);
bool a610_va_contains(const struct a610_va *va, uint64_t address, uint64_t size);
bool a610_va_note_fence(struct a610_va *va, uint64_t address, uint32_t fence);
/* Caller must clear page-table leaves and complete SMMU TLBSYNC first. */
bool a610_va_release(struct a610_va *va, uint64_t address, uint64_t size,
                     uint32_t completed_fence, bool tlb_synced);

#endif
