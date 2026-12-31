/* Bootstrap only. Caller serializes commands, owns DMA and holds power and
 * IOMMU leases through quiescence. A failed operation quarantines the queue.
 * Never release mapped pages based on a failed wait. */
#include "../R4E/a610.h"
#include "../R4E/command.h"
enum phase610 { DETACHED610, CONFIGURED610, INIT610, READY610, VERIFIED610, QUARANTINE610 };
struct q610 {
    enum phase610 phase;
    uint32_t *ring;
    volatile uint32_t *scratch;
    void *ctx;
    bool (*owned)(void *); /* powered, identified, mapped, authenticated */
    bool (*sample)(void *,uint32_t *,uint32_t *,uint32_t *,uint32_t *); /* read,write,status,combined faults */
    bool (*sync)(void *,volatile uint32_t *,unsigned);
    bool (*publish)(void *,unsigned);
    bool (*delay)(void *);
};
bool a610_verify_execution(struct q610 *,uint32_t);
