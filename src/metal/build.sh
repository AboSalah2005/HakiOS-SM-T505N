#!/bin/bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${METAL_TREE:?Set METAL_TREE}
BUILD=$ROOT/components/metal/build/metal-linux
SDK=${IOS_SDK:?Set IOS_SDK}
OUT="$HERE/../../.local/HakiosMetal.bundle/HakiosMetal"
mkdir -p "$HERE/../../.local/HakiosMetal.bundle"
/usr/lib/llvm-20/bin/clang -target arm64-apple-ios16.0 -isysroot "$SDK" -O1 \
  -fuse-ld=lld -Wl,-fixup_chains -bundle \
  -framework Foundation -framework IOKit -framework Metal -framework IOSurface -lobjc \
  -I "$BUILD" -iquote "$ROOT/components/metal/src" \
  -o "$OUT" "$HERE/metal_driver.m" "$ROOT/userland/userland/src/drawable.m"
cp "$ROOT/components/metal/src/metal_plugin.plist" "$HERE/../../.local/HakiosMetal.bundle/Info.plist"
python3 - "$OUT" <<'PY'
import struct,sys
with open(sys.argv[1],'r+b') as f:
    magic, cpu = struct.unpack('<II',f.read(8))
    assert magic==0xfeedfacf and cpu==0x0100000c
    f.write(struct.pack('<I',0x80000002))
PY
"${LDID:-ldid}" -S "$OUT"
file "$OUT"
sha256sum "$OUT"
