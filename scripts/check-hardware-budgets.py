#!/usr/bin/env python3
"""Hardware-floor budget lint for built plugins (adapted from DSSMM's
tests/test-hardware-budgets.py for this repository's plugins).

Immutable floor (GBM/DS class): 32KiB IWRAM total incl. stacks, 256KiB
EWRAM, 14MiB plugin ROM aperture (0x08000000-0x08E00000).  For every
plugin ELF/.gba present in the tree this checks section/symbol bounds
from the ELF itself and the stock stack reserve; missing artifacts are
reported and skipped, not failed (build the plugin first).  Also lints
the harness runners against emulator speedups (frameskip/turbo),
which would invalidate cycle-based gates.

Run after sourcing devkitARM (needs arm-none-eabi-nm):
    source work/offline/devkitpro/devkitarm.sh
    python3 scripts/check-hardware-budgets.py
Exit nonzero on any budget violation.
"""
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IWRAM_END = 0x03008000
EWRAM_END = 0x02040000
APERTURE = 0xE00000
STACK_FLOOR = 256  # bytes between highest IWRAM data and __sp_usr

# (elf path, gba path) per plugin; nonexistent entries are skipped.
# pceadvance uses the ARM SDT toolchain (armcc/armlink), not ELF, so it is
# not checkable with arm-none-eabi-nm here.
TARGETS = [
    ("pocketnes", "pocketnes/pocketnes.elf", "pocketnes/pocketnes.gba"),
    ("2600gba", "2600gba/prototype.elf", "2600gba/prototype.gba"),
    ("s8gba", "s8gba/s8gba.elf", "s8gba/s8gba.gba"),
    ("ngpgba", "ngpgba/ngpgba.elf", "ngpgba/ngpgba.gba"),
    ("gbavid", "gbavid/plugin/agv.elf", "gbavid/plugin/agv.gba"),
    ("image", "image/plugin/image.elf", "image/plugin/image.gba"),
    ("gbamp3", "gbamp3/mp3.elf", "gbamp3/mp3.gba"),
    ("gbatxt", "gbatxt/txt.elf", "gbatxt/txt.gba"),
    ("satoru-ezflash", "satoru/satoru_ezflash.elf", "satoru/satoru_ezflash.gba"),
    ("satoru-supercard", "satoru/satoru_supercard.elf", "satoru/satoru_supercard.gba"),
]

def symbols(elf):
    out = subprocess.check_output(
        ["arm-none-eabi-nm", str(elf)], text=True, stderr=subprocess.DEVNULL
    )
    syms = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            try:
                syms[parts[2]] = int(parts[0], 16)
            except ValueError:
                pass
    return syms

def main():
    failures = []
    checked = 0
    if not shutil.which("arm-none-eabi-nm"):
        print("SKIP: arm-none-eabi-nm not found (source devkitarm.sh first)")
        return 2
    for name, elf_rel, gba_rel in TARGETS:
        elf = ROOT / elf_rel
        gba = ROOT / gba_rel
        if not elf.exists():
            print(f"skip {name}: no ELF at {elf_rel} (not built)")
            continue
        checked += 1
        syms = symbols(elf)
        # In-range symbols for the top-symbol report. Overflow is any symbol
        # inside the region's address space past its end (the end marker
        # itself, e.g. __iwram_end, may equal the limit).
        iwram = [v for v in syms.values() if 0x03000000 <= v < IWRAM_END]
        ewram = [v for v in syms.values() if 0x02000000 <= v < EWRAM_END]
        iwram_over = [v for v in syms.values() if IWRAM_END < v < 0x04000000]
        ewram_over = [v for v in syms.values() if EWRAM_END < v < 0x03000000]
        if iwram_over:
            failures.append(f"{name}: IWRAM symbol above {IWRAM_END:#x}: {max(iwram_over):#010x}")
        if ewram_over:
            failures.append(f"{name}: EWRAM symbol above {EWRAM_END:#x}: {max(ewram_over):#010x}")
        if "__sp_usr" in syms and "__data_end__" in syms:
            headroom = syms["__sp_usr"] - syms["__data_end__"]
            status = "OK" if headroom >= STACK_FLOOR else "FAIL"
            print(f"{name}: IWRAM stack headroom {headroom}B (>= {STACK_FLOOR}) {status}")
            if headroom < STACK_FLOOR:
                failures.append(f"{name}: stack headroom {headroom}B < {STACK_FLOOR}B")
        if ewram:
            print(f"{name}: EWRAM top symbol {max(ewram):#010x} (limit {EWRAM_END:#x})")
        if gba.exists():
            size = gba.stat().st_size
            ok = size <= APERTURE
            print(f"{name}: artifact {size}B (aperture {APERTURE}B) {'OK' if ok else 'FAIL'}")
            if not ok:
                failures.append(f"{name}: artifact {size}B exceeds plugin aperture")
    # No-speedup lint over harness runner sources.
    pat = re.compile(r"frameskip|frameSkip|setSpeed|turbo", re.IGNORECASE)
    for src in (ROOT / "harnesses" / "src").glob("*.c"):
        for lineno, line in enumerate(src.read_text(errors="ignore").splitlines(), 1):
            if pat.search(line) and "no-speedup" not in line:
                failures.append(f"{src.relative_to(ROOT)}:{lineno}: speedup config: {line.strip()}")

    # Repo-wide no-speedup lint for harness scripts (adapted from DSSMM's
    # tests/test-hardware-budgets.py): any line naming mGBA must not select
    # frameskip, turbo or a speed multiplier.
    speedup = re.compile(r"(?i)(--frameskip\b|\bspeed\s*=|\bturbo\b\s*=|\bframeskip\b\s*=)")
    tracked = subprocess.check_output(
        ["git", "-C", str(ROOT), "ls-files"], text=True).splitlines()
    mgba_lines = 0
    for rel in tracked:
        if not rel.endswith((".sh", ".py")) or rel == "scripts/check-hardware-budgets.py":
            continue
        for lineno, line in enumerate(
                (ROOT / rel).read_text(errors="ignore").splitlines(), 1):
            if "mgba" not in line.lower():
                continue
            mgba_lines += 1
            if speedup.search(line):
                failures.append(f"{rel}:{lineno}: mGBA speedup config: {line.strip()}")
            tokens = line.replace('"', ' ').replace("'", ' ').split()
            for index, token in enumerate(tokens):
                if token == "-s" and index and "mgba" in tokens[index - 1].lower():
                    failures.append(f"{rel}:{lineno}: mGBA frameskip flag: {line.strip()}")
    if mgba_lines < 10:
        failures.append(
            f"mGBA no-speedup lint found only {mgba_lines} invocations; "
            "expected the harness scripts to be present")

    # The budget gate must stay wired into the aggregate scripts.
    for rel in ("scripts/build-all-plugins.sh", "scripts/test-baseline.sh"):
        if "check-hardware-budgets.py" not in (ROOT / rel).read_text(errors="ignore"):
            failures.append(f"{rel}: does not run scripts/check-hardware-budgets.py")
    if checked == 0:
        print("\nFAIL: no plugin ELFs were found to check (build plugins first)")
        return 1
    if failures:
        print("\nFAIL:")
        for f in failures:
            print(f"  {f}")
        return 1
    print(f"\nPASS: hardware budgets within floor ({checked} plugins checked)")
    return 0

if __name__ == "__main__":
    sys.exit(main())
