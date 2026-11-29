# Squash-scaler restore and skip/redraw A/B (2026-11-28, historical)

Why the post-`e25691a` scalers were removed, and the measured skip-vs-redraw result. **Current scaler state: `PROGRESS.md` §1 and `docs/provenance/scaling-lookup-table.md`; the k=6→5 variant below is historical.**

## Why the resamplers were wrong

- `b0eeea0`/`30361f7` HQ: cached source lines at `line_ptr=160*line`; read pass used `src=6*row/5` and wrote `screen[240*row + (3*i)>>1]`.
- `d87cb84` line-selection: wrote source line to cache row `(line*5+2)/6`, then read row `(row*5+2)/6` — the forward formula used as if it were its own inverse — and stored at a 160-wide pitch on a 240-wide framebuffer.

Neither read pass inverted its write pass, so rows sampled the wrong source lines and stores landed mid-row: skewed/duplicated image (`work/visual-1.ppm`). This was a renderer mapping defect, not a harness/card issue. Restored approach: **one mapping, one pass, direct 240-wide stores**. The accepted lookup-table optimization preserves this mapping exactly; it only precomputes the row pointer and skip decision (`docs/provenance/scaling-lookup-table.md`).

## Restored k=6→5 variant (superseded)

`line_ptr=35+vwidth*(line-(line+1)/6)` for `line<192`; `tv_ptr=line_ptr`; 192→160 rows, cols 35..194, rows 0..159; 32 rows receive two lines. Native Off unchanged. Resample helpers removed; `tv_clear_pixel_cache()` still invalidates `bscreen`.

## A/B: redraw vs skip (mGBA, TV 10→101, identical state, 3/3)

Observer offsets from `prototype.elf` via `arm-none-eabi-nm`: `clk 0x60D8`, `clkcount 0x5F4C`, `tv_counter 0x5F5C`, `program_counter 0x60E4`, `ebeamy 0x68F0`, `pace_frame 0x7BA0`, `hbeam_state 0x65BC`, `vbeam_state 0x65C8`.

| Variant | Behavior | Stop frame | Master cycles |
|---|---|---:|---:|
| Redraw | all 192 lines; 6th drawn over previous row | 3300 | 335,095,367 |
| Skip | repeating line not drawn (state work still runs) | 3241 | 323,191,400 |

Skip saves 11,903,967 cycles (3.55%) over 91 Atari TV frames. Both cover rows 0..159. Mean error vs ideal nearest line: redraw 0.34, skip 0.50 source lines — sub-pixel at GBA resolution. Skip won on speed; later owner hardware testing drove the move to k=5→4 + `line<195` (see `PROGRESS.md`).

**Measurement trap:** the runner loads the plugin from the SD image, not the build tree. Restage with `PLUGIN_GBA=source/atari2600/prototype.gba bash scripts/make-sd-image.sh` after every rebuild, and restore the pristine image before each run; otherwise comparisons silently reuse a stale binary.

## Verification of that era

`build-plugin.sh`, `test-baseline.sh`, six-profile gate passed for SHA `6b7d2b22…`; stock-mGBA captures covered rows 0..159 at cols 35..194; Stella reference (`work/stella/flappy-240x160.png`, 12 px crop) matched composition/vertical coverage only. Timing is mGBA-model; physical speed/input/audio `UNVERIFIED`.
