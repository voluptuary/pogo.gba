# Prebuilt DSSMM kernels (offline)

These binaries are copied from `voluptuary/dssmm` GitHub releases for reproducible setup (no download required during restore).

DSSMM 8.5.0 is the single kernel base for the harnesses, the six-profile gate and the documentation. Older kernel images are kept only as clearly-labelled historical artifacts under `historical/` for replaying earlier results; they are not supported alternatives.

## Current: DSSMM 8.5.0

All four release tags resolve to source commit [`b675fb73d4391bfcd4a760653419f88be969eca7`](https://github.com/voluptuary/dssmm/tree/b675fb73d4391bfcd4a760653419f88be969eca7). SuperFW is Build 2269 (release title).

| Board | Release tag | Upstream asset | Local file | SHA-256 |
|---|---|---|---|---|
| EZ OMEGA DE Rev. A/B | `v8.5.0` | `ezkernelnew.bin` | `ezkernelnew-v8.5.0.bin` | `831abc6cbe58fec40fd85a84305a5eddd28d57d83647de2dc1cd641b87758f2d` |
| EZ OMEGA | `v8.5.0-omega` | `ezkernel.bin` | `ezkernel-v8.5.0-omega.bin` | `ccafdc302f4d30d2749c1a067659fdb9a2bb51aa21860d67d8b94f5c28ba4a80` |
| EZ BLUE | `v8.5.0-blue` | `ezbluekernel.bin` | `ezbluekernel-v8.5.0-blue.bin` | `d799bc9222d4798c758ef0fb4c4bf256d4c0d646b3197408d2d9a3db8195d06e` |
| SuperChis | `v8.5.0-superfw` | `superfw-chis.fw` | `superfw-chis-v8.5.0-superfw.fw` | `c59fe79880a44c5b0a76141d70e6674fe0a56f6d8add17b844b4ebde7191e038` |
| SuperCard SD | `v8.5.0-superfw` | `superfw-sd.fw` | `superfw-sd-v8.5.0-superfw.fw` | `4e34c6c8799f296106f9420340b9f11148bfc7138d9691267a13f34cfc2ed0ab` |
| SuperCard Lite | `v8.5.0-superfw` | `superfw-lite.fw` | `superfw-lite-v8.5.0-superfw.fw` | `1ceebd59a930d3874a5e50f829c89fe0d4356f9063ed89d43f9f4a600b9dc6b4` |

The release `license-update.zip` is retained as `dssmm-license-update-v8.5.0.zip`. Optional artwork is `dssmm-folder-art-v8.5.0.zip`. Full hashes are recorded in `../SHA256SUMS` and `../../../harnesses/cards.json`.

## Historical: DSSMM 8.4.3 (in `historical/`)

All four 8.4.3 release tags resolve to source commit `dcc53bc25fdbff3501ef78b7f6daf35c93f43f3f`. SuperFW is Build 1259 (the kernels README previously recorded 1096; the release binaries were updated in place, see DSSMM `docs/current-builds.md`). Retained for replaying earlier results only.

- `historical/ezkernelnew-v8.4.3.bin` — EZ-FLASH OMEGA Definitive Edition Rev. A/B
- `historical/ezkernel-v8.4.3-omega.bin` — EZ-FLASH OMEGA
- `historical/ezbluekernel-v8.4.3-blue.bin` — EZ-FLASH BLUE
- `historical/superfw-chis-v8.4.3-superfw.fw`, `historical/superfw-sd-v8.4.3-superfw.fw`, `historical/superfw-lite-v8.4.3-superfw.fw` — SuperFW
- `historical/dssmm-license-update-v8.4.3.zip`, `historical/dssmm-folder-art-v8.4.3.zip`

## Historical: DSSMM 8.4.2 (in `historical/`)

The following assets remain available for replaying earlier results only.

### EZ-FLASH (prebuilt)

- `historical/ezkernelnew-v8.4.2.bin` — from release tag `v8.4.2`, asset `ezkernelnew.bin` (EZ-FLASH OMEGA Definitive Edition Rev. A/B)
- `historical/ezkernel-v8.4.2-omega.bin` — from release tag `v8.4.2-omega`, asset `ezkernel.bin` (EZ-FLASH OMEGA)
- `historical/ezbluekernel-v8.4.2-blue.bin` — from release tag `v8.4.2-blue`, asset `ezbluekernel.bin` (EZ-FLASH OMEGA DE B / BLUE; upstream notes hardware untested)

### SuperFW (prebuilt)

- `historical/superfw-chis-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-chis.fw`
- `historical/superfw-sd-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-sd.fw`
- `historical/superfw-lite-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-lite.fw`

### Optional artwork

- `historical/dssmm-folder-art-v8.4.2.zip` — from DSSMM release `v8.4.2` (`folder-art.zip`). Place as `work/folder-art.zip` or set `FOLDER_ART_ZIP` before running `scripts/make-sd-image.sh`.

Source: https://github.com/voluptuary/dssmm (see `harnesses/cards.json` for recorded commit/tags and SHA-256).
