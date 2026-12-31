"""Compile the exact XNU activation error path in isolation on a build host."""
from pathlib import Path
import sys, subprocess, tempfile

src = (Path(sys.argv[1]) / "bsd/kern/kern_exec.c").read_text()
start = src.index("/* The activation path is still owned")
end = src.index("bad_notrans:", start)
assert src.index("execargs_free(imgp);", end) < src.index("hk_activation_failed = error")
assert src.count("!hk_activation_failed &&") == 2
assert 'TUNABLE_STR(exec_deny_names, 128, "exec_deny", "PerfPowerServices")' in src
code = r"""
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include <assert.h>
struct image_params {const char *ip_strings;};
static int hits;
static char received[256];
#define proc_best_name(p) "launchd"
#define kauth_getuid() 501
#define exec_failure_logged() true
static void loader_log_line(const char *s) {++hits; strcpy(received,s);}
static int activation(int error, struct image_params *imgp) {
""" + src[start:end] + r"""
    imgp->ip_strings=NULL;
    return error;
}
int main(void) {
    char longpath[1024];
    memset(longpath,'A',sizeof(longpath)-1);
    longpath[sizeof(longpath)-1]=0;
    struct image_params img={"/usr/bin/test"};
    assert(activation(EPERM,&img)==EPERM && !img.ip_strings && hits==1);
    assert(strstr(received,"uid 501 caller launchd target /usr/bin/test"));
    assert(activation(EPERM,&img)==EPERM && hits==1);
    img.ip_strings=longpath;
    assert(activation(EACCES,&img)==EACCES && hits==2 && strlen(received)<255);
    img.ip_strings=longpath;
    assert(activation(0,&img)==0 && hits==2);
    img.ip_strings=longpath;
    assert(activation(ENOENT,&img)==ENOENT && hits==2);
    puts("PASS activation ownership, bounds, errno, success and ENOENT");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/"activation"
    subprocess.run(["cc","-Wall","-Werror","-x","c","-","-o",exe],input=code.encode(),check=True)
    subprocess.run([exe],check=True)
