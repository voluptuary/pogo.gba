#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

out="${1:-work/plugin-sd.img}"
size_mb="${2:-64}"
filesystem="${3:-fat32}"
PLUGIN_NAME="${PLUGIN_NAME:-a26}"
plugin="${PLUGIN_GBA:-${PLUGIN_SOURCE_DIR:-2600gba}/prototype.gba}"
rom="${PLUGIN_ROM:-}"
if [[ -z "$rom" && "${PLUGIN_NAME,,}" == a26 ]]; then
  rom=test-roms/flappy.a26
fi
: "${rom:?set PLUGIN_ROM to the test ROM for this plugin}"
rom_name="${PLUGIN_ROM_NAME:-$(basename "$rom")}"
rom_ext="${rom_name##*.}"
if [[ ! "$PLUGIN_NAME" =~ ^[A-Za-z0-9_-]{1,16}$ ||
      "$rom_name" == */* || "$rom_name" == *\\* || "$rom_name" == .* ||
      "$rom_name" != *.* || "${rom_ext,,}" != "${PLUGIN_NAME,,}" ]]; then
  echo "invalid plugin extension or ROM filename (ROM suffix must match PLUGIN_NAME)" >&2
  exit 2
fi
test -r "$plugin" -a -r "$rom" || {
  echo "missing plugin or test ROM: $plugin / $rom" >&2
  exit 2
}
if [[ -n "${CONTROL_PLUGIN_EXT:-}" && "${CONTROL_PLUGIN_EXT,,}" == "${PLUGIN_NAME,,}" ]]; then
  echo "control extension would overwrite the primary plugin" >&2
  exit 2
fi
if [[ ! "$size_mb" =~ ^[0-9]+$ || "10#$size_mb" -lt 1 ]]; then
  echo "invalid image size (MiB): $size_mb" >&2
  exit 2
fi
if [[ "$out" != /* ]]; then out="$(pwd)/$out"; fi
for _guard in "$plugin" "$rom" "${CONTROL_PLUGIN_GBA:-}" "${CONTROL_ROM:-}" "${EZ_THEME_STYLE_BIN:-}"; do
  [[ -n "$_guard" ]] || continue
  if [[ "$(realpath -m "$out")" == "$(realpath -m "$_guard")" ]]; then
    echo "refusing to overwrite input file with SD image: $out" >&2
    exit 2
  fi
done
mkdir -p "$(dirname "$out")"

rm -f "$out"
truncate -s "$((10#$size_mb * 1024 * 1024))" "$out"
if [[ "$filesystem" == fat32 ]]; then
  command -v mkfs.vfat >/dev/null
  command -v mcopy >/dev/null
  mkfs.vfat -F 32 -n POGOTEST "$out" >/dev/null
  export MTOOLS_SKIP_CHECK=1
  image_mkdir() { mmd -i "$out" "::$1"; }
  image_copy() { mcopy -i "$out" "$1" "::$2"; }
elif [[ "$filesystem" == exfat ]]; then
  command -v mkfs.exfat >/dev/null
  command -v fsck.exfat >/dev/null
  command -v losetup >/dev/null
  command -v mount.exfat-fuse >/dev/null
  command -v fusermount3 >/dev/null
  mount_dir="$(mktemp -d "${TMPDIR:-/tmp}/pogo-exfat.XXXXXX")"
  loop_dev=""
  cleanup_exfat() {
    if mountpoint -q "$mount_dir"; then sudo umount "$mount_dir" || true; fi
    if [[ -n "$loop_dev" ]]; then sudo losetup -d "$loop_dev" || true; fi
    rmdir "$mount_dir" 2>/dev/null || true
  }
  trap cleanup_exfat EXIT
  mkfs.exfat -L POGOTEST -c 32K "$out" >/dev/null
  loop_dev="$(sudo losetup --find --show "$out")"
  sudo mount.exfat-fuse "$loop_dev" "$mount_dir"
  image_mkdir() { mkdir -p "$mount_dir/$1"; }
  image_copy() { mkdir -p "$mount_dir/$(dirname "$2")"; cp "$1" "$mount_dir/$2"; }
else
  echo "filesystem must be fat32 or exfat" >&2
  exit 2
fi

image_mkdir SYSTEM
image_mkdir SYSTEM/PLUG
image_mkdir SYSTEM/SAVER
image_mkdir ROMS
image_copy "$plugin" "SYSTEM/PLUG/${PLUGIN_NAME}.gba"
image_copy "$rom" "ROMS/$rom_name"
if [[ -n "${EZ_THEME_STYLE_BIN:-}" ]]; then
  if [[ "${EZ_THEME_STYLE_BIN##*.}" != "bin" && "${EZ_THEME_STYLE_BIN##*.}" != "BIN" ]]; then
    echo "EZ_THEME_STYLE_BIN must name a .bin EZ-FLASH theme style" >&2
    exit 2
  fi
  image_mkdir SYSTEM/KERNELS
  image_copy "$EZ_THEME_STYLE_BIN" "SYSTEM/KERNELS/$(basename "$EZ_THEME_STYLE_BIN")"
fi

# Optional DSSMM folder artwork pack (bundled vendor/offline/kernels/dssmm-folder-art-v8.4.3.zip, staged as work/folder-art.zip).
folder_art_zip="${FOLDER_ART_ZIP:-work/folder-art.zip}"
if [[ -f "$folder_art_zip" ]]; then
  if [[ "$filesystem" == exfat ]]; then
    unzip -oq "$folder_art_zip" "SYSTEM/IMGS/*" "SYSTEM/IMGS2/*" "SYSTEM/NAME.TXT" -d "$mount_dir" 2>/dev/null || true
  else
    folder_art_stage="$(mktemp -d "${TMPDIR:-/tmp}/pogo-folder-art.XXXXXX")"
    unzip -oq "$folder_art_zip" "SYSTEM/IMGS/*" "SYSTEM/IMGS2/*" "SYSTEM/NAME.TXT" -d "$folder_art_stage"
    if [[ -d "$folder_art_stage/SYSTEM/IMGS" ]]; then
      (cd "$folder_art_stage" && mcopy -i "$out" -s SYSTEM/IMGS "::SYSTEM/")
    fi
    if [[ -d "$folder_art_stage/SYSTEM/IMGS2" ]]; then
      (cd "$folder_art_stage" && mcopy -i "$out" -s SYSTEM/IMGS2 "::SYSTEM/")
    fi
    if [[ -f "$folder_art_stage/SYSTEM/NAME.TXT" ]]; then
      mcopy -i "$out" "$folder_art_stage/SYSTEM/NAME.TXT" "::SYSTEM/NAME.TXT"
    fi
    rm -rf "$folder_art_stage"
  fi
fi

if [[ -n "${CONTROL_PLUGIN_GBA:-}" || -n "${CONTROL_PLUGIN_EXT:-}" ||
      -n "${CONTROL_ROM:-}" || -n "${CONTROL_ROM_NAME:-}" ]]; then
  : "${CONTROL_PLUGIN_GBA:?set CONTROL_PLUGIN_GBA}"
  : "${CONTROL_PLUGIN_EXT:?set CONTROL_PLUGIN_EXT, for example nes}"
  : "${CONTROL_ROM:?set CONTROL_ROM}"
  : "${CONTROL_ROM_NAME:?set CONTROL_ROM_NAME, for example snailmaze.nes}"
  if [[ ! "$CONTROL_PLUGIN_EXT" =~ ^[A-Za-z0-9_-]{1,16}$ ||
        "$CONTROL_ROM_NAME" == */* || "$CONTROL_ROM_NAME" == *..* ||
        "$CONTROL_ROM_NAME" != *.* ]]; then
    echo "invalid control plugin extension or ROM filename" >&2
    exit 2
  fi
  ext_lower="${CONTROL_PLUGIN_EXT,,}"
  image_copy "$CONTROL_PLUGIN_GBA" "SYSTEM/PLUG/${ext_lower}.gba"
  image_copy "$CONTROL_ROM" "ROMS/${CONTROL_ROM_NAME}"
fi

# Optional extra plugin copies under other extensions (same binary staged
# under several SYSTEM/PLUG names, e.g. an image viewer staged as
# jpg.gba/png.gba/gif.gba/bmp.gba/jpeg.gba so the kernel launches it for
# any of those file types). PLUGIN_ALIASES is a comma-separated list.
if [[ -n "${PLUGIN_ALIASES:-}" ]]; then
  IFS=',' read -ra _plugin_aliases <<< "$PLUGIN_ALIASES"
  for _alias in "${_plugin_aliases[@]}"; do
    if [[ ! "$_alias" =~ ^[A-Za-z0-9_-]{1,16}$ ||
          "${_alias,,}" == "${PLUGIN_NAME,,}" ]]; then
      echo "invalid plugin alias: $_alias" >&2
      exit 2
    fi
    image_copy "$plugin" "SYSTEM/PLUG/${_alias,,}.gba"
  done
fi

sync
if [[ "$filesystem" == exfat ]]; then
  sudo umount "$mount_dir"
  sudo losetup -d "$loop_dev"
  loop_dev=""
  rmdir "$mount_dir"
  trap - EXIT
fi

echo "Created $filesystem SD image: $out"
