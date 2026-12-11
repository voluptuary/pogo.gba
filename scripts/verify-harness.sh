#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

export PLUGIN_NAME="${PLUGIN_NAME:-a26}"
export PLUGIN_SOURCE_DIR="${PLUGIN_SOURCE_DIR:-2600gba}"

image="${PLUGIN_SD_IMAGE:-work/plugin-sd.img}"
plugin_path="${PLUGIN_GBA:-$PLUGIN_SOURCE_DIR/prototype.gba}"
rom_path="${PLUGIN_ROM:-test-roms/flappy.a26}"
rom_name="${PLUGIN_ROM_NAME:-$(basename "$rom_path")}"
bash scripts/make-sd-image.sh "$image"
fsck.fat -n "$image" >/dev/null
mdir -i "$image" ::SYSTEM/SAVER >/dev/null
plugin="$(mtype -i "$image" "::SYSTEM/PLUG/${PLUGIN_NAME}.gba" | sha256sum | awk '{print $1}')"
rom="$(mtype -i "$image" "::ROMS/$rom_name" | sha256sum | awk '{print $1}')"
test "$plugin" = "$(sha256sum "$plugin_path" | awk '{print $1}')"
if [[ -n "${PLUGIN_ROM:-}" ]]; then
  test "$rom" = "$(sha256sum "$rom_path" | awk '{print $1}')"
else
  test "$rom" = "ad7bc56f0e4ae5938cc06f7cbd9be8a2cc8de715ca4a3eadfb057fd9d260afcb"
fi

python3 -m json.tool harnesses/cards.json >/dev/null
echo "FAT32 image: verified"
echo "Plugin on SD: $plugin"
echo "ROM on SD ($rom_name): $rom"
