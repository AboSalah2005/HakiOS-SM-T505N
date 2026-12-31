"""Regression for driverkitd on HakiOS. Pass the assembled XNU tree and built kernel."""
from pathlib import Path
import re
import subprocess
import sys

root, kernel = map(Path, sys.argv[1:])
source = (root / 'libkern/c++/OSKext.cpp').read_text()
guards = re.findall(r'if \(!iokitDaemonAvailable\(\)\) \{\n#if defined\(ARM64_BOARD_CONFIG_BCM2837\).*?\n#endif\n\s*\}', source, re.S)
assert len(guards) == 2
assert 'goto finish;' in guards[0] and 'return kOSKextReturnDisabled;' in guards[1]
assert 'IORecursiveLockUnlock(sKextLock)' in source.split(guards[0], 1)[1].split('finish:', 1)[1].split('return result;', 1)[0]
code = """
#include <cassert>
#define kIOKitDaemonName "driverkitd"
bool available;
bool iokitDaemonAvailable() {return available;}
void panic(const char*) { throw 1; }
enum { kOSKextReturnDisabled=17 };
bool cleaned=false;
int manage() { int result=0;
""" + guards[0] + """
return 1;
finish: cleaned=true; return result; }
int launch() {
""" + guards[1] + """
return 1; }
int main(){
 available=true;
 assert(manage()==1 && launch()==1 && !cleaned);
 available=false;
#ifdef ARM64_BOARD_CONFIG_BCM2837
 assert(manage()==17 && cleaned && launch()==17);
#else
 int n=0;
 try {manage();} catch(int) { n++; }
 try {launch();} catch(int) { n++; }
 assert(n==2);
#endif
}
"""
import tempfile
with tempfile.TemporaryDirectory() as directory:
    exe=Path(directory)/"test"
    for opts in ([], ["-DARM64_BOARD_CONFIG_BCM2837"]):
        subprocess.run(["c++", "-std=c++17", *opts, "-x", "c++", "-", "-o", exe], input=code, text=True, check=True)
        subprocess.run([exe], check=True)
assert b"Received unexpected request in environment where " not in kernel.read_bytes()
print("PASS: both unavailable paths, cleanup, available paths, upstream behavior, final kernel")
