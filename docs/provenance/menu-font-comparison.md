# Menu font comparison: Atari plugin vs PocketNES

**Date:** 2026-11-28 UTC
**Scope:** menu text rendering only. These are mGBA screenshots, not physical GBA or card evidence.

## Font asset

`pocketnes/src/font2.lz77` (Dwedit/PocketNES commit
`9c07f3d1d2a26b957769c5cde942060cc9ea6e64`, now vendored at the repository
root with the GamingFanboy365 port on top — the font asset is unchanged) is byte-identical to the plugin's
`2600gba/font/goomba-font.lz77`:

    SHA-256 b510f543304002598c8d7b29f6588b9f599fb36a32ba91f0eb8547ddbf794a12

The palette files are also byte-identical:

    SHA-256 cf41bfea117fdbfd362aaa655cc12540a90624ea57d1d30259478db6dc6dc2da

PocketNES decompresses this LZ77 asset into VRAM tile 298 and displays it with
palette bank 4 (normal) and bank 5 (highlighted). The plugin previously
decompressed the same glyph data but painted every non-zero 4-bpp nibble with a
single 15-bit color, discarding the gray/cyan shade ramps and making the menu
look like bold white text. It now maps each nibble through the palette banks and
uses the highlight bank for the selected row.

## Captures

Both captures are 240x160 RGB PNGs produced by stock mGBA 0.10.2 under Xvfb.

- Atari plugin fixture menu: `2600gba/fixture-0.png` (ignored), built
  with `bash scripts/build-fixture.sh`, opened with mGBA keyboard L+R (`a`+`s`).
- PocketNES menu: `work/PocketNES/pocketnes-test-1.png` (ignored; pre-move bundle
  build capture), built at the pinned PocketNES commit, with a locally generated 24,592-byte mapper-0 NES ROM
  appended behind a 48-byte PocketNES `romheader`. It was opened with the same
  L+R input while the key pair was held.

The PocketNES comparison ROM is deliberately synthetic and stays under ignored
`work/`. It is not a game or a redistributable ROM.

## Result

Both captures contain exactly the same 15 distinct RGB colors. The normal text
uses the gray ramp `(123,123,123)`, `(148,148,148)`, `(181,181,181)`,
`(206,206,206)`, `(231,231,231)`, `(247,247,247)`, `(255,255,255)` and the
selected row uses the cyan ramp `(123,181,181)`, `(140,206,206)`,
`(165,247,247)`, `(189,255,255)`.

The 8x8 pixel block for the selected leading `C` in the Atari menu at `(8,40)`
is byte-for-byte identical to the selected leading `C` in the PocketNES menu at
`(8,32)`, including every antialiasing shade. This confirms the plugin is
rendering the PocketNES glyphs and palette ramps, not merely white text.

The plugin footer now reads:

    2600 GBA - DSSMM by Merkin
    Original work by MikeDX
    & Virtual VCS

The owner-supplied second credit is 37 characters. At the PocketNES font's
fixed 8-pixel advance it needs 296 pixels and cannot fit on one 240-pixel GBA
row, so it is split after `MikeDX` without changing the wording.

## Menu pause and audio toggle

The menu blocks `mainloop()` while it is open, so no Atari instructions or TIA
frames advance. It additionally calls `tia_audio_suspend()` on entry and
`tia_audio_resume()` on exit; PocketNES likewise stops Direct Sound while its
menu is open.

The Audio toggle (now a top-level menu item) defaults Off. With audio off,
`tia_audio_write()` and `tia_audio_refill()` return before doing mixer work and
`tia_audio_silence()` clears SOUNDCNT_H, SOUNDCNT_X, DMA1 control and timer 0
control. Turning the toggle on resets the TIA tone state and arms Direct Sound;
`resume()` starts it when the menu closes. This is a code-path and mGBA baseline
result; physical GBA sound output and timing remain UNVERIFIED.

## Display scaling item

The Display page replaced the old dead `Render: Auto` item with `Scaling: On/Off`. Decoded 240x160 mGBA captures confirmed the label changed `Scaling: Off` → `Scaling: On` after one A press, with the three credit lines unchanged. The default has since been changed to On and the scaler redesigned; see `PROGRESS.md` §1 and `display-scaling.md` for the current geometry and cycle evidence.
