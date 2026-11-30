# ARM raster/collision and resolved-color fast paths (2026-11-29)

Measured on the SuperFW Build769 Chis **mGBA software model** with the bundled prebuilt kernel. These are diagnostic cycles, not physical GBA timing; physical speed/input/audio remain `UNVERIFIED`. Current plugin state: `PROGRESS.md` §1.

## Change

`source/atari2600/raster.c`:

- `draw_vector1()` is compiled as ARM code in IWRAM (`target("arm")`) with the existing Thumb→ARM veneer; only the cold 256-entry palette was moved out of IWRAM so the stack margin stays safe.
- Aligned groups of four collision-mask bytes that are all zero are resolved as one 32-bit `bscreen` comparison. Changed bytes are written individually and, when all four bytes change, the `bscreen` word and the four Mode-3 VRAM halfwords are written as 32-bit stores. Event boundaries, pixel-80 score/player split, collision calls, dirty-pair bookkeeping, and per-pixel color priority are unchanged.

`source/atari2600/display.c` / `source/atari2600/tia_audio.c`:

- `color[256]` moved from IWRAM to a late `.sbss` contribution in `tia_audio.c`. It is cold (palette setup and cache invalidation only). Putting it after `raster.o` preserves the existing `out_color`/`bscreen` addresses, so runner state-hash layout is unchanged.

No TIA timing, ROM, input, menu, renderer cadence, audio, or output geometry changed.

## Method

- Kernel: `vendor/offline/kernels/superfw-chis-v8.4.2-superfw.fw`, SHA-256 `f9ecf71d8a185295af580f93afa883288ec34efaaa1e8c3e04514c35e85a620e`.
- Runner: `build/harness-cmake/supercard-mgba-runner`; fresh 64 MiB FAT32 SD image per replay from the exact `source/atari2600/prototype.gba` under test. Observer offsets were re-read from each relinked ELF with `arm-none-eabi-nm` and masked to 15-bit IWRAM offsets.
- Input taps were identical and before the start gate: `600:0x1,1200:0x1,1800:0x80,1900:0x1`. Gate: TV counter 10 → 41; `load_failures=0` on every run; three replays per build/case produced identical cycles and hashes.
- Because the guest advances less per sampled GBA frame after the raster speedup, no second common sampled CPU phase was found for a matched-phase gate (the only common non-boot phase was TV23 `PC=0xF8A8`, `clk=455400`). Parity therefore uses the same frozen matrix convention as `docs/provenance/atari-performance-baseline.md`: capture, `bscreen`, VRAM, game RAM and RIOT hashes at both gate edges. Sampled CPU registers/TIA scratch registers can differ by the TV41 frame-boundary phase and are not treated as a behavior change.

## Measured result

Default build (Accurate / audio Off / scaling On), plugin SHA-256 `6987dbf9d7e6987db5d6d23722dc72913feb6975f40e2248b7492d06d71c1b62`:

| Build | TV10→41 cycles | Capture FNV64 |
|---|---:|---|
| Accepted `fc67aa01…` baseline | 99,447,566 | `367C55793E5697C4` |
| Thumb zero-mask word path | 95,865,253 | `367C55793E5697C4` |
| ARM raster + word path (intermediate; superseded below) | 91,089,352 | `367C55793E5697C4` |
| ARM raster + collisions + word path (superseded) | 90,678,390 | `367C55793E5697C4` |
| ARM raster + collisions + resolved colors (superseded) | 90,065,447 | `367C55793E5697C4` |
| ARM raster + collisions + resolved colors + shift-or padding (current source) | 89,826,708 | `367C55793E5697C4` |

Intermediate gain: **8.40%** fewer model cycles than the published baseline and **4.98%** fewer than the Thumb word-path intermediate. Start/stop game-RAM hashes (`82ED60596D157A21` / `B41B384D77D63371`), RIOT hashes, `bscreen` (`751FA1629FD78FC2` / `5C9226CEF1129918`) and VRAM (`50136912DA7FA10D` / `C0D1EC085E5A4C83`) match the baseline.

### Full 12-case matrix (3 identical replays/case)

| Renderer | Audio | Scaling | Baseline cycles | ARM raster cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 92,987,670 | 84,276,120 | 9.37% | `1516966A2BFFC365` |
| Accurate | Off | On | 99,447,566 | 91,089,352 | 8.40% | `367C55793E5697C4` |
| Accurate | PCM | Off | 93,255,576 | 84,528,195 | 9.36% | `1516966A2BFFC365` |
| Accurate | PCM | On | 99,727,997 | 91,355,046 | 8.40% | `367C55793E5697C4` |
| Fast | Off | Off | 81,331,940 | 75,380,629 | 7.32% | `916678FAC052ED65` |
| Fast | Off | On | 85,818,359 | 80,118,189 | 6.64% | `367C55793E5697C4` |
| Fast | PCM | Off | 81,578,799 | 75,616,948 | 7.31% | `916678FAC052ED65` |
| Fast | PCM | On | 86,073,674 | 80,362,629 | 6.64% | `367C55793E5697C4` |
| Turbo | Off | Off | 65,560,694 | 62,761,653 | 4.27% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 67,717,879 | 65,028,317 | 3.97% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 65,778,736 | 62,975,084 | 4.26% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 67,940,177 | 65,245,747 | 3.97% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64, start/stop `bscreen` and VRAM hashes, and `load_failures=0`. PCM WAV validation still shows DMA/FIFO active, while audio Off is silent. Raw CSVs/logs/captures are under ignored `work/perf/arm-raster/` and `work/perf/pad-table/`.

## Memory and extra checks

- `draw_vector1()` size is `0x604` bytes in ARM code; static IWRAM end is `0x03007CF0` (`riotWrite` end). Sampled `min_iwram_sp=0x03007DD8`, leaving 232 bytes at the sampled low-water mark. The sample is not a worst-case stack proof, but it is unchanged from the baseline while static usage moved down after the palette relocation.
- A forced B/W build (`riotRead[SWCHB]=0x03`, temporary only) produced a 240×160 capture with 0 non-grayscale pixels out of 38,400; source was restored and rebuilt to the SHA above.
- `scripts/build-plugin.sh`, `scripts/test-baseline.sh`, and `scripts/verify-harness.sh` passed; `verify-harness.sh` read `6987dbf9…` from the SD image. No card/kernel/SD harness change was used. The six-profile exFAT qualification remains the earlier `8a501360…` plugin evidence and was not repeated for this code-only change.

## Measured alternatives rejected

| Variant | Default TV10→41 cycles | Result |
|---|---:|---|
| Accepted `fc67aa01…` baseline | 99,447,566 | reference, output `367C55793E5697C4` |
| Resolved 2×256 pad-priority tables + pixel-80 split | 105,679,363 | ~6.2% slower; rejected |
| Full 4-pixel packed priority resolution (noinline helper) | 191,467,265 | far slower; rejected |
| Four-zero-mask word path, byte `bscreen` updates | 96,599,664 | faster, superseded |
| Four-zero-mask word path + 32-bit `bscreen` store | 96,011,769 | faster, superseded |
| Four-zero-mask word path + 32-bit `bscreen`/VRAM stores | 95,865,253 | fastest Thumb form, superseded by ARM |

