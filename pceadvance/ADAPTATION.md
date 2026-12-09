# PCEAdvance DSSMM plugin adaptation

This plugin is PCEAdvance v7.5 (upstream commit `2403e5f`, imported by
history-preserving subtree merge — see `THIRD_PARTY_NOTICES.md`)
adapted in place into a DSSMM PogoShell plugin. The emulator sources
in `src/` were converted from ARM SDT assembly to GNU as by
`tools/sdt2gas.py`; the plugin glue (DSSMM startup, kernel exit,
multiboot stubs, linker script, Makefile) lives alongside `src/`.

## Build

```sh
source work/offline/devkitpro/devkitarm.sh
make -C pceadvance        # produces pceadvance/pceadvance.gba (+ .map)
```

The first build also checks that `__iwram_end__` stays at or below
`PCE_RAM` (0x3005E00); the emulator's IWRAM layout is fixed by equates
in `src/equates.h`, so an overflow would silently corrupt PCE RAM.

## Test ROMs

- `test-roms/pce-smoke.pce` — self-built GPL smoke ROM
  (`test-rom/smoke.asm` + `make_smoke.py`, assembled with the vendored
  `pceas`; see `test-roms/PCE-SMOKE-LICENSE.txt`).
- `test-roms/pce-soundtest-beep.pce` — MIT-licensed sound test from
  pce-devel/PCE_Soundtest (`test-roms/PCE_SOUNDTEST-LICENSE.txt`).
- `test-roms/pce-bench.pce` — self-built GPL CPU throughput
  benchmark (`test-rom/bench.asm` + `make_bench.py`): no display,
  broad opcode mix (incl. VDC VRAM-write and VDC DMA loops) with
  RAM checksum. Gate baseline (frame 200, PCE_RAM state hash must
  stay `0B8BB7FAED3DB545`): with the DMA block, 1,124,021
  cycles/guest frame with the DMA cluster in ROM, 859,553 after
  the IWRAM move below. See `test-roms/PCE-BENCH-LICENSE.txt`.

Harness check (SuperCard/Chis model):

```sh
PLUGIN_GBA=pceadvance/pceadvance.gba PLUGIN_ROM=test-roms/pce-smoke.pce \
  PLUGIN_NAME=pce TEST_FRAMES=6000 TEST_OUT=work/pce-test/run \
  bash scripts/test-plugin.sh
```

## Conversion (SDT → GNU as)

`tools/sdt2gas.py` is a one-shot converter (run it on pristine
sources: it is *not* idempotent — restore the listed files from git
plus the saved pristine copies under `work/pce-build/` first; see
`work/pce-build/reconvert.sh` for the exact sequence used during
development). Files converted: `arcadecard/cart/cdrom/h6280/io/
memory/sound/vdc.s` and the asm headers. Not converted (excluded from
the build): `boot.s` (replaced by `plugin-startup.S`),
`bootclient*.s` (multiboot client; stubbed in `plugin_stubs.c`),
`visoly.s` (legacy PogoShell exit, replaced by `plugin_exit.c`),
`vdc_new.s` (unused upstream alternate core).

Mechanical transforms include: AREA→sections, EXPORT/IMPORT,
INCLUDE, DCB/DCW/DCD, EQU/SETA/GBLL, MACRO/MEND (`$param`→`\param`),
MAP allocations, SDT conditionals (`[ ] |`→`.if/.else/.endif`),
`%F/%B` locals, `2_` binaries, `RN` register aliases (`.req`),
`%` reserves, and addressing-mode expansions for SDT's bare-symbol
loads/stores and MAP-relative addressing. Two expansions matter for
correctness and are worth knowing when reading the converted code:

- MAP symbols are `basereg+offset` (two families: `globalptr` for the
  wram_globals tables, `pce_zpage` for the PCE-RAM buffers). Bare
  loads/stores become `[base,#off]`; `adr`/`add` forms become
  immediate-add decompositions (no literal pools).
- SDT bare-symbol loads/stores (`ldr reg,label`) become
  `stmfd sp!,{scr}; ldr scr,=label; op reg,[scr]; ldmfd sp!,{scr}`
  with `scr` ∈ {r1,r2}. The scratch is push/pop-preserved because
  r12 is the live `addy` alias and r1/r2 hold live values around
  these loads (clobbering r2 in irqhandler once broke REG_IF
  clearing and looped the IRQ dispatcher). The address load is
  always a plain `ldr<cond>` — never `ldrb/ldrh`, which would
  truncate the pointer.

