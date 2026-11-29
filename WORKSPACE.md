# Offline workspace: setup, build, checks

Repository-owned toolchain and pinned sources for the Atari 2600 PogoShell plugin + six DSSMM SuperCard/EZ-FLASH profiles (`harnesses/cards.json`). `vendor/offline/README.md` owns revisions/licenses/hashes. No network, pip, external git clone, or container pull for offline qualification. Host: x86_64 Ubuntu 24.04 (apt/dpkg/sudo/kernel supplied by the OS; this repo supplies the workspace software, not an OS). Generated binaries/images/build dirs stay ignored; physical cards unavailable in Codespaces.

## Bootstrap (run once)

    scripts/install-offline-host-tools.sh
    python3 scripts/setup-offline-workspace.py
    source work/offline/devkitpro/devkitarm.sh
    bash scripts/offline-baseline.sh

`offline-baseline.sh` restores pinned sources, builds plugin/fixtures/libs, checks PogoShell ABI + FAT image, runs mGBA/model/bus tests, and verifies SuperFW + three EZ source-kernel lanes. `OFFLINE_SKIP_EXTENDED=1` only for the `strace` core baseline (LeakSanitizer cannot run under ptrace).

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

`build-plugin.sh`: `A26_OPT_LEVEL=0|1|2|3|s` (default 3; -O3 measured ~1.2% faster in the Chis fixed-state replay with identical capture). `A26_LTO=1` was rejected (state/output diverged); `A26_RENDER_MODE=mode4` is experimental (scanout mismatch). Default Mode 3 for production. `make clean` before switching SuperFW `BOARD` (`chis`/`sd`/`lite` share generated names). Card/kernel/SD evidence stays separate; see `harnesses/README.md`, `PROGRESS.md`.

## EZ release lanes (full suites / individual steps)

    scripts/verify-ezflash-mgba.sh    # three five-case native launch suites + matching kernels + 300-frame model runs

Exact source tags in `harnesses/cards.json`; kernels built into ignored DSSMM checkout:

    source work/offline/devkitpro/devkitarm.sh
    git -C harnesses/third_party/dssmm checkout v8.4.1
    make -C harnesses/third_party/dssmm/ezfomegade clean && make -C harnesses/third_party/dssmm/ezfomegade -j2
    git -C harnesses/third_party/dssmm checkout v8.4.1-omega-test5
    make -C harnesses/third_party/dssmm/ezfomega clean && make -C harnesses/third_party/dssmm/ezfomega -j2
    git -C harnesses/third_party/dssmm checkout v8.4.1-blue-test5
    make -C harnesses/third_party/dssmm/ezfblue clean && make -C harnesses/third_party/dssmm/ezfblue -j2

Images/runs (kernel is the runner cartridge input, **not** on the SD image):

    bash scripts/make-sd-image.sh work/ez-de-sd.img 64
    bash scripts/make-sd-image.sh work/ez-omega-sd.img 64
    bash scripts/make-sd-image.sh work/ez-blue-sd.img 64
    build/harness-cmake/ezflash-mgba-runner harnesses/third_party/dssmm/ezfomegade/ezfomegade.gba 300 work/ez-de-sd.img work/ez-de.ppm
    build/harness-cmake/ezflash-mgba-runner harnesses/third_party/dssmm/ezfomega/ezfomega.gba 300 work/ez-omega-sd.img work/ez-omega.ppm
    build/harness-cmake/ezflash-mgba-runner harnesses/third_party/dssmm/ezfblue/targets/blue/ezbluekernel-development.gba 300 work/ez-blue-sd.img work/ez-blue.ppm
    fsck.fat -n work/ez-de-sd.img work/ez-omega-sd.img work/ez-blue-sd.img