The resolved-pad table added a large IWRAM/SRAM data footprint and per-event rebuild cost without beating the baseline. The full packed-priority form lost to function-call/branch bookkeeping. The zero-mask word path is narrow: it only triggers on four consecutive empty collision masks, which is where the measured win is.

## Follow-up: ARM collision updates (2026-11-29)

`set_collisions()` was also compiled as ARM code in IWRAM. Its ~`0xE8`-byte growth was offset by moving the cold 256-byte bankswitch RAM (`cartram`) to late `.sbss`; moving `cartram` alone was measured as cycle-neutral. Plugin SHA-256 `57c09ad72cbcebfd303ea883c43388b3c91cc7bd64eed36cb7977576f4edeb91`.

At the same TV10→41 Accurate/Off/Scaling On gate, `91,089,352 → 90,678,390` cycles (**0.45%** fewer, 3/3). This build happened to land on the same sampled CPU phase as the original `fc67aa01…` baseline (`start PC=0xF9F4`, `clk=182303`; `stop PC=0xF9F4`, `clk=799668`, `clkcount=3`), so start/stop CPU registers, game RAM, TIA, RIOT, `bscreen`, VRAM and capture hashes all match exactly while cycles fell 8.89% from the published baseline. The 12-case matrix gained 0.20–0.59% over the preceding ARM raster build with all frozen capture/video hashes preserved and `load_failures=0`. Sampled `min_iwram_sp=0x03007DD8`, now 272 B above the reduced static IWRAM end (`0x03007CC8`). `test-baseline.sh`, `verify-harness.sh`, and a forced B/W capture (0/38,400 non-grayscale pixels) passed.

A further aligned **two-zero-mask** pair path was tried before this change: it required growing `draw_vector1()` by `0x170` bytes, so `cartram` had to move out of IWRAM to avoid a stack/data collision. With `cartram` held constant, the pair path measured `92,581,514` vs `91,089,352` cycles (~1.6% slower) and was rejected; the four-zero-mask word path remains the only packed form.

## Follow-up: resolved output-color locals (2026-11-29)

`draw_vector1()` now caches the already-computed `out_color[]` values for the four current TIA color registers (`COLUBK`, player 0, player 1, playfield 0) and assigns the matching halfword alongside `pad` in every priority branch, so the per-pixel store no longer indexes `out_color[]`. The four-zero-mask word path also reuses the cached background halfword. Color values are refreshed after every `use_unified_change()` in the same places as the existing `pad` locals; B/W conversion still happens once in `tv_clear_pixel_cache()`. Plugin SHA-256 `8ffd38253069dc698bd1166085771f43a89cda3a588aed30220ee77992807989`.

At the TV10→41 Accurate/Off/Scaling On gate, `90,678,390 → 90,065,447` cycles (**0.68%** fewer, 3/3), with capture FNV64 `367C55793E5697C4` and start/stop CPU, game-RAM, TIA, RIOT, `bscreen` and VRAM hashes matching the preceding collision build (stop clock differs by 3 Atari clocks). The 12-case matrix gained 0.22–0.76% over ARM collisions (4.59–10.59% total vs the published baseline) with all frozen capture/video hashes preserved and `load_failures=0`. A background-only cache variant was simpler but measured `91,268,017` cycles (~0.65% slower than the collision build) and was rejected. `draw_vector1()` grew from `0x604` to `0x644` bytes, moving the static IWRAM end to `0x03007D08`; sampled `min_iwram_sp=0x03007DD8` is still 208 B above it. `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and a forced B/W capture (0/38,400 non-grayscale pixels) passed.

## Follow-up: shift-or background padding (2026-11-29)

The repeated-background word used by the four-zero-mask path is now built as `colubk | (colubk<<8) | (colubk<<16) | (colubk<<24)` instead of `colubk * 0x01010101`; the value is still computed at the point of use, so no extra hot local is needed. Plugin SHA-256 `d81ff3fe67193bb28302432d95d89f7b3def02168e4e1093115a3e3a20cd4f9c`.

At the same TV10→41 Accurate/Off/Scaling On gate, `90,065,447 → 89,826,708` cycles (**0.27%** fewer, 3/3), with capture FNV64 `367C55793E5697C4`, `bscreen`, VRAM, game RAM, RIOT and stop CPU/clock (`0xF9F4`, `799668`, `clkcount=3`) matching the resolved-color build and published baseline. The start sample shifted by 5 Atari clocks (`0xF9F9`, `182308`), so start CPU/TIA scratch hashes reflect that phase while game RAM and RIOT still match. The 12-case matrix gained 0.12–0.30% over resolved colors (4.70–10.85% total vs the published baseline) with all frozen capture/video hashes and `load_failures=0`. `draw_vector1()` shrank to `0x638` bytes, moving the static IWRAM end down to `0x03007D00`; sampled `min_iwram_sp=0x03007DD8` is 216 B above it. `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, and a forced B/W capture (0/38,400 non-grayscale pixels) passed.

Two other bounded forms were rejected: precomputing the repeated-background word as a hot local cost 24 more code bytes and measured `90,040,521` cycles (only ~0.03% faster than resolved colors), and combining the two contiguous collision-register words into 32-bit OR stores grew `set_collisions()` by `0x2C` bytes and measured `90,191,696` cycles (~0.14% slower). After this pass, ARM-targeting the small IWRAM `reset_vector()` measured `89,827,030` cycles (322 cycles slower, rejected) and ARM-targeting the large ROM `draw_playfield()` measured `99,863,122` cycles (~11% slower, rejected); both were restored without a committed change.

## Follow-up: slim ARM `do_screen()` (2026-11-29)

`source/atari2600/vmachine.c` now compiles `do_screen()` as ARM code in IWRAM and rewrites the nested state switches as two early returns plus one `ebeamx += clks * 3` update and one `in_draw` flag. The `vbeam_state`/`hbeam_state` transitions, playfield left→right copy, `tv_raster()` call timing, `tv_height + tv_overscan` check, and all global writes are unchanged. Plugin SHA-256 `c29ea18dfd6cd7c90aa699689aeeb34f0cb71ee22999a9e1e2ccadde09191664`. Published as GitHub release `0.1.15` with the same asset SHA and a tag on commit `00f6683`, on top of release `0.1.14`.

