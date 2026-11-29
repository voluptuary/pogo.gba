# Current state and next actions

**Updated:** 2026-11-29 · **Branch:** `main`

This is the concise status/evidence index. Rules → `AGENTS.md`, cold start → `HANDOFF.md`, setup/commands → `WORKSPACE.md`; durable details → `docs/provenance/` and `harnesses/README.md`.

## 1. Current task

Repository goal: GBA emulation-plugin testing/development platform (PogoShell), currently the Atari 2600 plugin toward PocketNES-class gameplay. The measured scaling-path pass accepted a precomputed row-pointer table; continue §4 with other bounded raster/audio changes only with matched-state before/after evidence.

**Accepted candidate:** `candidate/a26.gba` SHA-256 `8d490b6bda647a612ed68ec6e3353132d89d23492d9dce00028148b57781ebe3` (code-only advance over the `8a501360…` qualified baseline: 195-entry k=5→4 row/skip table and precomputed `draw_vector1()` pointer). The prior `8a501360…` asset was the `0.1.12` in-place replacement; releases are not retagged for this change. Scaling On = single-pass k=5→4 + `line<195` + vertical +2 + skip output row 157, cols 40..199, ~156 rows; Off = native centered 1:1. Menu: no Resume; Restart reloads game with current settings; Scaling and Console Color/B/W toggles clear the screen + pixel cache; B/W renders grayscale luma. Audio defaults Off. Accepted raster gains include cached TIA output color (124.09M vs 125.06M cycles), IWRAM `set_collisions` (122.02M), cached TIA color registers (116.27M), and the scaling lookup table (exact-phase 96,345,217 → 83,426,303, 13.41%; output/state hashes unchanged). Rejected: conditional pad tables, `tv_raster` in IWRAM, Mode 4 scanout, and 32-bit VRAM pair stores (4.27% slower). Details: `docs/provenance/scaling-lookup-table.md`, `docs/provenance/display-scaling.md`, `docs/provenance/atari-performance-baseline.md`.

## 2. Latest verified evidence

- `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` pass with the accepted `8d490b6b…` candidate; `verify-harness.sh` read that exact SHA from the SD image. The six-profile exFAT gate below was re-run 2026-11-29 for the prior `8a501360…` plugin with bundled prebuilt kernels and was not repeated for this code-only scaler change. B/W verified by a forced-grayscale mGBA capture (all pixels `r==g==b`), color path unchanged.
- Owner hardware testing: `0.1.1` shows full bottom `00 00`; trailing junk line reported and removed in `0.1.2` (skip output row 157). mGBA now shows no junk and complete `00 00`.
- Scaler history (mGBA diagnostic only): original `e25691a` is k=2→1 ÷2 → ~100 rows + `line<200` + `+240*25` + col35; the later HQ/line-selection resamplers skewed the image and were removed. k=6→5 A/B: skip 323,191,400 vs redraw 335,095,367 master cycles (TV 10→101, 3/3 identical). k=6→5-redraw on `line<192` still cropped `00 00` on owner hardware; k=5→4 + `line<195` retained it. This port has `tv_height=192`; `line<195` exposes VBLANK lines, hence the output-row-157 skip. The current k=5→4 path was measured in 2026-11-29: exact matched-phase 96,345,217 → 83,426,303 cycles (13.41%) with identical state/capture, and 12-case scaling-On gains of 13.41%/10.83%/6.83% (Accurate/Fast, audio Off); see `docs/provenance/scaling-lookup-table.md`.
- Renderer-mode A/B after the `do_screen` fast path (Chis mGBA TV10→41, matrix run twice identically): Accurate `116,457,264 → 114,793,472` cycles, Fast `97,911,103 → 96,245,395`, Turbo `74,370,815 → 72,705,399`. Current Fast/Turbo are 16.16%/36.66% below current Accurate; capture FNV64 and `load_failures=0` match per mode. The shortcut did not regress any mode in mGBA; physical GBA feel remains `UNVERIFIED`. See `docs/provenance/atari-performance-baseline.md`.
- New-kernel baseline (2026-11-29): 12-case current-build matrix (3 identical replays/case) with bundled prebuilt Chis `.fw` SHA `f9ecf71d…`, renderer Accurate/Fast/Turbo × PCM Off/On × scaling Off/On. Audio-off cycles: Accurate `92,931,414` (scaling Off) / `114,793,357` (On), Fast `81,324,592` / `96,245,336`, Turbo `65,581,246` / `72,706,053`; PCM costs +0.27–0.33%. Scaling Off saves 19.04%/15.50%/9.80% cycles (Accurate/Fast/Turbo). Default scaling-On/audio-Off cells match the old source-kernel run within 0.001%; game-RAM/RIOT hashes and `load_failures=0` matched all 36 runs. WAV validation shows PCM DMA/FIFO active and silent when Off. Full hashes, per-case plugin hashes, capture FNV64 and limits: `docs/provenance/atari-performance-baseline.md`; local raw logs: `work/perf/new-kernel-baseline/`. mGBA model only; physical GBA remains `UNVERIFIED`.
- Scaling lookup table (2026-11-29, Chis mGBA, prebuilt `.fw` SHA `f9ecf71d…`): phase-matched TV14→TV40 gate reduced 96,345,217 → 83,426,303 cycles (13.41%, 3/3) with every start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM, and capture hash identical. The 12-case TV10→41 matrix kept all frozen capture hashes; scaling-On gains 13.41%/10.83%/6.83% for Accurate/Fast/Turbo with audio Off, PCM adds the same small cost, and scaling Off is behaviorally unchanged. Plugin SHA `8d490b6b…`; full method/rejected variants: `docs/provenance/scaling-lookup-table.md`.
- No physical GBA timing/fps/input/audio result; the mGBA replay remains far below the 30 fps working target. PocketNES parity is not established. See `docs/provenance/squash-scaling-restore.md`, `docs/provenance/atari-performance-baseline.md`.

