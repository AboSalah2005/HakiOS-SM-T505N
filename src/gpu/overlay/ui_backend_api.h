#ifndef HAKIOS_GTA4L_A610_UI_BACKEND_API_H
#define HAKIOS_GTA4L_A610_UI_BACKEND_API_H

#include <stdbool.h>
#include <stdint.h>

bool gta4l_ui_active(void);
bool gta4l_ui_parameter(uint32_t key, uint64_t *value);
uint64_t gta4l_ui_address(uint64_t size);
void gta4l_ui_address_free(uint64_t address, uint64_t size);
void gta4l_ui_space(uint64_t *used, uint32_t *live, uint64_t *largest,
                    unsigned *holes, unsigned *most, uint64_t *lost,
                    uint32_t *refused);
bool gta4l_ui_map(uint64_t address, uint64_t phys, bool read_only);
int gta4l_ui_mapped(uint64_t address, uint64_t size,
    bool (*owner)(void *, uint64_t, uint64_t), void *owner_ctx);
bool gta4l_ui_unmap(uint64_t address, uint64_t size);
void gta4l_ui_to_memory(void *start, uint64_t size);
uint32_t gta4l_ui_submit(const uint64_t *addresses, const uint32_t *words,
    uint32_t count, uint64_t (*bo_address)(void *, uint32_t),
    void *bo_context, uint32_t bo_count);
bool gta4l_ui_done(uint32_t fence);
uint32_t gta4l_ui_last(void);
void gta4l_ui_worked(uint64_t *microseconds, uint32_t *submissions,
                     uint32_t by[7]);
void gta4l_ui_report(const char *why);
void gta4l_ui_ib(uint64_t ib[2]);
bool gta4l_ui_recover(void);
void gta4l_ui_stop(void);

#endif
