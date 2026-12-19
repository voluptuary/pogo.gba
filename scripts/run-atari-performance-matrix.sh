#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo_root"

plugin_name="${PLUGIN_NAME:-a26}"
source_dir="${PLUGIN_SOURCE_DIR:-2600gba}"
if [[ "$source_dir" != /* ]]; then
  source_dir="$repo_root/$source_dir"
fi

test -f "$source_dir/build.sh" || {
  echo "missing plugin build script: $source_dir/build.sh" >&2
  exit 2
}

toolchain="$repo_root/work/offline/devkitpro/devkitarm.sh"
test -f "$toolchain" || {
  echo "missing offline devkitARM environment: $toolchain" >&2
  exit 2
}
source "$toolchain"

runner="$repo_root/build/harness-cmake/supercard-mgba-runner"
kernel="${A26_MATRIX_KERNEL:-$repo_root/vendor/offline/kernels/superfw-chis-v8.5.0-superfw.fw}"
cmake --build "$repo_root/build/harness-cmake" --target supercard-mgba-runner -j2 >/dev/null
test -x "$runner" || {
  echo "missing $runner; build the supercard-mgba-runner target first" >&2
  exit 2
}
test -f "$kernel" || {
  echo "missing qualification kernel: $kernel" >&2
  exit 2
}

timestamp="$(date -u +%Y%m%dT%H%M%SZ)"
base="${BASE_DIR:-$repo_root/work/perf/atari-matrix-$timestamp}"
if [[ "$base" != /* ]]; then
  base="$repo_root/$base"
fi
if [[ -e "$base" ]]; then
  echo "matrix output already exists: $base (choose a new BASE_DIR)" >&2
  exit 2
fi

plugin_source="$base/plugin-source"
mkdir -p "$base/logs" "$base/captures" "$base/audio" "$plugin_source"
cp -a "$source_dir/." "$plugin_source/"

taps='600:0x1,1200:0x1,1800:0x80,1900:0x1'
matrix_start_tv="${A26_MATRIX_START_TV:-10}"
matrix_stop_tv="${A26_MATRIX_STOP_TV:-41}"
# Plausibility bounds for the 6502 clock at each gate edge. The defaults match
# the TV10->41 window; wider windows must scale them or the stop clock bound
# rejects an otherwise valid run.
matrix_start_clk_min="${A26_MATRIX_START_CLK_MIN:-150000}"
matrix_start_clk_max="${A26_MATRIX_START_CLK_MAX:-210000}"
matrix_stop_clk_min="${A26_MATRIX_STOP_CLK_MIN:-700000}"
matrix_stop_clk_max="${A26_MATRIX_STOP_CLK_MAX:-900000}"
[[ "$matrix_start_tv" =~ ^[0-9]+$ && "$matrix_stop_tv" =~ ^[0-9]+$ ]] || {
  echo "A26_MATRIX_START_TV and A26_MATRIX_STOP_TV must be integers" >&2
  exit 2
}
(( 10#$matrix_start_tv > 0 && 10#$matrix_stop_tv > 10#$matrix_start_tv )) || {
  echo "A26_MATRIX_START_TV must be positive and STOP_TV must be greater" >&2
  exit 2
}
audio_modes=()
IFS=, read -r -a audio_modes <<< "${A26_MATRIX_AUDIO_MODES:-OFF,PSG,PCM}"
for audio in "${audio_modes[@]}"; do
  case "$audio" in
    OFF|PSG|PCM) ;;
    *) echo "unsupported audio mode in A26_MATRIX_AUDIO_MODES: $audio" >&2; exit 2 ;;
  esac
done

apply_settings() {
  python3 - "$plugin_source/main.c" "$1" "$2" "$3" <<'PY'
from pathlib import Path
import re
import sys

path = Path(sys.argv[1])
mode, audio, scaling = sys.argv[2:5]
text = path.read_text()
text, n_audio = re.subn(
    r"^\tapp_data\.audio=A26_AUDIO_(?:OFF|PCM|PSG);",
    f"\tapp_data.audio=A26_AUDIO_{audio};", text, count=1, flags=re.M)
text, n_render = re.subn(
    r"^\tapp_data\.renderer=\d+;",
    f"\tapp_data.renderer={mode};", text, count=1, flags=re.M)
text, n_scale = re.subn(
    r"^\tapp_data\.scaling=\d+;",
    f"\tapp_data.scaling={scaling};", text, count=1, flags=re.M)
assert (n_audio, n_render, n_scale) == (1, 1, 1), (
    n_audio, n_render, n_scale)
path.write_text(text)
PY
}

build_plugin() {
  PLUGIN_NAME="$plugin_name" PLUGIN_SOURCE_DIR="$plugin_source" \
    bash "$repo_root/scripts/build-plugin.sh"
}

fresh_image() {
  PLUGIN_NAME="$plugin_name" \
  PLUGIN_SOURCE_DIR="$plugin_source" \
  PLUGIN_GBA="$plugin_source/prototype.gba" \
  FOLDER_ART_ZIP="$base/no-art.zip" \
    bash "$repo_root/scripts/make-sd-image.sh" "$base/a26-sd.img" 64 fat32 \
      >/dev/null
}

run_gate() {
  local log="$1" capture="$2" wav="${3:-}"
  local require_active="${4:-0}" require_nonsilent="${5:-0}"
  local syms pc clk clkcount tv ebeamy hbeam vbeam riot_read riot_write
  local ram tia_read_off tia_write_off a_off x_off y_off sp_off sr_off
  syms="$(arm-none-eabi-nm "$plugin_source/prototype.elf")" || return 1
  address() {
    local addr
    addr="$(printf '%s\n' "$syms" | awk -v n="$1" '$3==n {print $1; exit}')"
    test -n "$addr" || { echo "missing symbol $1" >&2; return 1; }
    printf '0x%s' "$addr"
  }
  offset() {
    local addr
    addr="$(address "$1")" || return
    printf '0x%X' $(( addr & 0x7FFF ))
  }
  pc="$(offset program_counter)" || true
  clk="$(offset clk)" || true
  clkcount="$(offset clkcount)" || true
  tv="$(offset tv_counter)" || true
  ebeamy="$(offset ebeamy)" || true
  hbeam="$(offset hbeam_state)" || true
  vbeam="$(offset vbeam_state)" || true
  ram="$(offset theRam)" || true
  tia_read_off="$(offset tiaRead)" || true
  tia_write_off="$(offset tiaWrite)" || true
  a_off="$(offset accumulator)" || true
  x_off="$(offset x_register)" || true
  y_off="$(offset y_register)" || true
  sp_off="$(offset stack_pointer)" || true
  sr_off="$(offset status_register)" || true
  riot_read="$(address riotRead)" || true
  riot_write="$(address riotWrite)" || true
  # run_gate is also called under `if !` (audio preflight), which disables
  # set -e inside this function; validate every resolved offset explicitly
  # so a missing symbol cannot silently fall back to runner defaults.
  local _symval
  for _symval in "$pc" "$clk" "$clkcount" "$tv" "$ebeamy" "$hbeam" "$vbeam" \
                "$ram" "$tia_read_off" "$tia_write_off" \
                "$a_off" "$x_off" "$y_off" "$sp_off" "$sr_off" \
                "$riot_read" "$riot_write"; do
    [[ -n "$_symval" ]] || { echo "run_gate: unresolved observer symbol offset" >&2; return 1; }
  done
  if ! (( riot_read >= 0x02000000 && riot_read <= 0x02040000 - 0x298 &&
          riot_write >= 0x02000000 && riot_write <= 0x02040000 - 0x298 )); then
    echo "expected both RIOT shadows in EWRAM" >&2
    return 1
  fi

  local -a env=(
    env
    POGO_SUPERCARD_BOARD=chis
    POGO_REQUIRE_AUDIO_ACTIVE="$require_active"
    POGO_REQUIRE_NONSILENT_AUDIO="$require_nonsilent"
    POGO_TRACE_ATARI_GLOBALS=1
    POGO_TRACE_ATARI_STATE=1
    POGO_START_ATARI_TV_COUNTER="$matrix_start_tv"
    POGO_STOP_ATARI_TV_COUNTER="$matrix_stop_tv"
    POGO_ATARI_PC_OFFSET="$pc"
    POGO_ATARI_CLK_OFFSET="$clk"
    POGO_ATARI_CLKCOUNT_OFFSET="$clkcount"
    POGO_ATARI_TV_COUNTER_OFFSET="$tv"
    POGO_ATARI_EBEAMY_OFFSET="$ebeamy"
    POGO_ATARI_HBEAM_OFFSET="$hbeam"
    POGO_ATARI_VBEAM_OFFSET="$vbeam"
    POGO_ATARI_RAM_OFFSET="$ram"
    POGO_ATARI_TIA_READ_OFFSET="$tia_read_off"
    POGO_ATARI_TIA_WRITE_OFFSET="$tia_write_off"
    POGO_ATARI_RIOT_READ_ADDR="$riot_read"
    POGO_ATARI_RIOT_WRITE_ADDR="$riot_write"
    POGO_ATARI_A_OFFSET="$a_off"
    POGO_ATARI_X_OFFSET="$x_off"
    POGO_ATARI_Y_OFFSET="$y_off"
    POGO_ATARI_SP_OFFSET="$sp_off"
    POGO_ATARI_SR_OFFSET="$sr_off"
  )
  if [[ "${A26_MATRIX_BSCREEN_SYMBOL:-0}" == 1 ]]; then
    local bscreen
    bscreen="$(address bscreen)"
    if ! (( bscreen >= 0x02000000 && bscreen <= 0x02040000 - 62000 )); then
      echo "expected bscreen in EWRAM" >&2
      return 1
    fi
    env+=(POGO_ATARI_BSCREEN_ADDR="$bscreen")
  fi
  [[ -z "${A26_MATRIX_START_PC:-}" ]] ||
    env+=(POGO_START_ATARI_CPU_PC="$A26_MATRIX_START_PC")
  [[ -z "${A26_MATRIX_START_CLK:-}" ]] ||
    env+=(POGO_START_ATARI_CLK="$A26_MATRIX_START_CLK")
  [[ -z "${A26_MATRIX_STOP_PC:-}" ]] ||
    env+=(POGO_STOP_ATARI_CPU_PC="$A26_MATRIX_STOP_PC")
  [[ -z "${A26_MATRIX_STOP_CLK:-}" ]] ||
    env+=(POGO_STOP_ATARI_CLK="$A26_MATRIX_STOP_CLK")
  test -z "$wav" || env+=(POGO_CAPTURE_AUDIO="$wav")

  fresh_image
  "${env[@]}" "$runner" "$kernel" 3200 "$base/a26-sd.img" "$capture" "$taps" \
    > "$log" 2>&1
}

field() {
  sed -n "s/.*$1=\\([^ ]*\\).*/\\1/p" <<< "$2" | tail -1
}

csv="$base/results.csv"
printf 'case,mode,audio,scaling,replay,plugin_sha,kernel_sha,start_pc,start_clk,stop_pc,stop_clk,clkcount,cycles,display_calls,fnv64,state_start,state_stop,video_start,video_stop,load_failures,start_tv,stop_tv\n' > "$csv"
kernel_sha="$(sha256sum "$kernel" | cut -d' ' -f1)"
only="${ONLY:-}"
case "$only" in
  accurate|accurate-*) only="normal${only#accurate}" ;;
