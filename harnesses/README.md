# GBA / DSSMM card / SD harness

Three independent layers: (1) mGBA runs GBA kernel/plugin code (CPU/memory/timers/video/DMA/input); (2) the matching DSSMM kernel + per-model card profile — never merge card mappings or kernel builds; (3) SD storage raw block image with plugins/ROMs/saves. The kernel is the runner's cartridge input, not a file on the SD image. Restore the pristine image byte-for-byte before every matching-kernel run; filesystem checks alone don't prove the emulated SD path. Profiles: `cards.json`; kernels: [voluptuary/dssmm](https://github.com/voluptuary/dssmm) (old untagged `f6350776…` audit snapshot is not release validation).

## Shared six-profile exFAT result

`scripts/verify-six-profile-image.sh`: 4 GiB exFAT / 32 KiB clusters, both control plugins + ROMs + Atari plugin/ROM, no kernel/theme; 3,200 frames per profile, `fsck.exfat -n` pre/post. Latest verified run: pristine SHA `2593e5da…`, Atari plugin `dc487cf2…`, zero synthetic storage failures. SD/Lite/Chis reach cartridge-mapped code; EZ runs ended in a kernel save-error dialog, so this run alone does **not** establish EZ handoff. Separate controlled scenarios below remain distinct. Physical cards `UNVERIFIED`.

## EZ-FLASH source boundary

Pinned EZ kernels share an SD transaction shape: command halfwords at `0x09FE0000`/`0x08000000`/`0x08020000`/`0x08040000`, address/count at `0x09600000`/`0x09620000`/`0x09640000`, completion `0x09FC0000`, data/control `0x09E00000`/`0x09400000`. FatFs chunks ≤4 sectors through the 2 KiB aperture. DE/OMEGA share page write; BLUE adds OS/game mode + flash preparation. Tools:
- `ezflash_sd_model` validates the unlock order, sector/count → raw image, staged write.
- `ezflash_mgba_sd` synthetic mGBA bus path (configurable ready status, no card latency).
- `ezflash-mgba-trace-smoke` passive callback trace: delegates every callback, checks channel-3 DMA into/out of `0x09E00000`, scheduling/wait fields, detach restoration. Not an EZ card.
- `ezflash-sd-model-test` multi-sector/byte-order/write-commit/image bounds; `ezflash-mgba-sd-smoke` transcripts via bus callbacks plus ARM LDM/STM and ROM-page remap.
- `ezflash-mgba-runner` runs matching DE/OMEGA/BLUE kernels with separate FAT images. 300-frame baselines: DE/BLUE 154 sectors read/30 written; OMEGA 100/30; zero failures, same initial menu framebuffer. Earlier PocketNES/Snail Maze scenario in `pocketnes-control.md`; current shared-image run ends in save-error dialog → handoff scenario-specific `UNVERIFIED`.

Synthetic response = status zero, no latency. PSRAM/SD blocks and S71 NOR commands are modeled separately; at the source-observed `0x0200` ROM-page commit, PSRAM is mirrored into `GBAMemory.rom` because mGBA instruction fetches bypass wrapped callbacks (host adaptation, not physical wiring). Env: `A26_EZ_TRACE_PC=1`, `A26_EZ_TRACE_EWRAM=<aligned>`, `A26_EZ_TRACE_REGS=1`. Physical PSRAM/NOR/card behavior, timing, shell return, reliable handoff `UNVERIFIED`. Source details: `docs/provenance/ezflash-source-audit.md`.

## SuperCard source boundary

SuperFW Build769: `rom_boot.S`, `src/supercard_driver.c`, `src/loader.c`, `src/supercard_io.S`; board mode `0x09FFFFFE` (bit0 SDRAM vs firmware/flash, bit1 SD, bit2 SDRAM write). Boot stub copies 1 KiB from `0x08000000` to IWRAM; loader stages plugin/game at `0x08000000` and launches in SDRAM mode. Runner switches CPU cartridge fetches between kernel ROM and model SDRAM. SD I/O is board-specific:
- **Lite** `SUPERCARD_LITE_IO`: 32-bit stream port `0x09200000`.
- **Chis** `SUPERCHIS_IO`: shared `0x09200000` reads, serial writes `0x09000000`/`0x0B000000`; Build769 programs eight NOR map entries (three-write sequence), SRAM bank via mode bit3. Published [SuperChis CPLD](https://github.com/ChisBread/SuperChis/blob/e2b85b1533cf45d50ef1c5fafafefff200fca480/superchis.vhd) describes four writes/different SRAM path → board revision equivalence `UNVERIFIED`; runner tests the Build769 transcript only (no NOR reads/SRAM banks). See `superchis-source-audit.md`.
- **SD** `SUPERCARD_FLASH_ADDRPERM`: sector reads `0x09100000`/`0x0B100000`, writes `0x09000000`/`0x0B000000`; LDM packing takes upper halfwords from every other transfer (520 port reads/sector). Selected-ROM run reaches `pl_normal` `0x080062A2`.

Source-derived traces: Lite/Chis read 3,900 data-port values per 30 CMD18 reads (130/sector: 512 bytes + 8-byte checksum); SD uses the alternate stream. 2,000-frame runs: SD had one block read, FNV64 `30C994B7E348742D`; Lite/Chis 60 blocks/3,900 reads, FNV64 `357015EFA2DF90AB`; EWRAM execution began frame 47 on all. Fresh 64 MiB FAT32 image SHAs: SD `1b5af972…`, Lite `af0ee598…`, Chis `61545f1e…`; plugin `cc868252…`, ROM `ad7bc56f…`. Fixed-total-frame captures are not synchronized game-state comparisons. Host tests cover SD windows/lane packing, serial writes, Chis NOR-map transcript. Chis NOR/SRAM, physical SD timing/mapping, GBA performance, Atari correctness `UNVERIFIED`.

PocketNES control (separate FAT32 images, identical taps `600:0x1,1200:0x1,1800:0x80,1900:0x1`): all three profiles reached cartridge code, frame-2200 splash captures FNV64 `C8F4325206720D24` / PPM `8595aa48…`, 1,432 blocks read/13 written, zero failures. 3,000-frame runs with `2350:0x8,2450:0x1` created `SYSTEM/SAVER/snailmaze.sav` (131,072 B, SHA `b5a41c37…`) and returned to kernel EWRAM (PPM `5bb42bf2…`); Snail Maze title/game not confirmed. Save semantics/power-cycle persistence `UNVERIFIED`; see `supercard-pocketnes-control.md`.

## Reuse DSSMM fixtures and runner

From `harnesses/third_party/dssmm/` (switch tags before each suite; restore `37c9e069…` after):

```sh
git checkout v8.4.1 && bash ezfomegade/scripts/test-native-launch-mgba.sh
git checkout v8.4.1-omega-test5 && bash ezfomega/scripts/test-native-launch-mgba.sh
git checkout v8.4.1-blue-test5 && bash ezfblue/scripts/test-native-launch-mgba.sh
git checkout 37c9e069c1f44c2d53ea633fa1bdcf97e788dcd4
```

These exercise real launch UI/path/metadata code but mock save/FAT/patch/card boot; not full card emulation. SuperFW native menu/renderer tests also skip physical SD/NOR/SDRAM init. DSSMM fixtures need devkitARM (see `WORKSPACE.md`); no Docker/devcontainer; absolute workspace paths matter (stale `/work/build-launch/` `.d` deps can break rebuilds). Checkouts/binaries/BIOS/firmware/SD images are ignored — never commit them.

`supercard-mgba-runner <kernel.gba> [frames [sd-image [capture.ppm [key-events]]]]` — key events `frame:mask` taps or `first-last:mask` holds (A `0x1`, B `0x2`, Up `0x40`, Down `0x80`); board via `A26_SUPERCARD_BOARD=lite|sd|chis` (default `lite`). Use a fresh image per profile (`scripts/make-sd-image.sh work/a26-sd-<board>.img 64`), matching kernel as first arg; no kernel/theme on image. ARM block transfers go through `loadMultiple`/`storeMultiple` — hooks must preserve upstream behavior; `struct mCore` needs inherited `$<TARGET_PROPERTY:mgba,COMPILE_DEFINITIONS>`.

## Atari diagnostics (read-only mGBA observations)

`A26_TRACE_ATARI_GLOBALS=1` reads plugin IWRAM clocks/PC/TIA counter/beam/pacing after frames; `A26_TRACE_ATARI_INTERVAL=60` throttles output. Offsets come from the current `prototype.elf` — recheck after relink; overrides: `A26_ATARI_PC_OFFSET`, `_CLK_OFFSET`, `_CLKCOUNT_OFFSET`, `_TV_COUNTER_OFFSET`, `_EBEAMY_OFFSET`, `_HBEAM_OFFSET`, `_VBEAM_OFFSET`, `_PACE_OFFSET` plus RAM/TIA/RIOT/CPU register offsets. `A26_STOP_ATARI_TV_COUNTER=N` enables precise cycle windows (start/stop gated optionally by `A26_STOP_ATARI_CPU_PC`/`_CLK`, `A26_START_ATARI_TV_COUNTER`/`_CPU_PC`/`_CLK`); requires cartridge-range PC and plausible clock. `A26_TRACE_ATARI_START=1` prints first start candidate; `A26_TRACE_ATARI_STATE=1` prints FNV hashes of RAM/TIA/RIOT/pixel-cache/VRAM/CPU. Runner reports lowest sampled IWRAM SP (once per frame, not worst-case) and WAITCNT. `A26_PROFILE_GUEST_PC=1` uses `mCore::step`, samples guest PCs every 32 instructions in-window, prints top 24 — attribution only, changes host overhead. Symbolic addresses: `arm-none-eabi-addr2line`. None of this measures physical ARM7 time; baselines: `docs/provenance/atari-performance-baseline.md`.

`A26_CAPTURE_AUDIO=work/audio.wav` streams mGBA stereo PCM with rate/peak/RMS; nonzero samples prove only that mGBA rendered output from DMA/timer writes, not sync or physical audio (`tia-audio.md`). `A26_TRACE_ATARI_INDEXED_VIDEO=1` (Mode 4 builds only) compares 38,400 VRAM indices with the EWRAM pixel cache and decoded scanout RGB; scanout can precede final VRAM writes at the state gate, so it is a diagnostic, not parity proof (`stellads-architecture-audit.md`).
