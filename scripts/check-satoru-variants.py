#!/usr/bin/env python3
"""Guardrail for Satoru upstream merges.

The local Makefile invents unified variant names (ezflash/supercard) that
upstream does not have (ezode/superchis/...). When upstream v0.99 added
rom_speed()'s SLOW_ROM_CART define to its superchis variant, our empty
supercard variant silently became wrong and white-screen-hung on real
SuperChis hardware (mGBA ignores WAITCNT, so emulator tests passed).

This check fails if:
  * a local variant loses a required define (the SLOW_ROM_CART class), or
  * an upstream variant's defines are not covered by the same-named local
    variant or its documented alias (superchis->supercard, ezode->ezflash), or
  * GAMECODE drifts from upstream, or a DATA file is missing, or code
    references a trimmed DATA bin (menuicons/logo3d).

Usage: check-satoru-variants.py [upstream-makefile]
Defaults to work/satoru-upstream-import/upstream/Makefile when present;
the upstream comparison is skipped (with a notice) when it is absent,
but the local required-define assertions always run.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAKEFILE = ROOT / "satoru" / "Makefile"
SRC = ROOT / "satoru" / "src"

# Defines each local variant must carry. ezode intentionally also carries
# RUMBLE_GPIO_BUILD (pre-existing Merkin choice, present before the merge).
REQUIRED = {
    "supercard": {"SLOW_ROM_CART=1"},
    "superchis": {"SLOW_ROM_CART=1"},
    "superfw": {"SLOW_ROM_CART=1"},
    "ezflash": {"EZFLASH_OMEGA_BUILD", "EZFLASH_DE_BUILD=1", "RUMBLE_GPIO_BUILD=1"},
    "ezode": {"EZFLASH_OMEGA_BUILD", "EZFLASH_DE_BUILD=1", "RUMBLE_GPIO_BUILD=1"},
    "ezo": {"EZFLASH_OMEGA_BUILD"},
    "everdrive": {"RTC_ALWAYS_ON=1"},
    "rumble": {"RUMBLE_GPIO_BUILD=1"},
    "batteryless_carts": {"FLASHCART=1"},
}
# Upstream variant -> local variant that must cover its defines.
ALIAS = {"superchis": "supercard", "ezode": "ezflash"}
# DATA bins trimmed by Merkin's Mix; code must not reference them.
TRIMMED_SYMBOLS = ["menuicons_bin", "menuiconspal_bin", "logo3d_bin", "logo3dpal_bin"]


def parse_variants(text):
    variants = {}
    current = None
    for line in text.splitlines():
        m = re.search(r"ifeq\s*\(\$\(VARIANT\),\s*([A-Za-z0-9_]+)\)", line)
        if m:
            current = m.group(1)
            variants.setdefault(current, set())
            continue
        if current and "VARIANTDEFS" in line and ":=" in line:
            rhs = line.split(":=", 1)[1]
            for tok in rhs.split():
                if tok.startswith("-D"):
                    variants[current].add(tok[2:])
    return variants


def parse_gamecode(text):
    m = re.search(r"GAMECODE\s*\?=\s*(\S+)", text)
    return m.group(1) if m else None


def parse_data_files(text):
    files = []
    for name in ("DATA1", "DATA2", "DATA3"):
        for m in re.finditer(rf"^{name}\s*:=\s*(.*)$", text, re.M):
            files += [t for t in m.group(1).split() if not t.startswith("#") and t != ""]
    # de-dup while preserving order
    out = []
    for f in files:
        if f not in out:
            out.append(f)
    return out


def main():
    failures = []
    text = MAKEFILE.read_text()
    variants = parse_variants(text)

    for name, required in REQUIRED.items():
        have = variants.get(name)
        if have is None:
            failures.append(f"variant {name!r} missing from satoru/Makefile")
            continue
        missing = required - have
        if missing:
            failures.append(f"variant {name!r} missing defines {sorted(missing)} (have {sorted(have)})")

    # DATA files must exist; trimmed bins must stay unreferenced.
    data_files = parse_data_files(text)
    for f in data_files:
        if not (SRC / f).exists():
            failures.append(f"DATA file {f} listed in Makefile but missing in satoru/src/")
    for symbol in TRIMMED_SYMBOLS:
        for path in SRC.rglob("*"):
            if path.is_file() and path.suffix in (".c", ".h", ".s", ".S", ".cpp"):
                if symbol in path.read_text(errors="ignore"):
                    failures.append(f"{path.relative_to(ROOT)} references trimmed DATA symbol {symbol}")

    # Optional upstream comparison.
    upstream = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "work/satoru-upstream-import/upstream/Makefile"
    if upstream.exists():
        utext = upstream.read_text(errors="ignore")
        for name, defines in parse_variants(utext).items():
            local_name = name if name in variants else ALIAS.get(name)
            if local_name is None or local_name not in variants:
                failures.append(f"upstream variant {name!r} has no local equivalent or alias")
                continue
            missing = defines - variants[local_name]
            if missing:
                failures.append(
                    f"upstream variant {name!r} defines {sorted(missing)} not covered by local {local_name!r}")
        if parse_gamecode(utext) != parse_gamecode(text):
            failures.append(
                f"GAMECODE drift: upstream {parse_gamecode(utext)!r} vs local {parse_gamecode(text)!r}")
    else:
        print(f"notice: upstream Makefile not found at {upstream}; skipping upstream comparison")

    if failures:
        for f in failures:
            print(f"FAIL: {f}")
        return 1
    print("satoru variant guardrail: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
