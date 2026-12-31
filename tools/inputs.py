"""Generate private build headers from locally supplied, hash-checked inputs.

No firmware, Apple cache bytes, image IDs, or device GPT data are stored here.
All generated files are written below .local/ (which is ignored by Git).
"""
from pathlib import Path
import argparse
import hashlib
import json
import sys
import uuid

ROOT = Path(__file__).resolve().parents[1]
LOCAL = ROOT / ".local"
OUT = LOCAL / "include"
SPEC = json.loads((ROOT / "src/inputs.json").read_text())


def checked_input(name: str) -> bytes:
    data = (LOCAL / (name + ".bin")).read_bytes()
    expected = SPEC[name]
    if [len(data), hashlib.sha256(data).hexdigest()] != expected:
        raise ValueError(f"Input mismatch for {name}; refusing to generate a header")
    return data


def array(name: str, data: bytes) -> str:
    rows = [f"static const unsigned char {name}[]={{"]
    rows.extend(",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32))
    rows.append("};")
    return "\n".join(rows)


def uuid_value(text: str, option: str) -> uuid.UUID:
    try:
        return uuid.UUID(text)
    except (ValueError, AttributeError) as exc:
        raise ValueError(f"{option} must be a UUID") from exc


def efi_initializer(value: uuid.UUID) -> str:
    # EFI_GUID stores UUID fields in the EFI mixed-endian structure layout.
    return (f"{{0x{value.time_low:08x}u,0x{value.time_mid:04x}u,"
            f"0x{value.time_hi_version:04x}u,{{" +
            ",".join(f"0x{x:02x}" for x in value.bytes[8:]) + "}}")


def save_header(name: str, body: str) -> None:
    OUT.mkdir(exist_ok=True, parents=True)
    path = OUT / name
    path.write_text("/* Generated locally by tools/inputs.py; do not commit. */\n" + body + "\n")
    print(f"Wrote {path.relative_to(ROOT)}")


def private_array_header(names: list[str], cache: Path | None = None) -> str:
    content = []
    for name in names:
        if name == "sample":
            if cache is None:
                raise ValueError("cache input requires --cache PATH")
            with cache.open("rb") as source:
                source.seek(26684)
                data = source.read(32)
            if [len(data), hashlib.sha256(data).hexdigest()] != SPEC[name]:
                raise ValueError("dyld cache probe did not match the published length/hash")
        else:
            data = checked_input(name)
        content.append(array(name, data))
    return "\n".join(content)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="kind", required=True)
    for kind in ("gpu", "touch"):
        sub.add_parser(kind, help=f"generate the private {kind} input header")
    cache = sub.add_parser("cache", help="generate the local dyld-cache probe header")
    cache.add_argument("--cache", type=Path, required=True, help="local arm64e dyld shared cache")
    image = sub.add_parser("image", help="generate a local system-image ID header")
    image.add_argument("--image-id", required=True, help="image UUID from the locally built system")
    partition = sub.add_parser("partition", help="generate private GPT/build-layout constants")
    partition.add_argument("--type-guid", required=True, help="GPT partition type GUID")
    partition.add_argument("--unique-guid", required=True, help="this device's GPT partition GUID")
    partition.add_argument("--first-lba", type=int, required=True)
    partition.add_argument("--last-lba", type=int, required=True)
    partition.add_argument("--write-first", type=int, required=True)
    partition.add_argument("--write-end", type=int, required=True, help="exclusive partition-relative sector")
    partition.add_argument("--block-size", type=int, default=512)
    args = parser.parse_args()

    try:
        if args.kind == "gpu":
            save_header("pinned.h", private_array_header(["ref_meta", "ref_zap", "ref_sqe"]))
        elif args.kind == "touch":
            save_header("ntfw.h", private_array_header(["ntfw"]))
        elif args.kind == "cache":
            save_header("cache_probe.h", private_array_header(["sample"], args.cache.resolve()))
        elif args.kind == "image":
            value = str(uuid_value(args.image_id, "--image-id")).upper()
            save_header("image_id.h", f'#define GTA_IMAGE_ID "{value}"')
        else:
            type_guid = uuid_value(args.type_guid, "--type-guid")
            unique_guid = uuid_value(args.unique_guid, "--unique-guid")
            if args.first_lba < 0 or args.last_lba < args.first_lba:
                raise ValueError("invalid whole-device LBA bounds")
            if args.write_first < 0 or args.write_end <= args.write_first:
                raise ValueError("invalid partition-relative write bounds")
            if args.block_size <= 0 or args.block_size & (args.block_size - 1):
                raise ValueError("block size must be a positive power of two")
            part_blocks = args.last_lba - args.first_lba + 1
            if args.write_end > part_blocks:
                raise ValueError("write window exceeds the selected partition")
            lines = [
                f"#define GTA_PART_TYPE_GUID {efi_initializer(type_guid)}",
                f"#define GTA_PART_UNIQUE_GUID {efi_initializer(unique_guid)}",
                f"#define GTA_PART_FIRST_LBA {args.first_lba}ULL",
                f"#define GTA_PART_LAST_LBA {args.last_lba}ULL",
                f"#define GTA_PART_WRITE_FIRST {args.write_first}ULL",
                f"#define GTA_PART_WRITE_END {args.write_end}ULL",
                f"#define GTA_PART_BLOCK_SIZE {args.block_size}u",
            ]
            save_header("partition.h", "\n".join(lines))
            print("Private GPT values remain under .local/ and must be independently verified.")
    except (OSError, ValueError, KeyError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