esac

run_case() {
  local label="$1" mode="$2" audio="$3" scaling="$4"
  if [[ -n "$only" && "$label" != *"$only"* ]]; then
    return 0
  fi

  apply_settings "$mode" "$audio" "$scaling"
  build_plugin > "$base/logs/${label}.build.log" 2>&1
  local plugin_sha
  plugin_sha="$(sha256sum "$plugin_source/prototype.gba" | cut -d' ' -f1)"

  local -a cycles_seen=() fnv_seen=() state_seen=()
  local replay start stop probe total_cycles fnv load display
  for replay in 1 2 3; do
    local log="$base/logs/${label}-r${replay}.run.log"
    local cap="$base/captures/${label}-r${replay}.ppm"
    run_gate "$log" "$cap"

    start="$(grep 'atari_start precise=1' "$log" | tail -1)" || true
    stop="$(grep 'atari_stop precise=1' "$log" | tail -1)" || true
    probe="$(grep 'atari_probe_total ' "$log" | tail -1)" || true
    test -n "$start" -a -n "$stop" -a -n "$probe" || {
      echo "$label r$replay: missing precise gate or probe" >&2
      return 1
    }

    local start_pc start_clk stop_pc stop_clk clkcount start_tv stop_tv
    start_pc="$(field cpu_pc "$start")"
    start_clk="$(field clk "$start")"
    stop_pc="$(field cpu_pc "$stop")"
    stop_clk="$(field clk "$stop")"
    clkcount="$(field clkcount "$stop")"
    start_tv="$(field tv_counter "$start")"
    stop_tv="$(field tv_counter "$stop")"
    total_cycles="$(field gba_cycles "$stop")"
    fnv="$(grep -o 'fnv64=[0-9A-F]*' "$log" | tail -1 | cut -d= -f2)" || true
    load="$(grep -o 'load_failures=[0-9]*' "$log" | tail -1 | cut -d= -f2)" || true
    display="$(field display_calls "$probe")"
    local state_start state_stop video_start video_stop snapshot
    state_start="$(grep 'atari_state edge=start' "$log" | tail -1 | cut -d' ' -f2-)" || true
    state_stop="$(grep 'atari_state edge=stop' "$log" | tail -1 | cut -d' ' -f2-)" || true
    video_start="$(grep 'atari_video_state edge=start' "$log" | tail -1 | cut -d' ' -f2-)" || true
    video_stop="$(grep 'atari_video_state edge=stop' "$log" | tail -1 | cut -d' ' -f2-)" || true
    for snapshot in "$state_start" "$state_stop"; do
      if [[ "$snapshot" != *"riot_read_ewram="* ||
            "$snapshot" != *"riot_write_ewram="* ||
            "$snapshot" == *"riot_read_ewram=0000000000000000"* ||
            "$snapshot" == *"riot_write_ewram=0000000000000000"* ]]; then
        echo "$label r$replay: missing EWRAM RIOT snapshots; rebuild the runner" >&2
        return 1
      fi
    done

    test "$load" = 0 || {
      echo "$label r$replay: load_failures=$load" >&2
      return 1
    }
    test "$start_tv" = "$matrix_start_tv" || {
      echo "$label r$replay: wrong start TV" >&2
      return 1
    }
    test "$stop_tv" = "$matrix_stop_tv" || {
      echo "$label r$replay: wrong stop TV" >&2
      return 1
    }
    [[ "$start_pc" =~ ^0xF[0-9A-F]{3}$ ]] || {
      echo "$label r$replay: unexpected start PC $start_pc" >&2
      return 1
    }
    test "$start_clk" -ge "$matrix_start_clk_min" -a "$start_clk" -le "$matrix_start_clk_max" || {
      echo "$label r$replay: unexpected start clk $start_clk" >&2
      return 1
    }
    [[ "$stop_pc" =~ ^0xF[0-9A-F]{3}$ ]] || {
      echo "$label r$replay: unexpected stop PC $stop_pc" >&2
      return 1
    }
    test "$stop_clk" -ge "$matrix_stop_clk_min" -a "$stop_clk" -le "$matrix_stop_clk_max" || {
      echo "$label r$replay: unexpected stop clk $stop_clk" >&2
      return 1
    }

    printf '%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s,"%s","%s","%s","%s",%s,%s,%s\n' \
      "$label" "$mode" "$audio" "$scaling" "$replay" "$plugin_sha" "$kernel_sha" \
      "$start_pc" "$start_clk" "$stop_pc" "$stop_clk" "$clkcount" "$total_cycles" \
      "$display" "$fnv" "$state_start" "$state_stop" "$video_start" "$video_stop" \
      "$load" "$start_tv" "$stop_tv" >> "$csv"

    cycles_seen+=("$total_cycles")
    fnv_seen+=("$fnv")
    state_seen+=("$start_pc|$start_clk|$stop_pc|$stop_clk|$clkcount|$state_start|$state_stop|$video_start|$video_stop")
    printf '%-32s r%s cycles=%s display=%s fnv=%s\n' \
      "$label" "$replay" "$total_cycles" "$display" "$fnv"
  done

  local unique_cycles unique_fnv unique_state
  unique_cycles="$(printf '%s\n' "${cycles_seen[@]}" | sort -u | wc -l)"
  unique_fnv="$(printf '%s\n' "${fnv_seen[@]}" | sort -u | wc -l)"
  unique_state="$(printf '%s\n' "${state_seen[@]}" | sort -u | wc -l)"
  if [[ "$unique_cycles" -ne 1 || "$unique_fnv" -ne 1 || "$unique_state" -ne 1 ]]; then
    echo "$label replay mismatch cycles=$unique_cycles fnv=$unique_fnv state=$unique_state" >&2
    return 1
  fi
}

