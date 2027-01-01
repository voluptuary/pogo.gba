#!/usr/bin/env python3
"""Savestate round-trip regression test for Satoru (SuperFW/Chis mGBA profile).

Runs the animated open GB test ROM (test-roms/make_gb_state_test.py) twice:
a reference run that quicksaves, and a load run that quicksaves, advances,
then quickloads. The per-frame framebuffer hash trace of the frames after
quickload must reappear contiguously in the reference run; only a complete
state restore can replay the identical frame sequence.

This covers the loader's tolerance of 4-byte-rounded compressed sizes: a
state whose LZO stream is not a multiple of 4 bytes used to be rejected
silently (lzo1x_decompress_safe returns LZO_E_INPUT_NOT_CONSUMED for the
padding), so quickload did nothing.

Upstream v1.20 made the R+Select / R+Start quick keys opt-in (off in a new
config), and SuperFW erases GBA SRAM when the selected ROM has no .sav file.
Both runs therefore stage a minimal Satoru SRAM chain as
/SYSTEM/SAVER/gb-state-test.sav with both quick keys enabled in its CONFIG
entry; SuperFW loads it into SRAM before launching Satoru.
"""
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "work" / "satoru-state"
KERNEL = ROOT / "vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw"
RUNNER = ROOT / "build/harness-cmake/supercard-mgba-runner"
PLUGIN = Path(os.environ.get("SATORU_PLUGIN_GBA",
                    ROOT / "satoru/satoru_supercard.gba"))
LAUNCH = "900-940:0x1,1500-1540:0x1,2100-2140:0x80,2500-2540:0x1"
QUICKSAVE = "2800-2815:0x100,2805-2808:0x4"
QUICKLOAD = "3600-3615:0x100,3605-3608:0x8"
REPLAY_START = 3650
REPLAY_FRAMES = 50
REFERENCE_SEARCH = (2850, 2990)
ROM_NAME = "gb-state-test.gb"
SAVE_NAME = Path(ROM_NAME).with_suffix(".sav").name


def quickkey_save_image():
    """Satoru SRAM chain: STATEID + one CONFIG entry with both quick keys on."""
    # configdata.reserved4: "CFG\0", 26 RTC bytes, one spare byte, then
    # reserved4[31] where bit 7 is the quick-load key (ui.h QUICKKEY_ON(1)).
    reserved4 = b"CFG\0" + b"\0" * 26 + b"\0" + b"\x80"
    config = (struct.pack("<HH", 160, 2) +  # sizeof(configdata), CONFIGSAVE
              bytes([0x02, 0, 0, 0]) +      # display: bit 1 = quick-save key
              struct.pack("<II", 0, 0) +    # sram_checksum, zero
              reserved4 + bytes(160 - 48))
    return (struct.pack("<I", 0x57A731D8) + config +
            bytes(0x8000 - 4 - len(config)))


def run(label, frames, taps):
    image = OUT / f"{label}.img"
    hashes = OUT / f"{label}.hashes"
    log = OUT / f"{label}.log"
    subprocess.run(["bash", "scripts/make-sd-image.sh", str(image), "64"],
                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL,
                   env={**os.environ, "PLUGIN_NAME": "gb",
                        "PLUGIN_GBA": str(PLUGIN),
                        "PLUGIN_ROM": str(OUT / ROM_NAME)})
    seed = OUT / SAVE_NAME
    seed.write_bytes(quickkey_save_image())
    subprocess.run(["mcopy", "-i", str(image), str(seed),
                    f"::/SYSTEM/SAVER/{SAVE_NAME}"],
                   cwd=ROOT, check=True,
                   env={**os.environ, "MTOOLS_SKIP_CHECK": "1"})
    env = {**os.environ, "POGO_SUPERCARD_BOARD": "chis",
           "POGO_FRAME_HASH_FILE": str(hashes)}
    with log.open("w") as stream:
        subprocess.run([str(RUNNER), str(KERNEL), str(frames), str(image),
                        str(OUT / f"{label}.ppm"), taps],
                       cwd=ROOT, env=env, stdout=stream,
                       stderr=subprocess.STDOUT, check=False)
    text = log.read_text(errors="replace")
    if "load_failures=0" not in text:
        raise SystemExit(f"FAIL: SD load failures in the {label} run")
    return {int(m.group(1)): m.group(2)
            for m in re.finditer(r"frame=(\d+) fnv64=([0-9A-F]+)",
                                hashes.read_text())}


def main():
    for path in (KERNEL, RUNNER, PLUGIN):
        if not path.exists():
            raise SystemExit(f"missing {path}")
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, "test-roms/make_gb_state_test.py",
                    str(OUT / ROM_NAME)],
                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL)

    reference = run("reference", 3000, f"{LAUNCH},{QUICKSAVE}")
    loaded = run("loaded", 3900, f"{LAUNCH},{QUICKSAVE},{QUICKLOAD}")

    sequence = [loaded.get(f) for f in range(REPLAY_START,
                                            REPLAY_START + REPLAY_FRAMES)]
    if None in sequence:
        raise SystemExit("FAIL: the load run ended before the replay window")
    best, best_start = 0, None
    for start in range(*REFERENCE_SEARCH):
        count = 0
        while (count < REPLAY_FRAMES and
               reference.get(start + count) == sequence[count]):
            count += 1
        if count > best:
            best, best_start = count, start
    if best != REPLAY_FRAMES:
        raise SystemExit(
            f"FAIL: post-quickload replay matched only {best}/{REPLAY_FRAMES} "
            f"reference frames (best at {best_start})")
    print(f"PASS: quickload replayed {REPLAY_FRAMES} identical frames "
          f"(test {REPLAY_START}.. matches reference {best_start}..)")


if __name__ == "__main__":
    main()
