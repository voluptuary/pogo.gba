# PCEAdvance DSSMM plugin (original-compiler build)

This plugin is FluBBa's PCEAdvance v7.5 (upstream commit `2403e5f`,
imported by history-preserving subtree merge — see
`THIRD_PARTY_NOTICES.md`) built **verbatim from the pristine
upstream sources with the original ARM SDT 2.51 compiler**, under
Wine. The emulator sources in `src/` are unmodified upstream SDT
form (the only edits are the small, separately documented fixes
listed under Known issues, applied directly to the SDT sources).

## Why the restart (2026-12-09)

The earlier devkitPro path (SDT→GAS conversion with
`tools/sdt2gas.py`, gbavid-derived startup, custom IWRAM layout)
was extensively optimized and verified in the mGBA harness —
guest behavior matched the SuperFW-embedded upstream binary
byte-for-byte in VRAM dumps — but **every converted build
black-screen freezes on GB Micro + SuperChis hardware**
(milestones 001–013), while FluBBa's SDT-built binaries (EZ4 zip
and the SuperFW-embedded `pceadvance-v7.5-scptch.gba.bin`) run
there. The conversion/adaptation layer is therefore treated as
defective for hardware use and abandoned; the previous work
remains in git history (`84a1495` and earlier). This build
restores the upstream build exactly: original compiler, original
`boot.s` copy-to-IWRAM boot, original `C_entry` Pogoshell scan
(the DSSMM kernel synthesizes the legacy table — that is how the
embedded upstream binary finds ROMs on the same hardware).

## Build

Requires ARM SDT 2.51 under Wine (proprietary toolchain, not
vendored here):

```sh
# one-time fetch (archive.org item arm-sdt-2-51), under gitignored work/
mkdir -p work/sdt-dl
curl -L -o work/sdt-dl/ARM_SDT_251_win32.zip \
  https://archive.org/download/arm-sdt-2-51/ARM_SDT_251_win32.zip
(cd work/sdt-dl && unzip -q ARM_SDT_251_win32.zip)

source work/offline/devkitpro/devkitarm.sh   # only for gbafix-free tools: actually not needed
make -C pceadvance
```

`make -C pceadvance` runs `armasm`/`armcc`/`armlink` from
`work/sdt-dl/ARM_SDT_251/ARM251/Bin` via Wine (prefix
`work/sdt/wineprefix`). Options replicate `src/pceadvance.apj`:
asm `-APCS 3/interwork -CPU ARM7TDMI -ARCH 4T -PreDefine 'BUILD
SETS "GBA"'`, C `-Ospace -apcs 3/interwork`, link
`-ro-base 0x02000000 -rw-base 0x03000000 -first boot.o(rom_code)
-bin` (+ embedded lib path). The header (title `PCEAdvance`,
gamecode `PCEA`, checksum `0x6e`) is in `boot.s`; no `gbafix`
step is applied. Override `SDT_DIR`/`WINE`/`WINEPREFIX` for other
installs. The toolchain itself is never committed.

Layout: RO is linked at EWRAM `0x02000000` and RW at IWRAM
`0x03000000`; `boot.s` copies RO→EWRAM and RW→IWRAM at startup
and continues execution from the copies (cart-running path), so
branches stay in range and hot code runs from RAM, as upstream
designed.

## Test ROMs

- `test-roms/pce-smoke.pce` — GPL smoke ROM (`test-rom/smoke.asm` +
  `make_smoke.py`, pceas; `test-roms/PCE-SMOKE-LICENSE.txt`).
- `test-roms/pce-bench.pce` — GPL CPU/VDC-DMA benchmark
  (`test-rom/bench.asm` + `make_bench.py`).
- `test-roms/pce-irqtest.pce` — GPL interrupt/status delivery test
  (`test-rom/irqtest.asm` + `make_irqtest.py`); phases recorded in
  RAM `$2010-$201C`, read via harness IWRAM dumps.
- `test-roms/pce-dmatest.pce` — GPL VDC DMA decrement test
  (`test-rom/dmatest.asm` + `make_dmatest.py`).
- `test-roms/pce-soundtest-beep.pce` — MIT sound test from
  pce-devel/PCE_Soundtest (`test-roms/PCE_SOUNDTEST-LICENSE.txt`).

Harness check (SuperCard/Chis model):

```sh
PLUGIN_GBA=pceadvance/pceadvance.gba PLUGIN_ROM=test-roms/pce-smoke.pce \
  PLUGIN_NAME=pce TEST_FRAMES=6000 TEST_OUT=work/pce-test/run \
  bash scripts/test-plugin.sh
```

## Known issues

- **VDC interrupt enable bits (upstream bug, fix pending as direct
  SDT edit):** `VDC_Check`/`VBL_Check` gate vsync status/pending
  on CR bit3 (burst) instead of bit5 (VSYNC IRQ), and
  `irq_scanlinehook` gates raster on CR bit2 instead of bit4, with
  raster status on bit2 instead of bit4. Guests polling VDC status
  or waiting on VSYNC/raster IRQs hang (reproduced with
  `pce-irqtest.pce` in the harness; the same hangs exist in the
  upstream binary). The GAS-build fixes for these bits (plus
  TIMER_W1 reload test and timer-pending clear in `irq6280`) are
  documented in git history and can be reapplied as minimal SDT
  source edits once the verbatim build is hardware-confirmed.
- **Timer reload/pending (upstream bugs, fix pending):**
  `TIMER_W1` tests `r1,#0` (always equal) so the counter never
  reloads on enable, and `irq6280` never clears timer pending
  (re-delivery after RTI).
- **Beep ROM corruption (unisolated):** with soundmode OFF the
  beep ROM corrupts globals0 in a regular pattern (alternating
  `&vdcRegPtrL` pointers and descending MAWR-encoded fields,
  onset within ~35 guest frames); with soundmode DS its frame
  counter ran sane and WAV capture was non-silent on the GAS
  build. Whether the verbatim SDT build shows the same is
  untested on hardware.
- **Rendering:** smoke text shows upstream scaled-mode glyph
  artifacts (scroll-dependent substitutions, speckles absent in
  the SDT/SuperFW binary's harness output, present in the GAS
  build's — that divergence was the chrshift row mapping, fixed
  there by enabling the self-modify store; in this build the
  store lands naturally since code runs from RAM copies).
  Physical GBA/card behaviour is UNVERIFIED for this build
  pending owner hardware tests.
- CD-ROM games need a System Card BIOS (not available); the CD
  path is untested. Multiboot client (`mbclient.c`, `bootclient*`)
  is built verbatim from upstream.
- Sound output uses the original PSG/DirectSound mixing; audio
  quality/sync in the harness is not yet verified for this build
  (WAV capture via `POGO_CAPTURE_AUDIO` works on the GAS build).