At the TV10→41 Accurate/Off/Scaling On gate with `GATE_START_PC=0xF9F9`, `GATE_START_CLK=182308`, and `GATE_STOP_PC_PATTERN=0xF9F4`, `89,826,708 → 88,290,316` cycles (**1.71%** fewer, 3/3; 11.29% vs the published `fc67aa01…` baseline). Start `PC=0xF9F9`/`clk=182308` and stop `PC=0xF9F4` match the baseline; stop `clk` is `799671` vs `799668`, but start/stop game RAM, TIA, RIOT, CPU registers, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4` all match `d81ff3fe…` exactly. `load_failures=0` on every run.

Full 12-case matrix (3 identical replays/case, frozen per-case plugin settings; baseline was `work/perf/bg32/full-matrix-shifts.csv`):

| Renderer | Audio | Scaling | Baseline cycles | Slim ARM `do_screen` cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 82,898,622 | 81,361,982 | 1.85% | `1516966A2BFFC365` |
| Accurate | Off | On | 89,826,708 | 88,290,651 | 1.71% | `367C55793E5697C4` |
| Accurate | PCM | Off | 83,149,116 | 81,610,138 | 1.85% | `1516966A2BFFC365` |
| Accurate | PCM | On | 90,090,997 | 88,551,408 | 1.71% | `367C55793E5697C4` |
| Fast | Off | Off | 74,721,889 | 73,184,904 | 2.06% | `916678FAC052ED65` |
| Fast | Off | On | 79,482,700 | 77,946,367 | 1.93% | `367C55793E5697C4` |
| Fast | PCM | Off | 74,957,037 | 73,418,289 | 2.05% | `916678FAC052ED65` |
| Fast | PCM | On | 79,727,130 | 78,187,882 | 1.93% | `367C55793E5697C4` |
| Turbo | Off | Off | 62,250,393 | 60,714,194 | 2.47% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 64,528,381 | 62,992,411 | 2.38% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 62,463,124 | 60,923,500 | 2.46% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 64,745,518 | 63,206,271 | 2.38% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64 and start/stop `bscreen`/VRAM hashes with `load_failures=0`; game-RAM/RIOT/TIA-read hashes matched, with a few start/stop CPU or TIA-scratch differences explained by the TV41 frame-boundary phase (the forced-phase single gate above matches those too). PCM WAV validation still shows DMA/FIFO active and audio Off silent. `do_screen()` is `0x14C` bytes (Thumb baseline `0x11C`), static IWRAM end moved from `0x03007D00` to `0x03007D38`, and sampled `min_iwram_sp=0x03007DD8` leaves 160 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; `verify-harness.sh` read `c29ea18d…` from the SD image. B/W color logic was not touched, so the prior forced-grayscale result still applies. Physical GBA timing/input/audio remain `UNVERIFIED`, and the six-profile exFAT gate was not repeated for this code-only change.

### Rejected variants in this pass

| Variant | Result |
|---|---|
| Link-time optimization (`A26_LTO=1`) | Removed the observer symbol `status_register`; gate unusable, rejected |
| Whole-build `A26_OPT_LEVEL=2` | `104,198,147` default-gate cycles (~16% slower), rejected |
| Pointer-induction rewrite of `draw_vector1()` | Smaller function but sampled a different phase; `90,339,533` cycles, rejected |
| Replacing `coltable[mask]` with `mask & (mask - 1)` | Reached TV41 at a different phase (`stop A=0x24`), so no exact-state comparison; rejected |
| Replacing `coltable[mask]` with `mask > 1` | Same phase problem and up to `109,172,107` cycles in combinations; rejected |
| Naive ARM `do_screen()` (`0x1F0` bytes) without relocation | Data/stack collision: capture `A39F30C9E6C98325`, different `riotWrite`/VRAM hashes; rejected |
| Naive ARM `do_screen()` plus `riotWrite` or `theRom` moved to `.sbss` | `89,222,608` / `90,359,089` cycles; observer hash or TIA-write phase parity failed, rejected |
| Naive ARM `do_screen()` plus `coltable` moved to `.sbss` | `89,704,145` cycles with shifted `bscreen` observer layout; rejected |
| Combined slim ARM `do_screen()` with ARM `use_unified_change()` | Exact parity but only `88,281,627` cycles (8,689 cycles / 0.01% better); not worth a second full matrix, reverted |
| Function-level `optimize("Os")` on ARM `do_screen()` | Plugin stalled at TV1 with no precise gate; rejected |

The useful gain came from reducing ARM-mode code size and branch count in the state machine, not from moving data out of IWRAM or changing emulator semantics.

## Follow-up: cached last collision mask (2026-11-29)

`source/atari2600/raster.c` now keeps a per-call `last_mask` local in `draw_vector1()` and invokes `set_collisions(mask)` only when the current collision mask differs from the previous pixel's mask. Playfield and sprite masks are replicated over four/eight color clocks, so repeated nonzero masks were still calling `set_collisions()` on every pixel. OR-ing the same collision bits again is idempotent, and the complete line is composed before the 6507 can read those registers; all event boundaries, priority rules, cached colors, `bscreen` updates and VRAM writes are unchanged. Plugin SHA-256 `4065d7adc8537bd5fcde823dbd3ae6df8a689aaf6777f226c0a09e6b9f400a64`. This intermediate candidate was later shipped in release `0.1.16`, on top of release `0.1.15`.

At the TV10→41 Accurate/Off/Scaling On gate with `GATE_START_PC=0xF9F9`, `GATE_START_CLK=182308`, and `GATE_STOP_PC_PATTERN=0xF9F4`, `88,290,316 → 87,660,956` cycles (**0.71%** fewer, 3/3). Start `PC=0xF9F9`/`clk=182308` and stop `PC=0xF9F4` match the `0.1.15` build; stop `clk=799668` differs by 3 clocks, but start/stop game RAM, TIA read/write, RIOT, CPU registers, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4` all match exactly. `load_failures=0` on every run.

Full 12-case matrix (3 identical replays/case, frozen per-case plugin settings; baseline was the `0.1.15` `work/perf/scaling-opt/full-matrix-final/results.csv`):

| Renderer | Audio | Scaling | 0.1.15 cycles | Cached-last-mask cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 81,361,982 | 80,636,661 | 0.89% | `1516966A2BFFC365` |
| Accurate | Off | On | 88,290,651 | 87,661,252 | 0.71% | `367C55793E5697C4` |
| Accurate | PCM | Off | 81,610,138 | 80,883,163 | 0.89% | `1516966A2BFFC365` |
| Accurate | PCM | On | 88,551,408 | 87,921,152 | 0.71% | `367C55793E5697C4` |
| Fast | Off | Off | 73,184,904 | 72,691,071 | 0.67% | `916678FAC052ED65` |
| Fast | Off | On | 77,946,367 | 77,516,806 | 0.55% | `367C55793E5697C4` |
| Fast | PCM | Off | 73,418,289 | 72,922,939 | 0.67% | `916678FAC052ED65` |
| Fast | PCM | On | 78,187,882 | 77,757,604 | 0.55% | `367C55793E5697C4` |
| Turbo | Off | Off | 60,714,194 | 60,479,916 | 0.39% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 62,992,411 | 62,788,483 | 0.32% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,923,500 | 60,689,553 | 0.38% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 63,206,271 | 63,001,858 | 0.32% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64 and start/stop `bscreen`/VRAM hashes with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched in all cases; a few Fast/Turbo CPU/TIA-scratch samples differ only by the TV41 frame-boundary phase (3 clocks), while the forced-phase single gate above matches every state hash. PCM WAV validation still shows DMA/FIFO active and audio Off silent. `do_screen()` is unchanged; `draw_vector1()` grew from `0x638` to `0x684` bytes, moving static IWRAM end from `0x03007D38` to `0x03007D80`, and sampled `min_iwram_sp=0x03007DD8` leaves 88 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; `verify-harness.sh` read `4065d7ad…` from the SD image. B/W color logic was not touched. Physical GBA timing/input/audio remain `UNVERIFIED`, and the six-profile exFAT gate was not repeated for this code-only change.

