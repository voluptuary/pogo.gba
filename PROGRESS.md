# Current state and next actions

**Updated:** 2026-11-28
**Branch at last checkpoint:** `main`

This file is the concise working-state index. `AGENTS.md` defines durable goals and rules; `HANDOFF.md` is the cold-start pointer; `WORKSPACE.md` owns setup and commands. Exact measurements and historical candidate records remain in `docs/provenance/`, harness results in `harnesses/README.md` and `harnesses/cards.json`.

## 1. Current task

Continue measured Atari optimization toward PocketNES-class performance; compare matching workloads and account for game time, rendering, input, and audio before claiming parity. Accepted candidate: `candidate/a26.gba`, SHA-256 `38abfbed7115944cb7ec85257ecc05ebaccda7464c57c7e39a2a976fd7679488`. Scaling default is now On (simple line-selection, no filtering); Off remains native 1:1. HQ On exact gate: 174,982,738 mGBA master cycles to the same Atari stop (frame 2772). Off path remains available and measured at 107,687,617 cycles. Six-profile gate passed. Published pre-release: `a26-prerelease-2026-11-28-default-on` (default line-selection scaling). Next: profile/optimise the line-selection path and UI/performance toggle.

The Display page offers `Scaling: On/Off`, default On. On uses simple integer-stride line selection (192 active Atari lines -> 160 GBA rows, no blending/filtering); Off writes centered native 1:1 pixels. Menu text uses the PocketNES font/shades, pauses emulation, and Audio defaults Off. Details: `docs/provenance/display-scaling.md` and `docs/provenance/menu-font-comparison.md`.

## 2. Latest verified evidence

- On 2026-11-28, `bash scripts/build-plugin.sh`, `bash scripts/test-baseline.sh`, and `SNAILMAZE_ROM=work/test-roms/minimal.nes bash scripts/verify-six-profile-image.sh` passed for the current candidate.
- Three identical-state Chis mGBA runs accepted the line-selection scaling change. The measured window fell from 870,705,686 to 174,982,738 mGBA cycles (79.9% reduction); Atari state, EWRAM pixel cache, VRAM, framebuffer, and capture hashes matched. The line-stride mapping preserves the bottom score bar naturally. Cycle cost is now comparable to the original optimization candidate's Off path (107M cycles) but with scaling On.
- These are mGBA software-model measurements, not GBA timing. The replay advanced about 4.55 Atari fps on mGBA's frame timeline; neither the 30 rendered fps working target nor PocketNES-class performance is close to established.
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
