# Atari performance evidence on the Chis mGBA model (2026-11-25/29)

Method and measured results for Atari optimizations. All numbers are **mGBA software-model** observations, not physical GBA timing; physical speed/input/audio remain `UNVERIFIED`. Current state: `PROGRESS.md` §1.

## Method

- Runner `build/harness-cmake/supercard-mgba-runner` (source `harnesses/src/mgba_supercard_runner.c`), SuperFW Build769 Chis fixture, fresh SD image per run. Exact Atari gate: TV counter 10 (`PC=0xF9F9`, `clk≈182308`) → TV 41 (`PC=0xF9F9`, `clk=799673`, `clkcount=2`), identical input taps **before** the start gate (`600:0x1,1200:0x1,1800:0x80,1900:0x1`); output/state hashes must match. Precise window runs whenever `POGO_STOP_ATARI_TV_COUNTER` is set; periodic global tracing (`POGO_TRACE_ATARI_GLOBALS`) is optional.
- Observer offsets are read from the linked ELF with `arm-none-eabi-nm` after **every relink** (defaults drift: e.g. `clk 0x60D8`, `clkcount 0x5F4C`, `tv_counter 0x5F5C`, `PC 0x60E4`, `ebeamy 0x68F0`, `pace_frame 0x7BA0`). Runner reads IWRAM only after `runFrame`.
- Three replays per build; accept only identical start/stop CPU/RAM/TIA/RIOT, pixel-cache, VRAM, framebuffer and capture hashes plus `load_failures=0`. An input tap inside the window diverged state and its comparison was discarded. Sampling SP is a sampled margin, not a worst-case stack bound (~44–68 bytes margins seen).
- Original baseline: exFAT 4 GiB image, SHA `b237c4c1…`, 2.71 Atari fps on mGBA's ~59.7 fps timeline (38 rendered frames / 840 GBA frames), ~6.21M model cycles per Atari frame vs a 30 fps budget of ~559k (≈11× gap). FAT32 Chis images later reached ~4.5–4.55 fps in the same model; comparisons across storage images are indicative, not strict.

## Accepted optimizations (all mGBA diagnostic)

| Change | Baseline → candidate cycles (TV10→41) | Gain | Notes |
|---|---:|---:|---|
| `mainloop()` in IWRAM, event queues in EWRAM | 3,179 → 3,083 external frames | ~3.0% | byte-identical capture `c11fdf92…`; placement only |
| `do_screen()` in IWRAM | 3,083 → 3,037 frames (3 runs) | ~1.4% | same capture; SD counts varied widely |
| `decRead()` in IWRAM | 3,036.7 → 3,025 frames | ~0.38% | SP margin ~908 B |
| `-O3` vs `-O2` | 3,025 → 2,989 frames | ~1.2% | +24 B IWRAM; same capture |
| `draw_vector1()` in IWRAM (ROM→IWRAM) | 153,937,508 → 116,551,603 | 24.29% | state/cache/VRAM hashes matched; PPM differed with scan phase — not pixel-parity evidence |
| snapshot `unified_count` per line | 116,551,386 → 116,380,800 | 0.146% | no event-order change |
| event-aware `CTRLPF` local | 115,357,494 → 114,499,940 | 0.743% | preserves mid-line changes; ~4.55 fps |
| collision-mask local cache | 130,890,554 → 118,173,459 | 9.72% | skips `set_collisions(0)`; six runs matched `289473db…` |
| one keypad snapshot per query | 118,173,459 → 118,171,704 | 0.0015% | retained as semantics cleanup, not perf |
| cached `dst` pointer in `draw_vector1()` | 118,171,704 → 117,342,823 | 0.70% | placement only |
| precomputed k=5→4 row table | 114,793,357 → 99,400,553 | 13.41% | exact matched-phase gate and 12-case matrix; `docs/provenance/scaling-lookup-table.md` |

Static IWRAM end / sampled SP after these builds: `0x03007D5C` / `0x03007D88` (44-byte sampled gap). Later scaler/menu work changed offsets again.

## Renderer cadence × `do_screen` fast path (2026-11-29)

Question: after adding the common no-boundary `do_screen()` shortcut, did Fast/Turbo stop helping, and did the shortcut still combine with frame skipping? Method: same Chis mGBA TV10→41 gate, identical input taps, offsets re-read from each relinked ELF, default `app_data.renderer` temporarily set to 0/1/2. `work/perf/measure-matrix.sh` ran the full 6-build matrix twice with identical results. "Prefast" is `d46b083^` `cpu.c` with current `display.c`; "current" is HEAD `cpu.c` (the shortcut). All runs `load_failures=0`.

| Renderer | Prefast cycles | Current cycles | Shortcut gain | Current vs current Normal |
|---|---:|---:|---:|---:|
| Normal (render all) | 116,457,264 | 114,793,472 | 1.43% | — |
| Fast (render 2/skip 1) | 97,911,103 | 96,245,395 | 1.70% | 16.16% fewer cycles |
| Turbo (render 1/skip 2) | 74,370,815 | 72,705,399 | 2.24% | 36.66% fewer cycles |

Capture FNV64 is stable per renderer across prefast/current (`367C55793E5697C4` for Normal and Fast, `703B1FFA76CFA285` for Turbo; Turbo differs from Normal because it ends on a skipped raster cadence, not from state divergence). Conclusion: in the mGBA model the shortcut did **not** regress any renderer; it saves about 1.665M cycles in every mode, so its gains and frame skipping are additive. Physical GBA speed/input latency remains `UNVERIFIED`.

## New-kernel baseline matrix (2026-11-29)

Freeze the current build for future A/B work: renderer Normal/Fast/Turbo (`app_data.renderer` 0/1/2) × PCM `OFF`/`PCM` (`app_data.audio`) × scaling `Off`/`On` (`app_data.scaling`). Method: same Chis mGBA TV10→41 gate and input taps as above, fresh 64 MiB FAT32 image per replay, observer offsets re-read from each relinked ELF, three replays per case. The kernel was the bundled prebuilt `vendor/offline/kernels/historical/superfw-chis-v8.4.2-superfw.fw` (SHA-256 `f9ecf71d8a185295af580f93afa883288ec34efaaa1e8c3e04514c35e85a620e`). One build per case patched only the three defaults; afterward the source was restored and rebuilt to plugin SHA-256 `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404`. All 36 replays were identical within each case, had `load_failures=0`, and reached TV10→41. Start/stop game-RAM hashes were identical across all cases (`82ED60596D157A21` / `B41B384D77D63371`), as were RIOT read/write hashes; sampled PC (`0xF9F4`/`0xF9F6`), `clkcount` (2/3), and TIA/register hashes vary slightly with the frame-boundary sample phase, so they are not used as state-parity evidence here.

| Renderer | Scaling | Audio OFF cycles | PCM cycles | PCM cost | Capture FNV64 |
|---|---|---:|---:|---:|---|
| Normal | On | 114,793,357 | 115,100,607 | +0.27% | `367C55793E5697C4` |
| Normal | Off | 92,931,414 | 93,199,038 | +0.29% | `1516966A2BFFC365` |
| Fast | On | 96,245,336 | 96,519,497 | +0.28% | `367C55793E5697C4` |
| Fast | Off | 81,324,592 | 81,572,245 | +0.30% | `916678FAC052ED65` |
| Turbo | On | 72,706,053 | 72,936,870 | +0.32% | `703B1FFA76CFA285` |
| Turbo | Off | 65,581,246 | 65,799,671 | +0.33% | `76FCA674C3C55CC5` |

Build SHA-256 by row (audio OFF / PCM):

- Normal, scaling On: `8a50136003f0f8b48ccc3791b584aa0eb3cdc8eafa97c62bce88bf9fdfe30404` / `7264338104ac1d4792769c0b9643f0e4c992590dfdbaa442937bb36e98e32f99`
- Normal, scaling Off: `dacd18a0def0e002564c0273aec4b55365a302935ce28b12c07edbba41cc115f` / `005c975eb8f2492f0c05818ee726055123894bf95e4a027829ad3e4e37405c60`
- Fast, scaling On: `79cc5537b11db8a076b72f8ac0c0db34c7de17484e834389abad557b435b9ece` / `3cdb40726d1bea833f93ed03a0250c636948b8356ee14cf70438dbb797ea41ee`
- Fast, scaling Off: `8c1c4b5f418606270e2213794505302bd4896881e4975c94cb4490900ce8c54f` / `7344753cab499393f0bc6daaf0c555e1ef7c47dc67f58d85442526d6cf1fb838`
- Turbo, scaling On: `aaebc78e901d745c0a0da22a172f8983afff851e02fd15951eed49bcd2904a88` / `8b269f47b0812b1ab0691cbc11d4e19e50bec2667f789e4375e3420bd886977e`
- Turbo, scaling Off: `32528c801f49876b93f0c1cb559ce7bc422ee54a9ca903f891b4c3818ef111c3` / `ac14ce2854a707402218694b6a62681211bc9f7de1eb3a85fb3c0cc40b192a32`

