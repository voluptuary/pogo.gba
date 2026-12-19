#!/usr/bin/env bash
# Modified in pogo.gba: retargeted to the pinned DSSMM checkout and
# gated on the 8.5.0 kernel source. Original: voluptuary/dssmm
# superfw/scripts/test-superfw-directsave-cache.sh (Apache-2.0).
set -euo pipefail
root="${DSSMM_SUPERFW_ROOT:-$(cd "$(dirname "$0")/../third_party/dssmm/superfw" && pwd)}"
# This replay targets the 8.5.0 kernel source; the pinned Build769 checkout
# does not carry the direct-save cache fixture.
if [[ ! -f "$root/tests/directsave-cache-test.c" ]]; then
  echo "SKIP: direct-save cache replay targets the 8.5.0 kernel source (fixture missing)"
  exit 0
fi
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

for board in sd lite chis; do
  board_flags=()
  case "$board" in
    lite) board_flags+=(-DSUPERCARD_LITE_IO) ;;
    chis) board_flags+=(-DSUPERCHIS_IO) ;;
  esac

  gcc -O1 -g -Wall -Wextra -Werror -fshort-enums "${board_flags[@]}" \
    -ffunction-sections -fdata-sections -fsanitize=address,undefined \
    -fno-pie -no-pie -I "$root" -I "$root/src" \
    "$root/tests/directsave-cache-test.c" "$root/src/save.c" \
    "$root/src/directsave_emu.c" "$root/src/nanoprintf.c" \
    -Wl,--gc-sections -o "$tmp/save-transfer-test-$board"
  "$tmp/save-transfer-test-$board"
done
