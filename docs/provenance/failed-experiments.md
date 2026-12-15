# Failed and rejected experiments — index and cleanup record

Consolidated index of experiments that were measured and rejected, reverted, or
abandoned in this repository, what replaced them, and the state of their files.
Detailed measurements live in `PROGRESS.md` §1 (cited by date/topic below);
this file is the finding aid so the failures are not re-tried. Code removed
from the tree remains reachable in git history (commits/tags cited there).
Physical GBA results stay `UNVERIFIED` where noted in `PROGRESS.md`.

Cleanup performed 2026-12-14 (owner-directed): unreferenced leftovers related
to the experiments below were removed from disk and from git after this record
was written. Ignored diagnostic material under `work/` (harness SD images,
captures, fixture generations, publish staging) was deleted wholesale,
following the 2026-12-09/11 housekeeping sweeps; the owner test archives
formerly tracked in `test-roms/` were removed from the tree 2026-12-15 at
owner direction (source suitable replacements from the Internet Archive
into ignored `work/` if needed); published binaries remain in `current/`
and the GitHub releases.

## Atari 2600 (`2600gba/`)

- **ASM threaded interpreter** (2026-12-06): generator-produced Thumb assembly
  core, all configurations state-exact but slower than the `-O3` C switch
  (best +6.5%). Source reverted byte-identical to 0.3.11; generator/artifacts
  (`work/asmcore/`) already removed in the Dec 11 sweep. See `PROGRESS.md`
  "ASM threaded interpreter conversion".
- **Dynarec experimental core** (parked, then merged and immediately reverted
  2026-12-09 at owner direction): cycle-exact host differential tests passed
  but ~3–4.4× slower than the C interpreter in mGBA cycles (short blocks;
  translate/dispatch overhead dominates). Branch deleted; content in git
  history only. Shipped sources remain the pre-merge interpreter. See
  `PROGRESS.md` "Dynarec experimental core" and `HANDOFF.md`.
- **ARM beam/unified probe** (stash, 2026-12-04): `target("arm")` annotations
  on `update_beam_edge`/`do_unified_change` plus a bundled PAL-conditional
  `init_screen` timing change (stash commit `6f12418…`, old path
  `a26/vmachine.c`). Combined build measured slower; whole stash rejected and
  dropped 2026-12-14. Note the bundled PAL hunk was *not* landed separately:
  current `2600gba/vmachine.c` still sets `tv_height=222`/`tv_frame=312`
  unconditionally as measured for 0.2.15 (see `PROGRESS.md` 2026-12-04
  performance-matrix entry).
- **Post-`0.3.5`/`0.3.10` optimization probes** (same-bank caching, dispatch
  tables, `-Os`/`-O2`/LTO, IWRAM relocations, superinstruction fusion,
  snapshot skips, register-resident locals, PWM/PCM path tweaks, etc.):
  all measured, all rejected/reverted in source. Full numbers in
  `PROGRESS.md` (2026-12-03…06 entries) and
  `docs/provenance/atari-performance-baseline.md`. No files remain; the
  early snapshots `docs/provenance/atari2600-test.json`,
  `docs/provenance/atari2600-test.txt`, and `docs/performance/baseline.json`
  are retained as historical evidence, not operational inputs.

## PCEAdvance (`pceadvance/`)

- **devkitPro/GAS conversion** (milestones 001–036, abandoned 2026-12-09):
  every GAS variant (script-converted, revival 027/028, clean 029/030,
  hand-converted 031–036 incl. stage-color localization) froze black/white
  on GB Micro/SuperChis despite harness passes; root cause not isolated.
  Canonical build is the original ARM SDT 2.51 (Wine) build of the upstream
  v7.5 sources. Branches/candidates/scratch trees were already deleted
  2026-12-09; details in `pceadvance/ADAPTATION.md` → "devkitPro conversion
  — abandoned" and `PROGRESS.md` 2026-12-09 entries.
- **Removed with the GAS line / multiboot removal** (deleted from git
  2026-12-14, proven unreferenced by the canonical Makefile OBJS/link line
  and by symbol search; `max_multiboot_size`/`mb_header` are now defined in
  `src/ui.c`): `src/vdc_new.s` (upstream duplicate VDC source; the build uses
  `vdc.s`), `src/mbclient.c`, `src/client.h`, `src/bootclient.c`,
  `src/bootclientirq.s`, `src/bootclient.apj`. Retained upstream IDE
  descriptors (`src/pceadvance.apj`, `src/*.tcd`) are not build inputs.