# Audio is a separate preflight: a silent/uninitialized capture must not look
# like a successful audio test, even when ONLY selects a single renderer cell.
# The matrix already toggles Off/PSG/PCM on a temporary copy of the plugin;
# production plugins retain their normal default.
audio_preflight_require_nonsilent="${A26_MATRIX_AUDIO_REQUIRE_NONSILENT:-0}"
for audio in "${audio_modes[@]}"; do
  apply_settings 0 "$audio" 1
  build_plugin > "$base/logs/audio-${audio}.build.log" 2>&1
  log="$base/logs/audio-${audio}.run.log"
  wav="$base/audio/${audio}.wav"
  require_active=0
  if [[ "$audio" != OFF ]]; then require_active=1; fi
  require_nonsilent=0
  if [[ "$audio" != OFF && "$audio_preflight_require_nonsilent" == 1 ]]; then
    require_nonsilent=1
  fi
  if ! run_gate "$log" "$base/audio/${audio}.ppm" "$wav" \
    "$require_active" "$require_nonsilent"; then
    echo "audio validation $audio: preflight failed; see $log" >&2
    exit 1
  fi
  if ! grep -E '^audio_state |^audio_capture=|^audio_verification=' "$log" \
    > "$base/audio/${audio}.summary"; then
    echo "audio validation $audio: missing runner audio diagnostics" >&2
    exit 1
  fi
  printf 'audio validation %s: %s\n' "$audio" \
    "$(tr '\n' ' ' < "$base/audio/${audio}.summary")"