Three other event/raster variants in this pass were reverted before measurement: batching same-x `unified` color changes grew `draw_vector1()` to `0x6FC` bytes, pushed static IWRAM end to `0x03007DF8` above the sampled stack minimum, and stalled the plugin with `display_calls=0`; per-type selective color refresh grew it to `0x808`; dropping only the redundant per-event `CTRLPF` reload grew it to `0x790`. The compiler's existing register allocation is already better than those rewrites. The accepted change is the narrow repeated-mask collision guard.

## Follow-up: inline ARM collision-vector clear (2026-11-29)

`source/atari2600/raster.c` now clears the 160 active `colvect` bytes with five inline ARM `stmia` bursts of seven low registers plus five trailing word stores. The old loop compiled to one Thumb→ARM `memset()` veneer call on every drawn line; the explicit sequence keeps the same byte range and values but removes the call. Plugin SHA-256 `a28ad7efbfd5d755556bc299ddba362506f6692462c2ae31a9ca8dc9906729e4`; this intermediate candidate was later shipped in release `0.1.16`, on top of the skipped-line build in `docs/provenance/scaling-lookup-table.md`.

At the TV10→41 Accurate/Off/Scaling On gate (`GATE_START_PC=0xF9F9`, `GATE_START_CLK=182308`, `GATE_STOP_PC_PATTERN=0xF9F4`), `78,989,621 → 77,250,227` cycles (**2.20%** fewer, 3/3; **22.32%** total vs `fc67aa01…`, **12.50%** below `0.1.15`). Start `PC=0xF9F9`/`clk=182308` and stop `PC=0xF9F4`/`clk=799668`/`clkcount=3` are unchanged. Start/stop game RAM, TIA read/write, RIOT, CPU registers, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4` all match exactly; `load_failures=0` on every run.

Full 12-case matrix (3 identical replays/case, same bundled kernel and frozen settings; baseline was the skipped-line `work/perf/scaling-opt/full-matrix-final/results.csv`):

| Renderer | Audio | Scaling | Skipped-line cycles | Inline clear cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 80,448,370 | 78,614,665 | 2.28% | `1516966A2BFFC365` |
| Accurate | Off | On | 78,989,917 | 77,250,523 | 2.20% | `367C55793E5697C4` |
| Accurate | PCM | Off | 80,694,416 | 78,857,742 | 2.28% | `1516966A2BFFC365` |
| Accurate | PCM | On | 79,233,606 | 77,490,796 | 2.20% | `367C55793E5697C4` |
| Fast | Off | Off | 72,639,320 | 71,397,216 | 1.71% | `916678FAC052ED65` |
| Fast | Off | On | 71,739,523 | 70,561,450 | 1.64% | `367C55793E5697C4` |
| Fast | PCM | Off | 72,870,927 | 71,626,757 | 1.71% | `916678FAC052ED65` |
| Fast | PCM | On | 71,970,021 | 70,789,384 | 1.64% | `367C55793E5697C4` |
| Turbo | Off | Off | 60,578,866 | 59,987,313 | 0.98% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 60,166,014 | 59,604,852 | 0.93% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,788,545 | 60,196,080 | 0.97% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 60,375,082 | 59,813,019 | 0.93% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64 and start/stop `bscreen`/VRAM hashes with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched in all cases; a few CPU/TIA-scratch samples differ only by the TV41 frame-boundary phase, while the forced-phase single gate matches every state hash. PCM WAV validation still shows DMA/FIFO active and audio Off silent. `draw_vector1()` and `do_screen()` are unchanged; the clear is `0x54` bytes in IWRAM, moving static IWRAM end to `0x03007DB0`, and sampled `min_iwram_sp=0x03007DE8` leaves 56 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; `verify-harness.sh` read `a28ad7ef…` from the SD image. B/W color logic was not touched. Physical GBA timing/input/audio remain `UNVERIFIED`, and the six-profile exFAT gate was not repeated for this code-only change.

Rejected alternatives in this pass: extending the aligned word path to four equal nonzero masks failed to link because it grew `draw_vector1()` into IWRAM data; an inline Thumb sequence of 40 word stores measured `77,634,498` cycles and changed stop `tia_write`; explicitly marking the seven-register clear `noinline` preserved state but cost `77,533,540` cycles by turning the inline path into a veneer call. Eight-register `stmia` variants were unstable without `noinline` because GCC inlined the ARM asm string into a Thumb caller and stalled the plugin (`display_calls=0`); with `noinline` they measured `77,514,297` cycles but changed stop `tia_write`. The accepted form is the narrow seven-register inline clear.

## Follow-up: normal-priority playfield-first ordering (2026-11-29)

`source/atari2600/raster.c` now tests `BL_MASK | PF_MASK` before the two player/missile groups in `draw_vector1()`'s normal-priority branch. Player and missile bits still win when they overlap playfield/ball bits, so the resolved color is unchanged; reversed priority is untouched. Playfield pixels are common on the measured rows, so they now avoid two player-bit tests. Plugin SHA-256 `c3d815fcb180f82875b5f5be1cfd8f12d1aa827da64c07daee7689521b748bed`; this is the published `0.1.16` build on top of the inline clear above, and the re-downloaded release asset matched this SHA.

At the TV10→41 Accurate/Off/Scaling On gate (`GATE_START_PC=0xF9F9`, `GATE_START_CLK=182308`, `GATE_STOP_PC_PATTERN=0xF9F4`), `77,250,227 → 77,157,834` cycles (**0.12%** fewer, 3/3; **22.41%** total vs `fc67aa01…`, **12.61%** below `0.1.15`). Start/stop CPU, game RAM, TIA read/write, RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4` all match the inline-clear build exactly; `load_failures=0` on every run.

Full 12-case matrix (3 identical replays/case, same bundled kernel and frozen settings; baseline was the inline-clear `work/perf/word-check/baseline-full-matrix.csv`):

