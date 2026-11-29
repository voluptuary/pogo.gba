# Atari performance evidence on the Chis mGBA model (historical, 2026-11-25/28)

Method and measured results for Atari optimizations. All numbers are **mGBA software-model** observations, not physical GBA timing; physical speed/input/audio remain `UNVERIFIED`. Current candidate/state: `PROGRESS.md` §1.

## Method

- Runner `build/harness-cmake/supercard-mgba-runner` (source `harnesses/src/mgba_supercard_runner.c`), SuperFW Build769 Chis fixture, fresh SD image per run. Exact Atari gate: TV counter 10 (`PC=0xF9F9`, `clk≈182308`) → TV 41 (`PC=0xF9F9`, `clk=799673`, `clkcount=2`), identical input taps **before** the start gate (`600:0x1,1200:0x1,1800:0x80,1900:0x1`); output/state hashes must match. Precise window runs whenever `A26_STOP_ATARI_TV_COUNTER` is set; periodic global tracing (`A26_TRACE_ATARI_GLOBALS`) is optional.
- Observer offsets are read from the linked ELF with `arm-none-eabi-nm` after **every relink** (defaults drift: e.g. `clk 0x60D8`, `clkcount 0x5F4C`, `tv_counter 0x5F5C`, `PC 0x60E4`, `ebeamy 0x68F0`, `pace_frame 0x7BA0`). Runner reads IWRAM only after `runFrame`.
- Three replays per build; accept only identical start/stop CPU/RAM/TIA/RIOT, pixel-cache, VRAM, framebuffer and capture hashes plus `load_failures=0`. An input tap inside the window diverged state and its comparison was discarded. Sampling SP is a sampled margin, not a worst-case stack bound (~44–68 bytes margins seen).
- Original baseline: exFAT 4 GiB image, SHA `b237c4c1…`, 2.71 Atari fps on mGBA's ~59.7 fps timeline (38 rendered frames / 840 GBA frames), ~6.21M model cycles per Atari frame vs a 30 fps budget of ~559k (≈11× gap). FAT32 Chis images later reached ~4.5–4.55 fps in the same model; comparisons across storage images are indicative, not strict.

## Accepted optimizations (all mGBA diagnostic)

| Change | Baseline → candidate cycles (TV10→41) | Gain | Notes |
|---|---:|---:|---|
| `mainloop()` in IWRAM, event queues in EWRAM | 3,179 → 3,083 external frames | ~3.0% | byte-identical capture `c11fdf92…`; placement only |
| `do_screen()` in IWRAM | 3,083 → 3,037 frames (3 runs) | ~1.4% | same capture; SD counts varied widely |
| `decRead()` in IWRAM | 3,036.7 → 3,025 frames | ~0.38% | SP margin ~908 B |
| `-O3` vs `-O2` | 3,025 → 2,989 frames | ~1.2% | +24 B IWRAM; same capture |
| `draw_vector1()` in IWRAM (ROM→IWRAM) | 153,937,508 → 116,551,603 | 24.29% | state/cache/VRAM hashes matched; PPM differed with scan phase — not pixel-parity evidence |
| snapshot `unified_count` per line | 116,551,386 → 116,380,800 | 0.146% | no event-order change |
| event-aware `CTRLPF` local | 115,357,494 → 114,499,940 | 0.743% | preserves mid-line changes; ~4.55 fps |
| collision-mask local cache | 130,890,554 → 118,173,459 | 9.72% | skips `set_collisions(0)`; six runs matched `289473db…` |
| one keypad snapshot per query | 118,173,459 → 118,171,704 | 0.0015% | retained as semantics cleanup, not perf |
| cached `dst` pointer in `draw_vector1()` | 118,171,704 → 117,342,823 | 0.70% | placement only |

Static IWRAM end / sampled SP after these builds: `0x03007D5C` / `0x03007D88` (44-byte sampled gap). Later scaler/menu work changed offsets again.

## Renderer cadence × `do_screen` fast path (2026-11-29)

Question: after adding the common no-boundary `do_screen()` shortcut, did Fast/Turbo stop helping, and did the shortcut still combine with frame skipping? Method: same Chis mGBA TV10→41 gate, identical input taps, offsets re-read from each relinked ELF, default `app_data.renderer` temporarily set to 0/1/2. `work/perf/measure-matrix.sh` ran the full 6-build matrix twice with identical results. "Prefast" is `d46b083^` `cpu.c` with current `display.c`; "current" is HEAD `cpu.c` (the shortcut). All runs `load_failures=0`.

| Renderer | Prefast cycles | Current cycles | Shortcut gain | Current vs current Accurate |
|---|---:|---:|---:|---:|
| Accurate (render all) | 116,457,264 | 114,793,472 | 1.43% | — |
| Fast (render 2/skip 1) | 97,911,103 | 96,245,395 | 1.70% | 16.16% fewer cycles |
| Turbo (render 1/skip 2) | 74,370,815 | 72,705,399 | 2.24% | 36.66% fewer cycles |

Capture FNV64 is stable per renderer across prefast/current (`367C55793E5697C4` for Accurate and Fast, `703B1FFA76CFA285` for Turbo; Turbo differs from Accurate because it ends on a skipped raster cadence, not from state divergence). Conclusion: in the mGBA model the shortcut did **not** regress any renderer; it saves about 1.665M cycles in every mode, so its gains and frame skipping are additive. Physical GBA speed/input latency remains `UNVERIFIED`.

## Rejected experiments (do not re-try without new evidence)

- **ARM-mode `mainloop()`**: per-function `target("arm")` in IWRAM failed to link (`.data` at `0x3009274`); moved to EWRAM → 27,856 B code, only 35 display calls and different framebuffer `cbce2ec7…` vs `3F6510F5…`. Reverted.
- **LTO**: end state diverged (EWRAM/VRAM/RAM/framebuffer hashes all differ) despite faster-looking numbers; reverted and O3 restored.
- **Raster beam-shortcut**, **branch-flattened `do_screen()`**, **unconditional line-start `CTRLPF` hoist**: no measurable gain or inconclusive at whole-frame resolution; reverted.
- **Resolved-color cache** (locals for `pl[0/1].col`, `pf[0].col`, `COLUBK`): candidate never reached the precise gate in 3,000 frames (PC/clock/TV zero, only 2 rendered calls); rejected.
- **Source transplants**: at pinned revisions, `MikeDX/2600_gba` has the same switch loop; `PocketStella` lacks its ARM assembly source; `StellaDS` (GPL-2, DS ARM9) is architectural inspiration only. No code copied.

## Host-only diagnostics

Valgrind Callgrind on the 3,200-frame replay: 99.94% host time in `_GBACoreRunFrame`, 44.27% in `GBAProcessEvents`. This is desktop harness overhead — never optimize mGBA to make Atari appear faster. Guest-PC sampling (`A26_PROFILE_GUEST_PC=1`) placed the hot samples inside `draw_vector1()`; attribution only, not before/after timing.

## Interpretation

Probe shows emulated clock/frame-counter progression, not physical cadence or input latency. `pace_frame=1` at a sample means that display call was not skipped, not a 30/60 fps result. Capture hashes establish repeatability for one cold-boot scenario only — not game correctness, audio, PAL, broad ROM compatibility, or a synchronized Stella match. Profile the ARM code and measure a before/after change on the exact gate before accepting any new optimization.
