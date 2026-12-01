# RasterChange packing and IWRAM raster hot paths (2026-11-30)

## Scope

This pass starts from published release `0.1.19` (plugin SHA-256
`d246d4307cbb46e8a560c57ffba07b7be02c14b00578b234737bf5c95779fc62`) and
produces candidate SHA-256
`31af4700d4a15bf7e06ad48526e6a796252671d3889a212c805ce103ba0495ae`.
All timing is mGBA-model evidence with the bundled prebuilt SuperFW Chis
firmware (`superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d…`). Physical GBA
speed, input latency and audio remain `UNVERIFIED`.

## Accepted changes

1. **Pack `RasterChange`.** `struct RasterChange` changed from three `int`
   fields (12 bytes) to `short x; unsigned char type; unsigned char val;`
   (4 bytes). The three static change lists (`pl_change[2][80]`,
   `pf_change[1][80]`, `unified[80]`) shrink from 3,840 bytes to 1,280 bytes,
   reducing `.sbss` pressure and cache footprint in the raster hot path.
2. **Move `tv_raster()` and `tv_raster1()` to IWRAM.** Both are
   per-visible-line raster entry points; placing them in IWRAM removes ROM
   wait-state fetch overhead from the line-composition dispatch path.

The two changes were validated together at the matched alt phase
(`stop clk=819583`) and in the 12-case matrix. Individually, `tv_raster()`
alone saved 492,083 cycles and adding `tv_raster1()` saved 1,369,910 more at
the same alt phase; packed `RasterChange` on top produced the combined result.

## Matched-phase gate

Chis mGBA, TV10 → TV41, renderer Normal, audio Off, scaling On, taps
`600:0x1,1200:0x1,1800:0x80,1900:0x1`, 3 identical replays. The candidate
reaches the same Atari endpoint at `stop clk=819583` (not the default
`799671` sampled phase), so comparison uses
`A26_STOP_ATARI_CLK=819583 GATE_STOP_CLK_MAX=820000`.

| Build | Cycles (3/3) |
|---|---:|
| `0.1.19` / `d246d430…` | 63,320,547 |
| Candidate / `31af4700…` | 62,358,396 |

That is **962,151 fewer cycles (1.52%)**. Both builds used
`start PC=0xF9F9`, `start clk=182308`, `stop PC=0xF9F4`, `stop clk=819583`,
`clkcount=3`, `load_failures=0`, and capture FNV64 `4370A2B23D96F36C`.
Sampled start/stop game RAM, TIA read/write, RIOT read/write, CPU registers,
bscreen, and VRAM hashes match exactly.

## 12-case matrix

Three identical replays per case; every candidate capture FNV64 and
start/stop bscreen/VRAM hash matches the `0.1.18` frozen baseline, with
`load_failures=0` throughout. The matrix runner used `GATE_STOP_CLK_MAX=820000`
to accept the same shifted Atari endpoint.

| Case | Baseline 0.1.18 | 0.1.19 | Candidate | Saved vs 0.1.18 | Saved vs 0.1.19 |
|---|---:|---:|---:|---:|---:|
| accurate-off-scaling-off | 63,111,723 | 62,331,338 | 61,376,673 | 2.75% | 1.53% |
| accurate-off-scaling-on | 62,120,411 | 61,339,642 | 60,407,321 | 2.76% | 1.52% |
| accurate-pcm-scaling-off | 63,325,594 | 62,543,939 | 61,587,520 | 2.74% | 1.53% |
| accurate-pcm-scaling-on | 62,332,815 | 61,549,874 | 60,616,704 | 2.75% | 1.52% |
| fast-off-scaling-off | 55,019,543 | 54,245,593 | 53,538,877 | 2.69% | 1.30% |
| fast-off-scaling-on | 54,392,442 | 53,618,030 | 52,926,790 | 2.69% | 1.29% |
| fast-pcm-scaling-off | 55,218,796 | 54,443,580 | 53,735,431 | 2.69% | 1.30% |
| fast-pcm-scaling-on | 54,591,098 | 53,814,844 | 53,122,506 | 2.69% | 1.29% |
| turbo-off-scaling-off | 46,297,160 | 45,529,494 | 45,096,225 | 2.59% | 0.95% |
| turbo-off-scaling-on | 46,018,757 | 45,250,051 | 44,824,153 | 2.60% | 0.94% |
| turbo-pcm-scaling-off | 46,480,751 | 45,711,251 | 45,275,784 | 2.59% | 0.95% |
| turbo-pcm-scaling-on | 46,199,995 | 45,431,579 | 45,003,712 | 2.59% | 0.94% |

PCM WAV validation remains active for PCM (`enabled=1`, `soundcnt_x=0x0080`,
`dma1_control=0xB640`, peak `24576`, RMS² `19,042,707`) and silent for Off
(peak 0, RMS² 0). A temporary forced console B/W build
(`riotRead[SWCHB]=0x03`, SHA `28808dd7…`) produced a 240×160 capture with
0/38,400 non-grayscale pixels; the source was restored and rebuilt to
`31af4700…`.

## Gates and placement

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed; `verify-harness.sh` read `31af4700…` from
the SD image. The six-profile exFAT gate passed with the same bundled prebuilt
kernels and a pristine image SHA `8f5bc58200c955d5050e9d6e01186f298a3a0fe84323150129e733ffe19fbe28`
restored before every run (zero failures, clean fsck). `git diff --check` passed.

## Rejected variants

- `decWrite()` in IWRAM (ARM or Thumb/Os): IWRAM `.data` overflow; rejected.
- TIA-write split/cold handler in IWRAM: IWRAM overflow; rejected.
- CPU register locals in `mainloop()`: IWRAM overflow; rejected.
- `draw_playfield()` in IWRAM: IWRAM overflow; rejected.
- `draw_ball`/`draw_missile`/`do_missile` in IWRAM: caused gate miss/hang in
  combination; rejected.
- `tv_raster1()` in IWRAM alone after `tv_raster()`: positive; combined with
  packing accepted.
- `use_unified_change()` inline in header: slower (1.52% regression at alt
  phase) due to code growth; rejected.
- `draw_playfield()` `optimize("Os")`: slower; rejected.
- Removing unused `coltable`: no meaningful gain; rejected as churn.
