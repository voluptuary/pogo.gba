# gbavid — AGV video player plugin for DSSMM (PogoShell)

Plays `.agv` videos (the single-file stream format from the
[EZ-FLASH .AGV Studio](https://gbavideo.github.io/gbc/ezflash-agv-encoder.html))
directly in DSSMM kernels, alongside the other plugins in this repository:
select a `.agv` file in the kernel menu and `SYSTEM/PLUG/agv.gba` launches
with the file appended (small files), or the plugin's own SD browser streams
large files (up to 2 GiB) from the card.

## Layout

- `plugin/` — the PogoShell plugin (this repository's code): DSSMM entry
  preserving the kernel argument block, appended-file autoplay, SD file
  browser + streaming playback, AGV decode core adapted from the upstream
  player (see below).
- `gbaSD/` — SD card access for SuperCard SD, EZ-Flash Omega/DE and
  EverDrive GBA (history-preserving subtree import, upstream commits are
  ancestors of `main`). Provides the unified `cart_io` API used by the
  plugin's FatFs diskio layer on every DSSMM kernel family.
- `upstream-player/` — pristine copies of the upstream EZ-FLASH SD player
  sources (`player_sd.c`, `diskio.c`) and encoder scripts from the
  gbavideo.github.io site repo at the pinned commit below. Reference and
  provenance only; the plugin does not build these files directly.
- `encoder/` — `make_sample_agv.py`, a format-compatible AGV encoder used
  to generate the test sample (moving-box synthetic clip + tone) without a
  browser/ffmpeg dependency.

## Upstream sources and licenses

See `THIRD_PARTY_NOTICES.md` (repo root) for the authoritative record:
gbaSD (GPL-3.0-or-later; SuperCard driver from SuperFW by David Guillen
Fandos, EZ-Flash Omega driver by Halim Jarrar, EverDrive driver ported from
krikzz's edio-gba under MIT, FatFs R0.15 by ChaN) and the argie EZ-FLASH
.AGV player/encoder sources (no license stated upstream; handled as
GPL-2.0 per repository policy).

## AGV format (as implemented by the upstream player)

- 40-byte header (`AgvHeaderFixed`): magic `AGV1`, total frames, vblanks
  per frame, audio rate, audio bytes per vblank, audio offset, keyframe
  interval, 15s/30s seek frame counts, timer-0 reload.
- Per-frame u32 index table (bit 31 set = keyframe; offsets relative to
  file start for standalone `.agv`).
- Frames: 600-byte mode map (2400 4×4 cells, 2 bits each) + u16 payload
  stream. Modes: 0 = copy previous (keyframe: last color), 1 = solid color,
  2 = two colors + 16-bit mask, 3 = four colors + two masks. Decoded into
  VRAM mode 3 (240×160 BGR555).
- Audio: 8-bit signed PCM region at `audio_offset`, played via DirectSound
  FIFO A (DMA1) clocked by Timer 0, Timer 1 cascade counting samples for
  pacing/seek.

Large files stream sector-by-sector through FatFs (FAT32 and exFAT, 64-bit
LBA) — no whole-file preload — so files up to 2 GiB play on every kernel.

## Build and test

```sh
source work/offline/devkitpro/devkitarm.sh
python3 gbavid/encoder/make_sample_agv.py work/gbavid/sample.agv
make -C gbavid/plugin
# DSSMM appended-file launch (Chis), then all six kernel profiles:
PLUGIN_NAME=agv PLUGIN_GBA=gbavid/plugin/agv.gba \
PLUGIN_ROM=work/gbavid/sample.agv \
TEST_FRAMES=5200 bash scripts/test-plugin.sh
PLUGIN_NAME=agv PLUGIN_GBA=gbavid/plugin/agv.gba \
PLUGIN_ROM=work/gbavid/sample.agv \
  bash scripts/verify-harness.sh   # staging check only
```

Physical card behavior remains `UNVERIFIED`; verification is the mGBA
DSSMM harness (see `harnesses/README.md`).
