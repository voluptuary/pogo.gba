#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash scripts/build-fixture.sh
fixture=2600gba/fixture.gba
export SDL_AUDIODRIVER=dummy
rm -f "$(dirname "$fixture")"/fixture-*.png
MENU_LOG="$(mktemp)"
export MENU_LOG
trap 'rm -f "$MENU_LOG"' EXIT
xvfb-run -a -s "-screen 0 1024x768x24" bash -c '
set -euo pipefail
cd "$1"
"/usr/games/mgba" -1 fixture.gba >"$MENU_LOG" 2>&1 &
pid=$!
trap "kill $pid 2>/dev/null || true" EXIT
sleep 4
xdotool keydown a; xdotool keydown s; sleep 0.25
xdotool keyup a; xdotool keyup s
sleep 1
xdotool key F12
' _ "$(dirname "$fixture")"
shots="$(find "$(dirname "$fixture")" -maxdepth 1 -name 'fixture-*.png' -printf '%p\n')"
if [[ -z "$shots" ]]; then
  echo "no fixture screenshot captured" >&2
  exit 1
fi
printf '%s\n' "$shots"
