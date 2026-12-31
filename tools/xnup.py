"""XNUP container reader and writer."""
import struct
MAGIC = 0x50554E58

def parse(blob: bytes):
    if len(blob) < 32 or struct.unpack_from("<II", blob) != (MAGIC, len(blob) - 8):
        raise ValueError("invalid XNUP header/length")
    entries = []
    off = 8
    while off + 24 <= len(blob):
        name_raw, size, flags = struct.unpack_from("<16sII", blob, off)
        if name_raw == bytes(16):
            if any(blob[off:off+24]) or off + 24 != len(blob):
                raise ValueError("invalid XNUP terminator")
            return entries
        end = off + 24 + size
        padded = off + 24 + ((size + 15) & ~15)
        if padded > len(blob) or any(blob[end:padded]):
            raise ValueError("invalid entry size/padding")
        name = name_raw.split(b"\0", 1)[0].decode("ascii")
        entries.append((name, flags, blob[off+24:end]))
        off = padded
    raise ValueError("missing XNUP terminator")

def pack(entries):
    body = bytearray()
    for name, flags, data in entries:
        body += struct.pack("<16sII", name.encode("ascii"), len(data), flags)
        body += data + bytes(-len(data) % 16)
    body += bytes(24)
    return struct.pack("<II", MAGIC, len(body)) + body
