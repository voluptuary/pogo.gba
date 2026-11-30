#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

export PLUGIN_NAME="${PLUGIN_NAME:-a26}"
export PLUGIN_SOURCE_DIR="${PLUGIN_SOURCE_DIR:-source/atari2600}"

PLUGIN_GBA="${PLUGIN_SOURCE_DIR}/prototype.gba" python3 scripts/build-card-fixture.py
seconds="${1:-5}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
timeout "${seconds}s" xvfb-run -a /usr/games/mgba "work/card-fixture/${PLUGIN_NAME}-card-fixture.gba" >/tmp/${PLUGIN_NAME}-card-mgba.log 2>&1 || rc=$?
rc="${rc:-0}"
if [[ "$rc" -ne 0 && "$rc" -ne 124 ]]; then
  cat /tmp/${PLUGIN_NAME}-card-mgba.log >&2
  exit "$rc"
fi
echo "PogoShell ABI cold-boot fixture survived $seconds seconds in stock mGBA"