Converted files carry a top-of-file "Modified in this repository"
note. Hand adaptations on top of the conversion are also marked
`Modified in this repository` at each site.

## Plugin glue

- `plugin-startup.S` (from `gbavid/plugin/startup.S`): ROM startup
  preserving the DSSMM argument block at 0x0203FBF8, clearing only
  .bss/.sbss, copying .data/.iwram/.ewram, calling `C_entry`. System
  stack from the linker script (`__sp_usr`); the PocketNES-derived
  font/fontpal blobs from the original `boot.s` are incbin'd here.
  It also clears kernel-leftover timer enables, REG_P1CNT, IE and IF
  (the DSSMM kernel can leave Timer1 running; `vdc_init` enables its
  IE bit before the sound state exists).
- `plugin_exit.c`: menu exit back to the kernel (SuperCard stub /
  firmware-map fallback, EZ-Flash kernel trampoline), adapted from
  gbavid. Cart detection comes from `gbavid/gbaSD`.
- `plugin_stubs.c`: multiboot-client stubs (`mb_header`,
  `max_multiboot_size`, `SendMBImageToClient` returns link error).
- `gba_pce.ld`: based on devkitARM `gba_cart.ld` with three changes:
  wram_globals0/1/2 placed contiguously (SDT MAP offsets assume
  globals1 follows globals0), .bss/.data in EWRAM, and stack tops
  just below `__irq_flags`. **Link with `ld --sysroot=...` directly**
  (see the Makefile comment): the gcc driver specs inject
  `gba_cart.ld` and ld merges the scripts, and without `--sysroot`
  ld also picks up a default script — both corrupt `ABSOLUTE(.)`
  symbol values.
- `Makefile`: devkitARM only. gbaSD section placement for the tight
  IWRAM budget: EZ driver outer functions in ROM, per-command/probe
  code in EWRAM (must be RAM while the kernel page is mapped);
  SuperCard sector writer in EWRAM (`GBASD_SC_WRITE_IN_EWRAM`);
  SuperCard SD reader renamed to EWRAM (SD mode remaps the ROM
  window, not EWRAM).

## Emulator adaptations (beyond the mechanical conversion)

- `C_entry` Pogoshell scan restored (upstream logic verbatim,
  only the iso `textstart` assignment made explicit). An earlier
  adaptation replaced it with a direct DSSMM ABI-block parse
  (0x0203FBF8 gamesize/gameaddr/strings) on the assumption that
  DSSMM does not provide the legacy table — wrong: the kernel
  synthesizes the table for legacy plugins (the SuperFW-embedded
  FluBBa binary depends on it and runs on SuperChis/GB Micro),
  while our ABI parse hung on hardware whose launch block differs
  from the harness kernel's (black-screen freeze on GB Micro,
  all milestones). With the scan restored, VRAM dumps are
  byte-identical to the SuperFW binary under identical harness
  runs. Hardware confirmation (Bonk) pending owner test.
- `CheckGBAVersion` computes the BIOS checksum directly instead of
  SWI 0x0D (the harness HLE BIOS never returns from that SWI).
- `waitframe` and the run-loop VBlank wait poll VCOUNT instead of
  BIOS IntrWait SWI 0x04 (same HLE limitation with a custom IRQ
  vector installed).
- C_entry unblocks the display unconditionally
  (`REG_DISPCNT &= ~FORCE_BLANK`): the DSSMM kernel leaves
  forced-blank set, which the original equality test
  (`REG_DISPCNT==FORCE_BLANK`) missed when other DISPCNT bits were
  also set, leaving the LCD blanked with VCOUNT halted and hanging
  every VCOUNT poll. (`FORCE_BLANK` in `gba.h` stays 0x80, matching
  the hardware-verified `a26/screenmode.h`.)
- IRQ masking: IME is masked after `vdc_init` and restored only once
  `loadcart` has completed and the VBlank handler is armed
  (`vblankfptr=&vblankinterrupt` moved to just after each `loadcart`
  call in rommenu).
- `vdcRegPtrL/H` storage moved from the VDC_W dispatch table (ROM)
  to wram_globals1 RAM: as ROM the `_VDC0W` stores were silently
  dropped (EZ-Flash, harness), breaking all VDC data transfers.
  Same treatment for `tmapadr`/`oldtilerow`/`sheight` (cart.s vars
  that were in ROM text; now word-aligned in wram_globals2).
- `sprDMA_W` uses DMA3 instead of BIOS CpuFastSet SWI 0x0C (HLE BIOS
  does not reliably return from it in IRQ context).
