"""Read one cumulative XNULOADER capture. Output numerical fields only."""
import hashlib
import json
from pathlib import Path
import re
import sys


def summarize(path):
    raw = Path(path).read_bytes()
    text = raw.split(b"--- kept lines", 1)[0].decode(errors="replace")
    data = {"sha256": hashlib.sha256(raw).hexdigest()}
    for prefix, keys in {
        "ui-total": "submit queued show ok timeout ioerr vsync senderr waiterr",
        "r12-var": "total used available failures",
        "touchq": "in out lost depth high peak_us copyerr",
        "r13-io": "pageins pageouts reactivate compress decompress",
    }.items():
        rows = [line for line in text.splitlines() if line.startswith(prefix + ":")]
        fields = dict(re.findall(r"(\w+)=([0-9]+)\b", rows[-1])) if rows else {}
        data[prefix] = {k: int(fields[k]) for k in keys.split() if k in fields}
    data["markers"] = {key: text.count(key) for key in (
        "poisoned=1", "the dispatch failed:", "crash SpringBoard",
        "crash backboardd", "crash cameracaptured", "crash watchdogd")}
    data["reported_slow_buffers_ms"] = {}
    for proc in ("backboardd", "iconservicesagent", "SpringBoard"):
        pat = r"hakiosmetal\[" + proc + r" \d+\]: a command buffer of .*? took (\d+) ms"
        data["reported_slow_buffers_ms"][proc] = list(map(int, re.findall(pat, text)))
    return data


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: python tools/snapshot.py capture.raw")
    print(json.dumps(summarize(sys.argv[1]), indent=2))
