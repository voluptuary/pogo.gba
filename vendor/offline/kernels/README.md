# Prebuilt DSSMM kernels (offline)

These binaries are copied from `voluptuary/dssmm` GitHub releases for reproducible setup (no download required during restore).

## Current: DSSMM 8.4.3

All four release tags resolve to source commit [`dcc53bc25fdbff3501ef78b7f6daf35c93f43f3f`](https://github.com/voluptuary/dssmm/tree/dcc53bc25fdbff3501ef78b7f6daf35c93f43f3f). SuperFW is Build 1096.

| Board | Release tag | Upstream asset | Local file |
|---|---|---|---|
| EZ OMEGA DE Rev. A/B | `v8.4.3` | `ezkernelnew.bin` | `ezkernelnew-v8.4.3.bin` |
| EZ OMEGA | `v8.4.3-omega` | `ezkernel.bin` | `ezkernel-v8.4.3-omega.bin` |
| EZ BLUE | `v8.4.3-blue` | `ezbluekernel.bin` | `ezbluekernel-v8.4.3-blue.bin` |
| SuperChis | `v8.4.3-superfw` | `superfw-chis.fw` | `superfw-chis-v8.4.3-superfw.fw` |
| SuperCard SD | `v8.4.3-superfw` | `superfw-sd.fw` | `superfw-sd-v8.4.3-superfw.fw` |
| SuperCard Lite | `v8.4.3-superfw` | `superfw-lite.fw` | `superfw-lite-v8.4.3-superfw.fw` |

The release `license-update.zip` is retained as `dssmm-license-update-v8.4.3.zip`. Optional artwork is `dssmm-folder-art-v8.4.3.zip`, byte-identical to `8.4.2`. Full hashes are recorded in `../SHA256SUMS` and `../../../harnesses/cards.json`.

## Historical: DSSMM 8.4.2

The following assets remain available for replaying earlier results.

### EZ-FLASH (prebuilt)

- `ezkernelnew-v8.4.2.bin` — from release tag `v8.4.2`, asset `ezkernelnew.bin` (EZ-FLASH OMEGA Definitive Edition Rev. A/B)
- `ezkernel-v8.4.2-omega.bin` — from release tag `v8.4.2-omega`, asset `ezkernel.bin` (EZ-FLASH OMEGA)
- `ezbluekernel-v8.4.2-blue.bin` — from release tag `v8.4.2-blue`, asset `ezbluekernel.bin` (EZ-FLASH OMEGA DE B / BLUE; upstream notes hardware untested)

### SuperFW (prebuilt)

- `superfw-chis-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-chis.fw`
- `superfw-sd-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-sd.fw`
- `superfw-lite-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-lite.fw`

### Optional artwork

- `dssmm-folder-art-v8.4.2.zip` — from DSSMM release `v8.4.2` (`folder-art.zip`). Place as `work/folder-art.zip` or set `FOLDER_ART_ZIP` before running `scripts/make-sd-image.sh`.

Source: https://github.com/voluptuary/dssmm (see `harnesses/cards.json` for recorded commit/tags and SHA-256).
