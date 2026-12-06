#!/usr/bin/env bash
# Desktop NGPC reference capture via Ngpcraft (native C++ core, headless).
# Diagnostic/visual reference only, like Stella for Atari: never GBA timing
# evidence. Full setup (fresh clone, offline afterwards) and procedure:
# docs/provenance/ngpcraft-reference.md
#
# Usage: bash scripts/capture-ngpcraft-reference.sh <rom.ngp/.ngc> [frames] [out.ppm]
# Env:   NGPCRAFT_DIR  clone dir (default: work/ngpcraft-emu, git-ignored)
#        NGPCRAFT_PIN  commit to check out on first clone
#                        (default: d7c662e802028a93a646f44a547ece64ef79efe4)
set -euo pipefail
cd "$(dirname "$0")/.."

rom="${1:?usage: capture-ngpcraft-reference.sh <rom> [frames] [out.ppm]}"
frames="${2:-1800}"
[[ -f "$rom" ]] || { echo "ROM not found: $rom" >&2; exit 2; }
out="${3:-work/ngpcraft-reference-$(basename "$rom" | sed 's/\.[^.]*$//')-${frames}f.ppm}"

dir="${NGPCRAFT_DIR:-$PWD/work/ngpcraft-emu}"
pin="${NGPCRAFT_PIN:-d7c662e802028a93a646f44a547ece64ef79efe4}"

if [[ ! -d "$dir/.git" ]]; then
  echo "cloning Ngpcraft into $dir (network needed only for this first clone)"
  git clone https://github.com/Tixul/Ngpcraft_emulator "$dir"
  git -C "$dir" checkout "$pin"
else
  head_now="$(git -C "$dir" rev-parse HEAD)"
  if [[ "$head_now" != "$pin" ]]; then
    echo "warning: Ngpcraft clone at $head_now, documented pin is $pin" >&2
  fi
fi

# Build the native core if needed (offline: system cmake + g++ only).
if [[ ! -f "$dir/cpp/build/ngpc_core.so" ]]; then
  echo "building Ngpcraft native core (offline)"
  cmake -S "$dir/cpp" -B "$dir/cpp/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "$dir/cpp/build" -j4 >/dev/null
fi

echo "ngpcraft commit: $(git -C "$dir" rev-parse HEAD)"
NGPCRAFT_DIR="$dir" python3 scripts/ngpcraft_reference.py "$rom" "$frames" "$out" "$dir"
echo "reference capture: $out (160x152 NGPC LCD, no border/crop)"
