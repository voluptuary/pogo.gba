# Current state and next actions

**Updated:** 2026-11-28
**Branch at last checkpoint:** `main`

This file is the concise working-state index. `AGENTS.md` defines durable goals and rules; `HANDOFF.md` is the cold-start pointer; `WORKSPACE.md` owns setup and commands. Exact measurements and historical candidate records remain in `docs/provenance/`, harness results in `harnesses/README.md` and `harnesses/cards.json`.

## 1. Current task

Continue measured Atari optimization toward PocketNES-class performance; compare matching workloads and account for game time, rendering, input, and audio before claiming parity. Accepted candidate: `candidate/a26.gba`, SHA-256 `0b5c548770140f493e46147ce218e3ff02ed519a570694c88745335b969f5b9a`. Scaling default is On; the On path is a single-pass squash renderer. v5 (owner choice) uses k=5->4: every 5th Atari line is skipped, 192 active lines -> ~154 output rows, centred on screen (3-row top/bottom margin; horizontal 40 px margins, cols 40..199, width 160); Off remains native 1:1. (v4 k=6->5 `row=line-(line+1)/6` filled all 160 rows; v5 trades full-height for skip-every-5th + centering.) Note: this port emulates `tv_height=192` (not 200). The post-`e25691a` high-quality and line-selection resamplers are removed because their separate read pass never inverted their write pass and skewed/duplicated the image. Redraw versus skip of the repeating line was measured: skip is 3.55% cheaper (323,191,400 versus 335,095,367 mGBA master cycles, TV counter 10 to 101, 3/3 identical runs) and was kept. Details: `docs/provenance/squash-scaling-restore.md`. Next: profile the restored path and continue the measured optimization pass in §4.1.

The Display page offers `Scaling: On/Off`, default On. On renders the 192 active Atari lines onto all 160 GBA rows in one pass with no resample stage; Off writes centered native 1:1 pixels. Menu text uses the PocketNES font/shades, pauses emulation, and Audio defaults Off. Details: `docs/provenance/squash-scaling-restore.md`, `docs/provenance/display-scaling.md`, and `docs/provenance/menu-font-comparison.md`.

## 2. Latest verified evidence

- On 2026-11-28, `bash scripts/build-plugin.sh`, `bash scripts/test-baseline.sh`, and `SNAILMAZE_ROM=work/test-roms/minimal.nes bash scripts/verify-six-profile-image.sh` passed for candidate SHA-256 `6b7d2b2273579c0e5435d2d9548851d4a64b18af1d68ae9bb1f9db00e6e6e754`; the six-profile run restored the same pristine exFAT image hash before all six matching kernel/model runs and the Chis log reports `load_failures=0` (`work/six-profile-scaler.log`).
- v4 k=6->5 squash scaler was A/B tested on the Chis mGBA model with an identical precise Atari window (TV counter 10 to 101, same start/stop state): redrawing the repeating line cost 335,095,367 master cycles, skipping it cost 323,191,400 (3.55% fewer), each 3/3 identical. Observer offsets were re-derived from `prototype.elf` with `arm-none-eabi-nm`. These figures are for v4 k=6->5; v5 k=5->4 was NOT re-measured (no performance claim).
- v5 menu: `Resume` removed; `Restart` reloads the game (power-on bank + clears cart RAM + re-init TIA/RIOT/CPU + reset vector + SP/SR + clears screen/cache) keeping current user settings (scaling/audio/swap/console color) and re-arming audio; scaling toggle clears screen + pixel cache. Verified on Chis mGBA harness.
- Scaling output verified on stock-mGBA fixture: v5 k=5->4 rows 3..156 (154), cols 40..199; v4 k=6->5 rows 0..159 cols 35..194. mGBA diagnostic only.
- Stock-mGBA fixture captures now cover rows 0..159 with the image band at columns 35..194 and straight vertical edges; the pre-restore half-height band occupied only rows 25..121, and the rejected line-selection build produced a duplicated, skewed image. The desktop Stella reference (`work/stella/flappy-240x160.png`) matches the composition and vertical coverage.
- These are mGBA software-model measurements, not GBA timing. The replay still runs far below the 30 rendered fps working target; neither that nor PocketNES-class performance is established.
- Published pre-release: `a26-prerelease-2026-11-28-v4` with asset SHA-256 `6b7d2b2273579c0e5435d2d9548851d4a64b18af1d68ae9bb1f9db00e6e6e754`.

Measurement details and rejected attempts: `docs/provenance/squash-scaling-restore.md`, `docs/provenance/atari-performance-baseline.md`. Physical GBA timing and input latency remain `UNVERIFIED`.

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
