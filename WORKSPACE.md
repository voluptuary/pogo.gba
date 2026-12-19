# Offline workspace: setup, build, checks

Repository-owned toolchain and pinned sources for the PogoShell plugins in this repo (Atari 2600 `2600gba/` — the primary focus — plus Satoru `satoru/` and NGPGBA `ngpgba/`) plus the six DSSMM SuperCard/EZ-FLASH profiles (`harnesses/cards.json`). The setup below is plugin-agnostic: build/test scripts honor `PLUGIN_NAME` (default `a26`) and `PLUGIN_SOURCE_DIR` (default `2600gba`) so another plugin can be selected without editing the scripts. `vendor/offline/README.md` owns revisions/licenses/hashes. No network, pip, external git clone, or container pull for offline qualification. Host: x86_64 Ubuntu 24.04 (apt/dpkg/sudo/kernel supplied by the OS; this repo supplies the workspace software, not an OS). Generated binaries/images/build dirs stay ignored; physical cards unavailable in Codespaces.

## Fresh fork quickstart (no prior knowledge needed)

Supported platform: x86_64 Ubuntu 24.04 with git, Python 3, make and sudo already present (a GitHub Codespace on this repo works as-is). Everything else — compiler toolchain included — is restored from this repository; no network, Docker or container pull is needed to build the plugins. Run exactly:

    scripts/install-offline-host-tools.sh        # sudo apt from the vendored local package repo (incl. wine + wine32:i386)
    python3 scripts/setup-offline-workspace.py  # verifies vendor hashes, restores devkitARM/libgba/Maxmod + ARM SDT 2.51 into work/
    bash scripts/build-all-plugins.sh           # clean-builds every plugin and checks each SHA-256 against its current release

`build-all-plugins.sh` needs no environment setup (it sources `work/offline/devkitpro/devkitarm.sh` itself), prints PASS/FAIL per plugin, and writes logs to `work/build-all/`. It is the turnkey check that a fresh fork builds everything. Notes:

