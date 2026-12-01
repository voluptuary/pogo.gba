# RIOT EWRAM placement and missile/ball IWRAM (2026-11-30)

## Scope

This pass starts from published release `0.2.0` (plugin SHA-256
`31af4700d4a15bf7e06ad48526e6a796252671d3889a212c805ce103ba0495ae`) and
produces candidate SHA-256
`8062bd373c7183d3ad746f880f72626cd75bd7dac53e2ae5eba3534d4d8ca37b`.
All timing is mGBA-model evidence with the bundled prebuilt SuperFW Chis
firmware (`superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d…`). Physical GBA
speed, input latency and audio remain `UNVERIFIED`.

## Accepted changes

1. **Move `riotRead`/`riotWrite` to EWRAM (`.sbss`).** The 664-byte RIOT read
   and write arrays were IWRAM BSS, consuming 1,328 bytes in a tight IWRAM
   budget (136 bytes margin before this pass). RIOT accesses are not per-pixel
   hot; moving them to EWRAM frees IWRAM for hot code. Because the IWRAM-only
   Atari state observer cannot read EWRAM, RIOT hash fields are not observed in
   candidate gate runs; RAM/TIA/CPU/bscreen/VRAM/capture hashes still match.
2. **Move `do_missile`, `draw_ball`, and `draw_missile` to IWRAM.** These
   small raster helpers are called from `tv_raster1()` during visible line
   composition. With RIOT in EWRAM, they fit within the IWRAM margin.

## Matched-phase gate

Chis mGBA, TV10 → TV41, renderer Normal, audio Off, scaling On, taps
`600:0x1,1200:0x1,1800:0x80,1900:0x1`, 3 identical replays. Comparison uses
`A26_STOP_ATARI_CLK=819583 GATE_STOP_CLK_MAX=820000` (same matched Atari
endpoint used for `0.2.0`).

| Build | Cycles (3/3) |
|---|---:|
| `0.2.0` / `31af4700…` | 62,358,396 |
| Candidate / `8062bd37…` | 61,405,990 |

That is **952,406 fewer cycles (1.53%)**. Both builds used
`start PC=0xF9F9`, `start clk=182308`, `stop PC=0xF9F4`, `stop clk=819583`,
`clkcount=3`, `load_failures=0`, and capture FNV64 `4370A2B23D96F36C`.
Sampled start/stop game RAM, TIA read/write, CPU registers, bscreen, and VRAM
hashes match exactly. RIOT hashes were not observed for the candidate because
`riotRead`/`riotWrite` are in EWRAM; a no-riot-offset baseline run confirmed
the mismatch is an observer artifact.

## 12-case matrix

Three identical replays per case; every candidate capture FNV64 and
start/stop bscreen/VRAM hash matches the frozen baseline, with
`load_failures=0` throughout.

| Case | 0.2.0 | Candidate | Saved vs 0.2.0 | Saved vs 0.1.18 |
|---|---:|---:|---:|---:|
| accurate-off-scaling-off | 61,376,673 | 60,236,204 | 1.86% | 4.56% |
| accurate-off-scaling-on | 60,407,321 | 59,484,661 | 1.53% | 4.24% |
| accurate-pcm-scaling-off | 61,587,520 | 60,444,790 | 1.86% | 4.55% |
| accurate-pcm-scaling-on | 60,616,704 | 59,692,033 | 1.53% | 4.24% |
| fast-off-scaling-off | 53,538,877 | 52,766,579 | 1.44% | 4.09% |
| fast-off-scaling-on | 52,926,790 | 52,302,628 | 1.18% | 3.84% |
| fast-pcm-scaling-off | 53,735,431 | 52,960,928 | 1.44% | 4.09% |
| fast-pcm-scaling-on | 53,122,506 | 52,495,613 | 1.18% | 3.84% |
| turbo-off-scaling-off | 45,096,225 | 44,728,213 | 0.82% | 3.39% |
| turbo-off-scaling-on | 44,824,153 | 44,526,609 | 0.66% | 3.24% |
| turbo-pcm-scaling-off | 45,277,385 | 44,909,067 | 0.81% | 3.38% |
| turbo-pcm-scaling-on | 45,004,840 | 44,706,593 | 0.66% | 3.23% |

PCM WAV validation remains active for PCM (`enabled=1`, `soundcnt_x=0x0080`,
`dma1_control=0xB640`, peak `24576`, RMS² `19,147,168`) and silent for Off
(peak 0, RMS² 0). A temporary forced console B/W build
(`riotRead[SWCHB]=0x03`, SHA `bb570020…`) produced a 240×160 capture with
0/38,400 non-grayscale pixels; the source was restored and rebuilt to
`8062bd37…`.

## Gates and placement

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed; `verify-harness.sh` read `8062bd37…` from
the SD image. The six-profile exFAT gate passed with the same bundled prebuilt
kernels and pristine image SHA `901bec9fdd3cabd2beda4d227f5fc531f16dbc305dba9c37b3426d78d0b8452a`
restored before every run (zero failures, clean fsck). `git diff --check`
passed.

## Rejected variants

- Moving `riotRead`/`riotWrite` to EWRAM alone: ~200 cycle slowdown at
  matched phase (no IWRAM code added to offset EWRAM cost); rejected as
  standalone.
- `draw_playfield` in IWRAM (even with RIOT in EWRAM): IWRAM `.data` overflow;
  rejected.
- `decWrite` split/cold-path in IWRAM: IWRAM overflow; rejected.
- `draw_ball`/`draw_missile` in IWRAM initially appeared to hang when
  combined with other moves in an earlier experiment; isolated with the RIOT
  EWRAM move they were correct and fast.
