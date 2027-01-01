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
  [2600gba]=693fb8d355dacd473837674106dbaf07831e56906cc43949a0c668afc0feb4bc
  [s8gba]=deb046d9f43ab5e2e3b41983bc9122945ab72c735075169ca7b732ceef277bcd
  [gbavid]=60430ef75f35e6c1bbb82b11f6575993502e481868d4dd5377d64096909aac29
  [image]=4dfc7f0e11fafa80839bca6fd49b35571d94aa9c73b55a1e798be750ac1be215
  [ngpgba]=e4a04c5e4740b02adbedecc4fa06c9a2fb117054a7ca9c75e7577a052e504585
  [satoru-ezflash]=050dfbbbc41899f15bf1ed13954daead4a19a940b73a22fc80e2084684a7c01b
  [satoru-supercard]=b1646c582a49d3d5c41355cd701f5c52026bbdf4e1f38f29fdf4236e78526010
  [satoru-superfw]=04fe3e5d31bbaf1469220ec7f2eb2d66493fd75e8f736836a730b0a415643d2d
  [pocketnes]=072ccf08176d0944b5bb1895d7eb6240dc7d4be8141305c42291ad6c6e7020de
  [pceadvance]=8ba9407e58b193ae39e7893d14a18ffc58e623ba352d3dea49be8b34364a372d
  [gbamp3]=f4d132c83d6f9e761c46bb688b3d12248c3622760dd8abd570be00eb780b53ed
  [gbatxt]=a1a8917af18b465d483c092ddbec5332841aeb5891c91a9a79281af6427463e8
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

# ngpgba (NGP GBA): v0.6.4 asset replaced in place (2026-12-17 upstream
# patch refresh); EXPECTED is that binary (see current/ngc.gba).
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
make -C satoru clean >/dev/null 2>&1
find satoru -name '*.o' -delete
if run satoru-superfw satoru-superfw.log make -C satoru VARIANT=superfw -j4; then
  check satoru-superfw satoru/satoru_superfw.gba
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
for n in sms gg sg sc col; do cp s8gba/s8gba.gba "current/$n.gba"; done
cp satoru/satoru_ezflash.gba current/satoru_ezflash.gba
cp satoru/satoru_supercard.gba current/satoru_supercard.gba
cp satoru/satoru_superfw.gba current/satoru_superfw.gba

echo
if ! python3 scripts/check-hardware-budgets.py; then
  echo "build-all: hardware budget check failed"
  exit 1
fi

echo "build-all: all plugins built and match their current releases byte-for-byte"