- **Measured-and-reverted SDT micro-opts**: RD-memtable/PCE_PALETTE layout
  surgery (+0.18%), joypad-poll fast path (slower), plain-pointer DMA loops
  (neutral-to-negative), ×4 DMA burst intermediate, scroll-fill early-out
  (blacked display). Source reverted each time; see `PROGRESS.md`
  2026-12-09 audit entries and `pceadvance/ADAPTATION.md`.

## PocketNES (`pocketnes/`)

- **WAITCNT probe widening** (2026-12-10): failed on hardware (Abadox still
  crashed, BurgerTime regressed); reverted to GamingFanboy365's verbatim
  probe, real fix was the restored first-128K PRG-to-EWRAM copy.
- **NES 2.0 widening / stage-tree candidates** (2026-12-10): reverted;
  stage1–3 bisect candidates deleted in the Dec 10 housekeeping sweep.
  See `PROGRESS.md` "PocketNES Abadox random load crash".
- Upstream files not in the pinned Makefile source lists (some mappers,
  `crash.c`, `disasm.c`, IDE/project files, `nespack/` tools) are retained
  deliberately: this is an upstream tree, mapper inclusion is not plain
  basename reference, and the pinned lists are the byte-identical build
  definition (`AGENTS.md`). Not churned by the 2026-12-14 cleanup.

## S8GBA (`s8gba/`)

- **Accurate mode** (pixel sprite parser, timestamped PSG DAC queue, Y-range
  cache, layout experiments): owner hardware froze with it enabled; removed
  wholesale 2026-12-09, published v1.1.11 is the rollback. Details in
  `s8gba/ADAPTATION.md` → "Removed Accurate-mode prototypes".

## NGPGBA (`ngpgba/`)

- **Rejected speed variants** (2026-12-06): TLCS fetch-point spin detector,
  chunk-entry spin throttle, palette skip-if-unchanged (~0%), plus
  2026-12-11 TLCS-side skip, Z80 poll-handler/register-map IWRAM moves and
  WAITCNT `0x40C0` (net-negative/no-effect). All reverted; the landed change
  is the Z80 poll-slice skip (bound 4). See `PROGRESS.md` NGPGBA entries.
- Upstream IDE/project files (`.vscode/`, `*.xcodeproj/`, `*.code-workspace`)
  retained as upstream tree completeness; not build inputs for the devkitARM
  Makefile build.

## Satoru (`satoru/`)

- `src/speedhacks_old._s` deleted from git 2026-12-14: upstream file never
  included by `src/all.s` (extension `._s` is outside the Makefile source
  set) and referenced nowhere; the `SPEEDHACKS_OLD` code paths in
  `ui.c`/`asmcalls.h` have no assembler counterpart in the build.
  Build-neutral by construction (verified by rebuild hash, see below).
- Upstream v1.02 already removed multiboot (`mbclient`/`gba_mb`) in the
  subtree merge; nothing further removed.

## GBAmp3 (`gbamp3/`)

- **Album-art approaches** (2026-12-13): JPEG-only decode (picojpeg), then
  streamed JPEG+PNG (own inflate), both replaced at owner direction by the
  re-encoder-embedded ≤64×60 BMP thumbnail (instant decode, no big buffers).
  Diagnostic trees/captures removed from ignored `work/` 2026-12-14
  (`work/ngp-gbamp3/`, ~1.2G harness SD images/captures/fixture MP3s and
  publish staging; fixtures were synthetic ffmpeg/PIL generations, the
  owner originals were later removed from the tree at owner direction,
  published zips on GitHub).
- **Keypad-IRQ latch** (2026-12-14): first input-responsiveness fix used a
  keypad interrupt handler (debug pixel + vector writes); it never delivered
  in the mGBA harness (HLE BIOS IRQ stub) and the EZ DSSMM kernel swaps the
  IRQ vector during SD windows. Removed before publish; replaced by the
  chunk-boundary polling latch (`key_poll`/`take_key_edges`) in `main.c`.
  The experimental tree was `work/diag/gbamp3/` (v1.0.1 IRQ variant plus a
  duplicated `exe/` build tree, ~523M) — deleted 2026-12-14.
- **Fixed-22050 Hz output resampler**: tried and reverted at owner direction
  (does not reduce decode work). **Forced-mono decode** (~205% at 44.1 kHz
  stereo): removed per owner direction; stereo decodes both channels.
  See `PROGRESS.md` GBAmp3 entries.

## Image viewer (`image/`)

- **GIF conversion-skipping**: implemented, measured slower than palette
  lookups, reverted (2026-12-10). No files remain.
