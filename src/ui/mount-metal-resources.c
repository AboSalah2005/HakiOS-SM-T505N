/* RAM-only 24B119 shader resources over the read-only system image. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>

struct resource {
    const char *source;
    const char *target;
    const char *file;
    off_t size;
};

int main(void)
{
    static const struct resource resources[] = {
        {"/hakios/metal-resources/MPSCore.framework",
         "/System/Library/Frameworks/MetalPerformanceShaders.framework/Frameworks/MPSCore.framework",
         "default.metallib", 34982512},
        {"/hakios/metal-resources/MPSImage.framework",
         "/System/Library/Frameworks/MetalPerformanceShaders.framework/Frameworks/MPSImage.framework",
         "default.metallib", 18328388},
        {"/hakios/metal-resources/MPSFunctions.framework",
         "/System/Library/Frameworks/MetalPerformanceShaders.framework/Frameworks/MPSFunctions.framework",
         "default.metallib", 239260},
        {"/hakios/metal-resources/RenderBox.framework",
         "/System/Library/PrivateFrameworks/RenderBox.framework",
         "default.metallib", 1948604},
        {"/hakios/metal-resources/RenderBox.framework",
         "/System/Library/PrivateFrameworks/RenderBox.framework",
         "archive.metallib", 833040},
    };
    struct stat st;
    char path[512];
    for (unsigned i = 0; i < sizeof(resources) / sizeof(resources[0]); i++) {
        const struct resource *r = &resources[i];
        if (i != 4) {
            if (stat(r->source, &st) != 0 || !S_ISDIR(st.st_mode) ||
                stat(r->target, &st) != 0 || !S_ISDIR(st.st_mode)) {
                printf("metal-resources: absent directory %s -> %s: %s\n",
                       r->source, r->target, strerror(errno));
                return 1;
            }
            if (mount("bindfs", r->target, MNT_RDONLY | MNT_UNION, (void *)r->source) != 0) {
                printf("metal-resources: bindfs union %s -> %s failed: %s\n",
                       r->source, r->target, strerror(errno));
                return 2;
            }
        }
        int n = snprintf(path, sizeof(path), "%s/%s", r->target, r->file);
        if (n < 0 || (size_t)n >= sizeof(path) || stat(path, &st) != 0 ||
            !S_ISREG(st.st_mode) || st.st_size != r->size) {
            printf("metal-resources: missing or wrong %s (expected %lld)\n",
                   path, (long long)r->size);
            return 3;
        }
        printf("metal-resources: verified %s %lld bytes\n", path, (long long)st.st_size);
    }
    return 0;
}