### Kernel re-qualification (2026-11-29)

The 2026-11-29 qualification runs used the bundled prebuilt DSSMM assets in `vendor/offline/kernels/` (release tags v8.4.2 / v8.4.2-omega / v8.4.2-blue / v8.4.2-superfw) via explicit harness overrides; harness defaults still point at the pinned source builds. Inputs: Atari plugin SHA-256 `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404`, Flappy ROM `ad7bc56f0e4ae5938cc06f7cbd9be8a2cc8de715ca4a3eadfb057fd9d260afcb`, PocketNES `56489d3951c43081e5acbf2d508f7794dd2a37a17b5c27c00c72f5da2414256c`, Snail Maze `1f6d866458dac2d1d857037f55339f2531447d0032608e8cf28bd34353366184` (offline copy `vendor/offline/roms/snailmaze.nes`, retrobrews commit `d20061bf9917e8bb8b947d4dba8c59372f5762a0`).

| Profile | Bundled asset | SHA-256 |
|---|---|---|
| ezfomegade | `ezkernelnew-v8.4.2.bin` | `6f1a827b8e1c29ba7fd76d0a473c4eb1bbf50cc547898d964b22f0f609ca5637` |
| ezfomega | `ezkernel-v8.4.2-omega.bin` | `0eeec52bd000bc638aad9197371f4fb7c8a5653a6a3559e7a00c8dde5b6b1d35` |
| ezfblue | `ezbluekernel-v8.4.2-blue.bin` | `5cbe549c5ccfd9f09fc231cebed82d45d23a5048c6d075901552f8b0f7271597` |
| supercard-sd | `superfw-sd-v8.4.2-superfw.fw` | `6682d01b7b6dff5e53b31a5af8f3c86a3af583f32d10e17cd6648df2bb9233bc` |
| supercard-lite | `superfw-lite-v8.4.2-superfw.fw` | `2b9676b27dbedd3ac63029b9169e80e345c70a66337ab3b73789b04433d17157` |
| supercard-chis | `superfw-chis-v8.4.2-superfw.fw` | `f9ecf71d8a185295af580f93afa883288ec34efaaa1e8c3e04514c35e85a620e` |