- picojpeg (primary) + TJpgDec (fallback) is the landed JPEG path;
  see `PROGRESS.md` 2026-12-10 entries.

## GBAvid / AGV Encoder (`gbavid/exe/`)

- **Electron portable encoder**: rejected by owner earlier; replaced by the
  Python/PyInstaller encoder, which is preserved (source + build script) in
  `gbavid/exe/python/`, and then by the native C encoder in
  `gbavid/exe/native/` (published in `AGV-Encoder.zip` under the existing
  `gbavid-v1.0.3` tag). On-disk build products `gbavid/exe/python/AGV-Encoder.exe`
  and `gbavid/exe/native/AGV-Encoder.exe` (both gitignored; copies are in the
  release zips and rebuildable from the kept FFmpeg caches in each `exe/build/`)
  were deleted 2026-12-14, following the Dec 11 cruft sweep.
- **Superseded capture scripts** (deleted from git 2026-12-14, zero
  references in docs/scripts/tests): `scripts/capture-stella-reference.py`
  (predecessor of `scripts/capture-stella-reference.sh`, which inlines the
  transform and is the documented path in `WORKSPACE.md` — the `.py` version
  scaled a desktop grab, which `AGENTS.md` forbids),
  `scripts/capture-fixture.sh` + `scripts/capture-fixture.py` (stock-mGBA
  Xvfb screenshot predecessors of `scripts/capture-menu.sh` and the harness
  runners), and `scripts/card-harness-info.sh` (printed "NOT IMPLEMENTED"
  from before the six-profile DSSMM harness existed).

## GBAmp3 re-encoder (`gbamp3/exe/`)

- **Python/Tkinter GUI** (`gui.py`, PyInstaller): replaced by the native C
  Win32 re-encoder (`gbamp3_reencoder.c`) 2026-12-11/13; `gui.py` already
  removed then. The tracked native exe (`gbamp3/exe/GBAmp3 Re-encoder.exe`)
  is a published artifact and was *not* removed.
- Re-encoder GUI test material under `work/ngp-test-new/` (synthetic
  tone/corrupt/empty inputs, outputs, screenshots, ~6.5M) deleted 2026-12-14.

## Tracked bytecode

- `gbavid/gbaSD/tests/__pycache__/check_ram_code.cpython-313.pyc` deleted
  from git 2026-12-14 (Python bytecode; `__pycache__/` was already ignored,
  the file had been committed upstream of the ignore rule).

## Ineffective render-toggle experiments (checked and not reused)

- Atari `A26_LTO=1` (diverged/rejected), scanout-mismatched `mode4` render
  mode, and the various IWRAM-size-shifting inline variants in `PROGRESS.md`
  were left as build-time options/history, not files: `scripts/build-plugin.sh`
  still documents the rejected options. No change.

## Deliberately kept during the 2026-12-14 cleanup

- `work/offline/` and `work/sdt-dl/` (offline toolchain restored from
  `vendor/offline/` by `scripts/setup-offline-workspace.py`) and
  `harnesses/third_party/` (pinned mGBA/DSSMM sources restored by setup):
  regenerable offline, but they are the working build inputs, as in the
  Dec 11 sweep.
- FFmpeg build caches `gbamp3/exe/build/` and `gbavid/exe/native/build/`
  (~0.5G each): the exe build scripts fetch FFmpeg online on first run and
  cache it here; deleting would break offline exe rebuilds. A third copy
  inside the deleted `work/diag/` tree went with that tree.
- `tests/tia_audio_test.c` (wired into `scripts/test-baseline.sh`) and the
  unwired `tests/collision_table_test.c` / `tests/pogo_layout_test.c`
  (both still compile; unwired before this cleanup and left unchanged).
- Historical provenance snapshots listed under Atari above, upstream trees
  (`pocketnes/`, `ngpgba/`, `s8gba/`, `gbavid/gbaSD/`) beyond the individually
  proven-dead files named above, all release tags, and the
  `ngpgba-upstream`/`satoru-upstream` remotes (local config, tips already
  ancestors of `main`).

## Verification for this cleanup

Tracked deletions were verified build-neutral by clean rebuilds
(`bash scripts/build-all-plugins.sh`): every plugin still reproduces its
EXPECTED release hash, except `gbavid`, which mismatches by the known
intentional future-build header-string diff recorded in `PROGRESS.md`
(2026-12-11). Ignored-output deletions (`build/`, plugin `build/` dirs and
root `.o/.elf/.gba/.map` products outside `current/`) are regenerable by
the normal builds and were re-swept after verification.
