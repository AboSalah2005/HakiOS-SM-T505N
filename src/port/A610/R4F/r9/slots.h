/* The first 16 records share a bounded reservation. Once full, all CPUs
 * only read the cache line. No clock, lock or allocation in steady state. */
static uint32_t hk_user_faults __attribute__((aligned(128)));
static inline bool hk_take_slot(void)
{
    uint32_t n = os_atomic_load(&hk_user_faults, relaxed);
    while (__builtin_expect(n < 16, 0)) {
        if (os_atomic_cmpxchg(&hk_user_faults, n, n + 1, relaxed)) {
            return true;
        }
        n = os_atomic_load(&hk_user_faults, relaxed);
    }
    return false;
}
