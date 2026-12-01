# Beam-adjust reset and draw-vector scheduling (2026-11-30)

## Scope

This pass starts from published release `0.1.18` (plugin SHA-256
`b514b8d59141fa4189dc181fc0c7b9fd7f2a4eddab39b4f978e25bed88a71478`) and
produces candidate SHA-256
`d246d4307cbb46e8a560c57ffba07b7be02c14b00578b234737bf5c95779fc62`.
All timing is mGBA-model evidence with the bundled prebuilt SuperFW Chis
firmware (`superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d…`). Physical GBA
speed, input latency and audio remain `UNVERIFIED`.

## Accepted changes

1. **`draw_vector1()` `no-schedule-insns2`.** Compiling the ARM IWRAM raster
   function with `optimize("no-schedule-insns2")` preserves every forced-gate
   state/video/capture hash and saves 18,550 cycles in the default gate
   (0.03%). The same attribute on `do_screen()` was cycle-neutral and on
   `mainloop()` overflowed IWRAM; both were rejected.
2. **Relocate `beamadj` reset.** The unconditional `beamadj = 0` at the top of
   every 6507 instruction was removed. The nine opcodes that set
   `BEAMNINE`/`BEAMTWELVE` now clear `beamadj` immediately after their single
   store/push. `beamadj` is read only by TIA position strobes and raster-change
   x coordinates during those stores. The forced TV10→41 phase comparison at a
   matched Atari endpoint shows identical start/stop CPU/RAM/TIA/RIOT, bscreen,
   VRAM and capture hashes, with 787,024 fewer cycles (1.23%) versus the
   nosched2-only build.

The display menu label `Renderer: Accurate` was renamed to `Renderer: Normal`;
it does not affect rendering or measurement.

## Forced-phase gate

Chis mGBA, TV10 → TV41, renderer Accurate/Normal, audio Off, scaling On, taps
`600:0x1,1200:0x1,1800:0x80,1900:0x1`, 3 identical replays.

| Build | Cycles (3/3) |
|---|---:|
| `0.1.18` / `b514b8d5…` | 62,120,411 |
| Candidate / `d246d430…` | 61,339,642 |

That is **780,769 fewer cycles (1.26%)**. Both builds used
`start PC=0xF9F9`, `start clk=182308`, `stop PC=0xF9F4`, `stop clk=799671`,
`clkcount=3`, `load_failures=0`, and capture FNV64 `367C55793E5697C4`.
Sampled start/stop game RAM, TIA read/write, RIOT read/write, CPU registers,
bscreen, and VRAM hashes match exactly.

## 12-case matrix

Three identical replays per case; every candidate capture FNV64 and
start/stop bscreen/VRAM hash matches the `0.1.18` baseline, with
`load_failures=0` throughout.

| Case | Baseline 0.1.18 | Candidate | Saved |
|---|---:|---:|---:|
| accurate-off-scaling-off | 63,111,723 | 62,331,338 | 1.24% |
| accurate-off-scaling-on | 62,120,411 | 61,339,642 | 1.26% |
| accurate-pcm-scaling-off | 63,325,594 | 62,543,939 | 1.23% |
| accurate-pcm-scaling-on | 62,332,815 | 61,549,874 | 1.26% |
| fast-off-scaling-off | 55,019,543 | 54,245,593 | 1.41% |
| fast-off-scaling-on | 54,392,442 | 53,618,030 | 1.42% |
| fast-pcm-scaling-off | 55,218,796 | 54,443,580 | 1.40% |
| fast-pcm-scaling-on | 54,591,098 | 53,814,844 | 1.42% |
| turbo-off-scaling-off | 46,297,160 | 45,529,494 | 1.66% |
| turbo-off-scaling-on | 46,018,757 | 45,250,051 | 1.67% |
| turbo-pcm-scaling-off | 46,480,751 | 45,711,251 | 1.66% |
| turbo-pcm-scaling-on | 46,199,995 | 45,431,579 | 1.66% |

PCM WAV validation remains active for PCM (`enabled=1`, `soundcnt_x=0x0080`,
`dma1_control=0xB640`, peak `24576`, RMS² `18,916,258`) and silent for Off
(peak 0). A temporary forced console B/W build (`riotRead[SWCHB]=0x03`, SHA
`d861b766…`) produced a 240×160 capture with 0/38,400 non-grayscale pixels;
the source was restored and rebuilt to `d246d430…`.

## Gates and placement

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed; `verify-harness.sh` read `d246d430…` from
the SD image. The six-profile exFAT gate passed with the same bundled prebuilt
kernels and pristine image SHA `15607fe933536df27eeff0e41db90cc79af93a5ee488555fd3914fd1b580a9c6`
restored before every run (zero failures, clean fsck). Static IWRAM end is
`0x030061D0`; sampled `min_iwram_sp=0x03007DF0`.

## Rejected variants

- `do_screen()` `no-schedule-insns2`: cycle-neutral; rejected.
- `mainloop()` `no-schedule-insns2`: `.data` overflowed IWRAM; rejected.
- `draw_vector1()` `no-schedule-insns` (insn1 instead of insn2): changed gate
  phase / no exact match; rejected.
- Menu-poll countdown in `mainloop()`: no measurable gain at matched phase;
  rejected.
- Selective unified color refresh: 0.64% slower at matched phase; rejected.
- Score-mode split80 rewrite: changed gate phase and was slower at matched
  phase; rejected.
