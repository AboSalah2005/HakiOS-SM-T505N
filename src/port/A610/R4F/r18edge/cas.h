#define gta_registry_update(ptr, prev, next, order, ...) ({ \
    bool committed = false; \
    do { \
        (prev) = os_atomic_load(ptr, order); \
        __VA_ARGS__ \
        committed = os_atomic_cmpxchg(ptr, prev, next, order); \
    } while (!committed); \
    committed; \
})
#define gta_registry_abort() break
