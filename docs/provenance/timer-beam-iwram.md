# Timer and beam-change helpers in IWRAM (2026-11-30)

## Scope

This pass starts from published release `0.2.1` (plugin SHA-256
`8062bd373c7183d3ad746f880f72626cd75bd7dac53e2ae5eba3534d4d8ca37b`) and
produces candidate SHA-256
`2d646dab4341542d39548b87c69a2aa38bb92c1306d6852fce9f2d31c75c5c1f`.
All timing is mGBA-model evidence with the bundled prebuilt SuperFW Chis
firmware (`superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d…`). Physical GBA
speed, input latency and audio remain `UNVERIFIED`.

## Accepted changes

1. **RIOT timer helpers in IWRAM.** `set_timer`, `timer_value`, `do_timer`,
   and `do_timer_irq` moved to `.iwram`. These are called from ROM and IWRAM
   memory paths during timer reads/writes and underflow checks; moving them out
   of ROM wait states removes a frequent cost.
2. **Beam/change helpers in IWRAM.** `update_beam_edge`, `do_unified_change`,
   and `do_pfraster_change` moved to `.iwram`. These small helpers are called
   from TIA writes and screen stepping.

## Matched-phase gate

Chis mGBA, TV10 → TV41, renderer Normal, audio Off, scaling On, taps
`600:0x1,1200:0x1,1800:0x80,1900:0x1`, 3 identical replays. Comparison uses
`A26_STOP_ATARI_CLK=819583 GATE_STOP_CLK_MAX=820000`.

| Build | Cycles (3/3) |
|---|---:|
| `0.2.1` / `8062bd37…` | 61,405,990 |
| Candidate / `2d646dab…` | 59,719,795 |

That is **1,686,195 fewer cycles (2.75%)**. Both builds used
`start PC=0xF9F9`, `start clk=182308`, `stop PC=0xF9F4`, `stop clk=819583`,
`clkcount=3`, `load_failures=0`, and capture FNV64 `4370A2B23D96F36C`.
Sampled start/stop game RAM, TIA read/write, CPU registers, bscreen, and VRAM
hashes match exactly. RIOT hashes were not observed for the candidate because
`riotRead`/`riotWrite` are in EWRAM.

## 12-case matrix

Three identical replays per case; every candidate capture FNV64 and
start/stop bscreen/VRAM hash matches the frozen baseline, with
`load_failures=0` throughout.

| Case | 0.2.1 | Candidate | Saved vs 0.2.1 | Saved vs 0.1.18 |
|---|---:|---:|---:|---:|
| accurate-off-scaling-off | 60,236,204 | 58,601,781 | 2.71% | 7.15% |
| accurate-off-scaling-on | 59,484,661 | 57,850,304 | 2.75% | 6.87% |
| accurate-pcm-scaling-off | 60,444,790 | 58,807,143 | 2.71% | 7.13% |
| accurate-pcm-scaling-on | 59,692,033 | 58,055,311 | 2.74% | 6.86% |
| fast-off-scaling-off | 52,766,579 | 51,131,883 | 3.10% | 7.07% |
| fast-off-scaling-on | 52,302,628 | 50,667,535 | 3.13% | 6.85% |
| fast-pcm-scaling-off | 52,960,928 | 51,323,873 | 3.09% | 7.05% |
| fast-pcm-scaling-on | 52,495,613 | 50,858,808 | 3.12% | 6.84% |
| turbo-off-scaling-off | 44,728,213 | 43,093,845 | 3.65% | 6.92% |
| turbo-off-scaling-on | 44,526,609 | 42,892,383 | 3.67% | 6.79% |
| turbo-pcm-scaling-off | 44,909,067 | 43,271,351 | 3.65% | 6.90% |
| turbo-pcm-scaling-on | 44,706,593 | 43,069,237 | 3.66% | 6.78% |

PCM WAV validation remains active for PCM (`enabled=1`, `soundcnt_x=0x0080`,
`dma1_control=0xB640`, peak `24576`, RMS² `19,080,193`) and silent for Off
(peak 0, RMS² 0). A temporary forced console B/W build
(`riotRead[SWCHB]=0x03`, SHA `230928ee…`) produced a 240×160 capture with
0/38,400 non-grayscale pixels; the source was restored and rebuilt to
`2d646dab…`.

## Gates and placement

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed; `verify-harness.sh` read `2d646dab…` from
the SD image. The six-profile exFAT gate passed with the same bundled prebuilt
kernels and pristine image SHA `717fdecb00c80966e76d68dbcfaa99907faea6382204ff628f1060796735ad75`
restored before every run (zero failures, clean fsck). `git diff --check`
passed.

## Rejected variants

- `use_unified_change`/`use_pfraster_change`/`use_plraster_change` in IWRAM:
  0.25% slower at matched phase (code placement/bss shift cost outweighed veneer
  savings); rejected.
