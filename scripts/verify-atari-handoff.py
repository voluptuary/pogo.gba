#!/usr/bin/env python3
"""Prove the Atari plugin actually starts in all six card/kernel profiles.

This closes the gap the six-profile exFAT gate documents: a storage pass
alone does not prove the intended guest software started. Each lane gets a
fresh 64 MiB FAT32 image with the exact plugin and ROM, the documented menu
replay, and a lane-specific handoff assertion:

- EZ lanes (mGBA): per-frame PC trace must contain sustained Atari IWRAM
  execution inside the linked 6502 mainloop after the launch window.
- SuperCard lanes (mGBA): Atari observer globals (offsets resolved from the
  current ELF) must report cartridge-range 6502 PCs with nonzero clk and
  TV counter.

Handoff evidence only: physical cards, timing, input latency and audio remain
UNVERIFIED. Run with devkitARM sourced (nm) after building the plugin.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "work" / "handoff-results"
EZ_EVENTS = "350-360:0x80,380-390:0x1,450-470:0x1,550-580:0x1"
SC_EVENTS = "600:0x1,1200:0x1,1800:0x80,1900:0x1,2200-2210:0x1"
KERNELS = ROOT / "vendor" / "offline" / "kernels"
OBSERVERS = {
    "POGO_ATARI_PC_OFFSET": "program_counter",
    "POGO_ATARI_CLK_OFFSET": "clk",
    "POGO_ATARI_CLKCOUNT_OFFSET": "clkcount",
    "POGO_ATARI_TV_COUNTER_OFFSET": "tv_counter",
    "POGO_ATARI_EBEAMY_OFFSET": "ebeamy",
    "POGO_ATARI_HBEAM_OFFSET": "hbeam_state",
    "POGO_ATARI_VBEAM_OFFSET": "vbeam_state",
}


def kernel(env_name, fallback):
    return Path(os.environ.get(env_name, KERNELS / fallback))


def observer_offsets(elf: Path) -> tuple[dict[str, int], range]:
    output = subprocess.check_output(["arm-none-eabi-nm", "-S", str(elf)], text=True)
    symbols = {}
    mainloop = range(0)
    for line in output.splitlines():
        parts = line.split()
        if len(parts) in (3, 4):
            symbols[parts[-1]] = int(parts[0], 16)
        if len(parts) == 4 and parts[2:] == ["T", "mainloop"]:
            start = symbols["mainloop"]
            mainloop = range(start, start + int(parts[1], 16))
    if not 0x03000000 <= mainloop.start < mainloop.stop <= 0x03008000:
        raise SystemExit(f"FAIL: missing or invalid IWRAM mainloop in {elf}")
    offsets = {}
    for env_name, symbol in OBSERVERS.items():
        if symbol not in symbols:
            raise SystemExit(f"FAIL: missing symbol {symbol} in {elf}")
        offsets[env_name] = symbols[symbol] & 0x7FFF
    return offsets, mainloop


def image_hashes(image):
    hashes = {}
    for name in ("::SYSTEM/PLUG/a26.gba", "::ROMS/flappy.a26"):
        data = subprocess.check_output(["mtype", "-i", str(image), name])
        import hashlib
        hashes[name] = hashlib.sha256(data).hexdigest()
    return hashes


def parse_ez_samples(text: str, launch_frame: int, mainloop: range) -> int:
    samples = 0
    for match in re.finditer(r"^trace frame=(\d+) pc=0x([0-9A-F]+)", text, re.M):
        frame, pc = int(match.group(1)), int(match.group(2), 16)
        if frame >= launch_frame and pc in mainloop:
            samples += 1
    return samples


def parse_sc_probes(text: str) -> int:
    probes = 0
    last_clk = last_tv = 0
    for line in text.splitlines():
        if not line.startswith("atari_probe "):
            continue
        fields = dict(part.split("=", 1) for part in line.split() if "=" in part)
        try:
            pc = int(fields.get("cpu_pc", "0"), 0)
            clk = int(fields.get("clk", "0"), 0)
            instruction_clocks = int(fields.get("clkcount", "0"), 0)
            tv = int(fields.get("tv_counter", "0"), 0)
        except ValueError:
            continue
        if not 2 <= instruction_clocks <= 8 or tv > clk:
            continue
        if 0xF000 <= pc <= 0xFFFF and clk > last_clk and tv > last_tv:
            probes += 1
            last_clk, last_tv = clk, tv
    return probes


def run_lane(lane, kind, board, kernel_path, runner, image, video, events,
             frames, offsets, mainloop, launch_frame, minimum):
    log = RESULTS / f"{lane}.log"
    env = dict(os.environ)
    if kind == "ez":
        env["POGO_EZ_TRACE_PC"] = "1"
        command = [str(runner), str(kernel_path), str(frames), str(image),
                   str(video), events]
    else:
        env["POGO_SUPERCARD_BOARD"] = board
        env["POGO_TRACE_ATARI_GLOBALS"] = "1"
        env["POGO_TRACE_ATARI_INTERVAL"] = "1"
        env["POGO_ATARI_LOOP_START"] = hex(mainloop.start)
        env["POGO_ATARI_LOOP_END"] = hex(mainloop.stop)
        env.update({name: hex(value) for name, value in offsets.items()})
        command = [str(runner), str(kernel_path), str(frames), str(image),
                   str(video), events]
    with log.open("w") as stream:
        subprocess.run(command, cwd=ROOT, env=env, stdout=stream,
                       stderr=subprocess.STDOUT, check=False)
    text = log.read_text(errors="replace")
    if kind == "ez":
        evidence = parse_ez_samples(text, launch_frame, mainloop)
        storage_ok = bool(re.search(r"\bfailures=0(\s|$)", text))
        label = "atari-mainloop-samples"
    else:
        evidence = parse_sc_probes(text)
        storage_ok = "load_failures=0" in text
        label = "cartridge-pc-probes"
    ok = storage_ok and evidence >= minimum
    print(f"{lane:16s} kernel={kernel_path.name:32s} {label}={evidence:5d} "
          f"(min {minimum}) storage_ok={int(storage_ok)} "
          f"{'PASS' if ok else 'FAIL'} log={log.relative_to(ROOT)}")
    return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--frames", type=int, default=2600)
    parser.add_argument("--min-ez-samples", type=int, default=100)
    parser.add_argument("--min-sc-probes", type=int, default=10)
    parser.add_argument("--launch-frame", type=int, default=600,
                        help="ignore EZ PC samples before this frame")
    parser.add_argument("--skip-build", action="store_true",
                        help="use the existing prototype.gba/.elf")
    args = parser.parse_args()

    plugin = ROOT / "2600gba" / "prototype.gba"
    elf = ROOT / "2600gba" / "prototype.elf"
    rom = ROOT / "test-roms" / "flappy.a26"
    if shutil.which("arm-none-eabi-nm") is None:
        raise SystemExit("FAIL: arm-none-eabi-nm not found; source work/offline/devkitpro/devkitarm.sh")
    if not args.skip_build:
        subprocess.run(["bash", "scripts/build-plugin.sh"], cwd=ROOT, check=True)
    for path in (plugin, elf, rom):
        if not path.exists():
            raise SystemExit(f"FAIL: missing {path}")
    offsets, mainloop = observer_offsets(elf)

    RESULTS.mkdir(parents=True, exist_ok=True)
    image = RESULTS / "base.img"
    subprocess.run(["bash", "scripts/make-sd-image.sh", str(image), "64"],
                   cwd=ROOT, check=True,
                   env={**os.environ, "PLUGIN_GBA": str(plugin),
                        "PLUGIN_ROM": str(rom)},
                   stdout=subprocess.DEVNULL)
    expected = image_hashes(image)
    for name, digest in expected.items():
        print(f"image {name} sha256={digest}")

    ez_runner = ROOT / "build" / "harness-cmake" / "ezflash-mgba-runner"
    sc_runner = ROOT / "build" / "harness-cmake" / "supercard-mgba-runner"
    for runner in (ez_runner, sc_runner):
        if not runner.exists():
            raise SystemExit(f"FAIL: missing runner {runner}")

    lanes = [
        ("ezfomegade", "ez", None, kernel("EZ_DE_KERNEL_GBA", "ezkernelnew-v8.5.0.bin")),
        ("ezfomega", "ez", None, kernel("EZ_OMEGA_KERNEL_GBA", "ezkernel-v8.5.0-omega.bin")),
        ("ezfblue", "ez", None, kernel("EZ_BLUE_KERNEL_GBA", "ezbluekernel-v8.5.0-blue.bin")),
        ("supercard-sd", "supercard", "sd", kernel("SUPERFW_SD_FW", "superfw-sd-v8.5.0-superfw.fw")),
        ("supercard-lite", "supercard", "lite", kernel("SUPERFW_LITE_FW", "superfw-lite-v8.5.0-superfw.fw")),
        ("supercard-chis", "supercard", "chis", kernel("SUPERFW_CHIS_FW", "superfw-chis-v8.5.0-superfw.fw")),
    ]
    failures = 0
    for lane, kind, board, kernel_path in lanes:
        if not kernel_path.exists():
            print(f"{lane:16s} FAIL missing kernel {kernel_path}")
            failures += 1
            continue
        lane_image = RESULTS / f"{lane}.img"
        shutil.copyfile(image, lane_image)
        minimum = args.min_ez_samples if kind == "ez" else args.min_sc_probes
        ok = run_lane(lane, kind, board, kernel_path,
                      ez_runner if kind == "ez" else sc_runner,
                      lane_image, RESULTS / f"{lane}.ppm",
                      EZ_EVENTS if kind == "ez" else SC_EVENTS,
                      args.frames, offsets, mainloop, args.launch_frame, minimum)
        failures += 0 if ok else 1
    if failures:
        print(f"FAIL: {failures} lane(s) without handoff evidence")
        return 1
    print("PASS: all six profiles reached the Atari plugin (software models only; physical cards UNVERIFIED)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
