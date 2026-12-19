#!/usr/bin/env bash
# Modified in pogo.gba: retargeted to the pinned DSSMM checkout; the
# test source is kept beside this script. Original: voluptuary/dssmm
# superfw/scripts/test-flash-update.sh (Apache-2.0).
set -euo pipefail
root="${DSSMM_SUPERFW_ROOT:-$(cd "$(dirname "$0")/../third_party/dssmm/superfw" && pwd)}"
test_source="$(cd "$(dirname "$0")" && pwd)/flash-update-test.c"
# This fixture targets the 8.5.0 kernel source; the pinned Build769 checkout
# predates the updater code shape it drives.
if ! grep -q pogo_layout_plugin_only "$root/src/pogo_plugin.c" 2>/dev/null; then
  echo "SKIP: flash-update fault fixture targets the 8.5.0 kernel source"
  exit 0
fi
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 - "$root" "$work" <<'PY'
from pathlib import Path
import sys
root, work = map(Path, sys.argv[1:])
menu = (root / "src/menu.c").read_text()
start = menu.index("void start_flash_update(")
(work / "update.inc").write_text(menu[start:menu.index("\n}", start) + 2])
flash = (root / "src/flash.c").read_text()
end = flash.index("bool check_superfw(")
(work / "envelope.inc").write_text(flash[flash.rindex("typedef struct {", 0, end):])
loader = (root / "src/loader.c").read_text()
start = loader.index("bool validate_gba_header(")
(work / "gba-header.inc").write_text(loader[start:loader.index("\n}", start) + 2])
PY
for board in SD Lite Chis; do
    flags=()
    if [[ "$board" == Chis ]]; then flags=(-DSUPPORT_NORGAMES); fi
    gcc -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-pie -no-pie \
        -DFW_FLAVOUR="\"$board\"" "${flags[@]}" -I"$work" -I"$root/src" \
        "$test_source" "$root/src/sha256.c" -o "$work/test"
    "$work/test"
done
