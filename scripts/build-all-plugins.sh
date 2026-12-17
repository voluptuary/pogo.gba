#!/usr/bin/env bash
# Build every plugin in this repository from a clean state and verify
# each binary byte-for-byte against its current release.
#
# Prerequisites (see WORKSPACE.md "Fresh fork quickstart"): host tools
# (scripts/install-offline-host-tools.sh) and the offline workspace
# (python3 scripts/setup-offline-workspace.py). This script sources
# the restored devkitARM itself; no Docker and no network are needed
# (PCEAdvance needs wine + wine32:i386 on the host to run the vendored
# ARM SDT 2.51 tools).
#
# Exit code is nonzero if any build fails or any hash mismatches.
# Per-plugin logs land in work/build-all/. To build just one plugin,
# use its make/build command from the table in WORKSPACE.md.
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$PWD"
LOGDIR="$ROOT/work/build-all"
mkdir -p "$LOGDIR"

if [ -f work/offline/devkitpro/devkitarm.sh ]; then
  # shellcheck disable=SC1091
  source work/offline/devkitpro/devkitarm.sh
elif [ -z "${DEVKITARM:-}" ]; then
  echo "error: no offline devkitARM found. Run:" >&2
  echo "  python3 scripts/setup-offline-workspace.py" >&2
  echo "then re-run this script." >&2
  exit 2
fi

# Expected SHA-256 of each current release binary (see WORKSPACE.md).
declare -A EXPECTED=(
  [2600gba]=80d51fcbce6543b46e935404665c489c8b8f1a50a9bb3d2461149f82ed14f3f1
  [s8gba]=818f839b3a989aa631609387426d2d753f6ab07a4e47ded1169e5aecb9ae9a9d
  [gbavid]=6f924e3ce464b8fab66f84bac5c319da4d4b0f265a2762b69e5096e3e1914d45
  [image]=e52cfd35d1976bed3bcb8f7d35b9c3fe4a2747a496994576d61a162c0ad2a3bc
  [ngpgba]=4bbe020c85bcf06a2cce978b27f4d3caa380baa1ca2c420bd4a92ab2da1af22c
  [satoru-ezflash]=f98310191dde3ad7f3be18931969d911be627b807f9476dc5988e53dd1020fcf
  [satoru-supercard]=9ccfeaa5d1a35d9e4482e52a9ed35c081025ec7391a36faf9ae2f8dd53ed9b60
  [pocketnes]=6ee9fbdf2f934ae66aa9a7803451f7515dcabb30f1b4c6291c42cca646beb502
  [pceadvance]=a4aa5f4efa69bef246537414be9799eb5f2c4f4f90f8439ea0cc17d4de179740
  [gbamp3]=957d451bbf3203ed247a0ef38cd308e419196b1140634c5da381f978a93e1cf1
  [gbatxt]=84c6a026d678ff657945e754ad5915619e57e524ba9a54974150e413c69391f1
)

failures=0
check() { # check <label> <file>
  local label="$1" file="$2" actual
  if [ ! -f "$file" ]; then
    echo "FAIL  $label: output missing ($file)"
    failures=$((failures + 1))
    return
  fi
  actual=$(sha256sum "$file" | cut -d' ' -f1)
  if [ "$actual" = "${EXPECTED[$label]}" ]; then
    echo "PASS  $label: $actual"
  else
    echo "FAIL  $label: hash mismatch"
    echo "        got      $actual"
    echo "        expected ${EXPECTED[$label]}"
    failures=$((failures + 1))
  fi
}

run() { # run <label> <log-name> <cmd...>
  local label="$1" log="$2"
  shift 2
  echo "--- building $label"
  if ! "$@" > "$LOGDIR/$log" 2>&1; then
    echo "FAIL  $label: build failed (see work/build-all/$log)"
    tail -n 15 "$LOGDIR/$log" | sed 's/^/        /'
    failures=$((failures + 1))
    return 1
  fi
  return 0
}

# 2600gba (2600 GBA)
find 2600gba -maxdepth 1 -name '*.o' -delete 2>/dev/null
if run 2600gba 2600gba.log bash scripts/build-plugin.sh; then
  check 2600gba 2600gba/prototype.gba
fi

# s8gba
make -C s8gba clean >/dev/null 2>&1
find s8gba -name '*.o' -delete
if run s8gba s8gba.log make -C s8gba -j4; then
  check s8gba s8gba/s8gba.gba
fi

