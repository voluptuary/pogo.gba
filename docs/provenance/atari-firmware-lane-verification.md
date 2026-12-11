# Atari/Flappy launch verification on the other five DSSMM firmware lanes (2026-11-29)

Chis has repeated Atari plugin evidence, but the earlier shared six-profile exFAT gate only proved that the SD image and plugin/ROM were readable on all six models: SuperCard SD/Lite/Chis reached cartridge code, while the three EZ lanes ended at a kernel save/error dialog (`PROGRESS.md` §2, `harnesses/cards.json`). This record closes that specific gap for the **other five** firmware/model lanes with direct launch-path runs of the exact current plugin and `flappy.a26`.

## Method

- Plugin `2600gba/prototype.gba` SHA-256 `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404`; ROM `test-roms/flappy.a26` SHA-256 `ad7bc56f0e4ae5938cc06f7cbd9be8a2cc8de715ca4a3eadfb057fd9d260afcb`. Both were extracted back from each fresh 64 MiB FAT32 image with `mtype` and hash-checked before launching.
- Kernels were the bundled prebuilt release assets passed as runner inputs (never copied onto the SD image): EZ DE/OMEGA/BLUE v8.4.2/v8.4.2-omega/v8.4.2-blue and SuperFW v8.4.2-superfw SD/Lite (`vendor/offline/kernels/`).
- Existing runners only: `build/harness-cmake/ezflash-mgba-runner` and `build/harness-cmake/supercard-mgba-runner`; 2,600 frames per lane. EZ events `350-360:0x80,380-390:0x1,450-470:0x1,550-580:0x1`; SuperFW events `600:0x1,1200:0x1,1800:0x80,1900:0x1,2200-2210:0x1` (the sequences already used in the harness/PocketNES control work).
- EZ PC tracing (`POGO_EZ_TRACE_PC=1`) recorded a transition from kernel EWRAM `pc=0x000001F8` before the A taps to plugin-range `0x0800xxxx`/Atari IWRAM `0x03005xxx` samples afterward. SuperCard observer offsets were re-read from the ELF (`pc=0x6154`, `clk=0x6148`, `clkcount=0x5FBC`, `tv_counter=0x5FCC`, `ebeamy=0x6960`, `hbeam=0x662C`, `vbeam=0x6638`) and yielded plausible Atari 6502 PC/clock/TIA samples.
- Captures were checked quantitatively: all five have 0% nonblack pixels in the outer columns 0–39/200–239 and 92.7% nonblack in columns 40–199 with 8–9 colors, matching the Atari Normal/scaling-On playfield layout. The archived reference retains its original filename: `work/perf/new-kernel-baseline/captures/accurate-off-scaling-on-r1.ppm`. The earlier six-profile EZ error captures instead have 96.9% nonblack side columns and 116 colors. This is a layout/state diagnostic, not a synchronized image comparison.

## Results

| Lane | Kernel SHA-256 (prefix) | Storage failures | Cartridge/Atari evidence | Capture SHA-256 |
|---|---|---|---|---|
| EZ DE (ezfomegade) | `6f1a827b…` | `failures=0`, 554 blocks read / 222 written | 1,172 plugin-region PC samples; final `pc=0x0300581C` (Atari IWRAM); FNV64 `541648B260ECF409` | `b6845358503fc82480677aa4967c8439b6164e7068a9d665db56a2c9448623a6` |
| EZ Original OMEGA | `0eeec52b…` | `failures=0`, 499 read / 222 written | 1,154 plugin-region PC samples; final `pc=0x0800118E`; FNV64 `CFE713840582919C` | `ae9eeef613248722a2b0b28a1c55d3bd6e2737bc394dcfe345663bf12c87e1af` |
| EZ BLUE | `5cbe549c…` | `failures=0`, 554 read / 222 written | 1,129 plugin-region PC samples; final `pc=0x0800321C`; S98 program path used; FNV64 `3EF3453366D4A8B0` | `bb0597a0f1ea79e8e4d6f579e0e0557514351163c928c00b38a1a77313bfb960` |
| SuperCard SD | `6682d01b…` | `load_failures=0`, 932 block loads | 149 cartridge PC samples (frames 1976–2597); Atari `cpu_pc=0xF883`, `clk=931432`, `tv_counter=47`; FNV64 `6C7A2533D212F845` | `3ba8a941e8e560e5ee2b0f3e57c3e97240775eb411d2d514306a1c2e27964281` |
| SuperCard Lite | `2b9676b2…` | `load_failures=0`, 932 block loads | 153 cartridge PC samples (frames 1972–2594); Atari `cpu_pc=0xF7F3`, `clk=942719`, `tv_counter=48`; FNV64 `AFC2A67363AF1065` | `c28809471bbd69097c9ec4fd10116ac6043b40058130f027d958f244af530a56` |

All five lanes passed: identical plugin/ROM hashes on the image, zero storage failures, sustained post-handoff cartridge/plugin execution, and Atari-layout captures. Logs, PPM/PNG captures and the local driver are under ignored `work/fw-verify/` (`verify-other-five.sh`, `logs/`, `captures/`). EZ final FNV64 values differ per lane because each kernel reaches a different frame/state; they are not synchronized equivalence claims.

## Scope

This is synthetic mGBA/card-model evidence for the bundled prebuilt kernels. It establishes that the current Atari plugin can be selected and can load/run `flappy.a26` in these five software-model lanes. It does **not** establish physical card compatibility, real GBA timing/input latency, accurate audio, save persistence, or EZ handoff on hardware; those remain `UNVERIFIED`. The shared six-profile exFAT result and its kernel/ROM/image hashes remain distinct evidence in `PROGRESS.md` and `harnesses/cards.json`.
