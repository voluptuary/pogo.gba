#!/usr/bin/env python3
"""Headless Ngpcraft (native C++ core) NGPC runner for reference captures.

Usage: ngpcraft_reference.py <rom.ngp/.ngc> <frames> <out.ppm>
Env:   NGPCRAFT_DIR  Ngpcraft clone dir (default: <repo>/work/ngpcraft-emu)

Setup (once, may use network for the clone only):
  git clone https://github.com/Tixul/Ngpcraft_emulator work/ngpcraft-emu
  git -C work/ngpcraft-emu checkout <pinned commit, see capture script>
  (cd work/ngpcraft-emu/cpp && cmake -B build -DCMAKE_BUILD_TYPE=Release \
      && cmake --build build)
After that everything is offline: system cmake/g++/python3 only.

Embedder requirements learned from the Ngpcraft sources:
  * load hle_bios/bios_hle.bin as the BIOS (NativeMachine(bios=...));
  * call set_timing_silicon() BEFORE reset() (the documented trap);
  * run_frames() owns the raster; on NGPC_UNIMPLEMENTED traps step PC+1
    and continue (the probe pattern in core/native.py).

Diagnostic reference only (like Stella for Atari): never GBA timing evidence.
"""
import hashlib
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NGPCRAFT_DIR = Path(sys.argv[4]) if len(sys.argv) > 4 else ROOT / "work/ngpcraft-emu"
sys.path.insert(0, str(NGPCRAFT_DIR))

from core import native  # noqa: E402


def main() -> int:
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    rom_path = Path(sys.argv[1])
    frames = int(sys.argv[2])
    out = Path(sys.argv[3])
    rom = rom_path.read_bytes()
    bios = (NGPCRAFT_DIR / "hle_bios" / "bios_hle.bin").read_bytes()
    print(f"rom={rom_path} sha256={hashlib.sha256(rom).hexdigest()} frames={frames}")
    print(f"ngpcraft_dir={NGPCRAFT_DIR}")
    t0 = time.time()
    m = native.NativeMachine(rom, bios=bios)
    try:
        m.set_timing_silicon()
        m.reset(bios_handoff=True)
        done = 0
        traps = 0
        total_exec = 0
        summary = None
        while done < frames:
            summary = m.run_frames(1, max_instrs=200_000)
            total_exec += summary.executed
            if summary.stop_status == 30:  # NGPC_UNIMPLEMENTED: step past trap byte
                traps += 1
                c = m.cpu()
                c.pc = (c.pc + 1) & 0xFFFFFF
                m.set_cpu(c)
                if traps > 10000:
                    print("too many traps, stopping")
                    break
            done = max(done, summary.frame_count)
        fb = m.framebuffer()
    finally:
        m.close()
    w, h = 160, 152
    if len(fb) != w * h:
        print(f"unexpected framebuffer length {len(fb)}")
        return 1
    # 12-bit 0BGR palette values: R=bits0-3, G=bits4-7, B=bits8-11.
    data = b"".join(
        bytes(((v & 0xF) * 17, ((v >> 4) & 0xF) * 17, ((v >> 8) & 0xF) * 17))
        for v in fb
    )
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(f"P6\n{w} {h}\n255\n".encode() + data)
    print(f"frames_done={done} executed={total_exec} traps={traps} "
          f"elapsed={time.time() - t0:.2f}s -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
