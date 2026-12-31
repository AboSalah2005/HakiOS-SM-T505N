#include "queue.h"
/* Sole caller must hold exclusive device, clock, power and address-space
 * leases, with an authenticated SQE running and an idle initialized ring.
 * owned() also checks the domain and the active translation root. */
struct hw610 {
    volatile uint32_t *regs;
    void *platform;
    bool (*owned)(void *);
    uint32_t (*translation_fault)(void *);
    bool (*dma_sync)(void *,volatile uint32_t *,unsigned);
    bool (*wait_us)(void *,unsigned);
    bool published;
    unsigned old_tail;
};
bool a610_hw_verify(struct q610 *,struct hw610 *,uint32_t);