| Renderer | Audio | Scaling | Inline clear cycles | Priority-order cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,614,665 | 78,533,945 | 0.10% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,250,523 | 77,158,130 | 0.12% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,857,742 | 78,777,083 | 0.10% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,490,796 | 77,398,553 | 0.12% | `367C55793E5697C4` |
| Fast | Off | Off | 71,397,216 | 71,344,065 | 0.07% | `916678FAC052ED65` |
| Fast | Off | On | 70,561,450 | 70,499,623 | 0.09% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,626,757 | 71,573,656 | 0.07% | `916678FAC052ED65` |
| Fast | PCM | On | 70,789,384 | 70,727,235 | 0.09% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,987,313 | 59,962,570 | 0.04% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,604,852 | 59,576,000 | 0.05% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,196,080 | 60,170,971 | 0.04% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,813,019 | 59,784,028 | 0.05% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64 and start/stop `bscreen`/VRAM hashes with `load_failures=0`. Game RAM and RIOT hashes matched in all cases; a few CPU/TIA-write samples differ only by the TV41 frame-boundary phase, while the forced-phase single gate matches every state hash. PCM WAV validation still shows DMA/FIFO active and audio Off silent. `draw_vector1()` shrank from `0x684` to `0x664` bytes, moving static IWRAM end to `0x03007D90`; sampled `min_iwram_sp=0x03007DE8` leaves 88 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; `verify-harness.sh` read `c3d815fc…` from the SD image. Published as GitHub release `0.1.16` with the same asset SHA and a tag on commit `eb96508`. B/W color logic was not touched. Physical GBA timing/input/audio remain `UNVERIFIED`, and the six-profile exFAT gate was not repeated for this code-only change.

Rejected alternatives in this pass: tracking the next aligned word with a cursor instead of testing alignment each pixel measured `77,674,141` cycles (0.55% slower) despite shrinking `draw_vector1()` to `0x648`; forcing only `pad` into `r10` measured `77,250,319` cycles (~92 cycles slower); forcing `pad` and `c16` into `r10`/`r11` on top of the reorder pushed static IWRAM end to `0x03007E00`, above the sampled stack minimum, and stalled the plugin. The accepted form is the narrow branch reorder.

### Rejection sweep after the accepted reorder (2026-11-29)

Re-profiling `c3d815fc…` left the top guest-PC samples in the per-pixel mask load, `bscreen` compare/store, and stack-fed color-store path, so the following bounded variants were built and measured against the same forced gate. None was accepted; the published `0.1.16` build remains `c3d815fc…`.

- Precomputing score-mode left/right playfield colors at each event measured `76,613,241` cycles but changed capture FNV64 to `A9C40491FD7C5C44` and changed VRAM; the narrower score-only rewrite failed its source-patch assertions before build and was abandoned.
- Packing `pad` and `c16` into one 32-bit local grew `draw_vector1()` to `0x6D0` and static IWRAM end to `0x03007E00`, above the sampled stack minimum, and stalled the plugin (`display_calls=1`). Precomputing all four packed colors grew it further to `0x6F4` / `0x03007E20` and was rejected without a gate.
- Replacing cached halfword colors with `dst[tv_ptr]=out_color[pad]` kept exact gate state/capture parity but measured `77,390,202` cycles (0.30% slower). Forcing only `c16` into `r10` also kept parity but measured `77,423,993` cycles (0.35% slower).
- Caching the resolved color across identical consecutive masks by reusing `last_mask` reached `72,707,030` cycles (5.77% faster) but changed RIOT writes and capture FNV64 to `A9C40491FD7C5C44`; invalidating at events caused extra `set_collisions()` calls at different phases. Separating color and collision guards preserved that intent but grew static IWRAM end to `0x03007E28`; `optimize("Os")` fit but measured `81,436,728` cycles (5.55% slower) and changed VRAM. One-bit invalidation variants either overran (`0x03007DF0` with sampled `min_iwram_sp=0x03007DE0`) or grew further (`0x03007E70`) and missed the gate. Using the unified-event index as a cache epoch avoided explicit event resets but still grew `draw_vector1()` to `0x72C` and static IWRAM end to `0x03007E58`, so it also missed the gate.

All rejected builds were restored to `c3d815fc…`; `git diff --check`, `build-plugin.sh`, and a fresh `sha256sum` confirmed the tree and artifact match the published build. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

## Follow-up: batched collisions and resolved-color cache (2026-11-29, unpublished)

`draw_vector1()` now accumulates the collision bits for one raster line into two 32-bit locals (`coll_lo`, `coll_hi`) using two 64-entry ROM tables, and writes the eight contiguous `tiaRead` collision bytes with two word ORs just before returning. The 6507 cannot read collision registers while the line is being composed, so per-transition `set_collisions()` calls are equivalent to one end-of-line publish. The old ARM helper became unreferenced and `--gc-sections` drops its `0x270` bytes from IWRAM. Exhaustive table checking against the old helper and `coltable` guard found 0 mismatches for all 256 mask values.

The resolved-color cache was retried after that IWRAM saving became available. A separate `last_color_mask` guard keeps `pad`/`c16` across consecutive pixels with the same mask; it is invalidated on every unified color event and at pixel 80 so score-mode color changes are respected. Collision accumulation stays on the existing `last_mask` guard. A first form changed capture FNV64 to `F9491491C578BAFC`: the four-zero-mask word path overwrote the cached `c16` when writing a repeated background word. Using a separate `c32` word local in that path, and writing `colubk` directly instead of assigning it to `pad`, restored exact parity. Disabling the cache or disabling it only in score mode confirmed the structural changes were behavior-neutral while the cache was the source of the difference.

At the TV10→41 Accurate/Off/Scaling On gate (`GATE_START_PC=0xF9F9`, `GATE_START_CLK=182308`, `GATE_STOP_PC_PATTERN=0xF9F4`):

| Build | Plugin SHA-256 | Cycles | Capture FNV64 |
|---|---|---:|---|
| Published `0.1.16` | `c3d815fc…` | 77,157,834 | `367C55793E5697C4` |
| Batched collisions | `a44d55ee…` | 76,940,873 | `367C55793E5697C4` |
| Batched + resolved-color cache | `d8974d60…` | 74,481,125 | `367C55793E5697C4` |

The batched-collision step is **0.28%** fewer cycles than `0.1.16`; the added color cache is **3.20%** fewer than batching alone and **3.47%** fewer overall (3/3 each). Start/stop CPU registers, game RAM, TIA read/write, RIOT, `bscreen`, VRAM and capture hashes match `0.1.16` exactly at the forced gate; `load_failures=0`.

Full 12-case matrix (3 identical replays/case, same bundled kernel and frozen settings; baseline was the `0.1.16` `work/perf/scaling-opt/full-matrix-final/results.csv`):

| Renderer | Audio | Scaling | 0.1.16 cycles | Batched + cache cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 75,550,255 | 3.80% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 74,481,523 | 3.47% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 75,786,818 | 3.80% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 74,716,235 | 3.47% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 69,181,699 | 3.03% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 68,579,549 | 2.72% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 69,406,783 | 3.03% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 68,803,557 | 2.72% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 59,006,686 | 1.59% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 58,743,379 | 1.40% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 59,213,207 | 1.59% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 58,949,494 | 1.40% | `703B1FFA76CFA285` |

