#!/usr/bin/env python3
"""Refresh vendor/offline/SHA256SUMS after changing vendored inputs.

scripts/setup-offline-workspace.py verifies every entry in the
manifest before restoring anything offline, so vendor/offline and
SHA256SUMS must always agree. Run this after adding or editing any
file under vendor/offline/:

    python3 scripts/refresh-vendor-manifest.py

Existing entries keep their order with recomputed hashes; new files
(except the exclusions below) are appended in path order. SHA256SUMS
itself cannot contain its own hash; tools/README.md is excluded to
match the historical manifest.
"""

from __future__ import annotations

import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VENDOR = ROOT / "vendor" / "offline"
EXCLUDE = {"SHA256SUMS", "tools/README.md"}


def main() -> None:
    manifest = VENDOR / "SHA256SUMS"
    entries: dict[str, str] = {}
    order: list[str] = []
    for line in manifest.read_text().splitlines():
        if not line.strip():
            continue
        digest, relative = line.split(maxsplit=1)
        key = relative.strip()
        if key.startswith("./"):
            key = key[2:]
        entries[key] = digest
        order.append(key)
    for key in order:
        path = VENDOR / key
        if not path.is_file():
            raise SystemExit(f"manifest entry has no file: {key}")
    on_disk = {
        str(p.relative_to(VENDOR))
        for p in VENDOR.rglob("*")
        if p.is_file() and str(p.relative_to(VENDOR)) not in EXCLUDE
    }
    new_keys = sorted(on_disk - set(entries))
    lines = []
    for key in order + new_keys:
        digest = hashlib.sha256((VENDOR / key).read_bytes()).hexdigest()
        lines.append(f"{digest}  ./{key}")
    manifest.write_text("\n".join(lines) + "\n")
    print(f"vendor/offline/SHA256SUMS refreshed ({len(lines)} entries).")


if __name__ == "__main__":
    main()