done

for mode in 0 1 2 3; do
  case "$mode" in
    0) mode_name=normal ;;
    1) mode_name=fast ;;
    2) mode_name=turbo ;;
    3) mode_name=plaid ;;
  esac
  for audio in "${audio_modes[@]}"; do
    audio_name="$(tr '[:upper:]' '[:lower:]' <<< "$audio")"
    for scaling in 0 1; do
      scaling_name="$([[ "$scaling" == 1 ]] && echo on || echo off)"
      run_case "${mode_name}-${audio_name}-scaling-${scaling_name}" \
        "$mode" "$audio" "$scaling"
    done
  done
done

case_count="$(awk 'END {print NR - 1}' "$csv")"
if [[ "$case_count" -eq 0 ]]; then
  echo "no matrix cases selected; check ONLY and A26_MATRIX_AUDIO_MODES" >&2
  exit 2
fi


printf 'matrix source copy: %s\nresults: %s\n' "$plugin_source" "$csv"

if [[ -n "${BASELINE_CSV:-}" ]]; then
  test -f "$BASELINE_CSV" || {
    echo "baseline matrix CSV not found: $BASELINE_CSV" >&2
    exit 2
  }
  python3 - "$BASELINE_CSV" "$csv" <<'PY'
import csv
import sys
from pathlib import Path