Every case kept its frozen capture FNV64, `bscreen`/VRAM hashes and `load_failures=0`. Game RAM, TIA-read, RIOT and CPU hashes matched; eight sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation still shows DMA/FIFO active and audio Off silent. `draw_vector1()` is `0x7EC` bytes in ARM code; dropping `set_collisions()` moved static IWRAM end from `0x03007D90` to `0x03007CB0`, while the sampled low-water mark fell from `0x03007DE8` to `0x03007DD0`, leaving 288 bytes. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `d8974d60…` from the SD image. These changes are internal and unpublished; physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

## Follow-up: cached background word, score split, and merged guard (2026-11-29, unpublished)

Profiling `d8974d60…` still attributed most samples to `draw_vector1()`, now concentrated on the per-pixel mask/collision/color guard and `bscreen` byte write rather than only the zero-mask word path. Three bounded changes were accepted in sequence, each with 3 identical forced-gate replays and exact start/stop state/capture parity:

| Build | Plugin SHA-256 | Cycles | Step gain |
|---|---|---:|---:|
| Batched collisions + color cache | `d8974d60…` | 74,481,125 | — |
| Cached background byte word + halfword pair | — | 74,379,611 | 0.14% |
| Score-mode-only split at pixel 80 | — | 74,045,156 | 0.45% |
| One guard for collisions and color resolution | `4d8fa4a7…` | 72,985,687 | 1.43% |

The cache keeps `bg_word` (four repeated `COLUBK` bytes) and `bg_pair` (repeated background halfword) refreshed with the cached output colors instead of rebuilding them in the aligned four-zero-mask path. The pixel-80 segment split is now gated on `CTRLPF` score mode; the normal-priority path does not need the extra boundary. Finally, `last_color_mask` was removed: a color event or score-half transition sets the existing `last_mask` to `0xFF`, so the first pixel after it re-resolves color while any repeated collision OR remains idempotent. This removes one compare and one local from every nonzero pixel.

Full 12-case matrix for `4d8fa4a71bc005ab394ab1cd761b623c6c44145693fc6cf62ecb11bd56697e73` against the `0.1.16` `work/perf/scaling-opt/full-matrix-final/results.csv` (3 identical replays/case):

| Renderer | Audio | Scaling | 0.1.16 cycles | Current cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 74,052,954 | 5.71% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 72,985,983 | 5.41% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 74,286,744 | 5.70% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 73,217,724 | 5.40% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 68,096,300 | 4.55% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 67,513,615 | 4.24% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 68,319,043 | 4.55% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 67,735,584 | 4.23% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 58,535,995 | 2.38% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 58,285,015 | 2.17% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 58,741,418 | 2.38% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 58,490,370 | 2.16% | `703B1FFA76CFA285` |

Every case preserved its frozen capture FNV64 and `bscreen`/VRAM hash with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched; seven sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation still shows DMA/FIFO active and audio Off silent, and a temporary forced B/W build (`riotRead[SWCHB]=0x03`) captured 0/38,400 non-grayscale pixels before the source was restored and rebuilt to the SHA above. `draw_vector1()` is `0x794` bytes; static IWRAM end fell to `0x03007C58` and sampled `min_iwram_sp=0x03007DE8` leaves 400 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `4d8fa4a7…` from the SD image. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

Rejected variants in this pass: an aligned eight-zero path inlined two background-word update loops and grew `draw_vector1()` from `0x7EC` to `0xC0C`, pushing `.data` outside IWRAM; moving the update loop into a non-inlined ARM helper kept the build but raised static end to `0x03007E30` above the `0x03007DF8` stack low-water mark and produced no precise gate, so it was reverted. A compact inline two-word loop fit in `0x75C` bytes but measured `76,083,198` cycles, 2.3% slower. Inlining `use_unified_change()` into the ARM raster and selectively refreshing only the changed color were both slower and changed sampled RIOT-write hashes, so both were reverted. Dropping the redundant `CTRLPF` reload also changed the sampled RIOT hash despite only 259 fewer cycles. A 512-byte resolved-color source table, first in ROM and then in IWRAM, fixed an initial stale-`cidx` capture mismatch but still measured `73,234,353`/`73,275,193` cycles, 0.34–0.40% slower than the branch-chain-free merged guard.

## Follow-up: simplified output writes (2026-11-29, unpublished)

Guest-PC sampling of the merged-guard build still put most samples in `draw_vector1()`, split between the per-pixel mask/collision/color guard and the `bscreen`/VRAM compare-and-write sequence. Three output-path changes were then measured at the same TV10→41 forced phase. Collision bits are ORed from the existing two 64-entry tables for every changed mask (entry 0 is zero), removing a zero test. An aligned four-zero-mask group now writes one whole `bscreen` word plus two VRAM halfwords instead of computing a byte-difference mask and updating only changed bytes. Each resolved pixel is written unconditionally rather than comparing `bscreen` first; the final pixel content is identical, and `tv_clear_pixel_cache()` still clears the cache on scaling/B/W changes.

| Build | Plugin SHA-256 | Cycles | Step gain |
|---|---|---:|---:|
| Merged guard | `4d8fa4a7…` | 72,985,687 | — |
| Unconditional collision table OR | — | 73,035,181 | −0.07% |
| Whole-word background writes without diff loop | — | 72,159,900 | 1.20% |
| Unconditional resolved-pixel writes | `2d5c5717…` | 71,314,635 | 1.17% |

All four builds had 3/3 identical forced-gate replays with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; `load_failures=0`. The small collision-table regression was retained because the following two output changes more than compensated and the final build is fastest across the full matrix.

Full 12-case matrix for `2d5c5717039533cc325dfadd83abe961ea09194f578b324fe8124dfefcc31aed` against the `0.1.16` `work/perf/scaling-opt/full-matrix-final/results.csv` (3 identical replays/case):

| Renderer | Audio | Scaling | 0.1.16 cycles | Current cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 72,219,996 | 8.04% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 71,314,934 | 7.57% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 72,450,749 | 8.03% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 71,543,589 | 7.56% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 67,308,080 | 5.66% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 66,735,325 | 5.34% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 67,530,857 | 5.65% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 66,955,707 | 5.33% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 57,816,959 | 3.58% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 57,556,871 | 3.39% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 58,021,032 | 3.57% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 57,761,023 | 3.38% | `703B1FFA76CFA285` |

Every case preserved its frozen capture FNV64 and `bscreen`/VRAM hash with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched; seven sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation showed `soundcnt_x=0x0080`, `dma1_control=0xB640`, capture peak `24576` and RMS² `19673544`; Off was silent with peak 0. A temporary forced B/W build (`riotRead[SWCHB]=0x03`) captured 0/38,400 non-grayscale pixels before the source was restored and rebuilt to the SHA above. `draw_vector1()` is `0x6B8` bytes; static IWRAM end fell further to `0x03007B80` and sampled `min_iwram_sp=0x03007DE8` leaves 616 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `2d5c5717…` from the SD image. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

