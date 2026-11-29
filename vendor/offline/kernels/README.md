# Prebuilt DSSMM kernels (offline)

These binaries are copied from `voluptuary/dssmm` GitHub releases for reproducible setup (no download required during restore).

## EZ-FLASH (prebuilt)

- `ezkernelnew-v8.4.2.bin` — from release tag `v8.4.2`, asset `ezkernelnew.bin` (EZ-FLASH OMEGA Definitive Edition Rev. A/B)
- `ezkernel-v8.4.2-omega.bin` — from release tag `v8.4.2-omega`, asset `ezkernel.bin` (EZ-FLASH OMEGA)
- `ezbluekernel-v8.4.2-blue.bin` — from release tag `v8.4.2-blue`, asset `ezbluekernel.bin` (EZ-FLASH OMEGA DE B / BLUE; upstream notes hardware untested)

## SuperFW (prebuilt)

- `superfw-chis-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-chis.fw`
- `superfw-sd-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-sd.fw`
- `superfw-lite-v8.4.2-superfw.fw` — from release tag `v8.4.2-superfw`, asset `superfw-lite.fw`

## Optional artwork

- `dssmm-folder-art-v8.4.2.zip` — from DSSMM release `v8.4.2` (`folder-art.zip`). Place as `work/folder-art.zip` or set `FOLDER_ART_ZIP` before running `scripts/make-sd-image.sh`.

Source: https://github.com/voluptuary/dssmm (see `harnesses/cards.json` for recorded commit/tags and SHA-256).
