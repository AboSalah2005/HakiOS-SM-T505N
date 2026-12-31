"""Fail closed on binaries, local paths, credentials and known device-only values."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src"
FORBIDDEN_EXTENSIONS = {".bin", ".dylib", ".efi", ".img", ".ipsw", ".raw", ".so", ".tar", ".xnup", ".zip"}
FORBIDDEN_TEXT = [
    ("device GPT LBA", re.compile(r"\b(?:15203328|61071326|25165824|41943040)\b")),
    ("device image UUID", re.compile(r"25A64054-88D5-40C4-9CF2-D1EB39A87408", re.I)),
    ("Windows user path", re.compile(r"[A-Z]:\\Users\\01141", re.I)),
    ("private WSL path", re.compile(r"/home/ahmed/|/mnt/[a-z]/HakiOS", re.I)),
    ("credential-like value", re.compile(r"(?:github_pat_|gh[pousr]_[A-Za-z0-9]{30,}|sk-[A-Za-z0-9]{30,})")),
    ("private key block", re.compile(r"-----BEGIN (?:RSA |OPENSSH |EC )?PRIVATE KEY-----")),
]

errors = []
for path in SOURCE.rglob("*"):
    if not path.is_file():
        continue
    if "__pycache__" in path.parts or path.suffix.lower() == ".pyc":
        continue
    rel = path.relative_to(ROOT).as_posix()
    if path.suffix.lower() in FORBIDDEN_EXTENSIONS:
        errors.append(f"binary extension: {rel}")
    raw = path.read_bytes()
    if b"\0" in raw:
        errors.append(f"binary content: {rel}")
        continue
    text = raw.decode("utf-8", errors="replace")
    for label, pattern in FORBIDDEN_TEXT:
        if pattern.search(text):
            errors.append(f"{label}: {rel}")

if errors:
    print("Publishability check failed:", file=sys.stderr)
    print("\n".join("- " + item for item in errors), file=sys.stderr)
    raise SystemExit(1)
print("Publishability check passed: src/ contains text source only; no known private values or credentials.")