With audio Off, scaling Off uses 19.04%/15.50%/9.80% fewer model cycles than scaling On for Normal/Fast/Turbo; with scaling On, Fast/Turbo use 16.16%/36.66% fewer cycles than Normal (same relative gap as the earlier source-kernel matrix). The default audio-off/scaling-on cells differ from the earlier source-built-Chis values by only −115/−59/+654 cycles (−0.0001%/−0.0001%/+0.0009% for Normal/Fast/Turbo), so the bundled prebuilt kernel did not change the measured guest-cycle baseline.

Separate WAV-capture validation (not included in the cycle table) confirmed the audio defaults: OFF has `enabled=0`, `soundcnt_x=0x0000`, `dma1_control=0x0000`, capture peak 0; PCM has `enabled=1`, `soundcnt_h=0x030C`, `soundcnt_x=0x0080`, `dma1_control=0xB640`, capture peak 24576 / RMS² 13913777. Raw per-replay logs, PPM captures, WAVs and `results.csv` are under ignored `work/perf/new-kernel-baseline/`. This is mGBA model evidence only; physical GBA speed, input latency and audio remain `UNVERIFIED`.

## Accepted scaling lookup table (2026-11-29)

The current scaler precomputes the existing k=5→4 row pointer in a 195-entry ROM table and passes it into `draw_vector1()`; no output geometry, cache, palette, or emulator timing changed. A phase-matched TV14 (`PC=0xF7F3`, `clk=264849`) → TV40 (`PC=0xF7F3`, `clk=783018`) gate with three identical replays reduced 96,345,217 → 83,426,303 cycles (13.41%) while matching every start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM, and capture hash. The 12-case TV10→41 matrix reduced scaling-On cycles by 13.41%/10.83%/6.83% (Normal/Fast, audio Off) with all frozen capture hashes preserved; scaling Off was unchanged. Plugin SHA `8d490b6bda647a612ed68ec6e3353132d89d23492d9dce00028148b57781ebe3`. Full method, rejected variants, and raw locations: `docs/provenance/scaling-lookup-table.md`.

A fourth renderer, `Renderer: Plaid`, was added after this matrix: fixed skip-four-draw-one (`tv_counter % 5 == 4`) through the existing frame-skip path. It measured 60,244,808 cycles at the same TV10→41 scaling-On/audio-Off gate (11.07% below Turbo) with stable captures and active PCM DMA/FIFO. See `docs/provenance/plaid-display-mode.md`.

## ARM raster + zero-mask word fast path (2026-11-29)

The current source builds `draw_vector1()` and `set_collisions()` as ARM code in IWRAM, resolves aligned four-zero-mask groups with 32-bit `bscreen`/VRAM stores using a shift-or repeated-background word, and caches the four current `out_color[]` halfwords alongside the resolved `pad` locals; the cold palette and bankswitch RAM moved to late `.sbss` to preserve the hash layout. At the same TV10→41 Normal/Off/Scaling On gate, `99,447,566 → 91,089,352` cycles after the raster pass (8.40%, 3/3), `→ 90,678,390` after ARM collisions (0.45% more), `→ 90,065,447` after resolved colors (0.68% more), and `→ 89,826,708` after shift-or padding (0.27% more, 9.67% total). Capture FNV64 `367C55793E5697C4` and the `bscreen`, VRAM, game-RAM and RIOT hashes stayed unchanged throughout. The 12-case matrix gained 3.97–9.37% with all frozen capture/video hashes and `load_failures=0`; ARM collisions added 0.20–0.59%, resolved colors 0.22–0.76%, and shift-or padding 0.12–0.30% on top (4.70–10.85% total). The intermediate raster build changed guest advance per sampled GBA frame, so sampled CPU/TIA phase could differ and no common sampled phase was available for an exact CPU-state gate; the collision and resolved-color builds resampled the published phase exactly, and the shift-or build kept the same stop phase with a 5-clock start shift. Sampled `min_iwram_sp=0x03007DD8` is 216 B above the current static IWRAM end, and forced B/W output remains fully grayscale. Plugin SHA `d81ff3fe67193bb28302432d95d89f7b3def02168e4e1093115a3e3a20cd4f9c`. This source advance is published as GitHub release `0.1.14` with asset SHA `d81ff3fe67193bb28302432d95d89f7b3def02168e4e1093115a3e3a20cd4f9c` and a tag on commit `6547d3e`; release `0.1.13` remains the earlier published build with asset SHA `fc67aa01b34b469b5ca7c891bb6e7aa711fb4fa73937408be7531885d3e5c159`. Full method/rejected variants: `docs/provenance/arm-raster-wordfast.md`.

A subsequent intermediate candidate (later shipped in `0.1.16`) `4065d7adc8537bd5fcde823dbd3ae6df8a689aaf6777f226c0a09e6b9f400a64` keeps a per-call `last_mask` local in `draw_vector1()` and skips `set_collisions()` when consecutive collision masks are identical; repeated ORs are idempotent. The forced-phase TV10→41 gate went from `88,290,316` to `87,660,956` cycles (another 0.71%, 3/3) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture hashes; stop clock differs by 3 Atari clocks. All 12 matrix cases gained 0.32–0.89% with frozen capture/video hashes and `load_failures=0`; `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and an 88-byte sampled IWRAM margin passed. Same-x event batching, selective per-type color refresh and dropping the per-event `CTRLPF` reload all grew `draw_vector1()` enough to exceed the stack margin or lose speed and were rejected. Physical GBA remains `UNVERIFIED`; full method and rejected variants: `docs/provenance/arm-raster-wordfast.md`.

A newer intermediate candidate (later shipped in `0.1.16`) `8dc56c40d6d0493f969cf50290692f78d2d5886f177e73973dd8c75fa109782a` consumes shape/color events on the 39 squashed-out source lines without composing their discarded pixels; the old path never registered collisions for those lines. The forced-phase TV10→41 gate went from `87,660,956` to `78,989,621` cycles (another 9.89%, 3/3; 20.57% total vs `fc67aa01…`) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture hashes. The six scaling-On matrix cases gained 4.17–9.89% while scaling Off stayed within ±0.23% with frozen capture/video parity; `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and a 104-byte sampled IWRAM margin passed. Deferring color events instead was rejected because it changed `tia_write`. Physical GBA remains `UNVERIFIED`; full method and rejected variant: `docs/provenance/scaling-lookup-table.md`.

A newer intermediate candidate (later shipped in `0.1.16`) `a28ad7efbfd5d755556bc299ddba362506f6692462c2ae31a9ca8dc9906729e4` replaces the per-line `memset()` veneer with five inline ARM seven-register `stmia` bursts plus five trailing word stores that clear the same 160 active `colvect` bytes. The forced-phase TV10→41 gate went from `78,989,621` to `77,250,227` cycles (another 2.20%, 3/3; 22.32% total vs `fc67aa01…`) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture hashes. All 12 matrix cases gained 0.93–2.28% with frozen capture/video parity and `load_failures=0`; `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and a 56-byte sampled IWRAM margin passed. Equal-nonzero-mask word packing, Thumb word stores, and eight-register `stmia` variants were rejected; physical GBA remains `UNVERIFIED`. Full method and rejected variants: `docs/provenance/arm-raster-wordfast.md`.

Published release `0.1.16` (`c3d815fcb180f82875b5f5be1cfd8f12d1aa827da64c07daee7689521b748bed`, tag on `eb96508`) checks playfield/ball bits before player bits in normal priority while preserving overlap winners. The forced-phase TV10→41 gate went from `77,250,227` to `77,157,834` cycles (another 0.12%, 3/3; 22.41% total vs `fc67aa01…`) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture hashes. All 12 matrix cases gained 0.04–0.12% with frozen capture/video parity and `load_failures=0`; the change shrank `draw_vector1()` to `0x664` and left an 88-byte sampled IWRAM margin. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the released asset was re-downloaded and matched that SHA. Physical GBA remains `UNVERIFIED`. Full method and rejected cursor/register variants: `docs/provenance/arm-raster-wordfast.md`.

Unpublished post-`0.1.16` raster candidate `4d8fa4a71bc005ab394ab1cd761b623c6c44145693fc6cf62ecb11bd56697e73` batches collision accumulation, caches the resolved output color and repeated background word/halfword, limits the pixel-80 split to score mode, and drives collision and color resolution from one `last_mask` guard. The forced-phase TV10→41 gate went `77,157,834 → 74,481,125 → 74,379,611 → 74,045,156 → 72,985,687` cycles (5.41% below `0.1.16`, 3/3 at each step) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`. The 12-case matrix gained 2.16–5.71% with frozen capture/video hashes and only TV41-phase `tia_write` differences outside the gate; PCM WAV validation stayed active for PCM and silent for Off, and a forced B/W capture had 0/38,400 non-grayscale pixels. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed with the SD image reading `4d8fa4a7…`; sampled IWRAM low-water is 400 B above the static end. Physical GBA remains `UNVERIFIED`. Full matrix, rejected variants and placement details: `docs/provenance/arm-raster-wordfast.md`.

