"""Exercise the kernel's real row compositor and panel copy against host memory."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / 'drivers/iokit/MiniIOMobileFramebuffer.cpp').read_text()


def section(first, end):
    start = source.index(first)
    return source[start:source.index(end, start)]


code = """
#include <stdint.h>
#include <cstring>
#include <cassert>
static unsigned dim;
unsigned hakios_backlight_dim() { return dim; }
bool scanWaitRows(int,int,uint64_t) { return true; }
bool scanInTime(int,uint64_t) { return true; }
uint8_t *fBackBuffer, *fBase;
uint32_t fColumn[2]={0,1}, fPanelHeight=1, fRowBytes=8, fScanLate, fDiffPixels;
uint32_t fDiffLeft, fDiffRight, fDiffBottom, fDiffTop;
uint16_t fColumnWeight[2]={0,0};
bool fOpaqueGOP, fDiff;
"""
code += section('static inline uint32_t\ndimPixel(', 'static uint32_t\nswapWord(')
code += section('static inline uint32_t\nblend(', '/*\n * Share `share`').replace(
    'IOMobileFramebuffer::drawRows', 'drawRows')
code += """
int main() {
    uint32_t in[2]={0x00112233,0x80553311}, back[2], screen[3]={0,0,0x01234567}, scratch[2];
    fBase=(uint8_t*)screen;
    RowJob j={};
    j.pixels=(uint8_t*)in;
    j.stride=8;
    j.sw=j.cx1=j.px1=2;
    j.sh=j.cy1=j.py1=1;
    for (int mode=0; mode<3; ++mode) for(int buffered=0;buffered<2;++buffered)
    for(int opaque=0;opaque<2;++opaque) for(int overlay=0;overlay<2;++overlay) {
        fOpaqueGOP=opaque;
        fBackBuffer=buffered ? (uint8_t*)back : nullptr;
        j.filter=mode==1;
        j.unscaled=mode==0;
        j.over=overlay;
        screen[0]=screen[1]=back[0]=back[1]=0x45201008;
        drawRows(&j,0,1,scratch);
        dim=256;
        if(buffered) toPanel(fBase,fBackBuffer,8,opaque);
        for(int x=0;x<2;++x) {
            auto composed=overlay ? over(in[x],0x45201008) : in[x];
            assert(screen[x]==(composed | (opaque ? 0xff000000u : 0)));
            if(buffered) assert(back[x]==composed);
        }
        assert(screen[2]==0x01234567);
    }
    for(dim=0;dim<=256;++dim) {
        toPanel(fBase,(uint8_t*)in,8,true);
        assert(screen[0]==(0xff000000u | ((17*dim/256)<<16) | ((34*dim/256)<<8) | (51*dim/256)));
    }
}
"""
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / 'display'
    subprocess.run(['c++', '-std=c++17', '-O2', '-x', 'c++', '-', '-o', binary],
                   input=code, text=True, check=True)
    subprocess.run([binary], check=True)
    print('PASS: 24 composition paths and 257 brightness levels')

# gop wait contract: run actual kernel methods against a deterministic lock/clock.
wait_code = r"""
#include <stdint.h>
#include <cassert>
using IOReturn = int;
enum {kIOReturnSuccess, kIOReturnTimeout, kIOReturnNotReady, kIOReturnIOError,
 SWAP_QUEUE=4, SWAP_ID=0, SWAP_HELD_MS=700, kMillisecondScale=1, THREAD_UNINT=0, THREAD_TIMED_OUT=9};
bool locked, deliver;
unsigned wakes, sleeps;
void IOLockLock(int) { assert(!locked); locked=true; }
void IOLockUnlock(int) { assert(locked); locked=false; }
void IOLockWakeup(int,void*,bool one) { assert(locked && !one); ++wakes; }
void clock_interval_to_deadline(int n,int,uint64_t *d) { *d=n; }
unsigned swapWord(unsigned n,int) { return n; }
struct IOMobileFramebuffer {
 int fSwapLock=0;
 bool fOpaqueGOP=true;
 unsigned fSwap[4]={}, fSwapFirst=3, fSwapsWaiting=0;
""" + section('uint32_t        fGopCopies;', 'void completeGop(uint32_t id, IOReturn status);') + r"""
 void completeGop(uint32_t,IOReturn);
 int IOLockSleepDeadline(int,void*,uint64_t d,int) {
    assert(locked && d==700); ++sleeps;
    if(deliver) { completeGop(42,kIOReturnSuccess); fSwapsWaiting=0; }
    return THREAD_TIMED_OUT;
 }
};
""" + section('void\nIOMobileFramebuffer::completeGop','bool\nIOMobileFramebuffer::swapAvailable') + r"""
int main() {
 IOMobileFramebuffer f{};
 assert(f.waitGop(0)==0 && f.waitGop(42)==kIOReturnNotReady);
 IOLockLock(0);
 for(unsigned n=1;n<=18;n++) f.completeGop(n,0);
 f.completeGop(42,kIOReturnIOError);
 IOLockUnlock(0);
 assert(f.waitGop(1)==kIOReturnNotReady && f.waitGop(42)==kIOReturnIOError);
 f.fSwapsWaiting=2; f.fSwap[0]=42;
 assert(f.waitGop(42)==kIOReturnTimeout && sleeps==1);
 deliver=true;
 assert(f.waitGop(42)==0 && wakes==20 && !locked);
 f.fOpaqueGOP=false;
 assert(f.waitGop(91)==0 && !locked);
}
"""
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / 'completion'
    subprocess.run(['c++','-std=c++17','-O2','-x','c++','-','-o',binary],input=wait_code,text=True,check=True)
    subprocess.run([binary],check=True,timeout=5)
    print('PASS: completion, error, stale ID, queue wrap, reused ID and deadline race')
