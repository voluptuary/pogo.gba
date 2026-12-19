[![Sponsor voluptuary](https://img.shields.io/badge/Sponsor-voluptuary-%23EA4AAA?style=flat&logo=github-sponsors)](https://github.com/sponsors/voluptuary)

# pogo.gba

Testing and development platform for PogoShell plugins for the GBA, with a reproducible offline build/test harness (six DSSMM SuperCard/EZ-Flash profiles plus mGBA card-model runners).

Plugin sources in this repo:

- **2600 GBA** (`2600gba/`) — Atari 2600 emulator; the primary focus.
- **PCEAdvance** (`pceadvance/`) — PC Engine / TurboGrafx-16 emulator (FluBBa's v7.5 base).
- **Satoru** (`satoru/`) — Game Boy / Game Boy Color emulator.
- **NGPGBA** (`ngpgba/`) — Neo Geo Pocket / Neo Geo Pocket Color emulator.
- **S8GBA** (`s8gba/`) — SEGA 8-bit emulator (Master System, Game Gear, SG-1000/SC-3000, Mark III and related systems).
- **PocketNES** (`pocketnes/`) — NES emulator, also the PogoShell control plugin used for harness work.
- **GBAvid** (`gbavid/`) — `.agv` video player.
- **GBAmp3** (`gbamp3/`) — MP3 player.
- **GBAtxt** (`gbatxt/`) — text/`.md` viewer and editor.
- **GBA Image Viewer** (`image/`) — JPG/BMP/GIF/PNG viewer.

Published builds are on the [Releases page](https://github.com/voluptuary/pogo.gba/releases); `current/` keeps the last published binary for each plugin.

New here? Start with `HANDOFF.md` (recovery index), `WORKSPACE.md` (offline setup, build, and check commands), and `PROGRESS.md` (current state and measured evidence). Source layout is indexed in `src/README.md`; harness details are in `harnesses/README.md`; licensing and third-party credits are in `LICENSE` and `THIRD_PARTY_NOTICES.md`. Harness evidence is not hardware proof — physical GBA/card results are recorded separately in `PROGRESS.md`.
