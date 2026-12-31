#!/usr/bin/env bash
# Build only. Never install this output automatically.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .local
test -s .local/include/identity.h || { echo "Supply .local/include/identity.h first" >&2; exit 1; }
clang --target=aarch64-unknown-windows -ffreestanding -fno-builtin -fno-stack-protector \
  -fshort-wchar -mgeneral-regs-only -O1 -Isrc/board -Isrc/loader -I.local/include \
  -DPAYLOAD_BASE=0x74000000ULL -DHAKIOS_DISABLE_PARTITION_WRITES -DHAKIOS_GTA4L_NO_PAN_UAO \
  -c src/loader/auto.c -o .local/auto.obj
for base in A1000000 78000000; do
  lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib /base:0x"$base" /Brepro \
    /out:.local/v6M-"$base".efi .local/auto.obj
  sha256sum .local/v6M-"$base".efi
done
