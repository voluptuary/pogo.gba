# CPU beam-edge and render-cadence optimization (2026-11-30)

## Scope

This pass starts from published release `0.1.17` (plugin SHA-256
`06a14474fba49cd1060c9a8a8e289b537d4766469b13f2b8985710c02a4c003a`) and
produces candidate SHA-256
`b514b8d59141fa4189dc181fc0c7b9fd7f2a4eddab39b4f978e25bed88a71478`.
All timing is mGBA-model evidence with the bundled prebuilt SuperFW Chis
firmware (`superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d…`). Physical GBA
speed, input latency and audio remain `UNVERIFIED`.

## Accepted changes

1. **WSYNC clock advance without division.** `decWrite()` previously computed
   `(tv_width - ebeamx) / 3` on every WSYNC. A normal remaining interval is at
   most 228 color clocks, so the candidate computes `(clocks * 171) >> 9` for
   `clocks < 512` and keeps division only for the out-of-range fallback. This
   is exactly `floor(clocks / 3)` over the reachable interval and removes an
   ARM `__aeabi_idiv` call from the WSYNC path.
2. **Cached beam edge.** `beam_edge` plus `update_beam_edge()` replace the
   repeated `vbeam_state == DRAWSTATE && hbeam_state == DRAWSTATE` and
   `ebeamx + clks * 3 < tv_width` checks in `mainloop()`. The hot loop now
   performs one add and one compare. The cached edge is refreshed at every
   vertical/hbeam transition. It preserves the old fast path: below the edge,
   `do_screen()` would only add the same clocks (during HSYNC its negative-x
   branch returns without other work), so skipping the call is equivalent.
3. **Cached render cadence.** `atari_render_frame` is refreshed by `tv_on()`,
   `tv_display()`, and the renderer menu toggle. `tv_raster()` reads this
   cached decision instead of evaluating the renderer/modulo expression on
   every raster line.

## Forced-phase gate

Chis mGBA, TV10 → TV41, renderer Accurate, audio Off, scaling On, taps
`600:0x1,1200:0x1,1800:0x80,1900:0x1`, 3 identical replays.

| Build | Cycles (3/3) |
|---|---:|
| `0.1.17` / `06a14474…` | 68,894,448 |
| Candidate / `b514b8d5…` | 62,120,411 |

That is **6,774,037 fewer cycles (9.83%)**. The profiler-enabled A/B used the
same replay and produced `68,894,419 → 62,120,381` cycles (also 9.83%), with
identical capture/state hashes. Both builds used `start PC=0xF9F9`,
`start clk=182308`, `stop PC=0xF9F4`, `stop clk=799671`, `clkcount=3`,
`load_failures=0`, and capture FNV64 `367C55793E5697C4`. The sampled start/stop
game RAM, TIA read/write, RIOT read/write, CPU registers, `bscreen`, and VRAM
hashes match exactly:

- `state_start ram=82ED60596D157A21`
- `state_stop ram=B41B384D77D63371`
- `video_start bscreen=751FA1629FD78FC2 vram=50136912DA7FA10D`
- `video_stop bscreen=5C9226CEF1129918 vram=C0D1EC085E5A4C83`

## 12-case matrix

Three identical replays per case; every candidate capture FNV64 and
start/stop `bscreen`/VRAM hash matches the `0.1.17` baseline, with
`load_failures=0` throughout.

| Case | Baseline | Candidate | Saved |
|---|---:|---:|---:|
| accurate-off-scaling-off | 69,886,199 | 63,111,723 | 9.69% |
| accurate-off-scaling-on | 68,894,835 | 62,120,411 | 9.83% |
| accurate-pcm-scaling-off | 70,112,983 | 63,325,594 | 9.68% |
| accurate-pcm-scaling-on | 69,119,333 | 62,332,815 | 9.82% |
| fast-off-scaling-off | 65,720,593 | 55,019,543 | 16.28% |
| fast-off-scaling-on | 65,092,884 | 54,392,442 | 16.44% |
| fast-pcm-scaling-off | 65,939,831 | 55,218,796 | 16.26% |
| fast-pcm-scaling-on | 65,310,083 | 54,591,098 | 16.41% |
| turbo-off-scaling-off | 57,044,633 | 46,297,160 | 18.84% |
| turbo-off-scaling-on | 56,764,874 | 46,018,757 | 18.93% |
| turbo-pcm-scaling-off | 57,247,442 | 46,480,751 | 18.81% |
| turbo-pcm-scaling-on | 56,967,214 | 46,199,995 | 18.90% |

The larger Fast/Turbo gains come from the cached render decision being
evaluated once per display refresh instead of per raster line; the emulated
time and audio path are unchanged in skipped-display frames.

PCM WAV validation remains active for PCM (`enabled=1`, `soundcnt_x=0x0080`,
`dma1_control=0xB640`, peak `24576`, RMS² `18,991,566`) and silent for Off
(peak 0). A temporary forced console B/W build (`riotRead[SWCHB]=0x03`, SHA
`ceb98449…`) produced a 240×160 capture with 0/38,400 non-grayscale pixels;
the source was restored and rebuilt to `b514b8d5…`. The forced B/W check uses
a fixed-frame capture rather than the precise gate because changing the
console switch intentionally changes game-visible input state.

## Gates and placement

`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed; `verify-harness.sh` read `b514b8d5…` from
the SD image. `git diff --check` passed. Static IWRAM end moved from
`0x03007B30` to `0x03007B70`; sampled `min_iwram_sp=0x03007DF0` leaves
640 bytes above it (baseline: 696 bytes).

## Rejected variant

A playfield-block word-table rewrite of `draw_playfield()` preserved the exact
forced-phase state and capture but measured `75,124,236` cycles
(`bf3f84a6…`, 9.04% slower than baseline) because the wider word stores lost
to the existing per-pixel path in IWRAM. A helper-copy form reduced that to
`69,629,912` cycles (`c4963f8f…`) but was still 1.07% slower than baseline, so
both were reverted before the accepted CPU/display changes were measured.

## Six-profile re-qualification

`scripts/verify-six-profile-image.sh` was re-run with the bundled prebuilt
v8.4.2 kernels and the default 4 GiB exFAT image. The pristine image SHA-256
`41ef49f403fbd2fdc065028ad53e8095a6575a34fa1358c87902733e14e09956` was
restored before each of the six 3,200-frame runs; all six passed with
`failures=0` / `load_failures=0` and clean pre/post `fsck.exfat -n`. SuperCard
SD/Lite/Chis reached cartridge code and produced Atari-layout captures
(`1e8a8970…`, `9980ff27…`, `b684a7fb…`, each 0% nonblack in the outer
columns and 92.7% in the playfield); the three EZ lanes still end in the
known kernel save/error capture `2e3ec637…`. Summary and per-profile logs:
`work/six-profile-b514.log` and `work/six-profile-b514/`. This is synthetic
storage/card-model evidence only.

## Limits

This is synthetic mGBA/card-model evidence only. Real GBA timing, input
latency, audio output, and PocketNES-class feel are `UNVERIFIED`.
