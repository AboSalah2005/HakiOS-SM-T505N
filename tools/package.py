"""Rebuild the RAM disk from a private R31M stage or repack a verified R31N disk."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import tempfile
import xnup

root = Path(__file__).resolve().parents[1]
local = root / ".local"
def build(tag):
    return json.loads((root / "evidence" / (tag + ".json")).read_text())["build"]

def verified(path, sha):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != sha:
        raise ValueError("SHA-256 mismatch for " + path.name)
    return data

def make_disk(work):
    source = Path(os.environ["R31M_STAGE"]).resolve()
    tools = Path(os.environ["METAL_TREE"]).resolve() / "tools/apfs"
    stage = work / "fw"
    dest = Path("lib/HakiosMetal.bundle/HakiosMetal")
    verified(source / dest, "fc2f8089feae2c439332c39a661ea89f62b00b3c2c4467b5f7e934e1816e1ea4")
    verified(source / "lib/libhakios-air.dylib", "5c4052e853f314ab1b3cbac2345f604fb2a0b23fa09444b4d7282857d2552f97")
    plugin = local / "HakiosMetal.bundle/HakiosMetal"
    verified(plugin, "8d76bef48b62bc8e5d9c7a5edeebfce5f46ab9476097938b0788f1d68885c71a")
    shutil.copytree(source, stage, symlinks=True)
    if (stage / dest).resolve() != stage / dest:
        raise ValueError("Refusing a symlink in the plugin path")
    shutil.copy2(plugin, stage / dest)
    image = work / "fw.apfs"
    subprocess.run(["python3", str(tools/"mkapfs.py"), "-z", "--plain", "fw", "--slack", "90",
                    "-o", str(image), f"fw={stage},manifest={local/'baseline.manifest'}"], check=True)
    subprocess.run(["python3", str(tools/"check-image.py"), str(image), f"fw={stage}"],
                   env=dict(os.environ, APFSCK="", APFS_TOOL=os.environ["APFS_TOOL"],
                            APFS_FNVSUM=os.environ["APFS_FNVSUM"]), check=True)
    return image.read_bytes()

ap = argparse.ArgumentParser()
ap.add_argument("--disk", type=Path, help="Use an existing R31N disk instead of building APFS")
args = ap.parse_args()
m, n = build("R31M"), build("R31N")
base = verified(local/"R31M-A610-Gmem-RAM.xnup", m["payload"])
parts = xnup.parse(base)
if args.disk:
    disk = verified(args.disk, n["components"]["ramdisk"])
else:
    with tempfile.TemporaryDirectory() as d:
        disk = make_disk(Path(d).resolve())
updated = [(k, flags, disk if k == "ramdisk" else b) for k, flags, b in parts]
cmd, = [b for k, _, b in updated if k == "cmdline"]
if b"ufs_write=0" not in cmd or b"var_apfs=0" not in cmd:
    raise ValueError("Unexpected storage policy")
packed = xnup.pack(updated)
if xnup.parse(packed) != updated or len(packed) >= 0x3F00000:
    raise ValueError("Invalid container")
digest = hashlib.sha256(packed).hexdigest()
target = local / ("R31N-A610-Icons-RAM.xnup" if digest == n["payload"] else "unverified-" + digest + ".xnup")
if target.exists():
    verified(target, digest)
else:
    with target.open("xb") as f:
        f.write(packed)
print(target.name, digest)
if digest != n["payload"]:
    raise SystemExit("Different build. Retained for offline review only.")
