[![Sponsor voluptuary](https://img.shields.io/badge/Sponsor-voluptuary-%23EA4AAA?style=flat&logo=github-sponsors)](https://github.com/sponsors/voluptuary)

# pogo.gba

Testing and development platform for PogoShell plugins for the GBA, with a reproducible offline build/test harness (six DSSMM SuperCard/EZ-Flash profiles plus mGBA model runners).

Plugins in this repo:

- **Atari 2600** (`2600gba/`) — the primary focus; latest release `Atari 2600 GBA Plugin v0.3.10`.
- **Satoru** (`satoru/`) — Game Boy/Game Boy Color emulator plugin; latest release `Satoru v0.99-rc1 Merkin's Mix`.
- **NGPGBA** (`ngpgba/`) — Neo Geo Pocket/Color emulator plugin based on FluBBaOfWard/NGPGBA; latest release `NGPGBA v0.6.0 Merkin's Mix` (`.gba` lane).
- **PocketNES** (`pocketnes/`) — NES emulator plugin (Dwedit) used as the PogoShell control plugin for harness work, with GamingFanboy365/pocketnes changes ported on top.

New here? Start with `HANDOFF.md` (recovery index), `WORKSPACE.md` (offline setup, build, and check commands), and `PROGRESS.md` (current state and measured evidence). Harness details are in `harnesses/README.md`; licensing and third-party credits are in `LICENSE` and `THIRD_PARTY_NOTICES.md`.
