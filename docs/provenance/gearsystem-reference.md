# Gearsystem reference (SMS / GG / SG-1000 desktop diagnostic)

Gearsystem is a very accurate desktop Sega Master System / Game
Gear / SG-1000 emulator (native C++ core, GPL-3.0, drhelius) used
here the same way Stella is used for Atari and Ngpcraft for NGPC:
a **visual/behaviour diagnostic only, never GBA timing
evidence**. It tells us what a ROM does on a correctly modelled
machine (system detection, palette format, display size/crop,
expected screens), so S8GBA plugin regressions can be told apart
from ROM or kernel problems. Physical GBA results remain
`UNVERIFIED` regardless.

Upstream: <https://github.com/drhelius/Gearsystem>, pinned commit
`82c7ed2319afab047633a9df4a72b18ac03fe1df` ("Show package build
warnings in Linux CI", 2026-12-08). That commit is the version
this procedure was verified against; later upstream commits may
change the core and are not assumed equivalent.

## Setup from a fresh fork/clone (offline after the first clone)

Everything lands under the git-ignored `work/` tree; nothing is
vendored into the repository. The only step that needs a network
is the initial `git clone`. After that, only the system toolchain
(`g++`, `gcc`, `python3` — no SDL, no pip installs: the headless
runner does not use the GUI editor) is required.

```bash
# 1. Clone the pinned reference emulator (network, once).
git clone https://github.com/drhelius/Gearsystem work/gearsystem-emu
git -C work/gearsystem-emu checkout 82c7ed2319afab047633a9df4a72b18ac03fe1df

# 2. Build the headless runner (offline). scripts/capture-gearsystem-reference.sh
#    does steps 1-2 automatically when the clone/runner is missing
#    (it warns instead of moving an existing clone at a different commit).
gcc -O2 -c work/gearsystem-emu/src/audio/emu2413/emu2413.c -o /tmp/emu2413.o
gcc -O2 -c work/gearsystem-emu/platforms/shared/dependencies/miniz/miniz.c -o /tmp/miniz.o
g++ -O2 -std=c++17 \
  -Iwork/gearsystem-emu/src -Iwork/gearsystem-emu/platforms/shared/dependencies/miniz \
  scripts/gearsystem_reference.cpp \
  work/gearsystem-emu/src/*.cpp work/gearsystem-emu/src/audio/*.cpp \
  /tmp/emu2413.o /tmp/miniz.o -o work/gearsystem-emu/build/gearsystem_reference
```

`scripts/gearsystem_reference.cpp` (this repository) is a small
host runner against the upstream core API (`GearsystemCore`):
it provides the `g_mcp_stdio_mode` flag the core's logging
references (normally defined by the desktop application, which
we do not link), loads the ROM from a buffer with its path (so
extension-based detection works), runs exact VBlank frames, and
writes the native packed framebuffer as a P6 PPM.

## Capturing a reference frame (headless, offline)

```bash
bash scripts/capture-gearsystem-reference.sh <rom.sms/.gg/.sg/.sc> [frames] [out.ppm] [keys]
# e.g. WingWarriors (GG homebrew, keep the .gg itself under ignored work/):
bash scripts/capture-gearsystem-reference.sh work/s8-test/gghomebrew/WingWarriors.gg 400 \
  work/gearsystem-reference/wingwarriors-400f.ppm
# SMS 2048 (retrobrews/sms-games, staged under ignored work/ only):
bash scripts/capture-gearsystem-reference.sh work/s8-test/retrobrews/2048grz.sms 600 \
  work/gearsystem-reference/2048grz-play.ppm "200-260:0x10"
```

Defaults: 1800 frames, output
`work/gearsystem-reference/<rom>-<frames>f.ppm` (native
framebuffer, no scaling/crop). The runner prints one summary
line per capture, e.g.
`gearsystem system=1 (GG) w=160 h=144 active=0,0,160,144 region=NTSC`
(system: 0=SMS, 1=GG, 2=SG-1000, 3=GG-in-SMS-mode; active is the
runtime active-region crop rectangle). Record that line beside
any capture used as evidence.

### Key injection

The optional 4th argument is a comma list of `first-last:mask`
holds or `frame:mask` single-frame taps, with mask bits in
Gearsystem `GS_Keys` values: Up `0x01`, Down `0x02`, Left
`0x04`, Right `0x08`, SMS Button 1 `0x10`, Button 2 `0x20`,
Start/Pause `0x80` (joypad 1). Note S8GBA's GBA->SMS mapping
differs (GBA B = SMS Button 1 by default); translate when
comparing input-driven states.

## Verified behaviour (this workspace, pinned commit)

- WingWarriors (`.gg`, 128 KiB, header byte `0x4C`):
  Gearsystem detects **GG** (`system=1`, 160x144, NTSC) from the
  `.gg` extension despite the SMS-nibble header byte, and boots
  to the title menu (logo, Start/About/Language). This is the
  behaviour S8GBA was fixed to match: the plugin now derives
  GG mode from the file extension like FluBBa's builder, instead
  of relying on the ROM header byte. S8GBA harness captures of
  the same title screen match the reference (160x144 1:1 in the
  240x160 GBA window, same palette).
- 2048 for SMS (retrobrews/sms-games `2048grz.sms`):
  Gearsystem detects **SMS** (`system=0`, 256x192). With
  Button 1 held at frames 200-260 it enters gameplay; S8GBA
  reaches the same gameplay screen (its B button is SMS
  Button 1).

## Caveats

- Gearsystem is a desktop diagnostic, not a timing oracle for
  the GBA plugin: frame counts here are exact emulated VBlanks
  of the guest machine, while S8GBA harness captures are
  fixed GBA-frame counts including kernel/plugin load time.
  Compare screens/colours/system detection, not cycle timing.
- Keep captures and the clone under ignored `work/`; record
  the pinned commit, the `gearsystem system=...` line, and the
  ROM hash beside any capture used as evidence. Never commit
  ROMs here (retrobrews ROMs are approved only for that
  project; see `reference/repositories.txt`).
- Re-pin deliberately: if the clone is updated past the pinned
  commit, re-run the WingWarriors and 2048 captures above and
  record the new frames/hashes here before trusting comparisons.
