# Ngpcraft desktop reference (NGP/NGPC)

Ngpcraft is a desktop Neo Geo Pocket emulator (native C++ core + PyQt6 shell,
MIT, tixul) used here the same way Stella is used for Atari: a **visual/behaviour
diagnostic only, never GBA timing evidence**. It tells us what a retail/plug-in
ROM does on a correctly-modelled machine (boot path, save-flash behaviour,
expected screens), so NGPGBA plugin regressions can be told apart from ROM or
kernel problems. Physical GBA results remain `UNVERIFIED` regardless.

Upstream: <https://github.com/Tixul/Ngpcraft_emulator>, pinned commit
`d7c662e802028a93a646f44a547ece64ef79efe4` ("Implement opcodes found by opspace
sweep", 2026-11-29). That commit is the version this procedure was verified
against; later upstream commits may change the core and are not assumed
equivalent.

## Setup from a fresh fork/clone (offline after the first clone)

Everything lands under the git-ignored `work/` tree; nothing is vendored into
the repository. The only step that needs a network is the initial `git clone`.
After that, only the system toolchain (`cmake`, `g++`, `python3` — no pip
installs, no PyQt6: the headless path does not use the GUI) is required.

```bash
# 1. Clone the pinned reference emulator (network, once).
git clone https://github.com/Tixul/Ngpcraft_emulator work/ngpcraft-emu
git -C work/ngpcraft-emu checkout d7c662e802028a93a646f44a547ece64ef79efe4

# 2. Build the native core (offline).
cmake -S work/ngpcraft-emu/cpp -B work/ngpcraft-emu/cpp/build \
  -DCMAKE_BUILD_TYPE=Release
cmake --build work/ngpcraft-emu/cpp/build -j4
# -> work/ngpcraft-emu/cpp/build/ngpc_core.so
```

`scripts/capture-ngpcraft-reference.sh` does steps 1–2 automatically when the
clone or library is missing (it warns instead of moving an existing clone that
is at a different commit), then runs the capture below.

## Capturing a reference frame (headless, offline)

```bash
bash scripts/capture-ngpcraft-reference.sh <rom.ngp/.ngc> [frames] [out.ppm]
# e.g. Sonic (owner test ROM, keep the .ngc itself under ignored work/):
bash scripts/capture-ngpcraft-reference.sh work/ngp-test/sonic.ngc 1800 \
  work/ngpcraft-reference/sonic-1800f.ppm
```

Defaults: 1800 frames (30 s of game time), output
`work/ngpcraft-reference/<rom>-<frames>f.ppm` (160×152 NGPC LCD, P6 PPM, no
border and no crop — the native framebuffer is the LCD only).

What the runner does (`scripts/ngpcraft_reference.py`, the procedure to copy
if you need variants):

1. Load `hle_bios/bios_hle.bin` from the clone as the BIOS image
   (`NativeMachine(rom, bios=...)`). Without it the native core has no BIOS
   vector table and traps at PC 0.
2. Call `set_timing_silicon()` **before** `reset(bios_handoff=True)`. Skipping
   this is the documented embedder trap in Ngpcraft's README: the core then
   runs the legacy timing model and frame advances stop almost immediately
   (`stop_status=30`, executed ≈ 0).
3. `run_frames(1)` in a loop, counting `summary.frame_count`; on
   `NGPC_UNIMPLEMENTED` (30) step `pc+1` and continue (the probe pattern in
   Ngpcraft's `core/native.py`). 1800 frames of Sonic takes ~3 s here.
4. Decode `framebuffer()` (160×152, 12-bit `0BGR` palette values:
   R=bits 0–3, G=bits 4–7, B=bits 8–11, expand ×17) to P6 PPM.

Do **not** use `ngpc_emu.py tick-frame` for execution comparisons: despite the
name it advances only the Phase-0 frame/scanline state model and executes no
CPU instructions (its docstring says so), so its screenshots are cold-boot
images. The PyQt6 GUI (`ngpc_emu.py ui`) is the other full path but needs
PyQt6 from pip and a display; the native-core script above avoids both.

## Verified behaviour (this workspace, pinned commit)

- Sonic the Hedgehog Pocket Adventure (`work/ngp-test/sonic.ngc`, SHA-256
  `ead73b11039667fe0dab8a4619605bacc5c5d7c708f083c29f8090fe96c6a091`):
  Ngpcraft passes Sonic's save-data check (its HLE flash driver works) and
  reaches gameplay — at 1800 frames the frame is the "NEO SOUTH ISLAND /
  ACT 1 / ZONE" title card. So for NGPGBA the acceptance bar is: at minimum
  the red/black checkerboard save-error screen (FluBBa v0.5.9 MB behaviour),
  passing beyond it (title/gameplay) is also a pass, and a solid static
  screen (white, black, stripes, …) is a failed build.
- The reference run prints `executed=10929225 traps=0` for Sonic to 1800
  frames, which distinguishes "guest running" from a frozen capture.

## Caveats

- Ngpcraft's HLE BIOS and silicon timing model are its own clean-room models,
  calibrated by its author against hardware measurements; treat disagreements
  as leads to verify against hardware/kernel evidence, not verdicts (its
  README says the same about its ROM analyzer).
- Keep captures and the clone under ignored `work/`; record the pinned commit
  and ROM hash beside any capture used as evidence. Never commit ROMs here.
  The one committed NGPC test ROM is the MIT-licensed
  `test-roms/ngpcdev-sample.ngc` (see `test-roms/NGPCDEV-LICENSE.txt`).
- Re-pin deliberately: if the clone is updated past the pinned commit, re-run
  the Sonic capture above and record the new frame/hash here before trusting
  comparisons.
