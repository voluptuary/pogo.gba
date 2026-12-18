#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

export PLUGIN_NAME="${PLUGIN_NAME:-a26}"
export PLUGIN_SOURCE_DIR="${PLUGIN_SOURCE_DIR:-2600gba}"

PLUGIN_GBA="${PLUGIN_GBA:-${PLUGIN_SOURCE_DIR}/prototype.gba}" python3 scripts/build-card-fixture.py
seconds="${1:-5}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
timeout "${seconds}s" xvfb-run -a /usr/games/mgba "work/card-fixture/${PLUGIN_NAME}-card-fixture.gba" >"$log" 2>&1 || rc=$?
rc="${rc:-0}"
if [[ "$rc" -eq 0 ]]; then
  cat "$log" >&2
  echo "FAIL: mGBA exited early (rc=0) before ${seconds}s — card-fixture did not survive boot" >&2
  exit 1
elif [[ "$rc" -ne 124 ]]; then
  cat "$log" >&2
  exit "$rc"
fi
echo "PogoShell ABI cold-boot fixture survived $seconds seconds in stock mGBA"
