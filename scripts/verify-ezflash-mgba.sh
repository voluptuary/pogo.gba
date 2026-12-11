#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

root="harnesses/third_party/dssmm"
repo_pin=37c9e069c1f44c2d53ea633fa1bdcf97e788dcd4
profile_filter="${EZFLASH_PROFILE:-}"
matched=0
restore_needed=0
restore_checkout() {
  if [[ "$restore_needed" == 1 ]]; then
    git -C "$root" checkout "$repo_pin" >/dev/null 2>&1 || true
  fi
}
trap restore_checkout EXIT

if [[ -n "${DEVKITPRO:-}" && -f "$DEVKITPRO/devkitarm.sh" ]]; then
  source "$DEVKITPRO/devkitarm.sh"
elif [[ -f work/offline/devkitpro/devkitarm.sh ]]; then
  source work/offline/devkitpro/devkitarm.sh
elif [[ -f /opt/devkitpro/devkitarm.sh ]]; then
  source /opt/devkitpro/devkitarm.sh
elif [[ -f /etc/profile.d/devkit-env.sh ]]; then
  source /etc/profile.d/devkit-env.sh
fi
: "${DEVKITARM:?devkitARM environment is not configured; follow WORKSPACE.md}"
if [[ -z "${PLUGIN_GBA:-}" ]]; then
  bash scripts/build-plugin.sh
fi
cmake -S harnesses -B build/harness-cmake -G Ninja
cmake --build build/harness-cmake --target ezflash-mgba-runner -j2

while IFS='|' read -r tag lane kernel_rel kernel_env bundled; do
  [[ -n "$tag" ]] || continue
  if [[ -n "$profile_filter" && "$lane" != "$profile_filter" ]]; then
    continue
  fi
  matched=1
  kernel="${!kernel_env:-}"
  if [[ -z "$kernel" && "${EZFLASH_SOURCE_BUILD:-0}" != 1 ]]; then
    kernel="vendor/offline/kernels/$bundled"
  fi
  if [[ -n "$kernel" ]]; then
    kernel_source="bundled-release"
    [[ -z "${!kernel_env:-}" ]] || kernel_source="local-binary-override"
    echo "profile=$lane kernel_source=$kernel_source kernel=$kernel"
  else
    restore_needed=1
    git -C "$root" checkout "$tag"
    if [[ -f "$root/$lane/scripts/test-native-launch-mgba.sh" ]]; then
      bash "$root/$lane/scripts/test-native-launch-mgba.sh"
    else
      echo "profile=$lane native-launch-fixture=UNAVAILABLE in pinned source revision"
    fi
    kernel_source="pinned-source-build"
    make -C "$root/$lane" clean
    make -C "$root/$lane" -j2
    kernel="$root/$lane/$kernel_rel"
  fi
  image="work/ez-${lane}-sd.img"
  capture="work/ez-${lane}-300.ppm"
  test -s "$kernel"
  bash scripts/make-sd-image.sh "$image" 64
  fsck.fat -n "$image" >/dev/null
  build/harness-cmake/ezflash-mgba-runner "$kernel" 300 "$image" "$capture" |
    awk '/^profile_kernel=/ && /[[:space:]]failures=0([[:space:]]|$)/ && /[[:space:]]commands=[1-9]/ {ok=1} {print} END {exit !ok}'

  kernel_hash="$(sha256sum "$kernel" | awk '{print $1}')"
  plugin_name="${PLUGIN_NAME:-a26}"
  plugin_hash="$(mtype -i "$image" "::SYSTEM/PLUG/${plugin_name}.gba" | sha256sum | awk '{print $1}')"
  rom_source="${PLUGIN_ROM:-test-roms/flappy.a26}"
  rom_name="${PLUGIN_ROM_NAME:-$(basename "$rom_source")}"
  rom_hash="$(mtype -i "$image" "::ROMS/$rom_name" | sha256sum | awk '{print $1}')"
  if mdir -i "$image" ::SYSTEM/KERNELS >/dev/null 2>&1; then
    echo "unexpected SYSTEM/KERNELS content in standard harness image" >&2
    exit 1
  fi
  expected_plugin_hash="${EXPECTED_PLUGIN_SHA256:-$(sha256sum "${PLUGIN_GBA:-${PLUGIN_SOURCE_DIR:-2600gba}/prototype.gba}" | awk '{print $1}')}"
  test "$plugin_hash" = "$expected_plugin_hash"
  test "$rom_hash" = "$(sha256sum "$rom_source" | awk '{print $1}')"
  echo "profile=$lane kernel_source=$kernel_source kernel_sha256=$kernel_hash image_sha256=$(sha256sum "$image" | awk '{print $1}') plugin_sha256=$plugin_hash rom_sha256=$rom_hash"
done <<'PROFILES'
v8.4.1|ezfomegade|ezfomegade.gba|EZ_DE_KERNEL_GBA|ezkernelnew-v8.4.3.bin
v8.4.1-omega-test5|ezfomega|ezfomega.gba|EZ_OMEGA_KERNEL_GBA|ezkernel-v8.4.3-omega.bin
v8.4.1-blue-test5|ezfblue|targets/blue/ezbluekernel-development.gba|EZ_BLUE_KERNEL_GBA|ezbluekernel-v8.4.3-blue.bin
PROFILES

restore_checkout
trap - EXIT
if [[ "$matched" -ne 1 ]]; then
  echo "no EZ profile matched EZFLASH_PROFILE='$profile_filter'" >&2
  exit 2
fi
