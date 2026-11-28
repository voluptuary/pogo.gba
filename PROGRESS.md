# Current state and next actions

**Updated:** 2026-11-28
**Branch at last checkpoint:** `main`

This file is the concise working-state index. `AGENTS.md` defines durable goals and rules; `HANDOFF.md` is the cold-start pointer; `WORKSPACE.md` owns setup and commands. Exact measurements and historical candidate records remain in `docs/provenance/`, harness results in `harnesses/README.md` and `harnesses/cards.json`.

## 1. Current task

Project goal: build and qualify a robust PogoShell plugin development, testing, and build environment across DSSMM SuperCard and EZ-Flash Omega kernels, then deliver `a26.gba` with Atari 2600 gameplay performance parity against PocketNES on GBA (real-time game speed, input latency, framerate, and audio quality), using desktop Stella as an additional like-for-like benchmark. Treat mGBA/Stella as diagnostic references, not physical GBA evidence.

The product subgoal is an Atari 2600 GBA emulator with performance on par with PocketNES. Continue the measured optimization pass toward that target; compare matching workloads and account for game time, rendering, input, and audio before claiming parity. The accepted production candidate is `candidate/a26.gba`, SHA-256 `1b712e0fd757c2cf6858a281b3604fe6224af94a00a301d0aa2bf3b01fe291e8`. Next inspect `draw_vector1()` for one bounded local/table change while preserving the 44-byte sampled IWRAM stack margin, or profile the full-screen scaling On path. Keep Mode 3 output and exact Atari-state comparisons.

The Display page offers `Scaling: On/Off`, default Off. On caches all 192 active Atari lines and resamples to 240x160; Off writes centered native 1:1 pixels. Menu text uses the PocketNES font/shades, pauses emulation, and Audio defaults Off. Details: `docs/provenance/display-scaling.md` and `docs/provenance/menu-font-comparison.md`.

## 2. Latest verified evidence

- On 2026-11-28, `bash scripts/build-plugin.sh`, `bash scripts/test-baseline.sh`, and `SNAILMAZE_ROM=work/test-roms/minimal.nes bash scripts/verify-six-profile-image.sh` passed for the current candidate.
- Three identical-state Chis mGBA runs accepted the raster mask cache, keypad snapshot, and VRAM pointer changes. The measured window fell from 130,890,554 to 117,342,823 mGBA cycles (10.35%); Atari state, cache, VRAM, framebuffer, and capture hashes matched. The keypad change alone was negligible. The four-color-local candidate was rejected: it missed the state gate and left a 44-byte sampled stack gap.
- These are mGBA software-model measurements, not GBA timing. The replay advanced about 4.55 Atari fps on mGBA’s frame timeline; neither the 30 rendered fps working target nor PocketNES-class performance is close to established.
- The candidate has no prerelease. The published scaling prerelease contains the earlier `be4757f2...` binary.

Measurement methods and rejected experiments: `docs/provenance/atari-performance-baseline.md`. Physical GBA timing and input latency remain `UNVERIFIED`.

## 3. Plugin and card support

The six target profiles and per-profile qualification state are in `harnesses/cards.json`; protocol evidence, existing tests, commands, and model limits are in `harnesses/README.md`. Kernel sources are from [voluptuary/dssmm](https://github.com/voluptuary/dssmm). Reuse those tests and the existing mGBA runners; preserve separate GBA, card/kernel, and SD-storage layers.

- SuperCard SD, Lite, and Chis Build769 have source/fixture and synthetic mGBA paths. The PocketNES control reaches cartridge code, creates/reads a save file, and returns to kernel code in the recorded Chis-family scenario. Physical card behavior, timing, and persistence remain `UNVERIFIED`; Chis NOR/SRAM modeling is incomplete.
- EZ DE, Original OMEGA, and BLUE have matching DSSMM release fixtures, source builds, and synthetic SD/PSRAM/NOR model runs. PocketNES handoff passed in a separate controlled scenario; the shared exFAT scenario ends in a kernel save-error dialog. Reliable per-scenario launch and physical behavior remain `UNVERIFIED`.
- mGBA is not physical-card qualification. No physical GBA performance, input-latency, or audio result is established.

See `docs/provenance/pocketnes-control.md`, `docs/provenance/supercard-pocketnes-control.md`, `docs/provenance/ezflash-source-audit.md`, and `docs/provenance/superchis-source-audit.md` for scenario details.

## 4. Remaining product work

1. Continue exact-state Atari profiling only after recording a comparable baseline for each candidate; monitor IWRAM/stack use and preserve output.
2. Establish real GBA timing/input evidence when hardware or a validated timing method is available.
3. Synchronize and validate TIA audio; current mGBA WAV output is non-silent but badly out of sync. Physical audibility is `UNVERIFIED`; see `docs/provenance/tia-audio.md`.
4. Compare menu conventions with PocketNES and Goomba; record gaps. Extend bankswitching, PAL/NTSC, controls, settings, and saves after the plugin and harness paths are stable.

The offline host setup and complete reproducible command set are in `WORKSPACE.md`. Generated binaries, ROMs, firmware, SD images, and build products remain ignored/local as specified in `AGENTS.md`.
