#!/usr/bin/env bash
# Generic PogoShell-plugin launch test on the SuperCard mGBA model:
# stage a plugin + ROM as SYSTEM/PLUG/<ext>.gba (+ optional alias copy),
# run the Chis runner with key taps, and classify the final capture.
# Plugin-specific wrappers (e.g. scripts/test-ngpgba.sh) set the env below.
#
# Required env:
#   PLUGIN_GBA       built plugin file to stage (any suffix; see PLUGIN_SUFFIX)
#   PLUGIN_ROM       ROM file to stage in ROMS/
# Optional env:
#   PLUGIN_SUFFIX    staged plugin suffix (default: gba; e.g. mb for
#                    multiboot-format plugins the kernel loads into RAM)
#   PLUGIN_NAME      staged plugin stem (default: ROM extension, e.g. ngc)
#   PLUGIN_ALIAS_EXT second staged plugin stem (default: ngp<->ngc swap, else none)
#   TEST_FRAMES      runner frames (default 4200)
#   TEST_TAPS        runner key events (default: verified menu-navigation holds)
#   TEST_OUT         artifact directory (default work/plugin-test/run)
#   TEST_MENU_TOP    RGB triple of the shell-menu dominant color (default 231,231,231)
#   TEST_MENU_NEXT   RGB triple that with a white top color means the plugin's
#                    own empty menu (default: disabled; wrappers may set it)
#   PLUGIN_DUMP_ADDR / PLUGIN_DUMP_SIZE / PLUGIN_DUMP_FILE
#                    passed through to the runner (EWRAM/IWRAM span dump)
# Exit 0 = game screen reached; 1 = shell menu / plugin-empty menu / solid hang /
# SD load failures; 2 = setup error.
set -euo pipefail
cd "$(dirname "$0")/.."

plugin="${PLUGIN_GBA:?set PLUGIN_GBA to the built plugin .gba}"
rom="${PLUGIN_ROM:?set PLUGIN_ROM to the ROM file to stage}"
[[ -f "$plugin" && -f "$rom" ]] || { echo "missing plugin or ROM: $plugin / $rom" >&2; exit 2; }
rom_name="$(basename "$rom")"
rom_ext="${rom_name##*.}"; rom_ext="${rom_ext,,}"
name="${PLUGIN_NAME:-$rom_ext}"
out="${TEST_OUT:-work/plugin-test/run}"
mkdir -p "$out"

img="$out/sd.img"
PLUGIN_NAME="$name" PLUGIN_GBA="$plugin" PLUGIN_ROM="$rom" PLUGIN_ROM_NAME="$rom_name" \
  bash scripts/make-sd-image.sh "$img" 64 >"$out/image.log" 2>&1
alias_ext="${PLUGIN_ALIAS_EXT:-}"
if [[ -z "${PLUGIN_ALIAS_EXT+x}" ]]; then
  case "$rom_ext" in
    ngc) alias_ext=ngp ;;
    ngp) alias_ext=ngc ;;
    *) alias_ext="" ;;
  esac
fi
if [[ -n "$alias_ext" ]]; then
  mcopy -i "$img" "$plugin" "::SYSTEM/PLUG/${alias_ext}.gba"
fi
suffix="${PLUGIN_SUFFIX:-gba}"
if [[ "$suffix" != gba ]]; then
  mdel -i "$img" "::SYSTEM/PLUG/${name}.gba"
  mcopy -i "$img" "$plugin" "::SYSTEM/PLUG/${name}.${suffix}"
  if [[ -n "$alias_ext" ]]; then
    mdel -i "$img" "::SYSTEM/PLUG/${alias_ext}.gba"
    mcopy -i "$img" "$plugin" "::SYSTEM/PLUG/${alias_ext}.${suffix}"
  fi
fi

frames="${TEST_FRAMES:-4200}"
taps="${TEST_TAPS:-900-940:0x1,1500-1540:0x1,2100-2140:0x80,2500-2540:0x1}"
runner=build/harness-cmake/supercard-mgba-runner
[[ -x "$runner" ]] || cmake -S harnesses -B build/harness-cmake -G Ninja >/dev/null
cmake --build build/harness-cmake --target supercard-mgba-runner -j2 >/dev/null
rm -f "$out/run.ppm"
rc=0
POGO_SUPERCARD_BOARD="${POGO_SUPERCARD_BOARD:-chis}" "$runner" \
  vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw \
  "$frames" "$img" "$out/run.ppm" "$taps" >"$out/run.log" 2>&1 || rc=$?
if [[ $rc -ne 0 && $rc -ne 124 ]]; then
  echo "FAIL: runner exited $rc (see $out/run.log)"; exit 1
fi
[[ -s "$out/run.ppm" ]] || { echo "FAIL: no capture produced (see $out/run.log)"; exit 1; }

if ! grep -q 'load_failures=0' "$out/run.log" || ! grep -q 'write_failures=0' "$out/run.log"; then
  echo "FAIL: SD load/write failures (see $out/run.log)"; exit 1
fi
# Require actual SD activity: a plugin that never touched the card did not load its ROM.
grep -qE 'block_loads=[1-9][0-9]*' "$out/run.log" || { echo "FAIL: no SD block loads (ROM not loaded)"; exit 1; }
grep -qE 'decoded_commands=[1-9][0-9]*' "$out/run.log" || { echo "FAIL: no SD commands decoded"; exit 1; }
grep -qE 'frame_counter_delta=[1-9][0-9]*' "$out/run.log" || { echo "FAIL: no frames advanced"; exit 1; }

# TEST_MIN_COLORS / TEST_SOLID_MAX let a plugin with a legitimately sparse
# screen (e.g. a black-background title) tune the generic classifier.
python3 - "$out/run.ppm" "${TEST_MENU_TOP:-231,231,231}" "${TEST_MENU_NEXT:-}" \
  "${TEST_MIN_COLORS:-4}" "${TEST_SOLID_MAX:-95}" <<'PY'
import sys
from collections import Counter
from PIL import Image

im = Image.open(sys.argv[1]).convert("RGB")
cols = Counter(im.getdata())
n = im.size[0] * im.size[1]
top_color, top_count = cols.most_common(1)[0]
print(f"capture: unique={len(cols)} top={top_color} ({100*top_count/n:.1f}%)")

def parse(triple):
    vals = [int(v) for v in triple.split(",")]
    if len(vals) != 3:
        raise SystemExit(f"FAIL: malformed color triple '{triple}' (need R,G,B)")
    return tuple(vals)

menu_top = parse(sys.argv[2])
if top_color == menu_top and top_count / n > 0.35:
    print("FAIL: still in the shell menu (plugin did not launch)")
    sys.exit(1)
if sys.argv[3]:
    nxt = parse(sys.argv[3])
    if top_color == (255, 255, 255) and top_count / n > 0.5 and cols.get(nxt, 0) / n > 0.1:
        print("FAIL: plugin menu with no ROM loaded (plugin ROM path failed)")
        sys.exit(1)
if top_count / n > int(sys.argv[5]) / 100:
    print(f"FAIL: near-solid frame (top colour > {sys.argv[5]}%)")
    sys.exit(1)
if len(cols) < int(sys.argv[4]):
    print(f"FAIL: only {len(cols)} unique colours (min {sys.argv[4]})")
    sys.exit(1)
print("PASS: game screen reached")
PY
