"""Verify a clean archive without a compiler, serial port or connected hardware."""
from hashlib import sha256
from pathlib import Path

root = Path(__file__).resolve().parent / "stages"
manifests = sorted(root.rglob("SHA256SUMS.txt"))
if not manifests:
    raise SystemExit("No project manifests found")
files = firmware = 0
for manifest in manifests:
    for entry in manifest.read_text(encoding="utf-8").splitlines():
        expected, name = entry.split("  ", 1)
        path = manifest.parent / name
        raw = path.read_bytes()
        if sha256(raw).hexdigest() != expected:
            raise SystemExit(f"SHA-256 mismatch: {path}")
        files += 1
        if path.suffix.lower() != ".hex":
            continue
        lines = raw.decode("ascii").splitlines()
        if not lines or lines[-1].upper() != ":00000001FF":
            raise SystemExit(f"Missing HEX EOF: {path}")
        for n, line in enumerate(lines, 1):
            row = bytes.fromhex(line[1:])
            if (not line.startswith(":") or len(row) < 5 or len(row) != row[0] + 5
                    or sum(row) % 256 or (row[3] == 1 and n != len(lines))):
                raise SystemExit(f"Invalid HEX record: {path} line {n}")
        firmware += 1
print(f"OK: {len(manifests)} projects, {files} files, {firmware} HEX files with rollback copies")