- `VDC_reset_` initializes SCROLLBUFF1/2 to the tslo2 sentinel
  pattern (entry = `(−line)<<16`, X = 0; matching newY's
  `scrollY+1−line` fill for scrollY = 0): the tslo2 scan looks for
  an entry matching oldtilerow, and kernel residue in EWRAM can
  otherwise make the first frame's scan run off the table. The scan
  itself is also hard-bounded to the 240-entry table (limit
  reloaded per iteration; tsbo2 clobbers r2).
- IWRAM-resident render loop: the tslo2/tsbo2/trloop cluster moved
  from ROM (.text) to IWRAM (`wram_code2` in cart.s), with a ROM
  trampoline (`tslo2veneer`) for the ROM→IWRAM entry branch and an
  `adr`/`ldr pc` veneer for the IWRAM→ROM `RedrawTiles` call (ARM
  branch range is ±32 MB; ROM↔IWRAM distance is 80 MB). Gate
  measurement (SuperCard runner `plugin_gate`, smoke ROM frame 200,
  chrfinish entry → scan exit): 86,595 → 26,598 cycles (−60k per
  guest frame), VRAM hash unchanged. The `chrshift` self-modify
  store was initially disabled to preserve the ROM build's fixed
  `lsr#13`; it is now re-enabled (the cluster is in IWRAM so the
  store lands) — VRAM dumps are then byte-identical to the
  SuperFW-embedded upstream binary (0 diff bytes over 96 KiB).
- IWRAM-resident memory dispatch: `ram_R`/`ram_W`/`rom_R0`–`R7`/
  `cdram_W`/`scdram_W`/`sram_R`/`sram_W` (memory.s `wram_code2`)
  moved from ROM to IWRAM by removing the memory.s override in
  `tools/sdt2gas.py`. `memset_`/`memorr_` stay in ROM
  (`rom_code` AREA split in the saved pristine memory.s copy —
  ROM callers use `bl`, which cannot reach IWRAM). Gate-measured:
  bench ROM period 1,123,095 → 841,844 cycles (−25%, state hash
  unchanged), smoke period 581,771 → 560,813 (VRAM hash unchanged).
  Regeneration note: `work/pce-build/reconvert.sh` copies
  `work/pce-build/memory-pristine.s` over the d69c565 restore
  before conversion (same pattern as cart/vdc); without that copy
  the AREA split is lost and ROM `bl memset_` sites fail to link.
- Joypad state in RAM: `joycfg`/`nrplayers`/`joySerial`/
  `joy0state`–`joy4state`/`joyempty`/`joyselect`/`joywrite` were
  DCB/DCD data in io.s `rom_code` (ROM) — JOYP_W writes and xmit's
  joy0state updates were silently dropped, so guest joypad input
  never worked in this adaptation (Button I / DPad both dead).
  Moved to `wram_code1` (IWRAM) with JOYP_W/JOYP_R in
  `wram_code2`; verified Button I BG-cycle and DPad scroll in the
  harness (smoke captures). Gate: bench unchanged (842,628 →
  842,630, state hash identical), smoke VRAM hash unchanged.
  (One filed pristine-io.s comment line must not start with
  `;in ` — the converter mangles it into a label.)
- IWRAM-resident IO dispatch + tile decode: io.s `wram_code1`
  (`IO_R`/`IO_W` dispatchers, TIMER/IRQ handlers) moved ROM →
  IWRAM by removing the io.s converter override (dispatch is
  table-based; the section has no `bl`), and cart.s
  `RedrawTiles`/`dotiles` moved to `wram_code2` with the tslo2
  cluster (called only via the tslo2-exit veneer; decode cost is
  per dirty tile group, so this matters for scrolling/uploading
  games even though static smoke does not exercise it). Bench
  gate: 1,123,588 → 842,628 cycles with identical state/VRAM
  hashes; smoke unchanged (560,813 → 560,901, VRAM hash identical).
- IWRAM budget: PCE_RAM moved 0x3004E00 → 0x3005E00
  (ch0waveform follows at PCE_RAM−0x100; the last $200 step made
  room for the IWRAM render cluster above), and the PCE-RAM tail buffers that moved to
  EWRAM (oam_buffer1/2/3, yscale_extra/lookup, chr_decode) live at
  0x02002000+ — deliberately below CD_PCM_RAM scratch
  (0x02007288+), which loadcart memsets during BRAM init. An earlier
  placement at 0x02008xxx collided with that scratch and silently
  zeroed CHR_DECODE after vdc_init built it.
