"""Send 24B119 Metal UI, shim and shader resources to v6M from RAM only."""

import argparse
if not __debug__: raise RuntimeError("Requires verified assertions")
import datetime
import hashlib
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[2]
SEND_IO = ROOT / "src/host/read-xnuloader-winusb.py"
LOCAL = ROOT / ".local"
import sys,json,re,time
parser=argparse.ArgumentParser()
action=parser.add_mutually_exclusive_group()
action.add_argument("--check",action="store_true")
action.add_argument("--ram",action="store_true")
parser.add_argument("--resume",action="store_true")
# This sender always requires the verified v6M loader.
a=parser.parse_args()
a.gpu=True
start=b'oem run 61031' if a.gpu else b'oem run'
route=json.loads((ROOT/"evidence/R31N.json").read_text())["build"]
data=(LOCAL/"R31N-A610-Icons-RAM.xnup").read_bytes()
resident=(LOCAL/"R24D-Cache-Resident.bin").read_bytes()
role=".local/captures"
digest=hashlib.sha256(data).hexdigest()
assert route["ram_only"] and not route["persistent_partition_writes"]
assert digest==route["payload"]=="1b2b9f814c6117f1b90a1bf9e2f78fef2f38f7d451f4e52aaf352e141ed18447"
assert hashlib.sha256(resident).hexdigest()=="0674fafe4b1c1c6d08c5ce20665d128eb786bea91010b1d1dc9645b92856c47a"
assert len(resident)==173228032 and len(data)==route["size"]
assert len(data)<0x3f00000 and len(resident)<256<<20
print("RAM verified",digest,len(data),len(resident))
if not a.ram and not a.check:sys.exit(0)
io = runpy.run_path(str(SEND_IO))
kernel, usb, H, U, c, check, command, read = (
    io[key] for key in ("kernel", "usb", "H", "U", "c", "check", "command", "read")
)
device = kernel.CreateFileW(io["DEVICE"], 0xC0000000, 0, None, 3, 0x40000000, None)
check(device != H(-1).value)
handle = H()
try:
    check(usb.WinUsb_Initialize(device, c.byref(handle)))
    timeout = U(15000)
    for endpoint in (1, 0x81):
        check(usb.WinUsb_SetPipePolicy(handle, endpoint, 3, 4, c.byref(timeout)))
    board = command(handle, b"getvar:board")
    result = command(handle, b"getvar:result")
    import time,re
    assert board==b"gta4l" and command(handle,b"getvar:usb-health").startswith(b"v1 ")
    assert result==b'idle' or result.startswith(b'returned ')
    fw=command(handle,b'getvar:r23-bridge')
    if a.gpu:
        assert fw==b'R31Bridge-USB-61031-v6M' and command(handle,b'getvar:r31-abi')==b'R31-UI-6'
    else:
        assert fw==b'R23Bridge-USB-61023-v5'
        print('R31 RAM on v5: no GPU lease; verify CPU/touch/display fallback only.')
    assert command(handle,b'getvar:r24-diag')==b'R27-Fence-private'
    def eligible():
        v=command(handle,b'getvar:r23-power')
        print(datetime.datetime.now().astimezone().isoformat(),v,flush=True)
        match=re.fullmatch(rb'mv=(\d+) temp=(\d+) eligible=1',v)
        return match and 3600<=int(match[1])<=5000 and 10<=int(match[2])<=35
    if not eligible():sys.exit(3)
    if not a.ram:sys.exit(0)
    archive=ROOT/role/datetime.datetime.now().strftime('run-%Y%m%d-%H%M%S')
    archive.mkdir(parents=True)
    (archive/'payload.sha256').write_text(digest)
    if not a.resume:
        command(handle,b'oem memmap')
        (archive/'preflight.raw').write_bytes(io['capture'](handle,'log',direct_log=True))

    def transfer(data):
        room=int(command(handle,b"getvar:max-download-size"),16)
        if room<len(data): raise ValueError('insufficient space')
        announced = command(handle, b"download:%08x" % len(data), b"DATA")
        if len(announced) != 8 or int(announced, 16) != len(data):
            raise RuntimeError("Loader rejected payload length")
        for offset in range(0, len(data), 65536):
            block = data[offset:offset + 65536]
            count = U()
            try:
                check(usb.WinUsb_WritePipe(handle, 1, block, len(block), c.byref(count), None))
            except OSError as exc:
                raise RuntimeError(f"USB stopped at offset {offset}; do not retry this transfer") from exc
            if count.value != len(block):
                raise RuntimeError(f"Short USB write at offset {offset}; do not retry this transfer")
            if offset % 4194304 == 0:
                print("sent", offset, "of", len(data), flush=True)
        if read(handle, 64) != b"OKAY":
            raise RuntimeError("Loader did not confirm payload; not running it")

    def resident_length():
        import zlib
        command(handle,b'oem ramdisk crc')
        command(handle,b'oem log')
        n=int(command(handle,b'upload',b'DATA'),16)
        assert 0<n<4096
        b=bytearray()
        while len(b)<n:
            packet=read(handle,n-len(b))
            if not packet:raise IOError('empty CRC')
            b.extend(packet)
        assert read(handle,64)==b'OKAY'
        (archive/'crc-response.raw').write_bytes(b)
        print('resident CRC reply',repr(bytes(b[:512])),flush=True)
        lines=[l.strip() for l in b.splitlines() if b'ramdisk crc' in l]
        size=re.fullmatch(rb'ramdisk crc: (\d+) bytes at (?:0x)?([0-9a-fA-F]+)',lines[0])
        assert size
        done=int(size[1])
        if done==0:
            assert len(lines)==1 and int(size[2],16)==0x8000000
            print('Resident is empty; send verified image from byte zero',flush=True)
            return 0
        assert len(lines)==2
        hit=re.fullmatch(rb'ramdisk crc 0: (?:0x)?([0-9a-fA-F]+)',lines[1])
        assert 0<done<=len(resident) and hit and int(hit[1],16)==zlib.crc32(resident[:done])
        assert done==len(resident) or done%(32<<20)==0
        print('Verified resident prefix',done,flush=True)
        (archive/('crc-%d.log'%done)).write_bytes(b)
        return done
    off=resident_length() if a.resume else 0
    while off<len(resident):
        if not eligible():sys.exit(3)
        command(handle,b"oem ramdisk append" if off else b"oem ramdisk")
        end=min(len(resident),off+(32<<20))
        transfer(resident[off:end])
        off=end
        print("resident confirmed",off,flush=True)
    if a.resume:
        command(handle,b'oem memmap')
        command(handle,b'oem log')
        n=int(command(handle,b'upload',b'DATA'),16)
        assert 0<n<65536
        allocation=bytearray()
        while len(allocation)<n:
            allocation.extend(read(handle,n-len(allocation)))
        assert read(handle,64)==b'OKAY'
        allocation=bytes(allocation)
        safe_map=(b'80000000 - 92000000  type 7' in allocation and
                  b'92000000 - 100000000  type 2' in allocation)
    else:
        command(handle,b'oem log')
        n=int(command(handle,b'upload',b'DATA'),16)
        assert 0<n<65536
        raw=bytearray()
        while len(raw)<n:
            raw.extend(read(handle,n-len(raw)))
        assert read(handle,64)==b'OKAY'
        allocation=bytes(raw)
        window=re.search(rb'phys window ([0-9a-f]+) size ([0-9a-f]+), claim status 0',allocation)
        dma=re.search(rb'low DMA memory ([0-9a-f]+)',allocation)
        safe_map=(window is not None and dma is not None and
                  int(window[1],16)==0x9a000000 and int(window[2],16)==0x66000000 and
                  0x80000000<=int(dma[1],16)<=0x92000000)
    (archive/'allocation.raw').write_bytes(allocation)
    if not safe_map:
        raise RuntimeError('GPU-safe memory window not observed; kernel will not run')
    assert resident_length()==len(resident)

    if not eligible():sys.exit(3)
    transfer(data)
    print("payload confirmed",len(data),digest,flush=True)
    if not eligible():sys.exit(3)
    final_state=command(handle,b'getvar:result')
    assert final_state==b'idle' or final_state.startswith(b'returned ')
    command(handle,start)
    print("RAM run acknowledged",datetime.datetime.now().astimezone().isoformat(),flush=True)
    time.sleep(3)
    status=command(handle,b'getvar:result')
    raw=io['capture'](handle,'log',direct_log=True)
    (archive/'000.raw').write_bytes(raw)
    print(status,"Verify h24 and UI separately.")
    sys.exit(0 if status.startswith(b"running") else 6)
finally:
    if handle.value:
        usb.WinUsb_Free(handle)
    kernel.CloseHandle(device)