Current unpublished candidate `2d5c5717039533cc325dfadd83abe961ea09194f578b324fe8124dfefcc31aed` simplifies the output path further: collision table entry 0 makes the mask-zero test unnecessary, four background pixels are written as one `bscreen` word and two VRAM halfwords without a partial-byte diff loop, and resolved pixels are written without a `bscreen` compare (final content is unchanged). The forced gate fell to `71,314,635` cycles (7.57% below `0.1.16`, 3/3) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; the 12-case matrix gained 3.38–8.04% with frozen capture/video hashes and only TV41-phase `tia_write` differences outside the gate. PCM WAV validation remains PCM-active/Off-silent, a forced B/W capture was 0/38,400 non-grayscale, the same three gates passed with SD SHA `2d5c5717…`, and sampled IWRAM low-water is 616 B above the static end. Restoring the collision zero test improved the single forced gate but lost 0.25–0.71% in all 12 matrix cases, so it was rejected; physical GBA remains `UNVERIFIED`. Details: `docs/provenance/arm-raster-wordfast.md`.

Unpublished candidate `559407e243fc592a0970ed7507aca2929160170b81694849e521900cbe5b4745` extends the word path to aligned runs of four identical nonzero masks, resolving color/collision once and writing one `bscreen` word plus two VRAM halfword pairs. The forced gate fell to `69,353,151` cycles (10.12% below `0.1.16`, 2.75% below `2d5c5717…`, 3/3) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; the 12-case matrix gained 4.46–10.43% with frozen capture/video hashes and only TV41-phase `tia_write` differences outside the gate. PCM WAV validation remains PCM-active/Off-silent, a forced B/W capture was 0/38,400 non-grayscale, the same three gates passed with SD SHA `559407e2…`, and sampled IWRAM low-water is 656 B above the static end. Physical GBA remains `UNVERIFIED`; details: `docs/provenance/arm-raster-wordfast.md`.

Unpublished candidate `07be4e56ff8783ea0a084d53249ba7caf903ba7acff38a63ff4b180ddbb38381` replaces the shift/OR repeat-mask expansion with `m * 0x01010101`, which GCC reduces to `and` plus two `add`s. The forced gate fell to `68,933,639` cycles (10.66% below `0.1.16`, 0.60% below `559407e2…`, 3/3) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; the 12-case matrix gained 4.69–10.97% with frozen capture/video hashes and only TV41-phase `tia_write` differences outside the gate. PCM WAV validation remains PCM-active/Off-silent, a forced B/W capture was 0/38,400 non-grayscale, the same three gates passed with SD SHA `07be4e56…`, and sampled IWRAM low-water is 704 B above the static end. Physical GBA remains `UNVERIFIED`; details: `docs/provenance/arm-raster-wordfast.md`.

Newest unpublished candidate `06a14474fba49cd1060c9a8a8e289b537d4766469b13f2b8985710c02a4c003a` reuses the low byte already loaded for the aligned repeat-mask check instead of reloading `colvect[i]`, carrying a 4-or-1 run count into the output paths. The forced gate fell to `68,894,448` cycles (10.71% below `0.1.16`, 0.06% below `07be4e56…`, 3/3) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; the 12-case matrix gained 4.71–11.01% with frozen capture/video hashes and only TV41-phase `tia_write` differences outside the gate. PCM WAV validation remains PCM-active/Off-silent, a forced B/W capture was 0/38,400 non-grayscale, the same three gates passed with SD SHA `06a14474…`, and sampled IWRAM low-water is 696 B above the static end. Physical GBA remains `UNVERIFIED`; details: `docs/provenance/arm-raster-wordfast.md`.

Published release `0.1.18` (`b514b8d59141fa4189dc181fc0c7b9fd7f2a4eddab39b4f978e25bed88a71478`) follows published `0.1.17` / `06a14474…` with a cached beam edge, exact division-free WSYNC clock arithmetic, and a cached render-cadence decision. The forced-phase TV10→41 gate fell from `68,894,448` to `62,120,411` cycles (9.83%, 3/3) with `start PC=0xF9F9`, `start clk=182308`, `stop PC=0xF9F4`, `stop clk=799671`, and exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4` parity. The 12-case matrix gained 9.68–18.93% with every capture/video hash frozen and `load_failures=0`; PCM WAV remains active and Off silent, a forced B/W capture is 0/38,400 non-grayscale, and the six-profile exFAT gate passed with the bundled prebuilt kernels. A playfield word-table variant was 9.04% slower and a helper-copy form 1.07% slower, so both were reverted. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed with SD SHA `b514b8d5…`; sampled low-water is `0x03007DF0`, 640 B above the new static IWRAM end `0x03007B70`. Physical GBA remains `UNVERIFIED`. Full method and data: `docs/provenance/cpu-beam-render-cache.md`.

A published release `0.1.15` (`c29ea18dfd6cd7c90aa699689aeeb34f0cb71ee22999a9e1e2ccadde09191664`) rewrites `do_screen()` as early returns plus one `ebeamx += clks * 3` update and compiles it as ARM code in IWRAM without moving data. The forced-phase TV10→41 gate went from `89,826,708` to `88,290,316` cycles (another 1.71%, 3/3; 11.29% total vs `fc67aa01…`) with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture hashes; stop clock differs by 3 Atari clocks. All 12 matrix cases gained 1.71–2.47% with frozen capture/video hashes and `load_failures=0`; `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and a 160-byte sampled IWRAM margin passed. Larger ARM `do_screen()` variants, data relocation, whole-build LTO/O2, pointer induction and `coltable` bit predicates were rejected. Physical GBA remains `UNVERIFIED`; full method and rejected variants: `docs/provenance/arm-raster-wordfast.md`.

## Rejected experiments (do not re-try without new evidence)

- **ARM-mode `mainloop()`**: per-function `target("arm")` in IWRAM failed to link (`.data` at `0x3009274`); moved to EWRAM → 27,856 B code, only 35 display calls and different framebuffer `cbce2ec7…` vs `3F6510F5…`. Reverted.
- **LTO**: end state diverged (EWRAM/VRAM/RAM/framebuffer hashes all differ) despite faster-looking numbers; reverted and O3 restored.
- **Raster beam-shortcut**, **branch-flattened `do_screen()`**, **unconditional line-start `CTRLPF` hoist**: no measurable gain or inconclusive at whole-frame resolution; reverted.
- **Resolved-color cache** (locals for `pl[0/1].col`, `pf[0].col`, `COLUBK`): candidate never reached the precise gate in 3,000 frames (PC/clock/TV zero, only 2 rendered calls); rejected.
- **Resolved pad-priority/source tables**: 2×256 pad table plus pixel-80 split measured 105,679,363 cycles vs 99,447,566 baseline (~6.2% slower); rejected. Full four-pixel packed priority resolution with a noinline helper measured 191,467,265 cycles; rejected. Aligned two-zero-mask pairs measured 92,581,514 vs 91,089,352 cycles with cold RAM held constant (~1.6% slower); rejected. Only the narrow four-zero-mask word path was kept.
- **Background-only output-color cache**: caching just `out_color[COLUBK]` measured 91,268,017 vs 90,678,390 cycles for the collision build (~0.65% slower); rejected. Caching all four current TIA output colors measured 90,065,447 and was kept.
- **32-bit collision-register OR stores**: combining the two contiguous four-byte collision groups measured 90,191,696 vs 90,065,447 cycles (~0.14% slower) and grew `set_collisions()` by `0x2C` bytes; rejected. A hot local for the repeated-background word gained only ~0.03% and grew `draw_vector1()` by 24 bytes; rejected in favor of the in-place shift-or expression (`89,826,708` cycles). ARM-targeting IWRAM `reset_vector()` measured 89,827,030 cycles (slightly slower); ARM-targeting large ROM `draw_playfield()` measured 99,863,122 cycles (~11% slower). Both were restored.
- **Source transplants**: at pinned revisions, `MikeDX/2600_gba` has the same switch loop; `PocketStella` lacks its ARM assembly source; `StellaDS` (GPL-2, DS ARM9) is architectural inspiration only. No code copied.

## Host-only diagnostics

Valgrind Callgrind on the 3,200-frame replay: 99.94% host time in `_GBACoreRunFrame`, 44.27% in `GBAProcessEvents`. This is desktop harness overhead — never optimize mGBA to make Atari appear faster. Guest-PC sampling (`POGO_PROFILE_GUEST_PC=1`) placed the hot samples inside `draw_vector1()`; attribution only, not before/after timing.

## Interpretation

Probe shows emulated clock/frame-counter progression, not physical cadence or input latency. `pace_frame=1` at a sample means that display call was not skipped, not a 30/60 fps result. Capture hashes establish repeatability for one cold-boot scenario only — not game correctness, audio, PAL, broad ROM compatibility, or a synchronized Stella match. Profile the ARM code and measure a before/after change on the exact gate before accepting any new optimization.