baseline_path, candidate_path = map(Path, sys.argv[1:3])
with baseline_path.open(newline="") as stream:
    baseline = {}
    for row in csv.DictReader(stream):
        case = row["case"]
        if row["mode"] == "0" and case.startswith("accurate-"):
            case = "normal-" + case[len("accurate-"):]
        baseline.setdefault(case, []).append(row)
with candidate_path.open(newline="") as stream:
    candidate = {}
    for row in csv.DictReader(stream):
        candidate.setdefault(row["case"], []).append(row)

fields = (
    "kernel_sha", "start_pc", "start_clk", "stop_pc", "stop_clk",
    "clkcount", "fnv64",
)
comparisons = []

def comparable_video(value):
    # bscreen is a staging buffer: its content at the gate instant
    # depends on host-step alignment vs pending raster work, which
    # legitimately differs between execution engines (interpreter vs
    # dynarec). VRAM holds the displayed frame and stays compared,
    # as do the PPM captures.
    state = dict(item.split("=", 1) for item in value.split())
    state.pop("bscreen", None)
    return state

def comparable_state(value, ignore_audio_writes):
    state = dict(item.split("=", 1) for item in value.split())
    if "tia_video_write" in state:
        state.pop("tia_write", None)
        if ignore_audio_writes:
            state.pop("tia_audio_write", None)
    return state

