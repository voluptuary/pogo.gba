#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

pocketnes="${POCKETNES_PLUGIN_GBA:-pocketnes/pocketnes.gba}"
snailmaze="${SNAILMAZE_ROM:-work/retrobrews-nes-games/snailmaze.nes}"
base_image="${SIX_PROFILE_BASE_IMAGE:-work/six-profile-exfat.img}"
run_image="${SIX_PROFILE_RUN_IMAGE:-work/six-profile-run.img}"
results="${SIX_PROFILE_RESULTS:-work/six-profile-results}"
image_mib="${SIX_PROFILE_IMAGE_MIB:-4096}"
frames="${SIX_PROFILE_FRAMES:-3200}"
include_control="${SIX_PROFILE_INCLUDE_CONTROL:-1}"

# Kernels/firmware are runner inputs, never SD contents. Defaults are the
# bundled release assets; overrides can select historical or source builds.
kernels=vendor/offline/kernels
ez_de_kernel="${EZ_DE_KERNEL_GBA:-$kernels/ezkernelnew-v8.5.0.bin}"
ez_omega_kernel="${EZ_OMEGA_KERNEL_GBA:-$kernels/ezkernel-v8.5.0-omega.bin}"
ez_blue_kernel="${EZ_BLUE_KERNEL_GBA:-$kernels/ezbluekernel-v8.5.0-blue.bin}"
superfw_sd="${SUPERFW_SD_FW:-$kernels/superfw-sd-v8.5.0-superfw.fw}"
superfw_lite="${SUPERFW_LITE_FW:-$kernels/superfw-lite-v8.5.0-superfw.fw}"
superfw_chis="${SUPERFW_CHIS_FW:-$kernels/superfw-chis-v8.5.0-superfw.fw}"

case "$include_control" in
  1)
    export CONTROL_PLUGIN_GBA="${CONTROL_PLUGIN_GBA:-$pocketnes}"
    export CONTROL_PLUGIN_EXT="${CONTROL_PLUGIN_EXT:-nes}"
    export CONTROL_ROM="${CONTROL_ROM:-$snailmaze}"
    export CONTROL_ROM_NAME="${CONTROL_ROM_NAME:-snailmaze.nes}"
    for input in "$CONTROL_PLUGIN_GBA" "$CONTROL_ROM"; do
      if [[ ! -s "$input" ]]; then
        echo "missing shared control input: $input" >&2
        exit 2
      fi
    done
    ;;
  0)
    unset CONTROL_PLUGIN_GBA CONTROL_PLUGIN_EXT CONTROL_ROM CONTROL_ROM_NAME
    ;;
  *)
    echo "SIX_PROFILE_INCLUDE_CONTROL must be 0 or 1" >&2
    exit 2
    ;;
esac
cmake -S harnesses -B build/harness-cmake -G Ninja >/dev/null
cmake --build build/harness-cmake --target ezflash-mgba-runner supercard-mgba-runner -j2 >/dev/null
for runner in build/harness-cmake/ezflash-mgba-runner build/harness-cmake/supercard-mgba-runner; do
  if [[ ! -x "$runner" ]]; then
    echo "missing runner: $runner (build the documented harness targets first)" >&2
    exit 2
  fi
done

bash scripts/make-sd-image.sh "$base_image" "$image_mib" exfat
fsck.exfat -n "$base_image"
base_hash="$(sha256sum "$base_image" | awk '{print $1}')"
mkdir -p "$results"

run_profile() {
  local id="$1" board="$2" kernel="$3" kind="$4" events="$5"
  local log="$results/$id.log" capture="$results/$id.ppm" before after
  test -s "$kernel"
  cp "$base_image" "$run_image"
  before="$(sha256sum "$run_image" | awk '{print $1}')"
  test "$before" = "$base_hash"
  fsck.exfat -n "$run_image" >/dev/null
  local -a run_args=("$kernel" "$frames" "$run_image" "$capture")
  [[ -z "$events" ]] || run_args+=("$events")
  if [[ "$kind" == ez ]]; then
    POGO_EZ_TRACE_PC=1 build/harness-cmake/ezflash-mgba-runner \
      "${run_args[@]}" >"$log" || true
    awk '/^profile_kernel=/ && /[[:space:]]failures=0([[:space:]]|$)/ && /[[:space:]]commands=[1-9]/ && /[[:space:]]blocks_read=[1-9]/ && /[[:space:]]psram_reads=[1-9]/ {ok=1} END {exit !ok}' "$log"
  else
    POGO_SUPERCARD_BOARD="$board" build/harness-cmake/supercard-mgba-runner \
      "${run_args[@]}" >"$log" || true
    grep -qE 'region=cartridge' "$log"
    awk '/^sd_protocol / && /decoded_commands=[1-9]/ && /block_loads=[1-9]/ && /load_failures=0([[:space:]]|$)/ {ok=1} END {exit !ok}' "$log"
    grep -qE 'write_failures=0' "$log"
  fi
  fsck.exfat -n "$run_image" >/dev/null
  after="$(sha256sum "$run_image" | awk '{print $1}')"
  printf 'profile=%s kernel_sha256=%s baseline_image_sha256=%s post_run_image_sha256=%s log=%s capture=%s\n' \
    "$id" "$(sha256sum "$kernel" | awk '{print $1}')" "$before" "$after" "$log" "$capture"
}

ez_events="${SIX_PROFILE_EZ_EVENTS-350-360:0x80,380-390:0x1,450-470:0x1,550-580:0x1}"
sc_events="${SIX_PROFILE_SUPERCARD_EVENTS-600:0x1,1200:0x1,1800:0x80,1900:0x1,2200-2210:0x1}"
run_profile ezfomegade ezfomegade "$ez_de_kernel" ez "$ez_events"
run_profile ezfomega ezfomega "$ez_omega_kernel" ez "$ez_events"
run_profile ezfblue ezfblue "$ez_blue_kernel" ez "$ez_events"
run_profile supercard-sd sd "$superfw_sd" supercard "$sc_events"
run_profile supercard-lite lite "$superfw_lite" supercard "$sc_events"
run_profile supercard-chis chis "$superfw_chis" supercard "$sc_events"

echo "PASS: the same pristine exFAT image hash was restored before all six matching kernel/model runs."