## Post-0.2.3 probes (2026-12-01)

The published `0.2.3` baseline measured `58,723,985` cycles on the precise
TV10→41 Chis mGBA gate (start `PC=0xF9F9`, `clk=182308`; stop
`PC=0xF9F4`, `clk=819583`). Three identical replays matched CPU/RAM/TIA,
`bscreen`, VRAM, and PPM capture `b60ec3bf…`, with `load_failures=0`.

| Probe | Exact-gate result | Disposition |
|---|---:|---|
| Replace the repeated-mask multiply check with `mask4 == ROR8(mask4)` | `58,746,544` cycles (+0.038%, 3/3) | Reverted: slower than baseline; no matrix run. |
| Add a direct `theRam` read path to zero-page LDX | `58,763,064` cycles (+0.067%, 3/3) | Reverted: slower than baseline; no matrix run. |
| Compile `mainloop()` with `no-schedule-insns2` | Link failed: `.data` at `0x03008300`, outside IWRAM. | Rejected: no buildable artifact. |

Both buildable candidates preserved the baseline PPM hash, start/stop CPU and
memory/video hashes, and zero-load-failure gate. The PPM and raw logs are in
ignored `work/perf/024-ror8/` and `work/perf/025-ldx-zero-page/`; the
published source and binary were restored to `0.2.3`.

Observer caveat: `pace_frame` is not present as a symbol in the published
`0.2.3` ELF. The runner's default pace offset can therefore report zero for
`pace_frame`/`rendered_calls`; this does not prove that `tv_raster()` or
`draw_vector1()` was skipped. Use cycle/state/capture evidence for these
probes; do not make a raster-path claim from that field.

## 0.2.3 revalidation and XOR mask check (2026-12-01)