Rejected in this pass: writing the four-background-pixel word unconditionally without comparing `bscreen` first was `71,974,085` cycles, 0.92% slower than keeping the whole-word compare. A 64-mask `seen_lo`/`seen_hi` bitmap that ORs each collision mask only once measured `73,337,553` cycles, 0.41% slower, and dropping the `cidx=mask&63` local was `73,728,500` cycles, 0.95% slower. An interleaved 128-word collision-pair table intended for `ldmia` measured `71,428,640` cycles, 0.16% slower than the two separate tables. Cached playfield/score-half locals moved the sampled phase (`start clk=198043`, TV 11) and changed the final capture hash to `AA8B9C3B5B9046FD`; they were reverted. Restoring the conditional zero-mask collision OR produced a better forced gate (`71,767,199` cycles) but was 0.25–0.71% slower in every one of the 12 matrix cases, so the unconditional table OR was retained.

## Follow-up: aligned nonzero-mask word writes (2026-11-29, unpublished)

A second guest-PC sample of `2d5c5717…` still concentrated top ranks in `draw_vector1()` stores at `0x0300570C`–`0x0300571C`, the mask compare at `0x030056BC`, and the four-zero path at `0x03005728`–`0x03005740`. Since playfield and player masks usually repeat across four TIA pixels, the aligned four-mask check now also detects a repeated nonzero byte (`mask4 == mask | mask<<8 | mask<<16 | mask<<24`). That run resolves the color and collision once through the shared guard, then writes one `bscreen` word and two VRAM halfword-pair stores; all event boundaries and the pixel-80 score split still end a run.

| Build | Plugin SHA-256 | Cycles | Step gain |
|---|---|---:|---:|
| Simplified output writes | `2d5c5717…` | 71,314,635 | — |
| Four identical nonzero masks per word | `559407e2…` | 69,353,151 | 2.75% |

The forced gate had 3/3 identical replays with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; `load_failures=0`.

Full 12-case matrix for `559407e243fc592a0970ed7507aca2929160170b81694849e521900cbe5b4745` against `work/perf/scaling-opt/full-matrix-final/results.csv` (3 identical replays/case):

| Renderer | Audio | Scaling | 0.1.16 cycles | Current cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 70,344,039 | 10.43% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 69,353,486 | 10.12% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 70,571,110 | 10.42% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 69,580,244 | 10.10% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 66,031,801 | 7.45% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 65,404,116 | 7.23% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 66,251,391 | 7.44% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 65,622,481 | 7.22% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 57,195,921 | 4.61% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 56,915,463 | 4.47% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 57,399,736 | 4.61% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 57,118,708 | 4.46% | `703B1FFA76CFA285` |

Every case preserved its frozen capture FNV64 and `bscreen`/VRAM hash with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched; ten sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation showed `soundcnt_x=0x0080`, `dma1_control=0xB640`, capture peak `24576` / RMS² `19411219`; Off was silent with peak 0. A temporary forced B/W build (`riotRead[SWCHB]=0x03`) captured 0/38,400 non-grayscale pixels before the source was restored and rebuilt to the SHA above. `draw_vector1()` is `0x690` bytes; static IWRAM end fell to `0x03007B58` and sampled `min_iwram_sp=0x03007DE8` leaves 656 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `559407e2…` from the SD image. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

## Follow-up: multiply-based repeat check (2026-11-29, unpublished)

The aligned-word check remained a top guest-PC cluster after the four-identical-mask path landed: `m<<8 | m<<16 | m<<24` cost several ALU instructions per aligned colvect word. Writing it as `m * 0x01010101` compiles to `and` plus two `add`s on ARM and leaves the comparison result unchanged.

| Build | Plugin SHA-256 | Cycles | Step gain |
|---|---|---:|---:|
| Four identical masks per word | `559407e2…` | 69,353,151 | — |
| Multiply-based repeat check | `07be4e56…` | 68,933,639 | 0.60% |

The forced gate had 3/3 identical replays with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; `load_failures=0`.

Full 12-case matrix for `07be4e56ff8783ea0a084d53249ba7caf903ba7acff38a63ff4b180ddbb38381` against `work/perf/scaling-opt/full-matrix-final/results.csv` (3 identical replays/case):

| Renderer | Audio | Scaling | 0.1.16 cycles | Current cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 69,921,155 | 10.97% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 68,933,935 | 10.66% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 70,147,710 | 10.95% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 69,159,056 | 10.65% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 65,744,721 | 7.85% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 65,119,540 | 7.63% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 65,963,849 | 7.84% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 65,337,018 | 7.62% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 57,056,160 | 4.85% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 56,778,309 | 4.70% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 57,259,189 | 4.84% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 56,980,687 | 4.69% | `703B1FFA76CFA285` |

Every case preserved its frozen capture FNV64 and `bscreen`/VRAM hash with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched; nine sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation showed `soundcnt_x=0x0080`, `dma1_control=0xB640`, capture peak `24576` / RMS² `19369586`; Off was silent with peak 0. A temporary forced B/W build (`riotRead[SWCHB]=0x03`) captured 0/38,400 non-grayscale pixels before the source was restored and rebuilt to the SHA above. `draw_vector1()` is `0x660` bytes; static IWRAM end fell to `0x03007B28` and sampled `min_iwram_sp=0x03007DE8` leaves 704 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `07be4e56…` from the SD image. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

## Follow-up: reuse the repeat-mask byte (2026-11-29, unpublished)

After the multiply-based check landed, guest-PC samples still clustered on the aligned-word setup and the `0x030057A4`–`0x030057B4` repeat test. The compiler reloaded `colvect[i]` after deciding that the four bytes were not identical; the check now assigns `mask=m` from the loaded word's low byte and only reloads when the word is not 4-aligned or the segment ends. The `run` value carries 4 or 1 into the existing output paths, so event boundaries and the single-pixel path are unchanged.

| Build | Plugin SHA-256 | Cycles | Step gain |
|---|---|---:|---:|
| Multiply-based repeat check | `07be4e56…` | 68,933,639 | — |
| Reuse loaded mask byte | `06a14474…` | 68,894,448 | 0.06% |