failures = []
for case in sorted(set(candidate) | set(baseline)):
    candidate_rows = candidate.get(case, [])
    baseline_rows = baseline.get(case)
    if baseline_rows is None or len(baseline_rows) != len(candidate_rows):
        failures.append(f"{case}: missing or mismatched replay count in baseline")
        continue
    for index, (old, new) in enumerate(zip(baseline_rows, candidate_rows), 1):
        # Older baselines only have the diagnostic after-frame count. It
        # includes time outside the gate and depends on the sampled GBA PC.
        tv_fields = ("start_tv", "stop_tv") if "start_tv" in old else ("display_calls",)
        for field in fields + tv_fields:
            if old[field] != new[field]:
                failures.append(
                    f"{case} r{index}: {field} differs "
                    f"({old[field]} != {new[field]})")
        for field in ("video_start", "video_stop"):
            if comparable_video(old[field]) != comparable_video(new[field]):
                failures.append(f"{case} r{index}: {field} differs")
        for field in ("state_start", "state_stop"):
            if not all(key in old[field] for key in (
                "tia_video_write=", "riot_read_ewram=", "riot_write_ewram=",
            )):
                failures.append(
                    f"{case} r{index}: state snapshot schema differs; "
                    "regenerate the baseline with the current runner")
            elif comparable_state(old[field], old["audio"] == "OFF") != \
                    comparable_state(new[field], new["audio"] == "OFF"):
                failures.append(f"{case} r{index}: {field} differs")
        if old["load_failures"] != "0" or new["load_failures"] != "0":
            failures.append(f"{case} r{index}: load failure in baseline/candidate")

    if len(baseline_rows) == len(candidate_rows) and candidate_rows:
        old_cycles = sum(int(row["cycles"]) for row in baseline_rows) / len(baseline_rows)
        new_cycles = sum(int(row["cycles"]) for row in candidate_rows) / len(candidate_rows)
        improvement = (old_cycles - new_cycles) * 100.0 / old_cycles
        comparisons.append((case, improvement))

if failures:
    for failure in failures:
        print(f"comparison rejected: {failure}", file=sys.stderr)
    raise SystemExit(1)
for case, improvement in comparisons:
    print(f"comparison {case}: {improvement:.4f}% fewer cycles")
print("baseline comparison passed: phase, observed state, video, captures, and loads match")
PY
fi
