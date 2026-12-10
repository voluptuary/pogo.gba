#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
packages="$PWD/vendor/offline/packages"
source_file=$(mktemp)
trap 'rm -f "$source_file"' EXIT
printf 'deb [trusted=yes] file:%s ./\n' "$packages" > "$source_file"

# The vendored repo also carries the i386 Wine packages PCEAdvance
# needs (wine32:i386 + libwine:i386; wine64 alone cannot run the
# 32-bit SDT executables). Enable the i386 architecture first so apt
# reads the i386 index entries from the flat local repository.
sudo dpkg --add-architecture i386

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
  stella mgba-sdl xvfb xdotool xauth \
  wine wine32:i386

if ! command -v wine >/dev/null 2>&1; then
  echo "WARNING: wine still not found after the local install. The"
  echo "PCEAdvance (SDT) build needs it (wine + wine32:i386 run the"
  echo "32-bit SDT executables); all other plugins build without wine."
  echo "Last resort uses the distribution archive:"
  if sudo apt-get update && sudo apt-get --no-install-recommends --yes install wine wine32:i386; then
    echo "wine installed from the distribution archive."
  else
    echo "WARNING: wine install failed. Install wine + wine32:i386 before"
    echo "building PCEAdvance."
  fi
fi

echo "Host tools installed from this repository's Ubuntu 24.04 offline package set."