The published build was rebuilt to SHA-256
`497c8092818f140c08eeddaa328f763edfab7fddeb1be88933330f9248a22b68`.
`build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed. Three
baseline exact-gate replays each measured `58,723,985` cycles at start
`PC=0xF9F9`, `clk=182308`, stop `PC=0xF9F4`, `clk=819583`; capture FNV64 was
`4370A2B23D96F36C`.

The published build's full 16-case renderer/audio/scaling matrix was also
rerun: three deterministic replays per case, stable per-case capture/video
hashes, and zero `load_failures`. Audio Off remained silent; PCM remained
active (peak 24576).

The hot aligned-word mask check in `draw_vector1()` now computes
`mask4 ^ (mask4 >> 8)` and shifts the result left by eight. The low 24 bits
encode differences between neighboring bytes, so this is zero exactly when
all four bytes match. Candidate SHA-256:
`1ca2af56890a0a6459899e99a83b27c5bae60a0aa734ffb1b69e9885bece6ee3`.
The exact gate measured `58,614,212` cycles, a 0.187% reduction, in three
identical replays. Start/stop CPU registers, game RAM, TIA read/write state,
`bscreen`, VRAM and capture FNV64 matched the baseline; `load_failures=0`,
and sampled `min_iwram_sp=0x03007DF8` was unchanged. `riotRead` is at
`0x0200fbcc` in EWRAM, beyond the observer's IWRAM window, so its reported
hash is not a valid parity check.

The full 16-case Normal/Fast/Turbo/Plaid × PCM Off/On × scaling Off/On
matrix (three replays per case) improved by 0.051–0.208% in all cases. Per-case
captures and `bscreen`/VRAM hashes matched, all replays were deterministic,
and `load_failures=0`. Some CPU/TIA samples at the broader TV10→41 matrix
edges differ because a faster raster reaches the sampled frame edge at a
slightly different guest phase; the exact-PC/clock gate above is the state
comparison. Audio Off remained silent and PCM remained DMA/FIFO-active
(peak 24576). This was a pre-audio candidate result; it was subsequently remeasured on the
final released build as described below. Physical GBA performance remains
`UNVERIFIED`.

## 0.2.4 release performance revalidation (2026-12-01)

The exact released `0.2.4` plugin SHA-256
`19655636121ab26aef720b61b7fa83d27109227915b307f8b371c293b8357224` was
measured against published `0.2.3`
(`497c8092818f140c08eeddaa328f763edfab7fddeb1be88933330f9248a22b68`) using
the same bundled Chis kernel, inputs, and TV10→41 state gate. Three
`0.2.4` replays each measured `58,614,186` cycles, versus `58,723,985` for
`0.2.3` (0.187% fewer). Start/stop PC and clock, CPU registers, game RAM, TIA
read/write state, `bscreen`, VRAM, and capture FNV64
`4370A2B23D96F36C` matched. The `riotRead` hash is excluded from parity:
`riotRead` resides in EWRAM (`0x0200fbcc`) beyond the runner's IWRAM
observation window. `load_failures=0`; sampled `min_iwram_sp=0x03007DF8`
was unchanged. Three exact-gate logs and captures are under ignored
`work/perf/0.2.4-exact-gate/`.

The full Normal/Fast/Turbo/Plaid × PCM Off/On × scaling Off/On matrix ran
three times per cell on each release. All 16 `0.2.4` cells used fewer
model cycles than their `0.2.3` counterparts, by 0.051–0.207%; cycle counts
were repeatable, per-cell capture FNV64s matched across releases, and all
runs had zero load failures. At the broader matrix edges, some sampled
CPU/TIA state hashes differ because the guest reaches the sampling frame edge
at a slightly different phase; the exact-PC/clock gate above is the state
parity comparison. Audio Off remained silent; PCM remained DMA/FIFO-active
(peak 24576). Raw data: ignored
`work/perf/026-baseline-matrix/results.csv`,
`work/perf/031-xor-byte-check-matrix/results.csv`, and their run logs.

The measured release-to-release change includes all source changes in
`0.2.4`; the timing difference is not attributed solely to the raster
optimization. These are mGBA-model results, not physical GBA timing.

Rejected alongside it: computed-goto opcode dispatch measured 57,709,069
cycles versus 56,885,255 in the matching Normal/scaled matrix case (1.45%
slower) with the same capture. Replacing the multiply-based repeated-byte
check with `mask4 == ROR8(mask4)` measured 58,746,544 cycles (0.038% slower)
and was discarded. A direct-RAM read for zero-page LDY reduced the exact-gate
cycles to 58,529,454, but changed the final capture hash from
`4370A2B23D96F36C` to `7A6CF3B5BA01D42C`; the PPM differed at 24 pixels in
output row 156, although the stop `bscreen` and VRAM hashes matched. The
candidate also reached the stop gate one mGBA frame earlier, so this
framebuffer mismatch was not accepted. Raw benchmark files are under ignored
`work/perf/026-baseline-matrix/`, `work/perf/028-threaded-dispatch/`,
`work/perf/030-xor-byte-check/`, `work/perf/031-xor-byte-check-matrix/`,
`work/perf/032-ldy-zero-page/`, and `work/perf/scaling-opt/`.

## Post-0.2.4 audio/menu follow-on (2026-12-01)

The unpublished source changes the audio menu cycle to Off → PSG → PCM
(default remains Off). `tv_display()` now invokes the PCM refill only when PCM
is selected, and `tia_audio_refill()` documents that call precondition rather
than repeating the mode check. The 16-case Normal/Fast/Turbo/Plaid × PCM
Off/On × scaling Off/On matrix was repeated three times per case against the
pre-change matrix. All cases were deterministic, retained their matching
capture FNV64 hashes, and had zero `load_failures`; the candidate used
0.0005–0.0070% fewer mGBA-model cycles in every cell. The precise
Normal/Off/scaling-On case repeated at `56,776,134` cycles in three runs.
This is a very small measured reduction and does not justify a new release by
itself. Raw results are under ignored
`work/perf/034-pcm-refill-entry/` and `work/perf/036-final-audio-order-refill/`.

A countdown rewrite of the 64-instruction menu poll was rejected: the same
matrix was 0.0042–0.0064% slower in all 16 cells, with matching captures. The
original polling code was restored. Results are under ignored
`work/perf/035-menu-poll-countdown/`. These are mGBA-model measurements;
physical GBA performance/audio remain `UNVERIFIED`.

## Fresh published/current baseline and raster probes (2026-12-01)

The published `0.2.4` asset was rebuilt from tag `0.2.4`; the source-built
plugin hash exactly matched the ZIP's `a26.gba` hash
`19655636121ab26aef720b61b7fa83d27109227915b307f8b371c293b8357224`.
Three synchronized Normal/Off/scaling-On replays each measured `56,778,961`
cycles, with identical start/stop PC and clocks, CPU/RAM/TIA state hashes,
`bscreen`, VRAM, capture FNV64 `367C55793D96F36C`, and zero `load_failures`.
The start was TV10 at `PC=0xF9F4`, `clk=182306`; stop was TV41 at
`PC=0xF9F6`, `clk=799673`. Exact logs and captures are under ignored
`work/perf/037-release-024-baseline/`.

The pushed source was rebuilt to SHA-256
`c5f1aecd8e0e3cda7f0922a8c0d0f15b4c18524e4b16a3899b45aee2b9623572`;
`test-baseline.sh` and `verify-harness.sh` passed. Its 16-case matrix repeated
three times per cell with identical cycles/captures per replay, matching
per-cell capture hashes against the 0.2.4 matrix, and zero load failures.
Each cell was 0.0005–0.0070% faster than 0.2.4. The Normal/Off/scaling-On
cell repeated at `56,776,134` cycles. Raw data is under ignored
`work/perf/038-current-rebaseline/`.

Two additional probes were rejected. Comparing the previous `bscreen` color
word before storing a repeated four-pixel raster run preserved the capture
but raised the synchronized Normal/Off/scaling-On count from `56,776,134`
to `56,804,258` cycles (+0.050%); see
`work/perf/039-run-cache-test/`. An inline zero-page RAM read fast path that
falls back to `decRead()` for non-RAM addresses did not link: `.data` landed
at `0x030089A0`, outside the IWRAM region. Both changes were reverted. No
new optimization or release was accepted from this pass; all timing is
mGBA-model evidence, and physical GBA speed remains `UNVERIFIED`.

## Collision-table index fast path (2026-12-01)

`draw_vector1()` now indexes the 64-entry collision tables directly with
`mask`, removing the redundant `mask & 63`. The range is guaranteed by the
renderer: `reset_vector()` clears the active vector, and playfield, player,
missile, and ball rasterization only OR the six object bits in `collisio.h`
(`0x01` through `0x20`). The generated ARM code no longer emits the index
`and`.

The precise Normal/Off/scaling-On TV10→41 gate improved from `56,776,134`
to `56,753,210` GBA cycles (0.0404%, three identical replays). All observed start fields except the invalid `riotRead` hash matched, as did
capture FNV64 `367C55793D96F36C` and start/stop `bscreen`/VRAM hashes; the stop
sample shifted by five Atari clocks. `riotRead` is outside the observer's
IWRAM window and is not a valid parity field. The 16-case
renderer/audio/scaling matrix was deterministic across three replays per
cell, improved every cell by 0.0107–0.0446%, preserved each baseline capture
and start/stop video hash, and had zero load failures. PCM audio validation
remained active and Off remained silent. Plugin SHA-256:
`0b53417c3a3c9d1d2f0d214baa18d68f1f6645373e6cde0d62497384bc6034aa`.
Raw runs are ignored under `work/perf/040-mask-index/` and
`work/perf/041-mask-index-matrix/`. This improvement is too small to justify
a release alone; physical GBA performance remains `UNVERIFIED`.

Follow-up probes were not retained. Removing the score-split flag measured
`56,768,743` cycles versus `56,753,210` (+0.0274%, three identical runs);
removing the stale-event clamp alone measured `56,753,309` (+99 cycles).
Both preserved the capture but were slower. Skipping collision-table reads
for zero masks produced an apparent single-run `54,996,225` cycles, but its
start was `clk=179643` with `bscreen=B4F75BF45202A97E`, versus the baseline
`clk=182308` and `bscreen=751FA1629FD78FC2`; the precise-gate script rejected
the start window and the result is not comparable. A fused event-bound
rewrite never reached the Atari gate (`display_calls=0`); its cause was not
established. All four variants were reverted. Raw diagnostics are under
`work/perf/042-zero-collision-lookup/`, `work/perf/043-score-split-flag/`,
`work/perf/044-remove-event-clamp/`, and
`work/perf/045-event-next-x/`.

## Playfield register caching (2026-12-01)

The `draw_pf0()`, `draw_pf1()`, and `draw_pf2()` loops expand the current
playfield register bits into `colvect`. Generated code had reloaded the same
register byte for each bit because compiler alias analysis conservatively
treated the `colvect` writes as potentially aliasing the playfield structure.
Each function now snapshots its own register byte before its bit loop;
raster-change events are still applied between calls, so subsequent
expansions use updated values.

On the TV10→41 Chis mGBA gate, Normal/Off/scaling-On fell from `56,753,210`
to `56,128,267` cycles (1.1012%, three identical replays), preserving the
capture FNV64 `367C55793D96F36C`, start/stop `bscreen` and VRAM hashes, game
RAM, TIA state, and the sampled CPU state except for the invalid observer
`riotRead` hash. Against the freshly measured released `0.2.4` gate at
`56,778,961`, the resulting build uses 1.1455% fewer cycles in this case.
The 16-cell renderer/audio/scaling matrix repeated three times per cell,
improved every cell by 0.3091–1.1354% over the saved prior-source matrix,
preserved every per-cell capture and start/stop video hash, and had zero
`load_failures`. PCM remained active and Off remained silent in the audio
validation. Sampled `min_iwram_sp=0x03007DF8` was unchanged. The source-built
plugin SHA-256 is
`2b388a87b67f2f6ae335ba304ceb890ad690a3d15b9150ca79b929d558492bcb`;
logs are under ignored `work/perf/046-pf0-local/`,
`work/perf/047-playfield-register-locals/`, and
`work/perf/048-playfield-register-matrix/`. `scripts/test-baseline.sh` and
`scripts/verify-harness.sh` passed. This is mGBA-model evidence only; physical
GBA performance remains `UNVERIFIED`.

## Playfield local-pointer induction (2026-12-01)

The PF0/PF1/PF2 expansion helpers now copy the global `pf_pos` cursor into a
local pointer, advance that pointer through each register's pixels, and write
it back once at the end of the helper. Raster changes still call the helpers
in the same order, and the next helper observes the updated global cursor.
This keeps repeated cursor increments out of the global while preserving the
existing pixel writes.

On the synchronized Normal/Off/scaling-On TV10→41 Chis mGBA gate, cycles
fell from `56,128,267` to `54,989,588` (2.0287%, three identical replays).
Start/stop PC and clock, CPU registers, game RAM, TIA read/write state,
`bscreen`, VRAM, and capture FNV64 `367C55793E5697C4` matched. The
observer's EWRAM-backed `riotRead` hash differed and is not valid parity
evidence. The sampled IWRAM stack low-water remained `0x03007DF8` in the
precise gate.

The full 16-case renderer/audio/scaling matrix improved every cell by
0.5654–2.0561% over the saved playfield-register matrix. All 48 replays were
deterministic per cell, preserved each cell's capture and start/stop video
hashes, and had zero load failures. PCM remained active and Off remained
silent in the audio validation; the lowest sampled IWRAM stack pointer across
the matrix was `0x03007DC0`, matching the previous matrix's minimum. The
source-built plugin SHA-256 is
`3045a95a2a559573b8074ca54e9fcfa463107fe6f03a6ce5cf4a56c04e7636b7`.
Raw evidence is under ignored `work/perf/049-pf0-local-pointer/`,
`work/perf/050-playfield-local-pointers/`, and
`work/perf/051-playfield-local-pointer-matrix/`. `scripts/build-plugin.sh`,
`scripts/test-baseline.sh`, and `scripts/verify-harness.sh` passed. These are
mGBA-model results; physical GBA performance remains `UNVERIFIED`. The change
was published in release `0.2.6` at commit `011c803`. Re-downloaded
`a26-0.2.6.zip` has SHA-256
`c216249cada5e7a78d873f183631967997810125a6290a4ee9a17c2712130f3c`; its
plugin binary matched the source build and the archive contains the seven
license/notice files without ROMs or captures.

## Normal-priority playfield direct stores (2026-12-01, unpublished)

In normal priority, `reset_vector()` clears `colvect` before
`draw_playfield()` runs ahead of the ball, missiles, and players. The
PF0/PF1/PF2 expansion therefore writes the playfield mask directly for each
set pixel instead of reading the cleared word and ORing the same mask into
it. Reversed priority still uses the original OR path because objects have
already drawn into the vector. The direct-store path is gated to normal
priority only.

The phase-matched Normal/Off/scaling-On Chis mGBA gate started at
TV20/PC `0xF883`/clk `398595` and stopped at TV42/PC `0xF9F6`/clk `819588`.
The 0.2.6 source baseline used `37,537,270` cycles; the direct-store candidate
used `37,484,808` (0.1398% fewer), exactly repeated in all three pairs.
CPU registers, game RAM, TIA read/write state, `bscreen`, VRAM, and capture
FNV64 `4370A2B23D96F36C` matched at both gates. The observer's
EWRAM-backed `riotRead` hash differed and is not valid parity evidence.
Every run had zero `load_failures`.

The 16-case renderer/audio/scaling matrix improved all cells by
0.0435–0.1587% over the saved 0.2.6 matrix. All 48 replays were deterministic
per cell and preserved capture FNV64 plus start/stop video hashes; PCM
remained active, Off remained silent, and sampled IWRAM stack low-water was
unchanged (`0x03007DC0` matrix minimum; `0x03007DF8` precise gate). The
candidate plugin SHA-256 is
`e7f4684696736a82fd97621b543522fa2e45bccb413d713b40acab61c613038b`.
`scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and
`scripts/verify-harness.sh` passed. This small gain is retained for further
optimization but does not justify a release by itself; physical GBA timing
remains `UNVERIFIED`.

