#ifndef HAKIOS_GTA4L_A610_PT_LIVE_H
#define HAKIOS_GTA4L_A610_PT_LIVE_H

#include "a610_pt.h"

/* The caller must exclude both the private display stream and all general
 * command producers for the entire call. An ambiguous post-publication
 * failure poisons the mapping: keep every backing page pinned, stop the
 * GPU, and never reuse the VA until a verified teardown/reset. */
struct a610_pt_live_ops {
    void *ctx;
    bool (*owned_idle)(void *ctx);
    void (*clean)(void *ctx, const void *address, size_t bytes);
    void (*barrier)(void *ctx);
    bool (*tlb_sync)(void *ctx);
    bool (*fault_free)(void *ctx);
};

enum a610_pt_live_result {
    A610_PT_DENIED = 0,
    A610_PT_READY = 1,
    A610_PT_POISONED = -1
};

enum a610_pt_live_result a610_pt_publish_live(
    struct a610_pt *pt, const struct a610_pt_live_ops *ops);

#endif