- `sram.c`: `BUFFER1` scratch moved from `Image$$RO$$Limit` (SDT
  end-of-image, not writable scratch in this layout) to a `.sbss`
  buffer.
- `ui.c`: GCC inline-asm spelling for the stack reset in
  `restart()`; `exit()` returns via `pce_exit()`; stack top matches
  `__sp_usr` from `gba_pce.ld`.

## Known issues (harness verification in progress)

- Emulation runs in the mGBA harness (smoke and soundtest ROMs reach
  the run loop, frames advance). Smoke text is legible but has
  systematic glyph substitutions (e.g. E renders as F), occasional
  multicolour speckle tiles, and the first tile column is
  half-cropped by the 8 px centering offset. Root-cause isolation
  (2026-12-09, VRAM dumps via the runner's new VRAM span support):
  PCE_VRAM font/tilemap uploads, CHR_DECODE, and dotiles decode are
  all byte-exact vs simulation, and the GBA tilemap produced by
  tslo2/trloop matches a faithful Python simulation of the pristine
  logic byte-for-byte at both the current fixed `lsr#13` and at the
  `chrshifttbl` `lsr#12` for smoke's mwreg — so execution is
  faithful and the divergence is in shift/display-scroll
  parameters. A/B captures: fixed shift13 (current build) looks
  correct at scroll 0 but stretches rows (source row halving) and
  mangles glyphs when scrollY≠0; enabling the chrshift store
  (shift12) is clean when scrolled but mangles glyphs at scroll 0
  (with correct scaled spacing); unscaled mode under shift13 also
  stretches. The chrshift store is now re-enabled (see the render
  loop bullet): with it, VRAM dumps are byte-identical to the
  SuperFW-embedded upstream binary (0 diff bytes), and the
  remaining glyph artifacts match that binary's harness output
  exactly — they are upstream scaled-mode stepping behavior, not
  adaptation defects. Remaining suspects for any hardware-only
  difference: DMA0 HOFS/VOFS scroll data (dmascrollbuff fills,
  incl. the pattern-init tail entries). Physical GBA/card
  behaviour is UNVERIFIED.
- PCM mixer in IWRAM: `pcmmix` (sound.s `wram_code2`, converter
  override removed) moved ROM → IWRAM so its self-modifying
  per-channel volume patches (`vol*_L/R` movs idioms written by
  Vbl_Sound_2) actually land; the ROM→IWRAM call uses an
  `ldr pc,=pcmmix` veneer. Funded by moving cold `pce_reset`
  (load-time only, h6280.s) IWRAM → ROM (`rom_code2` AREA) with an
  adr/ldr-pc veneer for its VDC_reset_ call. Beep DS-mode WAV
  nonzero samples 213,786 → 369,015 (PCM path now active); smoke
  capture unchanged.
- Sound variables in RAM: the whole `SoundVariables` block
  (PSG channel state, soundmode, mixer pointers) was in rom_code
  (ROM) — writes were silently dropped, so sound could never be
  enabled and PSG state never updated. Moved to a new
  `wram_globals3` IWRAM section (sound.s AREA split; regeneration
  via `work/pce-build/sound-pristine.s`). With soundmode=DS the
  beep ROM produces non-silent WAV (`POGO_CAPTURE_AUDIO`, peak
  24576) and its frame counter runs sane (the pcmmix mixer loop
  itself moved to IWRAM separately, see above).
- Timer/DMA interrupt delivery fixes: TIMER_W1's reload test was
  `tst r1,#0` (always zero - counter never reloaded on enable);
  irq6280 never cleared the timer pending bit after delivery
  (re-delivery storm). Fixed both (`tst r0,#1` rising-edge test;
  clear pending bit2 on TIM_VECTOR delivery). Extended
  `pce-irqtest.pce` phases verify DMA-complete and timer IRQs
  deliver cleanly (timer cadence finite, no storm); smoke/bench
  captures and PCE_RAM state unchanged.
- VDC interrupt enables corrected: VDC_Check/VBL_Check gated the
  vsync status bit and IRQ pending on CR bit3 (burst) instead of
  bit5 (VSYNC IRQ enable), and irq_scanlinehook gated raster on
  CR bit2 (interlace) instead of bit4 (RCR IRQ), with raster
  status on bit2 instead of bit4. Guests polling VDC status or
  waiting on VSYNC/raster IRQs hung forever (reproduced with the
  GPL `pce-irqtest.pce` ROM: all three phases hung pre-fix, pass
  post-fix with vsync/raster counts advancing; smoke capture
  pixel-identical). This matches the reported Bonk's Adventure
  black-screen freeze on GB Micro/SuperChis hardware (guest waits
  for VBlank IRQ before enabling display); hardware confirmation
  pending. Raster status bit is now bit4 per PCE spec (DMA
  completion still signals bit4 as upstream — documented ambiguity).
- Beep ROM (`pce-soundtest-beep.pce`): display is bottom-clipped
  garbage strips and globals0 is corrupted in a regular pattern
  (alternating pointer-like and descending `vram_w_adr`-encoded
  fields across slots ~1152–1228, frame/scanline/lastbank slots
  holding a constant `&vdcRegPtrL` pointer) — suggests a backwards
  fill or DMA loop with MAWR-encoded values landing in globals0;
  onset is within ~35 guest frames of launch (init uploads).
  Reproduces with soundmode=OFF (default) at 3000+ host frames;
  with soundmode=DS the counter runs sane (8726 frames/6000 host,
  non-silent WAV) — mode- or timing-dependent, unisolated.
  Smoke/bench unaffected.
- Performance baseline (smoke ROM, harness model, guest frame 200):
  originally 841,624 cycles/frame endframe→endframe (gate-measured),
  of which ≈641k is emulation work and ≈200k is waitframe poll
  spin at that phase. With the IWRAM render cluster, the pacing
  fix below, and the memory/io-handler moves the period is
  ≈560,900 cycles (≈ work only). Fixed-frame
  guest counts are quantized by the poll in the overrun regime —
  use gate cycles for before/after comparisons. chrfinish
  (entry→scan exit) was 86,595 cycles before the IWRAM move,
  26,598 after.
- IWRAM-resident VDC DMA: DMASrc/Dst/Len register handlers and
  the `vramdmaloop` transfer loop moved ROM → IWRAM
  (`wram_code1` AREA split in vdc.s; dispatch is table-based via
  vdcRegPtrL/H). Bench gate (with per-iteration DMA block):
  1,124,021 → 859,553 cycles, PCE_RAM state hash unchanged.
- Whole-frame chrfinish skip (`chrsettle`, cart.s): VRAM writes
  (VRAM_H_W, VDC DMA) and scroll-fill changes (newX/newY compare
  per entry) store 0 to `chrsettle`; chrfinish increments it per
  render and skips rendering at ≥3 (all rotating tilemap buffers
  current). Resets in loadcart/loadstate and after LUT reload.
  Steady-state chrfinish work 26,598 → ~200 cycles (gate segment;
  render path intact at 32,371 first-frame incl. LUT init, and
  scroll-tap captures are pixel-identical to the pre-skip build).
  PCE_PALETTE lookup moved to EWRAM (0x02002C00) and PCE_RAM up
  to 0x3005E00 for IWRAM headroom (was 32 B margin). Work-only
  (l03→l01 gate) smoke time is now 483,595 cycles/frame; the
  endframe period stays quantized at 2 host frames until work
  approaches the 280,896-cycle frame budget.
- Palette dirty flag: `paldirty` (vdc.s) is set by VCE palette
  writes (`_0404W`/`_0405W`) and the CR mapping switch (`_0400W`);
  endframe skips `PaletteTxAll` when clear (PaletteTxAll itself
  always copies and clears, so menu/brightness C callers keep
  force-copy semantics). Segment gate-measured at 7,039
  cycles/frame; PC sampling confirms PalCpy2 drops to zero
  samples in steady state (the endframe period at a given phase
  may not move until poll waste shrinks with total work).
- Frame pacing: the run-loop VBlank poll (l01 in h6280.s) returns
  immediately when entered already in VBlank (emulation overran
  the sync point) instead of discarding the rest of the host frame
  waiting for the next VBlank; when ahead it still syncs to
  VBlank. Slomo (novblankwait==2) keeps the full double wait
  (state 3 inserted). Emulated cycles per guest frame unchanged;
  only host pacing changed. Smoke run-frame count 1640 → 2220
  per 6000 host frames, capture pixel-identical.
- Several writable variables that lived in ROM text in the original
  IWRAM-resident build had to move to RAM (vdcRegPtrL/H, tmapadr,
  oldtilerow, sheight); more may exist (e.g. SIO vars in io.s,
  PSG buffer pointers in sound.s) — audit pending.
- CD-ROM games need a System Card BIOS (not available); the CD path
  is untested.
- Multiboot client is stubbed (link error path only).
- Sound output uses the original PSG/DirectSound mixing; audio
  quality/sync in the harness is not yet verified against the
  upstream PCEAdvance75_EZ4_Bin release binary.
