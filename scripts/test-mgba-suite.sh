#!/usr/bin/env bash
# Run the mGBA test suite (mgba-emu/suite) against the pinned mGBA core and
# compare with the recorded baseline.
#
# This qualifies the emulator, not our plugins or card models: it records how
# much of the GBA CPU/memory/timing behavior the pinned mGBA gets right. Known
# failures are expected (mGBA is not cycle-accurate); the gate fails only when
# a suite result drops below harnesses/mgba-suite-baseline.json.
set -euo pipefail

cd "$(dirname "$0")/.."
source work/offline/devkitpro/devkitarm.sh

suite_src="${MGBA_SUITE_DIR:-work/mgba-suite}"
if [[ ! -f "$suite_src/Makefile" ]]; then
  tarball="$(ls vendor/offline/sources/mgba-suite-*.tar.gz | head -1)"
  mkdir -p work
  tar -xzf "$tarball" -C work
fi
make -C "$suite_src" -j"$(nproc)" >/dev/null

cmake -S harnesses -B build/harness-cmake -G Ninja >/dev/null
cmake --build build/harness-cmake --target mgba-suite-runner -j2 >/dev/null

log=work/mgba-suite.log
build/harness-cmake/mgba-suite-runner "$suite_src/suite.gba" \
  --max-frames "${MGBA_SUITE_FRAMES:-200000}" | tee "$log" || true

python3 - "$log" harnesses/mgba-suite-baseline.json <<'PY'
import json
import re
import sys

log_path, baseline_path = sys.argv[1:]
baseline = json.load(open(baseline_path))
actual = {}
for match in re.finditer(r"^suite (.+?)\s+(\d+)/(\d+)\s+(?:PASS|FAIL)$",
                         open(log_path).read(), re.M):
    actual[match.group(1).strip()] = (int(match.group(2)), int(match.group(3)))
failures = []
for name, (passes, total) in baseline["suites"].items():
    if name not in actual:
        failures.append(f"missing suite: {name}")
        continue
    got_passes, got_total = actual[name]
    if got_total != total:
        failures.append(f"{name}: total {got_total} != baseline {total}")
    elif got_passes < passes:
        failures.append(f"{name}: {got_passes} passes < baseline {passes}")
if failures:
    print("mgba-suite REGRESSION:")
    for failure in failures:
        print(f"  {failure}")
    sys.exit(1)
print(f"mgba-suite: {len(baseline['suites'])} suites at or above baseline "
      f"(pinned suite {baseline['suite_commit'][:8]}, "
      f"mGBA {baseline['mgba_commit'][:8]})")
PY