- EZ: `scripts/verify-ezflash-mgba.sh` with the three `EZ_*_KERNEL_GBA` overrides exited 0 for all lanes (300 frames each, plugin/ROM hashes matched).
- `scripts/verify-six-profile-image.sh` with explicit prebuilt overrides: **PASS** on the 4 GiB exFAT image (32 KiB clusters). Pristine SHA-256 `5c91d113be32bcdf7a2b30b4258ba2a91b78b42b2f6f3765a1d992858cf2a47a` was restored before all six runs; each ran 3,200 frames with `failures=0` / `load_failures=0` and clean `fsck.exfat -n` pre/post. SuperCard SD/Lite/Chis reached cartridge code (~frames 2297/2293/2293) and read 986 blocks; EZ captures are byte-identical (`2e3ec637ff8a87dc0300e6b142808249b48694ec21b9c4bf87734654a399ba92`, consistent with the save/error state). SuperCard Lite/Chis capture `1368734a4d0b6a54047324597615e40f5f68df96d4a17a6d374e6109ea8689d7`, SD `bfb65cf93914eb953b9066a318f212f1561aaa9bd80a2dcca5824038fb48586b`. Summary: `work/six-profile-prebuilt-requal.log`; per-profile logs/captures in `work/six-profile-results/`. Full record: `harnesses/cards.json`.
- Standalone SuperFW smokes with the same .fw files: Chis 300 frames (`fnv64=4215522A25D49A98`), SD/Lite 2,000 frames (`fnv64=E760DCD3B41F1BF8`), all `load_failures=0`.
- Direct Atari + `flappy.a26` launch check (2026-11-29) for the five non-Chis lanes: EZ DE/OMEGA/BLUE and SuperCard SD/Lite each used a fresh FAT32 image with hash-matched plugin/ROM, ran 2,600 frames through the matching existing runner and bundled prebuilt kernel, and showed zero storage failures plus sustained post-handoff plugin/Atari execution and Atari-layout captures. The earlier shared exFAT scenario alone does not establish EZ handoff, but these separate scenarios do in the software model. Full per-lane hashes/evidence/limits: `docs/provenance/atari-firmware-lane-verification.md`.
- Scope: synthetic mGBA/storage-model evidence only. Physical cards, physical GBA timing/input/audio, and hardware EZ handoff stay `UNVERIFIED`; no performance claim from these fixed-frame captures.

## 3. Plugin and card support

Six DSSMM profiles/qualification state: `harnesses/cards.json`; protocol evidence/tests/commands/limits: `harnesses/README.md`. Prebuilt kernels: `vendor/offline/kernels/` (source: voluptuary/dssmm). Reuse existing tests/runners; keep GBA, card/kernel, and SD layers separate.

- SuperCard SD/Lite/Chis: source + fixture + synthetic mGBA paths; prebuilt-v8.4.2 re-qual above passed; current Atari + `flappy.a26` handoff verified on SD/Lite and Chis in software-model scenarios; PocketNES control reaches cartridge code, creates/reads a save, and returns to kernel in the recorded Build769 Chis scenario (older firmware, still distinct). Physical card/timing/persistence `UNVERIFIED`; Chis NOR/SRAM modeling incomplete.
- EZ DE/OMEGA/BLUE: DSSMM fixtures, source builds, synthetic SD/PSRAM/NOR runs; prebuilt-v8.4.2 re-qual above passed; current Atari + `flappy.a26` handoff verified on all three lanes in direct software-model scenarios; PocketNES handoff passed in an older controlled scenario, while the shared exFAT scenario ends in a kernel save/error state. Physical behavior/handoff `UNVERIFIED`.
- Scenario details: `docs/provenance/atari-firmware-lane-verification.md`, `docs/provenance/pocketnes-control.md`, `docs/provenance/supercard-pocketnes-control.md`, `docs/provenance/ezflash-source-audit.md`, `docs/provenance/superchis-source-audit.md`.

## 4. Remaining product work

1. Continue exact-state profiling with comparable baselines after the accepted scaling table; monitor IWRAM/stack margin and preserve output before accepting further changes.
2. Establish physical GBA timing/input evidence when available; re-check `00 00`, console B/W, Restart, and scaling-clear on hardware.
3. Synchronize/validate TIA audio (mGBA WAV non-silent but badly out of sync; physical audibility `UNVERIFIED`): `docs/provenance/tia-audio.md`.
4. Compare menu conventions with PocketNES/Goomba; extend bankswitching, PAL/NTSC, controls, settings, saves after the harness paths stabilize.

Offline setup and full command set: `WORKSPACE.md`. Generated binaries/ROMs/firmware/SD images/build outputs stay ignored/local (`AGENTS.md`).
