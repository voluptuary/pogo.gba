# Scaling lookup table A/B (2026-11-29)

Measured on the SuperFW Build769 Chis **mGBA software model** with the bundled prebuilt kernel. These are diagnostic cycles, not physical GBA timing; physical speed/input/audio remain `UNVERIFIED`. Current plugin state: `PROGRESS.md` §1.

## Question

Earlier HQ and line-selection resamplers were rejected because their write/read geometry did not invert and stores landed at the wrong pitch. That does not prove the k=5→4 squash mapping itself was wrong. This pass keeps the exact current output mapping and changes only how the output row is selected:

`row(line) = line + 2 - line/5` for `0 <= line < 195`, skip when `line % 5 == 4`, and skip output row 157 (source line 193).

## Change

`source/atari2600/raster.c` now contains a 195-entry ROM table `a26_line_ptr[]`. Each kept entry is `40 + 240*row`; skipped entries are `0xFFFF`. `tv_raster()` reads it once per raster call, still runs `reset_vector()` and `tv_raster1(line)` for collision/state work on skipped lines, and passes the precomputed pointer to `draw_vector1()` only when an output row is due. Scaling Off still uses `tv_raster1()`'s native `line_ptr`. No TIA timing, source-line selection, pixel cache, palette, or color-mode behavior changed.

The table was verified entry-by-entry against the formula above (195/195). It adds 390 bytes of ROM and no IWRAM; sampled `min_iwram_sp=0x03007DD8` is unchanged.

## Method

- Kernel: `vendor/offline/kernels/superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d8a185295af580f93afa883288ec34efaaa1e8c3e04514c35e85a620e`.
- Runner: `build/harness-cmake/supercard-mgba-runner`; fresh 64 MiB FAT32 SD image per replay from the exact `source/atari2600/prototype.gba` under test. Observer offsets were re-read from each relinked ELF with `arm-none-eabi-nm` and masked to 15-bit IWRAM offsets.
- Input taps were identical and before the start gate: `600:0x1,1200:0x1,1800:0x80,1900:0x1`. All runs had `load_failures=0`.
- Primary parity gate: TV counter 14 at `PC=0xF7F3`, `clk=264849` → TV counter 40 at `PC=0xF7F3`, `clk=783018`. This phase is sampled by both builds, so start/stop CPU registers, game RAM, TIA, RIOT, pixel cache, VRAM, capture, and cycles are directly comparable. Three replays per build were identical.
- Secondary gate: the frozen TV10→41 12-case matrix (renderer × PCM × scaling). That gate samples different CPU phases after a code-only cycle reduction, so capture and video/game-memory hashes are the parity evidence there; the matched-phase primary gate supplies exact CPU-state parity.

## Exact-state result (primary gate, 3/3)

| Build | Plugin SHA-256 | Cycles | Capture FNV64 |
|---|---|---:|---|
| Baseline | `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404` | 96,345,217 | `4370A2B23D96F36C` |
| Lookup table | `8d490b6bda647a612ed68ec6e3353132d89d23492d9dce00028148b57781ebe3` | 83,426,303 | `4370A2B23D96F36C` |

The gain is **13.41%** fewer model cycles. All three replays matched exactly; the baseline and candidate PPM captures were also byte-identical (SHA-256 `b60ec3bf9c4414fbee375fe07e1e0da8a59065b0e0942ef239a65c2eaff14c6e`). Other compared hashes included:

- start state: `ram=A67BF30DF57E5D6E`, `tia_read=8C3FD2D4F887CCDD`, `tia_write=56CF8909F1636717`, `riot_read=C31DA48B66487B59`, `riot_write=4FA2EF23A238D505`, `A=25 X=04 Y=20 SP=FF SR=00`;
- stop state: `ram=B41B384D77D63371`, `tia_read=8C3FD2D4F887CCDD`, `tia_write=56CF8909F1636717`, `riot_read=C31DA48B66487B59`, `riot_write=4FA2EF23A238D505`, `A=1F X=06 Y=20 SP=FF SR=00`;
- start video: `bscreen=18279929EAD1B1BA`, `vram=C6CC298756547E25`; stop video: `bscreen=E7F0FD58B5784974`, `vram=E208A7A308C3DED7`.
- `min_iwram_sp=0x03007DD8` in both builds.

## 12-case matrix (TV10→41, 3 identical replays/case)

| Renderer | Audio | Scaling | Baseline cycles | Lookup cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | On | 114,793,357 | 99,400,553 | 13.41% | `367C55793E5697C4` |
| Accurate | PCM | On | 115,100,607 | 99,679,665 | 13.40% | `367C55793E5697C4` |
| Fast | Off | On | 96,245,336 | 85,818,072 | 10.83% | `367C55793E5697C4` |
| Fast | PCM | On | 96,519,497 | 86,073,516 | 10.82% | `367C55793E5697C4` |
| Turbo | Off | On | 72,706,053 | 67,741,222 | 6.83% | `703B1FFA76CFA285` |
| Turbo | PCM | On | 72,936,870 | 67,963,005 | 6.82% | `703B1FFA76CFA285` |

Scaling Off is behaviorally unchanged: all six Off cells keep their frozen capture hashes (`1516966A2BFFC365`, `916678FAC052ED65`, `76FCA674C3C55CC5`) and differ by only about +0.01% cycles from the added function parameter/table layout. PCM WAV validation still shows DMA/FIFO active for PCM and silent capture for Off. Full raw logs, PPMs, WAVs, and CSVs are under ignored `work/perf/scaling-opt/`.

## Measured alternatives rejected

| Variant | TV10→41 Accurate/scaling-On cycles | Result |
|---|---:|---|
| Baseline | 114,793,357 | reference, output `367C55793E5697C4` |
| 32-bit aligned VRAM pair stores | 119,684,374 | byte-identical capture/video but 4.27% slower |
| `line+2-line/5` only | 110,643,323 | faster, output unchanged |
| `line != 193` skip only | 111,621,226 | faster, output unchanged |
| Both algebra changes | 107,472,129 | faster, output unchanged |
| Row table + skip flag | 99,736,559 | faster, output unchanged |
| Absolute VRAM pointer table | 99,713,233 | faster, output unchanged |
| Absolute table + one lookup | 99,419,320 | faster, output unchanged |
| Precomputed pointer argument (accepted) | 99,400,553 | fastest, exact matched-state parity |

The 32-bit pair-store experiment confirms that merging stores is possible without changing pixels, but the per-pair bookkeeping costs more than it saves on this dirty-cache path. The accepted table avoids arithmetic and redundant global loads without changing any pixel or emulator state.

## Checks

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` passed with plugin SHA `8d490b6bda647a612ed68ec6e3353132d89d23492d9dce00028148b57781ebe3` when this change was accepted; the runner read that exact SHA from the SD image. No launch/card-harness patch was used. A later display-mode addition advanced the default plugin SHA to `fc67aa01b34b469b5ca7c891bb6e7aa711fb4fa73937408be7531885d3e5c159`; both changes are published in GitHub release `0.1.13`. See `docs/provenance/plaid-display-mode.md`. The full six-profile exFAT qualification remains the earlier baseline-plugin evidence and was not re-run for these code-only changes.