Nearby probes were rejected: unconditional pointer advancement compiled to
the same plugin and gate result; carrying a cursor through the whole
playfield expansion produced slower generated code and was reverted. Raw
matrix and matched-phase evidence are under ignored
`work/perf/057-playfield-clear-store-matrix/` and
`work/perf/058-matched-phase/`.

## Split playfield dispatch and synchronized matrix cells (2026-12-01)

The current working candidate moves the clear/non-clear playfield choice out
of each playfield segment and into separate dispatch paths. To measure it,
the matrix runner now accepts `A26_MATRIX_START_TV`/`A26_MATRIX_STOP_TV`
(defaults 10/41). The runner reports the legacy 45-byte `tia_write` hash,
the non-audio TIA-write hash, and a separate hash for AUDC/AUDF/AUDV bytes;
`POGO_TRACE_ATARI_TIA_REGISTERS=1` also prints the raw register bytes at each
precise edge. The comparator checks non-audio TIA state, checks the audio
register hash for PCM/PSG, and ignores it only in Off mode, where the candidate
intentionally retains sound registers while muted. Old CSVs without the split
snapshot must be regenerated with the current runner before cross-build
comparison. `riotRead` remains excluded because its EWRAM address cannot be
observed with the legacy 15-bit IWRAM-offset interface.

The rebuilt baseline source from `git archive HEAD` produced the same plugin
SHA and cycle count as the saved direct-store baseline. Against it, these
candidate cells passed three deterministic replays each with matching phase,
guest state, video state, capture, kernel, display count, and zero load
failures:

| Renderer | Audio | Scaling | TV window | Baseline cycles | Candidate cycles | Fewer cycles |
|---|---|---|---:|---:|---:|---:|
| Normal | PCM | On | 10→40 | 53,332,877 | 53,079,053 | 0.4759% |
| Fast | Off | On | 10→41 | 48,362,562 | 48,196,253 | 0.3439% |
| Fast | PCM | On | 10→41 | 48,551,918 | 48,377,337 | 0.3596% |
| Turbo | Off | On | 10→41 | 41,286,091 | 41,213,394 | 0.1761% |
| Plaid | Off | Off | 10→41 | 38,793,456 | 38,754,130 | 0.1014% |

These are focused mGBA-model measurements relative to the committed
direct-store source, not a complete matrix or a release-to-release claim.
Normal/PCM at TV10→41 was rejected: the stop-edge VBLANK register was
`0x02` in the baseline and `0x00` in the candidate despite equal PC/clock and
matching capture. Moving the stop edge to TV40 produced full state/output
parity. Normal/Off at TV10→40 still differed in sampled PC/clock and state;
its cycle delta is not accepted. The fixed matrix ROM is the open-source
`test-roms/flappy.a26`; private Pac-Man assets and captures were not used.
Physical GBA timing remains `UNVERIFIED`. Raw results are ignored under
`work/perf/068-*` and `work/perf/074-*` through `work/perf/085-*`.

## Hotspot follow-ups (2026-12-01)

A sampled guest-PC profile over the Normal/Off TV10→41 interval attributed
the largest sample groups to `draw_vector1()` (for example
`0x03005BFC`–`0x03005C14`) and `mainloop()` (`0x03000074` onward). The runner
samples one guest PC per 32 steps, and profiling adds observer overhead, so
this is attribution only, not a timing result. The profile reported
23,311,584 guest steps in the window; physical GBA timing is
`UNVERIFIED`.

Follow-up probes did not produce an accepted gain:

- Inlining `pf_update()` repeated the Normal/PCM result at 53,079,053
  cycles with matching sampled state/output, but did not change the measured
  cycle count; no gain was established.
- Local playfield-pointer and zero-register-guard variants were slower in
  their samples and/or failed phase/state parity. The zero-guard result was
  53,410,072 cycles, but its sampled start/stop TIA state did not match the
  baseline, so the delta is not accepted.
- A persistent `colvect` cursor yielded 48,693,964 cycles in its initial
  Fast/Off run, but its TV10 start clock, TIA state, video state, and final
  capture did not match the baseline. A retry with the baseline start-clock
  threshold (`182303`) sampled PC `0xF3BF` at TV10/clk `182304`, rather than
  the expected `0xF9F4`; the matrix rejected it before a cycle comparison.
  Treat this as unresolved state/phase divergence, not evidence of either a
  performance gain or a confirmed rendering defect.
- Changing `draw_vector1()`'s pixel index from signed to unsigned also failed
  the start gate: it sampled PC `0xF7F0` and different RAM/TIA/video state.
  Adding an explicit signed cast for the event-coordinate clamp did not
  restore parity. No cycle comparison is accepted; the cause remains
  unresolved.
- Interleaving the 64 low/high collision lookup pairs preserved all 64 table
  values but produced different VRAM hashes and capture FNV64 in Fast/Off,
  despite matching sampled CPU/RAM/TIA state and `bscreen` hashes. Its
  deterministic 48,457,537-cycle result is therefore rejected; investigate
  the video divergence before revisiting this layout.
- Caching `tv_width` at `draw_vector1()` entry did not reach a precise Atari
  gate in 3,200 runner frames (`display_calls=0`, `load_failures=0`), so it
  has no usable timing result and is rejected.
- Compiling `mainloop()` in ARM mode failed at link time because the IWRAM
  image exceeded its region. No build or timing result was produced.

These are isolated experiments under ignored `work/perf/086-*` through
`work/perf/102-*`; none was copied into the shared plugin source. Continue
only from a gate with matching guest phase, state, and output. The dedicated
current-source Fast/Off baseline at the `182303` start-clock threshold
repeated at 48,196,253 cycles, but it does not validate the rejected cursor
unsigned-index, or paired-table variants.

## Cost attribution and rejected probes (2026-12-03, mGBA only)

All runs used the Normal/PCM/scaling-On cell, three identical replays, matching
start/stop phase within a window, `load_failures=0`, and the qualification kernel.
A wider gate was used for attribution only: TV 10→141 (131 Atari frames) measured
`231,595,058` cycles with capture FNV64 `1AAE0F7FB70E67D4`; it is **not** a
replacement for the TV10→41 release gate and its capture hash differs from the
narrow-window `367C55793E5697C4`.

Component split on that window (diagnostic builds, state intentionally broken so
cycle counts are attribution only, not acceptance evidence):

| Build | Cycles | Share |
|---|---:|---:|
| Full (compose + `draw_vector1`) | 231,595,058 | 100% |
| No raster at all (`tv_raster` → `update_registers`) | 141,575,169 | 61.1% interpreter/`do_screen` |
| Compose only (`reset_vector` + `tv_raster1`, no `draw_vector1`) | 188,540,546 | +20.3% composition |
| `draw_vector1` | — | 18.6% |

So the 6507 interpreter plus beam/line machinery dominates; per-line playfield
expansion and pixel composition are secondary. `POGO_PROFILE_GUEST_PAGES=1` (new)
aggregates the existing sampler by 256-byte page and confirms the spread:
`mainloop()` pages ≈45%, `draw_vector1()` pages ≈22%, `decWrite()` ≈4%,
`pl_draw1()` ≈2.5%, and the compose helpers ≈4%.

Rejected probes (none copied into the shared source):

- **ARM mode for SDRAM-resident helpers.** Compiling `pl_draw1()`,
  `draw_playfield()`, `draw_playfield_clear()`, `decWrite()` and
  `use_unified_change()` as ARM raised the wide gate to `263,259,411` cycles
  (+13.7%). 32-bit fetches from the SDRAM cartridge window are much worse than
  Thumb there; ARM help seen in IWRAM does not transfer to SDRAM.
- **IWRAM RAM-store fast path.** A small `a26_store()` helper that handled the
  page-0/1 RAM case in IWRAM and called `decWrite()` otherwise measured
  `235,827,200` cycles (+1.8%). Stores in this workload are dominated by TIA
  register writes, so the extra test and second call cost more than the avoided
  SDRAM call.
- **Playfield row cache.** Caching the expanded playfield-only `colvect` row and
  copying/ORing it when PF0/PF1/PF2/reflection were unchanged measured
  `232,213,298` cycles (+0.27%) with hits; forcing every line through the slow
  path was `245,732,585` (+6.1%). The expansion loops are cheaper than a
  160-byte EWRAM copy plus two calls, and the cache needs 160 bytes that the
  IWRAM stack margin cannot spare.
- `use_unified_change()` in IWRAM measured `231,589,398` cycles with matching
  capture, a 0.0024% difference indistinguishable from sampling phase; not kept.