- **Wine/PCEAdvance:** PCEAdvance is built with the original proprietary ARM SDT 2.51 under Wine (the devkitPro/GAS conversion freezes on hardware — see `pceadvance/ADAPTATION.md`). The SDT zip is vendored at `vendor/offline/toolchain/ARM_SDT_251_win32.zip` and extracted by setup to `work/sdt-dl/`; nothing to download. The 32-bit SDT executables need `wine` **with wine32:i386** on Ubuntu (wine64 alone cannot run them). Wine is vendored too: `scripts/install-offline-host-tools.sh` enables the i386 architecture and installs `wine` + `wine32:i386` (and their full dependency closure) from the local package repo — no network needed for this either (verified: a bare-status apt simulation against only the vendored repo resolves the complete 240-package Wine install).
- **PocketNES is built only with the vendored offline devkitARM — never via Docker** (owner direction, 2026-12-09). `source work/offline/devkitpro/devkitarm.sh && make -C pocketnes -j4` produces the release binary byte-for-byte; the source/object order is pinned in `pocketnes/Makefile`/`Makefile_mb` (do not restore `$(wildcard)` — host and container make sort globs differently, which permutes mapper objects and changes the bytes).
- **AGV Encoder (`gbavid/exe/native/AGV-Encoder.exe`, native C) is not part of the plugin builds.** The exe is not tracked in git (the shipped copy is in the GBAvid release's `AGV-Encoder.zip`); rebuilding it with `bash gbavid/exe/native/build-windows-exe.sh` needs MinGW-w64 + a one-time network fetch of static FFmpeg (cached in `gbavid/exe/native/build/` afterwards). The original Python/PyInstaller encoder is preserved in `gbavid/exe/python/` (its build script there). See `gbavid/exe/README.md`.

Single-plugin builds (after setup; `source work/offline/devkitpro/devkitarm.sh` first):

| Plugin | Command | Output |
|---|---|---|
| 2600 GBA (`a26`) | `bash scripts/build-plugin.sh` | `2600gba/prototype.gba` |
| S8GBA | `make -C s8gba -j4` | `s8gba/s8gba.gba` |
| GBAvid | `make -C gbavid/plugin -j4` | `gbavid/plugin/agv.gba` |
| GBAmp3 | `make -C gbamp3 -j4` | `gbamp3/mp3.gba` |
| GBAtxt | `make -C gbatxt -j4` | `gbatxt/txt.gba` |
| Image Viewer | `make -C image/plugin -j4` | `image/plugin/image.gba` |
| NGPGBA | `make -C ngpgba -j4` | `ngpgba/ngpgba.gba` |
| Satoru (EZ-Flash) | `make -C satoru VARIANT=ezflash -j4` | `satoru/satoru_ezflash.gba` |
| Satoru (SuperCard) | `make -C satoru VARIANT=supercard -j4` (clean first) | `satoru/satoru_supercard.gba` |
| PocketNES | `make -C pocketnes -j4` | `pocketnes/pocketnes.gba` |
| PCEAdvance | `make -C pceadvance -j1` (wine; SDT in `work/sdt-dl/`) | `pceadvance/pceadvance.gba` |

Expected release SHA-256 values are embedded in `scripts/build-all-plugins.sh`. If you change anything under `vendor/offline/`, run `python3 scripts/refresh-vendor-manifest.py` afterwards (offline setup verifies the manifest and fails closed otherwise). Troubleshooting: missing host tools → rerun `scripts/install-offline-host-tools.sh`; missing `work/offline/devkitpro/devkitarm.sh` → rerun `python3 scripts/setup-offline-workspace.py`; PCEAdvance-only failures → check wine/wine32 and `work/build-all/pceadvance.log`. The full harness baseline (mGBA/card models, six-profile gate) is the Bootstrap sequence below.

## Bootstrap (run once)

    scripts/install-offline-host-tools.sh
    python3 scripts/setup-offline-workspace.py
    source work/offline/devkitpro/devkitarm.sh
    bash scripts/offline-baseline.sh

`offline-baseline.sh` restores pinned sources, builds plugin/fixtures/libs, checks PogoShell ABI + FAT image, runs mGBA/model/bus tests, and verifies SuperFW + three EZ source-kernel lanes. Prebuilt-kernel qualification uses the bundled 8.5.0 defaults in **EZ release lanes** and **Six-profile shared exFAT image** below. `OFFLINE_SKIP_EXTENDED=1` only for the `strace` core baseline (LeakSanitizer cannot run under ptrace).

## Quick build/check commands

From repo root:

    bash scripts/build-plugin.sh
    python3 scripts/test-pogo-abi.py
    bash scripts/verify-harness.sh
    bash scripts/build-fixture.sh
    bash scripts/test-baseline.sh
    cmake -S harnesses -B build/harness-cmake -G Ninja
    cmake --build build/harness-cmake --target supercard-model-test mgba-core-smoke supercard-mgba-runner ezflash-mgba-trace-smoke ezflash-sd-model-test ezflash-mgba-sd-smoke -j2
    build/harness-cmake/supercard-model-test
    build/harness-cmake/mgba-core-smoke
    build/harness-cmake/ezflash-mgba-trace-smoke
    build/harness-cmake/ezflash-sd-model-test
    build/harness-cmake/ezflash-mgba-sd-smoke

Evidence manifests: `scripts/run-with-manifest.py` wraps any command and records a JSON manifest (source commit/branch, dirty paths, selected `--env` values, `--tool` versions, timeout, exit status, duration) plus the full log under ignored `build/manifests/`:

    python3 scripts/run-with-manifest.py --label atari-matrix \
      --env A26_MATRIX_AUDIO_MODES --tool python3 --tool gcc \
      -- bash scripts/run-atari-performance-matrix.sh

`build-plugin.sh`: `A26_OPT_LEVEL=0|1|2|3|s` (default 3; -O3 measured ~1.2% faster in the Chis fixed-state replay with identical capture). `A26_LTO=1` was rejected (state/output diverged); `A26_RENDER_MODE=mode4` is experimental (scanout mismatch). Default Mode 3 for production. `make clean` before switching SuperFW `BOARD` (`chis`/`sd`/`lite` share generated names). Card/kernel/SD evidence stays separate; see `harnesses/README.md`, `PROGRESS.md`.

For another emulator, stage the exact plugin with `PLUGIN_NAME`, `PLUGIN_GBA`, and `PLUGIN_ROM`. See `harnesses/README.md` → **Bringing up another emulator plugin** for the PocketNES example, six-profile workload overrides, and system-independent SuperCard checkpoints. The Atari-specific standalone fixture and matrix are separate.

### Game Boy Micro compatibility

[Nintendo's specifications](https://www.nintendo.co.jp/n08/hardware/micro/spec/index.html) list GBA cartridges, a 240×160 display, 288 KiB of WRAM, and 96 KiB of VRAM. [GBATEK](https://problemkaputt.de/gbatek.htm#gbatechnicaldata) documents the Micro's EWRAM timing difference and its incompatibility with the undocumented overclock setting. Keep Atari production builds on ARM7TDMI/Thumb-1, the standard memory map, and default EWRAM timing. On Micro, keep SuperFW's separate **EWRAM boost** setting disabled, including when using settings copied from another handheld. If a future plugin enhancement is incompatible, keep the compatible path as the default and label its optional toggle “GBM not compatible.”

Check the release ELF with `arm-none-eabi-readelf -A` and `arm-none-eabi-nm`: count initialized IWRAM through `__data_end__` when comparing with `__sp_usr` and the sampled minimum stack address. Review any changes to startup or memory control for accesses to `0x04000800` and its mirrors. The six flashcart lanes model card/kernel/SD behavior; physical Micro boot, gameplay, and timing remain `UNVERIFIED`.

## EZ release lanes (full suites / individual steps)

    scripts/verify-ezflash-mgba.sh    # 300-frame model runs with bundled DSSMM 8.5.0

The default EZ artifacts and SuperFW Build 1096 firmware are under `vendor/offline/kernels/` (see `vendor/offline/kernels/README.md`). Select a different EZ binary with the corresponding `EZ_DE_KERNEL_GBA`, `EZ_OMEGA_KERNEL_GBA`, or `EZ_BLUE_KERNEL_GBA` override. `EZFLASH_SOURCE_BUILD=1` retains the pinned source-build and native-fixture checks.

    cp vendor/offline/kernels/dssmm-folder-art-v8.5.0.zip work/folder-art.zip   # optional artwork

Direct EZ runner examples (kernel is the runner cartridge input, not on the SD image):

    bash scripts/make-sd-image.sh work/ez-de-sd.img 64
    build/harness-cmake/ezflash-mgba-runner vendor/offline/kernels/ezkernelnew-v8.5.0.bin 300 work/ez-de-sd.img work/ez-de.ppm
    fsck.fat -n work/ez-de-sd.img

`make-sd-image.sh` creates `SYSTEM/PLUG`, `SYSTEM/SAVER`, `ROMS` + plugin/test ROM and may stage `SYSTEM/IMGS*`/`NAME.TXT` from `work/folder-art.zip` (or `FOLDER_ART_ZIP`). `SYSTEM/KERNELS` is for optional theme-style `.bin` (`EZ_THEME_STYLE_BIN`), not the active kernel. Control plugin/ROM: `CONTROL_PLUGIN_GBA`, `CONTROL_PLUGIN_EXT`, `CONTROL_ROM`, `CONTROL_ROM_NAME`. Runner events: comma-separated `frame:mask` tap or `first-last:mask` hold (GBA button bits); `POGO_EZ_TRACE_PC=1`, `POGO_EZ_TRACE_EWRAM=<aligned>`. Model uses synthetic ready status/no card latency but upstream mGBA callbacks retain GBA-side costs. SuperCard: pass a prebuilt `work/kernels/superfw-*.fw` (or `vendor/offline/kernels/*`) directly to `supercard-mgba-runner` with `POGO_SUPERCARD_BOARD=lite|sd|chis`; firmware is not on the SD image. Record provenance/hash/result in `harnesses/cards.json` for any re-qualification.

## Six-profile shared exFAT image

4 GiB exFAT, 32 KiB clusters; contains `SYSTEM/PLUG/a26.gba`, `SYSTEM/PLUG/nes.gba`, empty `SYSTEM/SAVER/`, `ROMS/flappy.a26`, `ROMS/snailmaze.nes`; no kernel/theme. Fresh byte-identical copy per run; hash + `fsck.exfat -n` checked before/after:

    scripts/verify-six-profile-image.sh
    SIX_PROFILE_IMAGE_MIB=64 scripts/verify-six-profile-image.sh   # fast debug only; default 4096 for qualification

The gate defaults to the bundled 8.5.0 binaries and prints each `kernel_sha256`. To select another complete set, pass all six overrides; for example, to reproduce the earlier 8.4.2 setup:

    EZ_DE_KERNEL_GBA=vendor/offline/kernels/ezkernelnew-v8.4.2.bin \
    EZ_OMEGA_KERNEL_GBA=vendor/offline/kernels/ezkernel-v8.4.2-omega.bin \
    EZ_BLUE_KERNEL_GBA=vendor/offline/kernels/ezbluekernel-v8.4.2-blue.bin \
    SUPERFW_SD_FW=vendor/offline/kernels/superfw-sd-v8.4.2-superfw.fw \
    SUPERFW_LITE_FW=vendor/offline/kernels/superfw-lite-v8.4.2-superfw.fw \
    SUPERFW_CHIS_FW=vendor/offline/kernels/superfw-chis-v8.4.2-superfw.fw \
      scripts/verify-six-profile-image.sh

The offline control ROM is `vendor/offline/roms/snailmaze.nes` (retrobrews/nes-games `d20061bf...`); stage it under `work/retrobrews-nes-games/` or set `SNAILMAZE_ROM`. Snail Maze rights vary; keep it out of new distributions.

SuperFW validation (Unicorn/lcov; system Python for Unicorn, ASan workaround for GCC trampoline only in that fixture):

    export PATH=/usr/bin:$PATH
    export ASAN_OPTIONS=detect_stack_use_after_return=0
    source work/offline/devkitpro/devkitarm.sh
    export CC=gcc
    bash harnesses/third_party/dssmm/superfw/scripts/verify.sh

## Stella reference / visual checks

Stella is a visual diagnostic, never GBA timing evidence. `capture-stella-reference.sh` takes a native snapshot under Xvfb, reduces doubled horizontal sampling to 160 Atari pixels, selects a centered 160x192 TIA viewport, applies an explicit per-ROM crop (0–79; default 0), and maps nearest-neighbour to 240x160. Atari logical image 160x190; TIA playfield 40x192 bits; each bit = 4 Atari pixels; CRT overscan masks ~10–12 pixels/side. Check game edges; don't scale the whole desktop window. See `AGENTS.md` and `capture-stella-reference.sh`.

    scripts/capture-stella-reference.sh test-roms/flappy.a26 work/stella/flappy-240x160.png 12

State-sensitive comparisons need reproducible game state/input and TV standard; host speed runs (`stella -speed 1` / `-turbo 1`) are diagnostics only. Keep captures under ignored `work/`; record crop beside each image.

## Ngpcraft reference (NGP/NGPC desktop diagnostic)

Ngpcraft is the NGPC equivalent of the Stella reference: native-core headless captures via `scripts/capture-ngpcraft-reference.sh` (clone pinned under ignored `work/ngpcraft-emu`, cmake build offline, `scripts/ngpcraft_reference.py` runner). Fresh-clone offline setup, exact run procedure, and verified Sonic behaviour are in `docs/provenance/ngpcraft-reference.md`. Diagnostic only, never GBA timing evidence.

## Gearsystem reference (SMS/GG/SG-1000 desktop diagnostic)

Gearsystem is the SMS-like-systems equivalent of the Stella reference: native-core headless captures via `scripts/capture-gearsystem-reference.sh` (clone pinned under ignored `work/gearsystem-emu`, `g++` build offline, `scripts/gearsystem_reference.cpp` runner). Fresh-clone offline setup, exact run procedure, key-injection format, and verified WingWarriors/2048 behaviour are in `docs/provenance/gearsystem-reference.md`. Diagnostic only, never GBA timing evidence.

## Optional homebrew / PocketNES control

RetroBrew catalog commit `0e16f397...`; `.bin` → `.a26` via `scripts/stage-homebrew-rom.sh` under ignored `work/`; rights vary, do not redistribute (see `docs/provenance/atari2600-homebrew-roms.md`).

    git clone https://github.com/retrobrews/atari2600-games work/atari2600-games
    git -C work/atari2600-games checkout 0e16f397027ebb5d3be204c90efff169419ba5f8
    scripts/stage-homebrew-rom.sh work/atari2600-games flappy_the_duck

PocketNES control (no license file; build locally, don't redistribute):

    source work/offline/devkitpro/devkitarm.sh
    make -C pocketnes -j2
    mkdir -p work/pocketnes-control && cp pocketnes/pocketnes.gba work/pocketnes-control/nes.gba
    CONTROL_PLUGIN_GBA=work/pocketnes-control/nes.gba CONTROL_PLUGIN_EXT=nes CONTROL_ROM=work/retrobrews-nes-games/snailmaze.nes CONTROL_ROM_NAME=snailmaze.nes bash scripts/make-sd-image.sh work/chis-pocketnes-sd.img 64
    fsck.fat -n work/chis-pocketnes-sd.img

Native Chis Pogo loader/FatFs/ABI fixture (system Python Unicorn + pinned `firmware.ewram.elf`):

    PATH=/usr/bin:$PATH python3 harnesses/third_party/dssmm/superfw/scripts/test-native-plugins-arm.py --pack work/pocketnes-control --extension nes --game-bytes 40976

Same replay with DSSMM upstream's IWRAM stack-guard write hook (generic copy in `harnesses/`, vendored original untouched):

    source work/offline/devkitpro/devkitarm.sh
    PATH=/usr/bin:$PATH python3 harnesses/test-native-plugins-arm.py --pack work/pocketnes-control --extension nes --game-bytes 40976

Hardware-floor budgets lint over built plugin ELFs (IWRAM stack headroom, EWRAM bound, 14MiB aperture, no-speedup lint on harness runners; adapted from DSSMM's `tests/test-hardware-budgets.py`):

    source work/offline/devkitpro/devkitarm.sh
    python3 scripts/check-hardware-budgets.py

See `docs/provenance/pocketnes-control.md`; physical card behavior remains `UNVERIFIED`.

Satoru (GBC emulator plugin in `satoru/`): build with
`make -C satoru VARIANT=supercard` (SuperCard) or `VARIANT=ezflash`
(EZ-Flash) after sourcing devkitARM. For the SD plugin staging
(`SYSTEM\PLUG\gb.gba` + `gbc.gba` copies + ROM selection) and the
verified harness run that launches a test ROM, see
`docs/provenance/satoru-testing.md` — including why the `supercard`
variant must define `SLOW_ROM_CART=1` and why appended-ROM mGBA smoke
tests cannot catch that white-screen bug.

## NGPGBA (Neo Geo Pocket plugin in `ngpgba/`)

Build and test (toolchain sourced first):

    source work/offline/devkitpro/devkitarm.sh
    make -C ngpgba -j4                                              # cartridge build -> ngpgba/ngpgba.gba
    make -C ngpgba TARGET=ngpgba_mb BUILD=build_mb -j4               # multiboot build -> ngpgba/ngpgba_mb.gba (frozen lane; see PROGRESS.md)
    bash scripts/test-ngpgba.sh                                     # Sonic test ROM from work/ via the generic harness
    NGPGBA_PLUGIN_SUFFIX=mb bash scripts/test-ngpgba.sh             # multiboot staging variant
    NGPGBA_ROM=test-roms/ngpcdev-sample.ngc bash scripts/test-ngpgba.sh  # open-source sample ROM, no private ROM needed

`scripts/test-ngpgba.sh` is a thin wrapper over the generic `scripts/test-plugin.sh` (see `harnesses/README.md` → **Bringing up another emulator plugin**). Overrides: `NGPGBA_ROM`, `NGPGBA_GBA`, `NGPGBA_FRAMES`, `NGPGBA_TAPS`, `NGPGBA_OUT`, `NGPGBA_SKIP_BUILD=1`, `NGPGBA_PLUGIN_SUFFIX=mb`, plus `PLUGIN_DUMP_ADDR/SIZE/FILE` pass-through. Owner test ROMs are no longer kept in the tree: place an extracted ROM under ignored `work/` (e.g. `work/ngp-test/`) or pass `NGPGBA_ROM` — the tracked open-source `test-roms/ngpcdev-sample.ngc` works for smoke tests, and suitable ROMs can be sourced from the Internet Archive into ignored `work/` when needed. Stage plugins as `SYSTEM\PLUG\ngc.gba`/`ngp.gba` (kernel loader prefers `.gba` over `.mb` when both are present). Desktop reference: `scripts/capture-ngpcraft-reference.sh` (see `docs/provenance/ngpcraft-reference.md`). Current state, acceptance gate, and hardware results: `PROGRESS.md` §1.

## Recovery

- Regenerate ignored `2600gba/prototype.gba`: `bash scripts/build-plugin.sh`; `work/plugin-sd.img`: `bash scripts/verify-harness.sh`.
- Missing mGBA source after checkout: `python3 scripts/setup-offline-workspace.py` (also reapplies the tracked `harnesses/patches/mgba-rtc-fault-hooks.patch` used by the optional RTC fault options).
- Build scripts call host devkitARM directly; no Docker. No `.devcontainer`/Docker-in-Docker.
- New-build test sequence (including the observer-offset trap): `harnesses/README.md` → **New-build test playbook (first-try checklist)**.
- Current checkpoint: `HANDOFF.md`; current state/evidence: `PROGRESS.md`.
