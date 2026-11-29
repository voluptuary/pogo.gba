# Current state and next actions

**Updated:** 2026-11-28 · **Branch:** `main`

This is the concise status/evidence index. Rules → `AGENTS.md`, cold start → `HANDOFF.md`, setup/commands → `WORKSPACE.md`; durable details → `docs/provenance/` and `harnesses/README.md`.

## 1. Current task

Repository goal: GBA emulation-plugin testing/development platform (PogoShell), currently the Atari 2600 plugin toward PocketNES-class gameplay. Continue the measured optimization pass in §4: profile the current raster/scaler path for bounded changes; before/after measurements must match state and preserve output.

**Accepted candidate:** `candidate/a26.gba` SHA-256 `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404` (HEAD `e0ef3ca`; includes the CPU `do_screen` fast path and Help-page original-work credit). Release `0.1.12` was replaced in place with this asset; `0.1.13` remains the prior fast-path build. Scaling On = single-pass k=5→4 + `line<195` + vertical +2 + skip output row 157, cols 40..199, ~156 rows; Off = native centered 1:1. Menu: no Resume; Restart reloads game with current settings; Scaling and Console Color/B/W toggles clear the screen + pixel cache; B/W renders grayscale luma. Audio defaults Off. Raster hot-path gains accepted: cached TIA output color (124.09M vs 125.06M cycles), IWRAM `set_collisions` (122.02M cycles), and cached TIA color registers (116.27M cycles, TV 10->41, capture `367C55793E5697C4` unchanged). Rejected in this pass: conditional pad tables (156.88M, slower), `tv_raster` in IWRAM (stack pressure/hash change), and Mode 4 scanout (slower/hash mismatch). Details: `docs/provenance/display-scaling.md`, `docs/provenance/menu-font-comparison.md`.

## 2. Latest verified evidence

- `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` pass at HEAD; the six-profile exFAT gate passed on earlier accepted builds and has not been re-run for the current CPU/UI build; B/W verified by a forced-grayscale mGBA capture (all pixels `r==g==b`), color path unchanged.
- Owner hardware testing: `0.1.1` shows full bottom `00 00`; trailing junk line reported and removed in `0.1.2` (skip output row 157). mGBA now shows no junk and complete `00 00`.
- Scaler history (mGBA diagnostic only): original `e25691a` is k=2→1 ÷2 → ~100 rows + `line<200` + `+240*25` + col35; the later HQ/line-selection resamplers skewed the image and were removed. k=6→5 A/B: skip 323,191,400 vs redraw 335,095,367 master cycles (TV 10→101, 3/3 identical). k=6→5-redraw on `line<192` still cropped `00 00` on owner hardware; k=5→4 + `line<195` retained it. This port has `tv_height=192`; `line<195` exposes VBLANK lines, hence the output-row-157 skip. No speed claim for k=5→4: performance was not re-measured for that path.
- Renderer-mode A/B after the `do_screen` fast path (Chis mGBA TV10→41, matrix run twice identically): Accurate `116,457,264 → 114,793,472` cycles, Fast `97,911,103 → 96,245,395`, Turbo `74,370,815 → 72,705,399`. Current Fast/Turbo are 16.16%/36.66% below current Accurate; capture FNV64 and `load_failures=0` match per mode. The shortcut did not regress any mode in mGBA; physical GBA feel remains `UNVERIFIED`. See `docs/provenance/atari-performance-baseline.md`.
- No physical GBA timing/fps/input/audio result; the mGBA replay remains far below the 30 fps working target. PocketNES parity is not established. See `docs/provenance/squash-scaling-restore.md`, `docs/provenance/atari-performance-baseline.md`.

## 3. Plugin and card support

Six DSSMM profiles/qualification state: `harnesses/cards.json`; protocol evidence/tests/commands/limits: `harnesses/README.md`. Kernel sources: voluptuary/dssmm. Reuse existing tests/runners; keep GBA, card/kernel, and SD layers separate.

- SuperCard SD/Lite/Chis: source + fixture + synthetic mGBA paths; PocketNES control reaches cartridge code, creates/reads a save, and returns to kernel in the recorded Chis scenario. Physical card/timing/persistence `UNVERIFIED`; Chis NOR/SRAM modeling incomplete.
- EZ DE/OMEGA/BLUE: DSSMM fixtures, source builds, synthetic SD/PSRAM/NOR runs; PocketNES handoff passed in a controlled scenario, shared exFAT scenario ends in a kernel save-error dialog. Physical behavior `UNVERIFIED`.
- Scenario details: `docs/provenance/pocketnes-control.md`, `docs/provenance/supercard-pocketnes-control.md`, `docs/provenance/ezflash-source-audit.md`, `docs/provenance/superchis-source-audit.md`.

## 4. Remaining product work

1. Exact-state profiling with comparable baselines; monitor IWRAM/stack margin and preserve output before accepting changes.
2. Establish physical GBA timing/input evidence when available; re-check `00 00`, console B/W, Restart, and scaling-clear on hardware.
3. Synchronize/validate TIA audio (mGBA WAV non-silent but badly out of sync; physical audibility `UNVERIFIED`): `docs/provenance/tia-audio.md`.
4. Compare menu conventions with PocketNES/Goomba; extend bankswitching, PAL/NTSC, controls, settings, saves after the harness paths stabilize.

Offline setup and full command set: `WORKSPACE.md`. Generated binaries/ROMs/firmware/SD images/build outputs stay ignored/local (`AGENTS.md`).