- Removing the write-only `coltable[256]` (no readers anywhere in the tree) is
  behaviour-neutral (identical capture and state) and moves static IWRAM end to
  `0x03007CBC`, restoring ~260 bytes of sampled stack headroom over the published
  `0x03007DBC`. It is a robustness change, not a speed claim.

Harness additions for this work: `A26_MATRIX_START_CLK_MIN/_MAX` and
`A26_MATRIX_STOP_CLK_MIN/_MAX` let the matrix validate wider TV windows, and
`POGO_PROFILE_GUEST_PAGES=1` buckets the guest-PC sampler by page. Both are
diagnostic only and do not change the default qualification gate.

## Per-instruction paddle accounting removal (2026-12-03, mGBA only)

The old paddle counter accumulated instruction clocks and was only read by
`INPT0`. The new read derives that count as `clk - paddle_clock_base`. A TIA
discharge sets the base to `clk`. `WSYNC` advances both `clk` and, for a paddle,
the base by the skipped clocks, preserving the old count. CPU restart subtracts
the pre-reset `clk` from the base so it also preserves that count. The first
probe omitted these adjustments; its cycle results do not qualify the change.
An isolated host check linking the actual `decRead`, `decWrite` and `init_cpu`
handlers covered the threshold, discharge, `WSYNC`, restart and clock wrap.

The comparison used `POGO_PROFILE_GUEST_PC=1` with explicit Atari PC/clock
constraints. This evaluates the existing gate after each GBA instruction,
reducing phase mismatch between builds. The reported figure is
`mTimingCurrentTime` (emulated GBA cycles).

With `A26_MATRIX_START_PC=0xF9F9`, `A26_MATRIX_START_CLK=182308`,
`A26_MATRIX_STOP_PC=0xF9F9`, `A26_MATRIX_STOP_CLK=799673` (TV10→41):

| Workload | 0.2.8 cycles | Candidate cycles | Fewer cycles |
|---|---:|---:|---:|
| Normal/Off/scaling-On (exact production binaries) | 54,654,752 | 53,823,187 | 1.5215% |
| Normal/PCM/scaling-On | 54,847,495 | 54,014,936 | 1.5180% |

Both matched observed CPU/RAM/TIA/RIOT-write state, pixel cache, VRAM and
framebuffer (`367C55793E5697C4`), had three identical replays and zero load
failures. Logs: `work/perf/096-release028-gate/` and
`work/perf/097-paddle-corrected-gate/`.

The TV10→141 Normal/PCM/scaling-On replay fell from `231,594,903` to
`228,075,924` cycles (1.5195%, three identical replays; matching observed state,
video and capture). Its exact TV edges matched, although the after-frame probe
counted 140 vs. 139 from its separate, PC-filtered boot-to-stop samples. The
matrix now records and compares the exact TV edges. The updated path was
rerun on Normal/PSG/scaling-On: `54,747,159` to `53,915,821` (1.5185%; three
identical replays with matching state/video/capture), despite the same
one-count difference in the separate diagnostic. Logs:
`work/perf/099-release028-wide/`, `work/perf/100-paddle-corrected-wide/`,
`work/perf/104-psg-new-observer-base/`, and
`work/perf/105-psg-new-observer-candidate/`.

The follow-up RIOT timer probe shifted the remaining clocks directly, using
`(timer_count - elapsed) >> timer_res` in place of subtracting the rounded-up
elapsed divider ticks. Normal/PCM/scaling-On matched state and video but
rose from `54,014,936` to `54,053,179` cycles (+0.0708%, three identical
replays). The probe was discarded; logs: `work/perf/098-timer-remaining/`.

## Empty player graphics (2026-12-03, mGBA only)

After choosing GRP or its vertical-delay latch, the normal, double and quad
player raster routines return immediately for a zero graphics byte. The player
change queue is still consumed at the same positions. A host comparison of
the old and new routines matched over 1,382,400 combinations of graphics
bytes, position, sprite width, reflection, delay and player mask.

On the same TV10→41 constrained replay, the exact `0.2.9` and `0.2.10`
production binaries measured `53,823,187` and `52,640,266` cycles (2.1978%
fewer). The other six focused cells improved 0.6393–2.3021%, covering
Normal, Fast, Turbo and Plaid, both scaling settings and Off/PSG/PCM. Each
comparison matched observed phase, state and output with three identical
replays and zero load failures. Logs: `work/perf/101-empty-player/` and
`work/perf/102-player-*/`, plus `work/perf/109-player-psg/`.

Build, baseline and FAT verification passed. All six bundled v8.4.2 lanes
passed with the same 4 GiB exFAT image restored before every run and clean
filesystem checks (`work/six-profile-030/qualification.log`). Physical GBA
timing/input/audio remain `UNVERIFIED`.

## RIOT observer correction (2026-12-03)

Both RIOT shadow arrays are in EWRAM. The legacy observer masked their
addresses to IWRAM offsets, so historical RIOT hashes do not establish RIOT
parity. The matrix now passes both complete EWRAM addresses from the current
ELF and requires both hashes in the baseline and candidate. Replaying the
exact `0.2.8`, `0.2.9` and `0.2.10` production binaries reproduced `54,654,752`,
`53,823,187` and `52,640,266` cycles on the Normal/Off/scaling-On gate,
with both RIOT hashes and the other observed state, video, and capture
matching on all three replays per version. Logs: `work/perf/112-riot-028/`,
`work/perf/113-riot-029/` and `work/perf/114-riot-030/`.

## Beam offsets relative to the next edge (2026-12-03)

The 6507 loop now tests the sign of the horizontal beam offset instead of
loading and comparing the next edge every instruction. TIA writes still get
the same absolute horizontal coordinate. The first build grew static IWRAM
to `0x03007ED0` and failed the standalone fixture boot. Moving cartridge
bank-copy code and shared keypad scanning out of IWRAM reduced static end to
`0x03007BA8` (`0x118` bytes below `0.2.10`), with a lowest sampled IWRAM
SP of `0x03007DF8` across the five qualified replay cells. That is a sampled
margin, not a proof of the worst case.

The exact production build improved `52,640,266` → `52,022,249` cycles
(1.1740%) over `0.2.10` on Normal/Off/scaling-On TV10→41, or 4.8166% fewer
cycles than `0.2.8`. Five focused cells across all renderer modes and all
audio choices improved 1.1725–1.6405%, matching observed guest state
(including both RIOT shadows), video, capture and load status in three
identical replays each. Logs: `work/perf/116-beam-keypad/` and
`work/perf/117-beam-base-*/` through `work/perf/119-beam-production.log`.

Host differentials matched 379,512 horizontal beam transitions, 40,960
cartridge reads and ROM bank side effects, and 24,576 keypad input
combinations, including more than one selected row. Build, baseline, FAT
and all six prebuilt v8.4.2 model lanes passed. The exFAT image was restored
before each run (`work/six-profile-031/qualification.log`). Physical GBA
timing/audio/input remain `UNVERIFIED`.

Follow-up probes: skipping whole empty playfields while preserving raster
events saved 0.1088% in one earlier Normal/PCM/scaling-On cell
(`work/perf/103-empty-playfield/`); no release claim. Folding the WSYNC
position reset into the relative-beam origin calculation saved 0.0242%
with full observed parity in one Normal/Off/scaling-On cell
(`work/perf/120-beam-wsync/`); neither change was adopted.

After `0.2.11`, packing RIOT timer flags into one word was slower:
`52,022,249` → `52,155,269` cycles (+0.2557%, three matched Normal/Off
replays with observed state and output parity). The probe was discarded;
logs: `work/perf/121-timer-status/`.

## Chis Build 1096 baseline (2026-12-03)

The matrix now defaults to `vendor/offline/kernels/historical/superfw-chis-v8.4.3-superfw.fw`
(SHA-256 `324e4d96f2a0e46380bd100be07d4135049cabcb5f8c106be8870aa89051f319`).
The unchanged `0.2.11` source was rebuilt for all four renderer modes, all
three audio modes and both scaling settings. All 24 cells passed three
deterministic TV10→41 replays with `POGO_STEP_ATARI_GATE=1`, Atari PC `0xF9F9`
at both edges, and clocks `182308` and `799673`. All runs reported zero SD
load failures.

| Renderer | Cycle range across audio/scaling settings |
|---|---:|
| Normal | 52,022,582–52,807,052 |
| Fast | 45,945,612–46,482,224 |
| Turbo | 39,382,478–39,700,176 |
| Plaid | 36,958,188–37,222,912 |

The exact production plugin (Normal/Off/scaling-On) measured `52,022,582`
cycles and capture FNV64 `367C55793E5697C4`; the default scheduler gate also
passed for that cell (`52,022,727` cycles). Use like-for-like gate settings
and kernel hashes for future comparisons. `A26_MATRIX_KERNEL` can select
the retained 8.4.2 binary when reproducing older measurements. These are
mGBA baselines, not a plugin speed change. CSVs and captures:
`work/dssmm-843/matrix/`.

## 0.2.15 vs 0.2.14 regression matrix (2026-12-04, mGBA only)

