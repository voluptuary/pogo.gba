# Squash-scaling restore (2026-11-28)

## Owner request

The owner reported that every scaling implementation after the `e25691a` release build produced skewed or corrupted images, and asked to roll the scaler back to that method with one change: keep the squash renderer but make the displayed image 160 GBA rows tall instead of the half-height band it produced. Other recent work (menu restructure, audio fix, raster-loop optimizations) had to stay.

## What the post-`e25691a` attempts did wrong

Three different On paths shipped after `e25691a`, and each one split the work into a *write* pass and a separate *read/resample* pass with two different line-to-row formulas:

- `b0eeea0`/`30361f7` high-quality resample: cached source lines at `line_ptr=160*line`, then a post-raster pass read them back with `src=6*row/5` and wrote `screen[240*row + (3*i)>>1]`.
- `d87cb84` line-selection (the last one before this restore): wrote source line `line` to cache row `(line*5+2)/6`, then the resample pass read row `(row*5+2)/6` — the same forward formula used as if it were an inverse, and it wrote framebuffer pixels at a 160-wide pitch (`screen[160*line + i]`) on a 240-wide framebuffer.

Because the read pass never inverts the write pass, rows are sampled at the wrong source line and the direct framebuffer stores land mid-row, so the picture is skewed and duplicated. `work/visual-1.ppm` from that attempt shows the game image compressed into the top band and repeated. No hardware model or card harness change is involved; this was purely a renderer mapping defect.

## Restored method

`source/atari2600/raster.c` now uses the `e25691a` squash structure with a single mapping and a single pass:

- `tv_raster1()` sets `line_ptr = 35 + vwidth * row` with `row = line - (line+1)/6` for `line < 192`. `vwidth` is 240, so `line_ptr` is a direct framebuffer/`bscreen` index: column 35, row `row`.
- `draw_vector1()` starts at `tv_ptr = line_ptr` in both modes, so each of the 160 pixels of a line is stored once at `screen[240*row + 35 + x]`. There is no second pass, no blend, and no horizontal expansion, so no code path can mix rows or pitches.
- `tv_raster()` runs the scaling path for lines 0..191 and skips the line that repeats the previous row (see the A/B below). The native **Off** path is unchanged.
- The resample helpers (`blend5`, `tv_scale_row`, `tv_scale_begin`, `tv_scale_ready`) and their state are removed; `tv_clear_pixel_cache()` still invalidates `bscreen` when the menu toggles Scaling.

The mapping covers every output row exactly:

| property | value |
|---|---|
| source lines used | 0..191 (192 active Atari lines) |
| output rows written | 0..159 (no gaps) |
| rows receiving two lines | 32 (lines 5, 11, 17, …, 191) |
| image band | rows 0..159, columns 35..194 (160 pixels wide, unchanged from `e25691a`) |
| vertical scale | 192 → 160 (0.833), horizontal 1:1 |

## Redraw versus skip A/B

Both variants were built from this tree, staged onto their own freshly rebuilt SD image, and measured with the same precise Chis mGBA window (`A26_START_ATARI_TV_COUNTER=10`, `A26_STOP_ATARI_TV_COUNTER=101`, identical Atari start/stop state). Observer offsets were re-derived from the linked `prototype.elf` with `arm-none-eabi-nm`: `clk` `0x60D8`, `clkcount` `0x5F4C`, `tv_counter` `0x5F5C`, `program_counter` `0x60E4`, `ebeamy` `0x68F0`, `pace_frame` `0x7BA0`, `hbeam_state` `0x65BC`, `vbeam_state` `0x65C8`.

| Variant | Behavior | External frame at stop | Window (mGBA master cycles) | Repeats |
|---|---|---:|---:|---|
| Redraw | all 192 lines drawn; the sixth line of each group is drawn over the previous row | 3300 | 335,095,367 | 3/3 identical |
| Skip (kept) | the repeating line is not drawn; its `tv_raster1()` state work still runs | 3241 | 323,191,400 | 3/3 identical |

Skip is 11,903,967 master cycles (3.55%) cheaper over the same 91 Atari TV frames, which is the cost of 32 `draw_vector1()` calls (~130k cycles per Atari frame). Both variants produced captures covering rows 0..159 with the image band at columns 35..194. Sampling accuracy against the ideal nearest line (`1.2*row`): redraw 0.34 source lines mean absolute error, skip 0.50 source lines (0.28 versus 0.42 GBA rows) — sub-pixel at GBA resolution. Skip was kept as the better performer; switching to redraw is a one-line change in `tv_raster()`.

A measurement trap worth remembering: the runner loads the plugin from the SD image, not from the build tree. The first A/B attempt restaged nothing and compared the same binary twice; the image must be rebuilt with `PLUGIN_GBA=source/atari2600/prototype.gba bash scripts/make-sd-image.sh` after every rebuild before it means anything.

## Verification

```sh
source work/offline/devkitpro/devkitarm.sh
bash scripts/build-plugin.sh
bash scripts/capture-fixture.sh
bash scripts/test-baseline.sh
SNAILMAZE_ROM=work/test-roms/minimal.nes bash scripts/verify-six-profile-image.sh
scripts/capture-stella-reference.sh test-roms/flappy.a26 work/stella/flappy-240x160.png 12
```

- `bash scripts/test-baseline.sh` passed for plugin SHA-256 `6b7d2b2273579c0e5435d2d9548851d4a64b18af1d68ae9bb1f9db00e6e6e754` (PogoShell ABI, SuperCard model, mGBA core smoke, fixture boots).
- Stock-mGBA fixture captures of `flappy.a26` report content on rows 0..159 (previously rows 25..121 for the half-height squash band) with the image at columns 35..194 and straight, unskewed tree edges.
- Six DSSMM profiles: see `work/six-profile-scaler.log` and `PROGRESS.md`.
- The desktop Stella reference (`work/stella/flappy-240x160.png`, 160x192 TIA viewport, 12 px side crop, nearest-neighbour to 240x160) shows the same composition: patterned ceiling at the top, tree columns, score bar at the left edge, and the bottom marks on the last rows. It is a visual diagnostic only; the GBA image is 160 px wide (columns 35..194) while the Stella reference is scaled to the full 240 columns, so the two are compared for structure and vertical coverage, not pixel equality.

## Limits

- All timing above is mGBA software-model timing. Physical GBA speed, input latency, and sound remain `UNVERIFIED`.
- The 192 → 160 vertical reduction drops 32 source lines per frame (unavoidable at this height); a raster effect landing on one of those lines is delayed by one output row in the kept variant.
- The horizontal image width is still 160 pixels at columns 35..194, exactly as in `e25691a`; only the vertical extent changed, per the owner's request.
- Launching the plugin through the baseline key sequence on the 64 MiB FAT32 image reached the game in every pristine-restored run, but two earlier runs without restoring the image ended on the kernel file browser. Restore the pristine image before each runner invocation, as `harnesses/README.md` already requires.
