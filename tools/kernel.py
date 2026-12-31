"""Compile board replacements against a prepared R18 tree. Never modify its source."""
from pathlib import Path
import hashlib
import json
import os
import subprocess

root = Path(__file__).resolve().parents[1]
tree = Path(os.environ["XNU_TREE"]).resolve()
obj = tree / "BUILD/obj/DEVELOPMENT_ARM64_BCM2837"
src = root / "src"
out = root / ".local/kernel"
out.mkdir(exist_ok=True, parents=True)
port = src / "port/A610/R4F"
power = port / "r20power"
r24 = power / "r24"
seven = r24 / "gpu-seven-f"
gpu = src / "gpu"
ui = src / "ui"
touch = src / "touch"
storage = src / "storage"
performance = src / "performance"
board = tree / "bsd/dev/board"
sources = {
    "lat-input": port.parent / "R4E/lat-input.c",
    "drivers": port.parent / "R4E/drivers.c",
    "loader_return": touch / "loader_return.c",
    "ufs": storage / "ufs.c", "cputop": performance / "cputop.c",
    "battery": power / "battery.c", "bench": port / "response/bench.c",
    "cpufreq": r24 / "gpu-seven-lowvolt-cpu/cpufreq.c",
    "a64emu": seven / "a64emu.c", "backlight": seven / "backlight.c",
    "hw": port / "hw.c", "queue": port / "queue.c",
    "gmem": ui / "a610_execution_trace.c",
    "adreno_failure_trace": ui / "adreno_failure_trace.c",
    "BoardGPU_ib_window": ui / "BoardGPU_ib_window.cpp",
    "MiniIOMobileFramebuffer": ui / "MiniIOMobileFramebuffer.cpp",
}
sha = lambda b: hashlib.sha256(b).hexdigest()
for patch in sorted((src / "xnu").rglob("*.json")):
    path = patch.relative_to(src / "xnu").with_suffix("")
    change = json.loads(patch.read_text())
    base = (tree / path).read_bytes().replace(b"\r\n", b"\n")
    if sha(base) != change["base"]:
        raise ValueError(f"Wrong R18 revision for {path}")
    lines = base.decode().splitlines(True)
    for start, end, added in reversed(change["edits"]):
        lines[start:end] = added
    result = "".join(lines).encode()
    if sha(result) != change["result"]:
        raise ValueError(f"Edit verification failed for {path}")
    dest = out / path
    dest.parent.mkdir(exist_ok=True, parents=True)
    dest.write_bytes(result)
    sources[dest.stem] = dest

def compile_one(name):
    stem = Path(name).stem
    template = {"lat-input": "input", "adreno_failure_trace": "adreno",
                "BoardGPU_ib_window": "BoardGPU"}.get(stem, stem)
    low = stem in ("hw", "queue", "gmem") or stem.endswith(".xnu")
    if low:
        template = "adreno"
    record, = obj.glob("*/*/" + template + Path(name).suffix + ".json")
    job = json.loads(record.read_text().strip().rstrip(","))
    cmd = job["arguments"].copy()
    file = gpu / (stem[:-4] + ".c") if stem.endswith(".xnu") else sources[stem]
    cmd[cmd.index("-o")+1] = str(out / name)
    includes = [root / ".local/include"]
    if low:
        cmd.extend(["-DA610_XNU", "-DA610_UI_RAM_TEST=1"])
        includes += [ui, gpu / "route", gpu / "overlay", gpu, seven, r24, power]
    if stem == "adreno_failure_trace":
        includes += [gpu / "overlay", gpu, board, r24, power, port / "r16cx", port.parent / "R4E", port.parent]
    if stem == "MiniIOMobileFramebuffer":
        cmd.append("-DHAKIOS_A610_METAL_UI_RAM_TEST=1")
        file = out / "MiniIOMobileFramebuffer.cpp"
        file.write_bytes((ui / file.name).read_bytes())
        includes += [port / "pairs", seven]
    if stem in ("apfs_vfsops", "IOKitBSDInit"):
        includes += [r24 / "cache2"]
    if stem == "task_policy":
        includes.append(port / "r5b")
    if stem == "sleh":
        includes.append(port / "r9")
    if stem == "a64emu":
        includes += [r24 / "fp", port / "r8time", port / "r7c", port / "r6", port / "prefs"]
    if stem == "cpufreq":
        includes += [power, port / "r16cx", seven, port / "r18edge", r24]
    if stem == "kern_exec":
        includes += [seven, port / "r5b"]
    includes += [Path(job["file"]).parent, port / "r11b", port / "power610", port.parent / "R4E",
                 touch, port / "pairs", port / "response", port / "icons", port / "font",
                 seven, power, r24, board, src / "board"]
    cmd[cmd.index(job["file"])] = str(file)
    cmd[1:1] = [item for path in includes for item in ("-iquote", str(path))]
    print("Building", name, flush=True)
    subprocess.run(cmd, cwd=job["directory"], check=True)

objects = []
failed = []
for path in (src / "kernel.list").read_text().splitlines():
    if path.startswith("overlay/"):
        name = Path(path).name
        try:
            compile_one(name)
        except subprocess.CalledProcessError:
            failed.append(name)
        objects.append(out / name)
    else:
        objects.append(tree / path)
if failed:
    raise SystemExit("Failed: " + ", ".join(failed))
for path in objects:
    if not path.is_file():
        raise FileNotFoundError(path)
(out / "gmem.list").write_text("".join(str(p)+"\n" for p in objects))
print("All objects verified present. Ready to link.")
