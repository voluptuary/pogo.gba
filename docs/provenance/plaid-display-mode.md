# Plaid display mode (2026-11-29)

`Renderer: Plaid` is a fourth display/renderer mode, selected after Turbo in the Display menu. It uses the existing frame-skip path: four TV frames are skipped and one is drawn (`tv_counter % 5 == 4`). The menu cycles Accurate → Fast → Turbo → Plaid → Accurate. All numbers below are from the SuperFW Build769 Chis **mGBA software model** with the bundled prebuilt kernel; physical GBA speed, input latency, and audio remain `UNVERIFIED`.

## What changed

- `source/atari2600/display.c`: `atari_pace_render()` returns true only when `tv_counter % 5 == 4` for `app_data.renderer == 3`.
- `source/atari2600/ui.c`: menu label `Renderer: Plaid`; renderer index wraps modulo 4.
- No change to TIA timing, emulated CPU, input taps, scaling geometry, palette, pixel cache, or audio code. Skipped frames still run `update_registers()` from the existing frame-skip path. `tv_display()` still calls `tia_audio_refill()`, advances the pace timer, and increments `tv_counter`, so emulated time and audio continue while VRAM output is suppressed.

Fast/Turbo already used the same mechanism with different cadences (`%3 != 0` and `%3 == 2`). Plaid is a fixed cadence, not a new timing model.

## Measurement

Kernel: `vendor/offline/kernels/superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d8a185295af580f93afa883288ec34efaaa1e8c3e04514c35e85a620e`. Runner: `build/harness-cmake/supercard-mgba-runner`; fresh 64 MiB FAT32 image per replay from the exact plugin under test. The precise TV10→41 gate and input taps (`600:0x1,1200:0x1,1800:0x80,1900:0x1`) match `docs/provenance/atari-performance-baseline.md`. Observer offsets were re-read with `arm-none-eabi-nm` and masked to 15-bit IWRAM offsets. Three replays per case were identical and had `load_failures=0`.

| Renderer (scaling On, audio Off) | Plugin SHA-256 (first 12) | Cycles | Capture FNV64 |
|---|---|---:|---|
| Accurate | `8d490b6bda64` | 99,400,553 | `367C55793E5697C4` |
| Fast | `e1a1a2a223a7` | 85,818,072 | `367C55793E5697C4` |
| Turbo | `3754ade3e5c6` | 67,741,222 | `703B1FFA76CFA285` |
| Plaid | `9f4e9f48d5ca` | 60,244,808 | `4370A2B23D96F36C` |

Plaid is **11.07%** fewer model cycles than Turbo at the same TV10→41 gate and scaling/audio settings. This is a display-cadence change: the final framebuffer samples a different Atari frame, so its capture hash is not expected to match the other renderers. All three Plaid PPM captures were byte-identical (SHA-256 `b60ec3bf9c4414fbee375fe07e1e0da8a59065b0e0942ef239a65c2eaff14c6e`, 240×160 RGB). Start/stop game-RAM hashes matched the other renderers (`82ED60596D157A21` / `B41B384D77D63371`); sampled CPU/TIA registers vary with the frame-boundary phase and are not used as parity evidence here.

Audio was checked separately with renderer 3, PCM, scaling On: plugin SHA-256 `ccea7f0b26d033cc00d401ef69f7f449df760205c18d47219d06601895e1018b`, 60,453,568 cycles, `load_failures=0`, `audio_state enabled=1 soundcnt_h=0x030C soundcnt_x=0x0080 dma1_control=0xB640`, capture peak 24576 / RMS² 15460745. FIFO/DMA remained active while four of every five TV frames skipped raster output.

## Checks and limits

The committed default remains renderer 0 (Accurate), audio Off, scaling On. Temporary `main.c` defaults were restored and rebuilt to plugin SHA-256 `fc67aa01b34b469b5ca7c891bb6e7aa711fb4fa73937408be7531885d3e5c159`; `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` pass with that asset, and the runner read the same SHA from the SD image. It is published as GitHub release `0.1.14` with asset `a26.gba`. Raw logs, PPMs, WAV, and CSV rows are under ignored `work/perf/new-kernel-baseline/`. The six-profile exFAT qualification was not repeated for this display-mode addition.