`make-sd-image.sh` creates `SYSTEM/PLUG`, `SYSTEM/SAVER`, `ROMS` + plugin/test ROM. `SYSTEM/KERNELS` is for optional theme-style `.bin` (`EZ_THEME_STYLE_BIN`), not the active kernel. Control plugin/ROM: `CONTROL_PLUGIN_GBA`, `CONTROL_PLUGIN_EXT`, `CONTROL_ROM`, `CONTROL_ROM_NAME`. Runner events: comma-separated `frame:mask` tap or `first-last:mask` hold (GBA button bits); `A26_EZ_TRACE_PC=1`, `A26_EZ_TRACE_EWRAM=<aligned>`. Model uses synthetic ready status/no card latency but upstream mGBA callbacks retain GBA-side costs. Newer kernels: ignored `work/kernels/` + `EZ_DE_KERNEL_GBA`/`EZ_OMEGA_KERNEL_GBA`/`EZ_BLUE_KERNEL_GBA`, `EZFLASH_PROFILE` to limit a lane; record provenance/hash/result in `harnesses/cards.json`. SuperCard: pass new kernel directly to `supercard-mgba-runner`.

## Six-profile shared exFAT image

4 GiB exFAT, 32 KiB clusters; contains `SYSTEM/PLUG/a26.gba`, `SYSTEM/PLUG/nes.gba`, empty `SYSTEM/SAVER/`, `ROMS/flappy.a26`, `ROMS/snailmaze.nes`; no kernel/theme. Fresh byte-identical copy per run; hash + `fsck.exfat -n` checked before/after:

    scripts/verify-six-profile-image.sh
    SIX_PROFILE_IMAGE_MIB=64 scripts/verify-six-profile-image.sh   # fast debug only; default 4096 for qualification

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

## Optional homebrew / PocketNES control

RetroBrew catalog commit `0e16f397...`; `.bin` → `.a26` via `scripts/stage-homebrew-rom.sh` under ignored `work/`; rights vary, do not redistribute (see `docs/provenance/atari2600-homebrew-roms.md`).

    git clone https://github.com/retrobrews/atari2600-games work/atari2600-games
    git -C work/atari2600-games checkout 0e16f397027ebb5d3be204c90efff169419ba5f8
    scripts/stage-homebrew-rom.sh work/atari2600-games flappy_the_duck

PocketNES control (no license file; build locally, don't redistribute):

    python3 scripts/setup-offline-workspace.py
    source work/offline/devkitpro/devkitarm.sh
    make -C work/PocketNES -j2
    mkdir -p work/pocketnes-control && cp work/PocketNES/pocketnes.gba work/pocketnes-control/nes.gba
    CONTROL_PLUGIN_GBA=work/pocketnes-control/nes.gba CONTROL_PLUGIN_EXT=nes CONTROL_ROM=work/retrobrews-nes-games/snailmaze.nes CONTROL_ROM_NAME=snailmaze.nes bash scripts/make-sd-image.sh work/chis-pocketnes-sd.img 64
    fsck.fat -n work/chis-pocketnes-sd.img

Native Chis Pogo loader/FatFs/ABI fixture (system Python Unicorn + pinned `firmware.ewram.elf`):

    PATH=/usr/bin:$PATH python3 harnesses/third_party/dssmm/superfw/scripts/test-native-plugins-arm.py --pack work/pocketnes-control --extension nes --game-bytes 40976

See `docs/provenance/pocketnes-control.md`; physical card behavior remains `UNVERIFIED`.

## Recovery

- Regenerate ignored `source/atari2600/prototype.gba`: `bash scripts/build-plugin.sh`; `work/a26-sd.img`: `bash scripts/verify-harness.sh`.
- Missing mGBA source after checkout: `python3 scripts/setup-offline-workspace.py`.
- Build scripts call host devkitARM directly; no Docker. No `.devcontainer`/Docker-in-Docker.
- New-build test sequence (including the observer-offset trap): `harnesses/README.md` → **New-build test playbook (first-try checklist)**.
- Current checkpoint: `HANDOFF.md`; current state/evidence: `PROGRESS.md`.
