#!/usr/bin/env bash
# NGPGBA launch test: thin wrapper over the generic repo-wide harness
# (scripts/test-plugin.sh). This script only supplies NGPGBA configuration:
# build the plugin, extract the owner test ROM (never committed), and pass
# plugin/ROM/classifier settings through.
#
# Usage: bash scripts/test-ngpgba.sh
# Env overrides:
#   NGPGBA_ROM      path to an extracted .ngp/.ngc ROM
#                   (default: unzip test-roms/ngpc.zip -P pocket into work/ngp-test/)
#   NGPGBA_GBA      built plugin .gba to stage (default: ngpgba/ngpgba.gba)
#   NGPGBA_FRAMES   runner frames (default 4200)
#   NGPGBA_TAPS     runner key events (default: test-plugin.sh defaults)
#   NGPGBA_OUT      artifact directory (default work/ngp-test/run)
#   NGPGBA_SKIP_BUILD=1  reuse existing built plugin file
#   NGPGBA_PLUGIN_SUFFIX staged suffix (default: gba; mb builds the
#                        multiboot target and stages ngc.mb/ngp.mb)
#   PLUGIN_DUMP_ADDR / PLUGIN_DUMP_SIZE / PLUGIN_DUMP_FILE
#                   passed through to the runner (RAM span dump)
# Exit status is test-plugin.sh's: 0 = game screen reached, 1 = menu/hang/
# load failures, 2 = setup error. Note the capture classifier is a smoke
# test only; a blank-LCD or error screen can still classify as a pass.
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ -z "${DEVKITARM:-}" && -f work/offline/devkitpro/devkitarm.sh ]]; then
  # shellcheck disable=SC1091
  source work/offline/devkitpro/devkitarm.sh
fi

out="${NGPGBA_OUT:-work/ngp-test/run}"
mkdir -p "$out" work/ngp-test

rom="${NGPGBA_ROM:-}"
if [[ -z "$rom" ]]; then
  if [[ ! -f work/ngp-test/sonic.ngc && -f test-roms/ngpc.zip ]]; then
    unzip -o -q -P pocket test-roms/ngpc.zip -d work/ngp-test
  fi
  rom="$(find work/ngp-test -maxdepth 1 \( -iname '*.ngc' -o -iname '*.ngp' \) | head -1)"
fi
[[ -n "$rom" && -f "$rom" ]] || { echo "no test ROM: set NGPGBA_ROM or provide test-roms/ngpc.zip" >&2; exit 2; }
echo "test ROM: $rom ($(basename "$rom"))"

suffix="${NGPGBA_PLUGIN_SUFFIX:-gba}"
export PLUGIN_SUFFIX="$suffix"
if [[ "${NGPGBA_SKIP_BUILD:-0}" != 1 ]]; then
  if [[ "$suffix" == mb ]]; then
    make -C ngpgba TARGET=ngpgba_mb BUILD=build_mb -j4 >"$out/build.log" 2>&1 || { tail -20 "$out/build.log"; exit 1; }
  else
    make -C ngpgba -j4 >"$out/build.log" 2>&1 || { tail -20 "$out/build.log"; exit 1; }
  fi
fi

if [[ "$suffix" == mb ]]; then
  export PLUGIN_GBA="${NGPGBA_GBA:-$PWD/ngpgba/ngpgba_mb.gba}"
else
  export PLUGIN_GBA="${NGPGBA_GBA:-$PWD/ngpgba/ngpgba.gba}"
fi
export PLUGIN_ROM="$rom"
export TEST_OUT="$out"
export TEST_MENU_NEXT="173,181,198"
[[ -n "${NGPGBA_FRAMES:-}" ]] && export TEST_FRAMES="$NGPGBA_FRAMES"
[[ -n "${NGPGBA_TAPS:-}" ]] && export TEST_TAPS="$NGPGBA_TAPS"

exec bash scripts/test-plugin.sh
