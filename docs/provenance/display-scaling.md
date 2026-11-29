# Display scaling: first full-screen experiment (2026-11-28, superseded)

Historical record of the HQ resampler and scaling toggle. **Current scaler/menu state: `PROGRESS.md` §1 and `docs/provenance/squash-scaling-restore.md`.**

## What was tried

`Render: Auto` was replaced by `Scaling: On/Off` in `ui.c`; toggling invalidates `bscreen` via `tv_clear_pixel_cache()` while the menu pauses emulation. **HQ On** cached all 192 active lines at `line_ptr=160*line`, then a separate post-raster pass resampled with `src=6*row/5` + a five-tap BGR555 blend and expanded 160→240 cols via `x=(3*i)>>1` (each TIA playfield bit → 6 GBA columns). **Off** drew native 1:1 lines 16..175 at cols 40..199 (16+16 crop). Final candidate SHA `be4757f2…`.

This HQ path and the later line-selection resampler were **rejected**: their read pass did not invert the write pass and stored at a 160-wide pitch on a 240-wide framebuffer, producing skewed/duplicated images. See `squash-scaling-restore.md`.

## Menu/font verification (still relevant)

Fixture captures decoded against the unpacked PocketNES `font2.lz77` glyph table (nibbles ≥2 visible; 1 = antialias):

| Capture | Decoded y=40 | SHA-256 |
|---|---|---|
| `fixture-0.png` | `Scaling: Off` | `60828d4cdb30355edb94686abdf0850add953a525994b2445dd89ec41c0d3261` |
| `fixture-1.png` / `fixture-2.png` | `Scaling: On` | `bf4a5e110cd761b3e91cf85142a9a847a1828837f6324721e93502067a1ca379` |

All three decode to the footer lines `2600 GBA - DSSMM by Merkin`, `Original work by MikeDX`, `& Virtual VCS` (15 colors). See `menu-font-comparison.md`.

## Early cycle window (superseded measurements)

Gate: TV counter 10, PC `0xF9F9`, `clk=182308` → TV 41, PC `0xF9F9`, `clk=799673`; fresh 64 MiB FAT32 Chis image per run, identical key events, observer offsets from `arm-none-eabi-nm`.

| Path | Plugin SHA | mGBA master cycles | External frames |
|---|---|---:|---:|
| Prior squashed display (0.0.1) | `32fdfa498826…` | 114,215,730 | 2,500 |
| HQ-era scaling Off | `be4757f2a41a…` | 130,890,554 | 2,574 |
| HQ-era scaling On | temporary (`scaling=1`) | 914,630,511 | 6,083 |

On needed a 20,000-frame run to reach the stop gate; captures differ because they are sampled after whole external frames, not at identical scanout phase. mGBA model only — **not** physical timing or production readiness. All six DSSMM profiles passed the shared exFAT gate then (`work/six-profile-final2.log`); `rg` was replaced with `grep -qE` in `verify-six-profile-image.sh`.
