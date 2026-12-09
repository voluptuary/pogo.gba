#!/usr/bin/env bash
# Desktop SMS/GG/SG-1000 reference capture via Gearsystem (native C++
# core, headless). Diagnostic/visual reference only, like Stella for
# Atari and Ngpcraft for NGPC: never GBA timing evidence. Full setup
# (fresh clone, offline afterwards) and procedure:
# docs/provenance/gearsystem-reference.md
#
# Usage: bash scripts/capture-gearsystem-reference.sh <rom.sms/.gg/.sg/.sc> [frames] [out.ppm] [keys]
#   keys: comma list of "first-last:mask" holds or "frame:mask" taps,
#         mask bits are Gearsystem GS_Keys (Up=0x01 Down=0x02 Left=0x04
#         Right=0x08 Button1=0x10 Button2=0x20 Start/Pause=0x80)
# Env:   GEARSYSTEM_DIR  clone dir (default: work/gearsystem-emu, git-ignored)
#        GEARSYSTEM_PIN  commit to check out on first clone
#                        (default: 82c7ed2319afab047633a9df4a72b18ac03fe1df)
set -euo pipefail
cd "$(dirname "$0")/.."

rom="${1:?usage: capture-gearsystem-reference.sh <rom> [frames] [out.ppm] [keys]}"
frames="${2:-1800}"
[[ -f "$rom" ]] || { echo "ROM not found: $rom" >&2; exit 2; }
out="${3:-work/gearsystem-reference-$(basename "$rom" | sed 's/\.[^.]*$//')-${frames}f.ppm}"
keys="${4:-}"

dir="${GEARSYSTEM_DIR:-$PWD/work/gearsystem-emu}"
pin="${GEARSYSTEM_PIN:-82c7ed2319afab047633a9df4a72b18ac03fe1df}"
runner="$dir/build/gearsystem_reference"

if [[ ! -d "$dir/.git" ]]; then
  echo "cloning Gearsystem into $dir (network needed only for this first clone)"
  git clone https://github.com/drhelius/Gearsystem "$dir"
  git -C "$dir" checkout "$pin"
else
  head_now="$(git -C "$dir" rev-parse HEAD)"
  if [[ "$head_now" != "$pin" ]]; then
    echo "warning: Gearsystem clone at $head_now, documented pin is $pin" >&2
  fi
fi

# Build the headless reference runner if needed (offline: system g++ only).
if [[ ! -x "$runner" ]]; then
  echo "building Gearsystem reference runner (offline)"
  mkdir -p "$dir/build"
  gcc -O2 -c "$dir/src/audio/emu2413/emu2413.c" -o "$dir/build/emu2413.o"
  gcc -O2 -c "$dir/platforms/shared/dependencies/miniz/miniz.c" -o "$dir/build/miniz.o"
  g++ -O2 -std=c++17 \
    -I"$dir/src" -I"$dir/platforms/shared/dependencies/miniz" \
    scripts/gearsystem_reference.cpp \
    "$dir"/src/*.cpp "$dir"/src/audio/*.cpp \
    "$dir/build/emu2413.o" "$dir/build/miniz.o" \
    -o "$runner"
fi

echo "gearsystem commit: $(git -C "$dir" rev-parse HEAD)"
mkdir -p "$(dirname "$out")"
"$runner" "$rom" "$frames" "$out" "$keys"
echo "reference capture: $out (native framebuffer PPM; see system/size line above)"
