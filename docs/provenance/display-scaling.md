# Display scaling evidence (2026-11-28)

## Owner request and implemented behavior

The owner asked for a Display-menu scaling toggle with a high-quality full-screen **On** mode and the cheapest possible native **Off** mode. The prior dead `Render: Auto` item was replaced by `Scaling: On/Off` in `source/atari2600/ui.c`; the default is Off (`app_data.scaling=0`). Toggling invalidates the pixel cache through `tv_clear_pixel_cache()` while the menu has emulation paused.

### On

`source/atari2600/raster.c` caches all 192 active Atari lines into compact 160-byte rows (`line_ptr=160*line`), then a post-raster pass resamples 192 source rows to 160 output rows:

- Source row for output row `r` is `6*r/5`, with a five-tap weighted blend (`(5-f)/5`, `f/5`) applied independently to the BGR555 red, green, and blue channels when `f != 0`.
- Each 160-pixel source row expands to 240 columns with `x=(3*i)>>1`; even source pixels write one column and odd source pixels write two. A four-pixel TIA playfield bit therefore maps to exactly six GBA columns, preserving the 40-bit horizontal playfield structure.
- Each output row is emitted once both source lines it samples exist; no row is emitted before its data is cached.
- The full 240x160 framebuffer is used.

This is the first high-quality full-screen implementation and is explicitly not claimed as a final optimized path.

### Off

Off writes native 1:1 pixels with no scaling arithmetic:

- Only Atari lines 16..175 are drawn (a 16-line crop at the top and bottom).
- The first drawn line starts at column 40, and each later line advances `line_ptr` by 240, so the 160 active pixels occupy columns 40..199.
- `tv_raster()` skips object/playfield work for lines outside the displayed range in both modes.

Off is cheaper than On, but it draws all 160 visible lines at native 1:1. The previous shipped path used `squash=1` and drew roughly every other line with a vertical stretch, so the Off comparison below is **not** evidence that Off is cheaper than that older squashed display.

## Menu and credit verification

A 240x160 mGBA fixture capture sequence opened the menu, selected Display, captured the initial state, pressed A, and captured the toggled state. The PNG glyphs were decoded against the unpacked PocketNES `font2.lz77` glyph table (nibbles >= 2 are visible after palette shading; nibble 1 is antialiasing).

| Capture | Decoded line at y=40 | SHA-256 |
|---|---|---|
| `source/atari2600/fixture-0.png` | `Scaling: Off` | `60828d4cdb30355edb94686abdf0850add953a525994b2445dd89ec41c0d3261` |
| `source/atari2600/fixture-1.png` | `Scaling: On` | `bf4a5e110cd761b3e91cf85142a9a847a1828837f6324721e93502067a1ca379` |
| `source/atari2600/fixture-2.png` | `Scaling: On` | `bf4a5e110cd761b3e91cf85142a9a847a1828837f6324721e93502067a1ca379` |

All three captures also decode to the exact footer lines `2600 GBA - DSSMM by Merkin`, `Original work by MikeDX`, and `& Virtual VCS`. Each capture has 15 colors, matching the earlier PocketNES menu-font comparison.

Gameplay captures from the final candidate showed the intended bounds: Off x=40..199, y=0..159; On x=0..239, y=0..159. Side-crop policy for comparison images remains documented in `WORKSPACE.md` and `scripts/capture-stella-reference.sh`; On implements a full-screen resample rather than a Stella-style overscan crop.

## Build and harness checks

```sh
source work/offline/devkitpro/devkitarm.sh
bash scripts/build-plugin.sh
bash scripts/test-baseline.sh
SNAILMAZE_ROM=work/test-roms/minimal.nes bash scripts/verify-six-profile-image.sh
```

- Final candidate/plugin SHA-256: `be4757f2a41a0bc218e09256feeb7d2afa24c59092135c2290ec0ff860cd42d1`.
- `scripts/build-plugin.sh` and `scripts/test-baseline.sh` passed.
- All six DSSMM card/kernel profiles passed the shared 4 GiB exFAT gate with zero modeled storage load failures; log `work/six-profile-final2.log`. The script's former `rg` dependency was replaced with `grep -qE` so it runs in the documented workspace without an extra package.
- `main.c` now includes `resource.h` instead of duplicating `struct resource`; the rebuilt candidate remained byte-identical.

## Precise mGBA cycle windows

The same Atari start/stop gate was used for every measurement: TV counter 10, PC `0xF9F9`, `clk=182308` to TV counter 41, PC `0xF9F9`, `clk=799673`. Each run used a fresh 64 MiB FAT32 Chis image, the same key events, and updated observer offsets verified with `arm-none-eabi-nm`. Three repeats of the prior and Off paths produced identical windows and captures. Three On repeats reached the same start gate but not the stop gate within 6,000 external frames; one 20,000-frame run supplied the On stop window below.

| Path | Plugin SHA-256 | Window (mGBA master cycles) | External frames to stop gate |
|---|---|---:|---:|
| Prior squashed display (HEAD baseline) | `32fdfa4988264e6fe2b5ba510ebb45e2aa799848687eae7aaf44d512ac0b5324` | 114,215,730 | 2,500 |
| New scaling Off | `be4757f2a41a0bc218e09256feeb7d2afa24c59092135c2290ec0ff860cd42d1` | 130,890,554 | 2,574 |
| New scaling On | temporary build with `app_data.scaling=1` | 914,630,511 | 6,083 |

At 3,200 external frames, the On build had not yet reached the same Atari stop gate; the On row above required a 20,000-frame run. The three PPM captures are intentionally different because the display paths are different and the captures are sampled after whole external frames, not at an identical mGBA scanout phase.

These are source-shaped mGBA model measurements. They do not establish physical GBA timing, input latency, or sound, and they must not be used to claim that On is production-ready for hardware.

## Limits

- On's weighted vertical resampling adds a per-pixel blend and horizontal expansion pass outside the IWRAM raster loop; its measured cost is high and needs profiling before any performance claim.
- Off is semantically unscaled but is not cheaper than the old every-other-line squashed image because it draws all 160 visible lines.
- Menu captures are mGBA screenshots decoded against the shipped font asset; they verify labels and credits, not physical panel timing.
- EZ plugin handoff, physical card behavior, real GBA speed, and synchronized TIA sound remain `UNVERIFIED`.
