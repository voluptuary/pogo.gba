# Third-Party Notices and Attributions

This repository contains original work and third-party/open-source components.
Each component remains under its own license. When distributing binaries or
source, comply with all applicable licenses.

## Repository licensing summary

- **Default repository license:** GNU General Public License, version 2
  (`LICENSE`), unless a file or directory states otherwise.
- **Component licenses:** see sections below and license files kept with each
  component.
- **If outside software brought into this repository does not state a license,**
  treat it as GPL-2.0 for repository handling until the actual license is
  verified, and record the verification in this file.

## Satoru

- **Path:** `satoru/`
- **Upstream project:** Satoru (Game Boy / Game Boy Color emulator for GBA)
- **Upstream author:** Excalica
- **Upstream source:** https://github.com/Excalica/Satoru
- **Imported revision:** `305237271e9bd91ca5405f877e5163e3a6fa0bcc`
  (upstream `v0.99-rc1`, 2026-12-05), merged history-preserving into
  `satoru/` (subtree merge; upstream commits are ancestors of `main`).
  Previous import was upstream `4436f2b` ("Version v0.9-rc1").
- **Local changes on top (Merkin's Mix, reapplied on the import):** text
  main menu instead of icon tiles; Display-menu palette row and preview
  fixes; shoulder-button hotkey on release; `DATA2` trimmed to
  `fontpal.bin designs.bin` (menu-icon/logo3D bins not embedded, icon-tile
  menu not carried over); upstream Rocket Games/Wisdom Tree mapper support
  kept from upstream. The upstream RTC clock menu is included as a text
  menu entry (hidden when the game has no MBC3/HuC-3/TAMA5 clock).
- **License:** GPL-2.0-or-later (see `satoru/LICENSE`)
- **Original copyright notice retained (from upstream Satoru README, as
  imported into this repository):**

  > Copyright (C) 2026 Excalica
  >
  > Satoru is free software: you can redistribute it and/or modify it under the
  > terms of the GNU General Public License as published by the Free Software
  > Foundation, either version 2 of the License, or (at your option) any later
  > version (GPL-2.0-or-later). It is distributed WITHOUT ANY WARRANTY; see
  > [LICENSE](LICENSE) for details.

- **Upstream credits retained by Satoru:** FluBBa (Goomba), Dwedit (Goomba
  Color), EvilJagaGenius/Jaga (Jagoomba Color), Minucce, Sterophonick,
  EZ-Flash, Nuvie, Radimerry, Therealteamplayer (Jagoomba Color), Michele
  Primavera/michyprima (MiGoomba, Maelle), Endrift (mGBA), Lior Halphon/LIJI32
  (SameBoy), Sindre Aamås/libretro (Gambatte), Nintendo Power 62-83 (Super Game
  Boy palettes), gbdev (Pan Docs), and others listed in Satoru source/history.
- **Local modifications:** this repository contains modified Satoru source files;
  modified files carry a top-of-file notice stating they were modified in this
  repository. Full change history is in Git.

## miniLZO (bundled in Satoru)

- **Path:** `satoru/src/minilzo.107/`
- **Author:** Markus Franz Xaver Johannes Oberhumer
- **License:** GNU General Public License v2+ (see `satoru/src/minilzo.107/COPYING`)
- **Copyright:** Copyright (C) 1996-2000 Markus Franz Xaver Johannes Oberhumer

## a26 / Atari 2600 GBA plugin

- **Path:** `a26/`
- **License:** GPL-3.0-or-later for repository adaptations as stated in source
  headers; upstream Virtual VCS/x2600-derived sources retain their original GPL
  notices. See `a26/COPYING` and `a26/NOTICE.txt`.
- **Upstream provenance (from `a26/NOTICE.txt`):** Experimental DSSMM Atari2600
  plugin based on MikeDX/2600_gba (upstream commit
  `2eb18dd8a5b832c939efe510b4e493ad4cf25437`). Virtual VCS/X2600: Alex Hornby,
  Daniel Boris and the x64 contributors. See `a26/CREDITS` and notices retained
  in each source file.
- **Local modifications:** files modified in this repository carry a
  top-of-file notice where applicable; Git history records details.

## DSSMM / DSSMM-related harness code

- **Path:** `harnesses/third_party/dssmm/`
- **DSSMM license:** Apache License 2.0 (`harnesses/third_party/dssmm/LICENSE`)
- **SuperFW (bundled under DSSMM):** GPL-3.0
  (`harnesses/third_party/dssmm/superfw/COPYING`), with additional license
  files under `harnesses/third_party/dssmm/superfw/docs/licenses/`.
- **Prebuilt 8.4.3 test kernels:** unmodified upstream release assets from
  `dcc53bc25fdbff3501ef78b7f6daf35c93f43f3f`; see
  `vendor/offline/kernels/README.md` for corresponding source, per-board tags,
  and the release license archive.
- **Local modifications:** no repository-local modifications to tracked DSSMM
  third-party source files at the time of this notice unless explicitly marked.

## mGBA (test harness dependency)

- **Path:** `harnesses/third_party/mgba/`
- **License:** Mozilla Public License 2.0 (`harnesses/third_party/mgba/LICENSE`)
- **Local modifications:** no repository-local modifications to tracked mGBA
  third-party source files at the time of this notice unless explicitly marked.

## Test ROMs / assets

- **Path:** `test-roms/`
- **flappy.a26:** test ROM used for harness validation. Provenance/license must
  be verified before redistribution outside the established project workflow;
  if license is not stated, treat as GPL-2.0 for repository handling until
  verified and recorded here.
- **Path:** `test-roms/gameboy/`
- **Game Boy display/PPU tests:** CGB Acid Hell, CGB Acid2, DMG Acid2, and a
  selected Mealybug Tearoom PPU subset, authored by Matt Currie
  (`mattcurrie`). The Acid Hell and Mealybug files were sourced from
  [`c-sp/gameboy-test-roms` v7.0](https://github.com/c-sp/gameboy-test-roms/releases/tag/v7.0);
  Acid2 binaries were sourced from the upstream `mattcurrie/cgb-acid2` v1.1
  and `mattcurrie/dmg-acid2` v1.0 releases. Each test project is MIT-licensed;
  its license text is retained under `test-roms/gameboy/licenses/`. ROM
  provenance, expected-image notes, and SHA-256 checksums are in
  `test-roms/gameboy/README.md`.

## Vendor offline binaries

- **Path:** `vendor/offline/`
- **Contents:** pinned offline build inputs/kernels/firmware used by harnesses.
- **License/provenance:** recorded in `docs/provenance/` and component source
  locations where available. Do not add proprietary firmware or copyrighted
  ROMs. If a component has no stated license, treat as GPL-2.0 for repository
  handling until verified and recorded.

## Repository source availability

Source code for repository-maintained components is in Git at this repository
root. See `src/README.md` for the root source index.
