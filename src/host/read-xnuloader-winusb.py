"""Read one log or screenshot from the gta4l loader in a single WinUSB session."""
import argparse
import ctypes as c
import time
from pathlib import Path

DEVICE = r"\\?\USB#VID_18D1&PID_D00D#xnuloader#{dee824ef-729b-4a0e-9c14-b7117d33a817}"
H, U, B, P = c.c_void_p, c.c_uint32, c.c_ubyte, c.c_void_p
usb = c.WinDLL("winusb", use_last_error=True)
kernel = c.WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = [c.c_wchar_p, U, U, P, U, U, H]
kernel.CreateFileW.restype = H
kernel.CloseHandle.argtypes = [H]
usb.WinUsb_Initialize.argtypes = [H, c.POINTER(H)]
usb.WinUsb_Free.argtypes = [H]
usb.WinUsb_SetPipePolicy.argtypes = [H, B, U, U, P]
usb.WinUsb_FlushPipe.argtypes = [H, B]
for fn in (usb.WinUsb_ReadPipe, usb.WinUsb_WritePipe):
    fn.argtypes = [H, B, P, U, c.POINTER(U), P]


def check(ok):
    if not ok:
        raise c.WinError(c.get_last_error())


def read(handle, size):
    buf, count = c.create_string_buffer(size), U()
    check(usb.WinUsb_ReadPipe(handle, 0x81, buf, size, c.byref(count), None))
    if count.value == 0:
        raise IOError("empty USB packet")
    return buf.raw[:count.value]


def command(handle, cmd, prefix=b"OKAY"):
    # The loader copies up to 127 bytes and interprets the command as a C string.
    packet = cmd.ljust(64, b"\0")
    count = U()
    check(usb.WinUsb_WritePipe(handle, 1, packet, len(packet), c.byref(count), None))
    if count.value != len(packet):
        raise IOError("short USB write")
    reply = read(handle, 64)
    print(cmd, reply[:64], flush=True)
    if not reply.startswith(prefix):
        raise IOError("unexpected Fastboot reply")
    return reply[4:]


def capture(handle, mode, *, direct_log=False):
    if direct_log and mode != "log":
        raise ValueError("Direct read is for logs only")
    timeout = U(12000 if direct_log else 3500)
    for ep in (1, 0x81):
        check(usb.WinUsb_SetPipePolicy(handle, ep, 3, 4, c.byref(timeout)))
    if not direct_log:
        if command(handle, b"getvar:board") != b"gta4l":
            raise IOError("board not confirmed")
        result = command(handle, b"getvar:result")
        if not result:
            raise IOError("empty loader state")
    if mode == "screen":
        command(handle, b"oem screenshot")
        if command(handle, b"getvar:screen") != b"1200 2000 4800":
            raise IOError("unexpected geometry")
    else:
        command(handle, b"oem log")
        if direct_log:
            time.sleep(0.15)
    header = command(handle, b"upload", b"DATA")
    size = int(header, 16)
    if len(header) != 8 or not 0 < size <= 16777216 or (mode == "screen" and size != 9600000):
        raise IOError("unexpected upload size")
    data = bytearray()
    while len(data) < size:
        data.extend(read(handle, min(1048576, size - len(data))))
    if read(handle, 64) != b"OKAY":
        raise IOError("incomplete transfer")
    if mode == "log" and b"XNULOADER" not in data:
        raise IOError("unexpected log content")
    return data


_lost_sync = False


def resync(handle):
    # Only our exclusive, read-only viewer session. Never replay a download or OEM action.
    for ep in (1, 0x81):
        check(usb.WinUsb_SetPipePolicy(handle, ep, 3, 4, c.byref(U(3500))))
    check(usb.WinUsb_FlushPipe(handle, 0x81))
    if (command(handle, b"getvar:board") != b"gta4l" or
            command(handle, b"getvar:product") != b"xnuloader"):
        raise IOError("USB replies out of sequence")


def snapshot(mode, *, direct_log=False):
    global _lost_sync
    if mode not in ("log", "screen"):
        raise ValueError("unknown capture mode")
    device = kernel.CreateFileW(DEVICE, 0xc0000000, 0, None, 3, 0x40000000, None)
    check(device != H(-1).value)
    handle = H()
    try:
        check(usb.WinUsb_Initialize(device, c.byref(handle)))
        if _lost_sync:
            resync(handle)
        data = capture(handle, mode, direct_log=direct_log)
        _lost_sync = False
        return data
    except OSError:
        if handle.value:
            _lost_sync = True
        raise
    finally:
        if handle.value:
            usb.WinUsb_Free(handle)
        kernel.CloseHandle(device)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["log", "screen"])
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = snapshot(args.mode)
    with args.output.open("xb") as out:
        out.write(data)
    print(args.output, len(data))


if __name__ == "__main__":
    main()