Full 24-cell matrix (4 renderer x 3 audio x 2 scaling indices x 3 replays) on the
Chis Build 1096 kernel (`superfw-chis-v8.4.3-superfw.fw`) with the synchronized
TV10->41 gate. Plugin SHA-256 was `bc1035a0…` for `0.2.14` and `6794a42e…` for the
published `0.2.15` build. Captures compared by FNV64.

1. `0.2.15` with the PAL frame length reverted to the `0.2.14` values
   (`tv_height=192`, `tv_frame=262`) against `0.2.14`: captures matched
   FNV64 `367C55793E5697C4` in all 24 cells; measured GBA cycles were within
   noise of zero for the Off cells and at most +0.073% for the normal-path
   cells (Normal +0.073%, Fast +0.052%, Turbo/Plaid +0.005%-+0.022%). Stop-state
   sampling differed on three cells; the tiny cycle deltas and identical
   captures leave no performance regression attributable to the paddle/menu/
   scaling-selection changes.
2. Shipped `0.2.15` new `PAL` scaling mode (case names `scaling-none`,
   `scaling-ntsc`, `scaling-pal`): Normal/Off PAL was +20.70% GBA cycles vs the
   shipped NTSC cell; Fast/PCM/Plaid/Turbo PAL were +6.0%..-+16.2%. This is the
   new rendering path cost, not a regression against `0.2.14`.

The shipped `0.2.15` also forces PAL frame timing (`tv_height=222`,
`tv_frame=312`) unconditionally in the default build, which dominates measured
cost: the new PAL mode measured +20.7% cycles over NTSC, i.e. roughly the frame
length change overhead. Keep PAL timing behind the `app_data.pal`/scaling
selection rather than a hard default where a like-for-like comparison is needed.

## Raster-change handlers in IWRAM (2026-12-04, `0.3.1`)

`do_plraster_change()`, `use_unified_change()`, `use_pfraster_change()` and
`use_plraster_change()` moved from ROM to `.iwram`. `tv_raster1()` (IWRAM) calls
these per scanline, so each call previously crossed a ROM veneer. No emulation
state was changed; the guest trajectory is identical.

Exact `0.3.0` release binary (plugin SHA `37370d72…`) vs `0.3.1` candidate
(`bff56b39…`) on the Chis Build 1096 model, three deterministic replays each:

| Gate | `0.3.0` cycles | `0.3.1` cycles | Gain |
|---|---:|---:|---:|
| Normal/Off/scaling-On, TV10→41 | 41,797,267 | 41,043,968 | 1.80% |
| Normal/Off/scaling-On, TV10→141 | 176,480,915 | 173,297,664 | 1.80% |
| PAL Normal/Off/scaling-2, TV10→39 | 46,093,552 | 45,462,585 | 1.37% |

The full 24-cell matrix improved in every cell (1.59–3.39% fewer cycles), with
72/72 identical replays, `load_failures=0`, and identical capture FNV64 and
video-state hashes. The wide gate kept FNV64 `1AAE0F7FB70E67D4`; the PAL gate
kept bscreen `77FB7ADB8264E558`, VRAM `E24587255DF456BF`. Three scaling-off
Normal cells sampled a neighboring 6507 stop boundary (2–5 clocks) because the
faster code changes which GBA instruction boundary observes the TV crossing;
normalizing cycles by the exact guest-clock span leaves the same deltas.
Moving `draw_playfield()` to IWRAM was also tried on top and was cycle-neutral
(+113), so it was reverted. Static IWRAM end `0x03006FB8`; sampled minimum
matrix stack `0x03007DC8`. Physical GBA `UNVERIFIED`.

## Player drawing path in IWRAM (2026-12-04, `0.3.2`)

The compiler inlined `pl_normal()` into every `nusize` branch of `pl_draw1()`,
producing five copies in ROM. For `0.3.2`, `pl_normal()` is outlined with
`noinline` and `pl_normal()`, `pl_double()`, `pl_quad()`, `pl_update()` and
`pl_draw1()` run from `.iwram`. One shared player-draw path replaces the
duplicated copies, and `tv_raster1()` now calls it directly instead of through
the `__pl_draw1_veneer`. Emulation state is unchanged.

`0.3.1` vs `0.3.2` on the Chis Build 1096 model, three deterministic replays:

| Gate | `0.3.1` cycles | `0.3.2` cycles | Gain |
|---|---:|---:|---:|
| Normal/Off/scaling-On, TV10→41 | 41,043,968 | 39,671,809 | 3.34% |
| Normal/Off/scaling-On, TV10→141 | 173,297,664 | 167,494,658 | 3.35% |
| PAL Normal/Off/scaling-2, TV10→39 | 46,093,552 | 43,840,498 | 4.89% |

The full 24-cell matrix improved in every cell (0.93–3.78%), with 72/72
identical replays, `load_failures=0`, and identical capture FNV64 and
video-state hashes. Against the `0.3.0` release binary the focused gate is
`41,797,267 → 39,671,809` (5.09%). Static IWRAM end `0x030079B0`, `0x550` below
`__sp_usr`; because the hot path now stays in IWRAM, the cartridge-PC stack
observer samples no longer occur, so the earlier `0x03007DC8` low-water remains
the reference. Adding `draw_playfield()` as well pushed the static end to
`0x03007E78` and the fixture failed to boot, so that variant was rejected.
Physical GBA `UNVERIFIED`.

## Mask hoisting + write-dispatch reorder (2026-12-04, `0.3.3`)

Two safe micro-optimizations, measured against `0.3.2` (`c865d281…`), Chis
Build 1096, three deterministic replays, matching capture FNV64 and
`video_stop`; cycle counts are per-guest-clock normalized where a cell samples a
neighboring 6507 boundary:

1. `pl_normal()`, `pl_double()`, `pl_quad()` hoist `p->mask` into a local
   (`pm`), removing repeated byte reloads in the inner loops.
2. `decWrite()` reorders dispatch: RAM, then TIA, then cartridge (the cart
   block moved to `else if (a & 0x1000)` before RIOT), shorter hot paths with
   identical semantics.

Result: ~0.18% fewer cycles on the focused Normal/Off/scaling-On TV10→41 gate
(`39,671,809 → 39,598,005`); full 24-cell matrix per-clock gains 0.183–0.197%;
wide TV10→141 vs `0.3.1` `176,480,915 → 167,181,918`; PAL TV10→39
`43,840,498 → 43,764,338` per-clock; video/capture parity, `load_failures=0`.
The harness comparator can reject a cell on strict `state_start`/`state_stop`
instruction-boundary phase while output matches. Build, baseline/FAT, audio
diagnostics, and all six 4 GiB exFAT lanes passed. Static IWRAM end
`0x030078F8`.

## RAM-bank exploration (2026-12-04): IWRAM is full; `.iwram_data` works; no cycle gain

After `0.3.2`, static IWRAM end `0x030079B0`, observed min-SP `0x03007DC8`,
~`0x550` bytes free; `mainloop`, `theRom`, `draw_vector1`, `decWrite`,
`decRead`, `draw_playfield_clear`, `tv_raster1`, `pl_*`, `do_screen`,
`set_timer`, `do_timer*`, `update_beam_edge`, `use_*_change`, `draw_missile`,
`draw_ball`, `draw_mask_run`, `reset_vector` are all already in IWRAM.

- `a26_coll_lo`/`a26_coll_hi` (512 B read-only word-read) are in **ROM**
  (`0x080075dc`), not IWRAM. Relocating them to IWRAM using a **new
  `.iwram_data` input section** (`*(.iwram .iwram*)`, avoids section-type
  conflict) **links and is correct** but measured **-0.20% slower** on the
  focused gate (+`__data_end__` 0x200), so reverted.
- `.ewram` relocation puts the table at ewram origin `0x02000000`, which
  **overlaps `bscreen`** (`0x02000204`); collisions corrupted
  (`video_stop` mismatch) and cycles regressed -0.71%; inconclusive on speed,
  rejected on correctness.
- GBA **EWRAM `0x02000000` (256 KiB, 16-bit, 3-cycle) is already used**:
  `bscreen`, `unified`, `pf_change`, `pl_change`, `riotRead/Write`, `cart`,
  `cartram`. **SRAM `0x0E000000` is currently unused.** GBA SRAM is **8-bit
  access only** (unsafe for `a26_coll` word reads, opcode `ldrh`, `mask4`
  word read of `colvect`), slower than IWRAM/ROM here, may be reserved by
  PogoShell/SuperCard for saves, and `docs/provenance` already lists
  **SRAM (`0x0E000000`) usability for SuperCard-Lite/SD/EZ-Flash and physical
  hardware as `UNVERIFIED`**; mGBA passing does not prove physical SRAM.
- Moving `draw_playfield` to IWRAM: no free space (`0x03007E78`), rejected.
- Harness diagnostic: `POGO_PROFILE_GUEST_TOP=N` (default 24, ≤4096) and
  `share=%` added to `guest_pc_sample`.