The forced gate had 3/3 identical replays with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`; `load_failures=0`.

Full 12-case matrix for `06a14474fba49cd1060c9a8a8e289b537d4766469b13f2b8985710c02a4c003a` against `work/perf/scaling-opt/full-matrix-final/results.csv` (3 identical replays/case):

| Renderer | Audio | Scaling | 0.1.16 cycles | Current cycles | Gain | Capture FNV64 |
|---|---|---|---:|---:|---:|---|
| Accurate | Off | Off | 78,533,945 | 69,886,199 | 11.01% | `1516966A2BFFC365` |
| Accurate | Off | On | 77,158,130 | 68,894,835 | 10.71% | `367C55793E5697C4` |
| Accurate | PCM | Off | 78,777,083 | 70,112,983 | 11.00% | `1516966A2BFFC365` |
| Accurate | PCM | On | 77,398,553 | 69,119,333 | 10.70% | `367C55793E5697C4` |
| Fast | Off | Off | 71,344,065 | 65,720,593 | 7.88% | `916678FAC052ED65` |
| Fast | Off | On | 70,499,623 | 65,092,884 | 7.67% | `367C55793E5697C4` |
| Fast | PCM | Off | 71,573,656 | 65,939,831 | 7.87% | `916678FAC052ED65` |
| Fast | PCM | On | 70,727,235 | 65,310,083 | 7.66% | `367C55793E5697C4` |
| Turbo | Off | Off | 59,962,570 | 57,044,633 | 4.87% | `76FCA674C3C55CC5` |
| Turbo | Off | On | 59,576,000 | 56,764,874 | 4.72% | `703B1FFA76CFA285` |
| Turbo | PCM | Off | 60,170,971 | 57,247,442 | 4.86% | `76FCA674C3C55CC5` |
| Turbo | PCM | On | 59,784,028 | 56,967,214 | 4.71% | `703B1FFA76CFA285` |

Every case preserved its frozen capture FNV64 and `bscreen`/VRAM hash with `load_failures=0`. Game RAM, TIA-read and RIOT hashes matched; nine sampled cells differed only in `tia_write` at the TV41 frame-boundary phase, which the forced gate matches exactly. PCM WAV validation showed `soundcnt_x=0x0080`, `dma1_control=0xB640`, capture peak `24576` / RMS² `19382854`; Off was silent with peak 0. A temporary forced B/W build (`riotRead[SWCHB]=0x03`) captured 0/38,400 non-grayscale pixels before the source was restored and rebuilt to the SHA above. `draw_vector1()` is `0x668` bytes; static IWRAM end fell to `0x03007B30` and sampled `min_iwram_sp=0x03007DE8` leaves 696 B. `build-plugin.sh`, `test-baseline.sh`, and `verify-harness.sh` passed; the runner read `06a14474…` from the SD image. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

### Rejection sweep after the reused-mask change (2026-11-29)

A fresh `A26_PROFILE_GUEST_PC=1` sample still ranked the aligned-word check (`0x0300577C`–`0x030057B4`) alongside the 6507 dispatch loop. Each variant below was built from `06a14474…`, re-read with `arm-none-eabi-nm`, and measured with the same forced gate (3/3 identical replays, capture FNV64 `367C55793E5697C4`, exact forced-phase state/video parity); none was accepted, and the source and artifact were restored to `06a14474…`.

| Variant | Default TV10→41 cycles | Result |
|---|---:|---|
| `pad4 = pad * 0x01010101` / `c32 = c16 * 0x00010001` | 68,894,448 cycle-neutral | GCC emits the same stores; rejected |
| Precomputed `word_end = next_x & ~3` | 70,856,381 | 2.85% slower; extra live local spilled registers |
| Reused unused `whole` for `word_end` | 70,856,381 | 2.85% slower; same spill |
| `whole = next_x - 4`, compare `i <= whole` | 69,922,774 | 1.49% slower |
| Inline `i < (next_x & ~3)` | 70,044,548 | 1.67% slower |
| Eight-byte runs for zero and repeated nonzero masks | 70,134,252 | 1.80% slower; `draw_vector1()` grew to `0x87C` |
| Eight-byte zero runs only | 69,312,938 | 0.61% slower; `draw_vector1()` grew to `0x770` |
| Eight-byte repeated nonzero runs only | 69,416,140 | 0.76% slower; `draw_vector1()` grew to `0x754` |
| Cache `pad4`/`c32` in the mask-change guard | 69,207,836 | 0.45% slower; multiply form was identical |

The instruction-count reductions did not survive ARM register allocation: replacing `i+4 <= next_x` with any precomputed limit added a live value and caused spills, while eight-pixel paths added code and extra compares without enough long runs to pay for them. The current `i+4 <= next_x` check and per-run `pad4`/`c32` rebuild remain the fastest measured forms. `build-plugin.sh`, `test-baseline.sh`, `verify-harness.sh`, `git diff --check`, and a rebuild to SHA `06a14474…` passed after the sweep. The six-profile exFAT gate was then re-run for that exact SHA with the bundled prebuilt DSSMM kernels (`work/six-profile-current-06a.log`), passing all six lanes with zero failures and clean pre/post fsck; its fixed-frame captures are not phase-synchronized with earlier-plugin captures. Physical GBA behavior and PocketNES parity remain `UNVERIFIED`.

### Stopped post-qualification probe (2026-11-29)

Work was stopped after the six-profile re-qualification. The tree and both plugin artifacts were restored to `06a14474…`; `git status` was clean. The following probes were measured or attempted from that exact source, but none was accepted as a change:

| Probe | Result | Disposition |
|---|---|---|
| `A26_LTO=1` build | Plugin SHA `cafe8d6f6e9a364b3e81755f8d5ca6104af2cf02db8d1bade6348738ec701fe4`; `arm-none-eabi-nm` has no `status_register` symbol, so the runner's observer offsets are unavailable. One trial stopped at PC `0xF9F9` instead of the `0xF9F4` gate. | Rejected: no precise matched-phase evidence. |
| `mainloop()` compiled ARM via `target("arm")` | Link failed: `.data` at `0x30094e0` outside IWRAM (`work/perf/lto/mainloop-arm-build.log`). | Rejected: no buildable artifact. |
| Cache `app_data.left == PADDLE` outside the dispatch loop, refresh after menu poll | Plugin SHA `d1b1da324c1b42c62ae93c0424cac1763e4c584b964e06f4fab1d7b3b5bbf6ea`; forced gate `69,236,861` cycles (0.50% slower, 3/3), exact state/video/capture parity, but `min_iwram_sp=0x03007DE0` (8 B less margin). | Rejected: slower and slightly less stack margin. |
| `draw_vector1()` with `optimize("no-schedule-insns2")` | Plugin SHA `427b9754c22d85b37ab838dc670488a0651755bddb7c1c518cb4c14f55b549ef`; forced gate `68,875,875` cycles, 18,573 fewer than `06a14474…` (-0.027%), 3/3 identical with exact start/stop CPU/RAM/TIA/RIOT, `bscreen`, VRAM and capture FNV64 `367C55793E5697C4`, `load_failures=0`, `min_iwram_sp=0x03007DE8`, and unchanged `draw_vector1()`/`do_screen()` sizes. | **Unqualified observation only:** work stopped before the 12-case matrix, audio/B-W checks, and full harness gates. Source saved as `work/perf/raster-attrs/nosched2-raster.c`; source/binary restored to `06a14474…`. Do not describe this as an accepted gain. |

The guest-PC profile still puts the per-instruction tail in `mainloop()` (`0x030000B8`–`0x030000C6`: `clk += clkcount`, `app_data.left` test, optional paddle accumulation) alongside the aligned-word raster check. The failed/pending variants above are the only new probes from this stopped pass.
