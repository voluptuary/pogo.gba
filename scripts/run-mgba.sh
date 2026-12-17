#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

rom="${1:-test-roms/flappy.a26}"
seconds="${2:-5}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
set +e
log="$(mktemp)"
trap 'rm -f "$log"' EXIT
timeout "${seconds}s" xvfb-run -a /usr/games/mgba "$rom" >"$log" 2>&1
rc=$?
set -e
if [[ $rc -eq 0 ]]; then
  # A boot fixture should run for the full duration; exiting early means it
  # crashed or fell through to BIOS. Only a timeout (124) means it survived.
  cat "$log" >&2
  echo "FAIL: mGBA exited early (rc=0) before ${seconds}s — boot fixture did not survive" >&2
  exit 1
elif [[ $rc -ne 124 ]]; then
  cat "$log" >&2
  exit "$rc"
fi
