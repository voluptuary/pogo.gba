#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

export PLUGIN_NAME="${PLUGIN_NAME:-a26}"
export PLUGIN_SOURCE_DIR="${PLUGIN_SOURCE_DIR:-source/atari2600}"

bash scripts/make-sd-image.sh
fsck.fat -n work/a26-sd.img >/dev/null
mdir -i work/a26-sd.img ::SYSTEM/SAVER >/dev/null
plugin="$(PLUGIN_GBA="$PLUGIN_SOURCE_DIR/prototype.gba" bash scripts/make-sd-image.sh >/dev/null && mtype -i work/a26-sd.img "::SYSTEM/PLUG/${PLUGIN_NAME}.gba" | sha256sum | awk '{print $1}')"
test -n "$plugin"
test "$plugin" = "$(sha256sum "$PLUGIN_SOURCE_DIR/prototype.gba" | awk '{print $1}')"
test "$(mtype -i work/a26-sd.img ::ROMS/flappy.a26 | sha256sum | awk '{print $1}')" = "ad7bc56f0e4ae5938cc06f7cbd9be8a2cc8de715ca4a3eadfb057fd9d260afcb"

python3 -m json.tool harnesses/cards.json >/dev/null
echo "FAT32 image: verified"
echo "Plugin on SD: $plugin"
echo "Flappy on SD: ad7bc56f0e4ae5938cc06f7cbd9be8a2cc8de715ca4a3eadfb057fd9d260afcb"