# gbavid (GBAvid): v1.0.4 includes the GBAVID->GBAvid browser-header
# rename (2026-12-11) and the DFS card scan; EXPECTED is the v1.0.4
# release binary (see current/agv.gba).
make -C gbavid/plugin clean >/dev/null 2>&1
if run gbavid gbavid.log make -C gbavid/plugin -j4; then
  check gbavid gbavid/plugin/agv.gba
fi

# gbamp3 (MP3 player)
make -C gbamp3 clean >/dev/null 2>&1
if run gbamp3 gbamp3.log make -C gbamp3 -j4; then
  check gbamp3 gbamp3/mp3.gba
fi

# gbatxt (GBAtxt text/.md viewer+editor)
make -C gbatxt clean >/dev/null 2>&1
if run gbatxt gbatxt.log make -C gbatxt -j4; then
  check gbatxt gbatxt/txt.gba
fi

# image (GBA Image Viewer; release ships copies of this one binary)
make -C image/plugin clean >/dev/null 2>&1
if run image image.log make -C image/plugin -j4; then
  check image image/plugin/image.gba
fi

# ngpgba (NGP GBA): EXPECTED is the published v0.6.4 binary (see
# current/ngc.gba). The development tree is ahead of it after the
# 2026-12-17 upstream patch refresh, so this check mismatches by design
# until the next NGPGBA release updates current/ and EXPECTED.
make -C ngpgba clean >/dev/null 2>&1
find ngpgba -name '*.o' -delete
if run ngpgba ngpgba.log make -C ngpgba -j4; then
  check ngpgba ngpgba/ngpgba.gba
fi

# satoru (both card variants; clean between them)
make -C satoru clean >/dev/null 2>&1
find satoru -name '*.o' -delete
if run satoru-ezflash satoru-ezflash.log make -C satoru VARIANT=ezflash -j4; then
  check satoru-ezflash satoru/satoru_ezflash.gba
fi
make -C satoru clean >/dev/null 2>&1
find satoru -name '*.o' -delete
if run satoru-supercard satoru-supercard.log make -C satoru VARIANT=supercard -j4; then
  check satoru-supercard satoru/satoru_supercard.gba
fi

# pocketnes (offline devkitARM build — the only supported method,
# never Docker; source lists are pinned in the Makefiles so this
# matches the release byte-for-byte)
find pocketnes -name '*.o' -delete
rm -rf pocketnes/build pocketnes/build_mb
rm -f pocketnes/pocketnes.gba pocketnes/pocketnes.elf pocketnes/pocketnes_mb.gba pocketnes/pocketnes_mb.elf
if run pocketnes pocketnes.log make -C pocketnes -j4; then
  check pocketnes pocketnes/pocketnes.gba
fi

# pceadvance (ARM SDT 2.51 under wine; SDT is vendored and extracted
# by scripts/setup-offline-workspace.py into work/sdt-dl/)
if command -v wine >/dev/null 2>&1; then
  make -C pceadvance clean >/dev/null 2>&1
  if run pceadvance pceadvance.log make -C pceadvance -j1; then
    check pceadvance pceadvance/pceadvance.gba
  fi
else
  echo "FAIL  pceadvance: wine not found (install wine + wine32:i386; see WORKSPACE.md)"
  failures=$((failures + 1))
fi

echo
if [ "$failures" -ne 0 ]; then
  echo "build-all: $failures failure(s); see work/build-all/ logs"
  exit 1
fi
# Refresh the tracked published current binaries (current/<stage-name>.gba,
# the current/ rule applied to all plugins) from the verified builds.
mkdir -p current
cp 2600gba/prototype.gba current/a26.gba
cp pocketnes/pocketnes.gba current/nes.gba
cp pceadvance/pceadvance.gba current/pce.gba
cp gbamp3/mp3.gba current/mp3.gba
cp gbavid/plugin/agv.gba current/agv.gba
cp gbatxt/txt.gba current/txt.gba
for n in jpg jpeg png gif bmp; do cp image/plugin/image.gba "current/$n.gba"; done
for n in ngc ngp; do cp ngpgba/ngpgba.gba "current/$n.gba"; done
for n in sms gg sg sc rom; do cp s8gba/s8gba.gba "current/$n.gba"; done
cp satoru/satoru_ezflash.gba current/satoru_ezflash.gba
cp satoru/satoru_supercard.gba current/satoru_supercard.gba

echo "build-all: all plugins built and match their current releases byte-for-byte"
