/* PID 1 handoff on the 24B119 system image. All aliases live in the
 * read-only APFS mount's in-memory synthetic table, never on the volume. */
#include "mini.h"
#include "appview-list.h"
#define ENOENT 2

static int synth(const char *path) {
    return sysctlbyname("kern.apfs_synthetic", NULL, NULL, path, strlen(path)) == 0;
}

static int install_view(void) {
    struct stat st;
    if (!synth("/HakiOSBootApps")) return 0;
    for (unsigned i = 0; i < APP_COUNT; i++) {
        if (stat(apps[i].info, &st) || st.st_size <= 0 || !synth(apps[i].alias)) {
            printf("appview: unavailable %s errno=%d\n", apps[i].info, errno);
            return 0;
        }
    }
    if (mount("bindfs", "/Applications", MNT_RDONLY, (void *)"/HakiOSBootApps") != 0)
        return 0;
    for (unsigned i = 0; i < APP_COUNT; i++) {
        if (stat(apps[i].info, &st) || st.st_size <= 0) return -1;
    }
    if (stat("/Applications/CarCamera.app/Info.plist", &st) == 0 || errno != ENOENT) return -1;
    return 1;
}

int main(int argc, char **argv, char **envp) {
    (void)argc;
    (void)argv;
    char *launch[] = {"/sbin/launchd.darwin", NULL};
    if (getpid() != 1) return 1;
    int view = install_view();
    printf("appview: selected=%u active=%d errno=%d\n", APP_COUNT, view, errno);
    if (view < 0) {
        /* The view is incomplete. Restore lookup of the original root. */
        if (mini_syscall(159, (long)"/Applications", 0, 0, 0, 0, 0) != 0) {
            printf("appview: cannot unmount incomplete view\n");
            for (;;) usleep(1000000);
        }
    }
    execve(launch[0], launch, envp);
    printf("appview: launchd exec failed errno=%d\n", errno);
    for (;;) usleep(1000000);
}
