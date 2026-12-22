# Satoru test staging (what actually works)

**Updated:** 2026-12-05 · **Status:** harness-verified procedure. Physical
SuperChis result for the `SLOW_ROM_CART` fix awaiting owner confirmation
(`UNVERIFIED` until then).

## Build variants — match the cart

From the repo root (toolchain sourced first, see `WORKSPACE.md`):

```sh
source work/offline/devkitpro/devkitarm.sh
make -C satoru VARIANT=supercard -j4   # SuperCard Chis/SD/Lite + SuperFW
make -C satoru VARIANT=ezflash  -j4   # EZ-Flash Blue/DE/Omega
```

Outputs: `satoru/satoru_supercard.gba`, `satoru/satoru_ezflash.gba`
(per-variant build dirs, so both can coexist).

**`supercard` must define `SLOW_ROM_CART=1`** (as upstream's `superchis`
variant does). Upstream v0.99 added `rom_speed()` in `main.c`, which at
boot switches the cartridge to fast ROM wait states after a checksum
self-test. SuperCard SDRAM cannot run at those timings on real hardware:
the resulting build loads to a white screen and hangs (power cycle to
return to the SuperFW menu). This regressed in the v0.99-rc1 merge
because our `supercard` variant defined nothing; the pre-merge Merkin
build (v0.9 base) had no `rom_speed()` at all and worked. In mGBA the
model ignores WAITCNT, so the bug is invisible there — do not rely on
emulator runs to catch it.

Do not run the ezflash build as a standalone SD ROM on SuperCard (or
vice versa): each variant's standalone SD/clock probing assumes its own
cart family.

## SD plugin staging (the path users actually run)

PogoShell picks the plugin by ROM extension, so stage **both** names:

- `SYSTEM/PLUG/gb.gba` — for `.gb` ROMs
- `SYSTEM/PLUG/gbc.gba` — copy of the same binary, for `.gbc` ROMs
- `ROMS/<game>.gb` (or `.gbc`)

```sh
PLUGIN_NAME=gb PLUGIN_GBA="$PWD/<path to satoru_supercard.gba>" \
  PLUGIN_ROM=work/satoru-repro/dmg-acid2.gb PLUGIN_ROM_NAME=dmg-acid2.gb \
  bash scripts/make-sd-image.sh work/satoru-test.img 64
mcopy -i work/satoru-test.img <path to satoru_supercard.gba> ::SYSTEM/PLUG/gbc.gba
```

`PLUGIN_NAME=gb` makes `make-sd-image.sh` stage the plugin as
`SYSTEM/PLUG/gb.gba` and validates the `.gb` ROM suffix. Any `.gb` ROM
works as the test ROM; the repro used `dmg-acid2.gb` (extracted from
`work/satoru-chis-sd.img` `::ROMS/dmg-acid2.gb`).

## Harness run (verified)

```sh
POGO_SUPERCARD_BOARD=chis \
build/harness-cmake/supercard-mgba-runner \
  vendor/offline/kernels/historical/superfw-chis-v8.4.3-superfw.fw \
  4200 work/satoru-test.img work/satoru-test.ppm \
  '900-940:0x1,1500-1540:0x1,2100-2140:0x80,2500-2540:0x1'
```

Verified result: `load_failures=0` and the final PPM is the dmg-acid2
screen (black 40%, cream `#FFEFCE` 34%, orange `#DE944A` 17%, purple
`#311852` 9%). The key holds matter: 1-frame taps at 600/1200 (the Atari
matrix pattern) **do not launch** here — the SuperFW menu poll misses
them; use ≥40-frame holds starting at ≥900 as above.

## Appended-ROM standalone check (different path — know its limits)

```sh
cat <variant .gba> <rom.gb> > app.gba
Xvfb :99 & DISPLAY=:99 mgba app.gba &   # screenshot with F12 (xdotool)
```

This bypasses SD/plugin launch entirely (Satoru boots the appended ROM
directly). Current Merkin, upstream, and previous-Merkin builds produced
byte-identical screens this way, including the white probe screen — so
appended mode **cannot** validate the SD launch path or the white-screen
bug above. Use the staging/runner path for launch bugs.

## Merging a new upstream Satoru — mandatory audit

The `SLOW_ROM_CART` miss came from merging upstream while keeping our
own variant names. Before calling a merge done:

1. Run `python3 scripts/check-satoru-variants.py` (also wired into
   `scripts/test-baseline.sh`). It asserts each local variant's required
   defines, that every upstream variant is covered by the same-named
   local variant or its alias (`superchis`→`supercard`,
   `ezode`→`ezflash`), that `GAMECODE` matches upstream, that listed
   DATA files exist, and that trimmed bins stay unreferenced. Point it
   at a fresh upstream checkout when merging:
   `python3 scripts/check-satoru-variants.py <upstream/Makefile>`.
2. Diff the build plumbing against upstream, not just `src/`:
   `Makefile` (variants/defines, `DATA1/2/3`, `GAMECODE`, LDFLAGS),
   `src/config.h` (new `#ifndef` defaults = new build defines to wire),
   `src/gba_my.specs`, `src/all.s`. List every new `-D` upstream added
   in the merged range (`git log -S` / diffing the two Makefiles) and
   map each one explicitly: covered, intentionally not carried (say
   why), or fixed.
3. List files upstream added in the range; for each one dropped by
   slimming/Merkin trims, confirm no remaining code references it.
4. Build **both** variants; run the SD plugin staging test above (not
   only appended-ROM — that path cannot catch cart-timing bugs).
5. Hardware-only paths (WAITCNT, GPIO/RTC, flashcart registers) are
   invisible to mGBA: treat emulator passes as no evidence for them.

## Troubleshooting white screen on hardware

1. Variant ↔ cart mismatch (ezflash build on SuperCard or vice versa).
2. `supercard` variant built without `SLOW_ROM_CART=1` (see above).
3. Plugin not staged as `gb.gba`/`gbc.gba` in `SYSTEM\PLUG`, or ROM not
   in `ROMS\` with matching extension.
