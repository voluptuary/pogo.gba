#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
packages="$PWD/vendor/offline/packages"
source_file=$(mktemp)
trap 'rm -f "$source_file"' EXIT
printf 'deb [trusted=yes] file:%s ./\n' "$packages" > "$source_file"

sudo apt-get \
  -o Dir::Etc::sourcelist="$source_file" \
  -o Dir::Etc::sourceparts=- \
  -o Acquire::Languages=none update
sudo apt-get \
  -o Dir::Etc::sourcelist="$source_file" \
  -o Dir::Etc::sourceparts=- \
  --no-install-recommends --yes install \
  build-essential cmake ninja-build pkg-config git python3 python3-pil \
  python3-unicorn lcov mtools dosfstools exfatprogs exfat-fuse fuse3 \
  stella mgba-sdl xvfb xdotool xauth

if ! command -v wine >/dev/null 2>&1; then
  echo "wine not found: the PCEAdvance (SDT) build needs it to run the"
  echo "32-bit ARM SDT executables (on Ubuntu this also needs wine32:i386;"
  echo "wine64 alone cannot run them). Wine is not in the vendored package"
  echo "set, so this one step uses the distribution archive. Skipping it"
  echo "only affects PCEAdvance; all other plugins build without wine."
  sudo dpkg --add-architecture i386 || true
  if sudo apt-get update && sudo apt-get --no-install-recommends --yes install wine; then
    echo "wine installed."
  else
    echo "WARNING: wine install failed (offline?). Install wine + wine32:i386"
    echo "from your distribution before building PCEAdvance."
  fi
fi

echo "Host tools installed from this repository's Ubuntu 24.04 offline package set."
