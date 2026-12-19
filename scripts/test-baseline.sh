#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

export PLUGIN_NAME="${PLUGIN_NAME:-a26}"
export PLUGIN_SOURCE_DIR="${PLUGIN_SOURCE_DIR:-2600gba}"

bash scripts/build-plugin.sh
python3 scripts/check-satoru-variants.py
python3 scripts/test-pogo-abi.py
python3 harnesses/test-shared-pogoshell.py
bash harnesses/run-dssmm-arm-replays.sh
bash scripts/verify-harness.sh
mkdir -p build/harness
cc -std=c11 -Wall -Wextra -Werror -pedantic -Iharnesses/include \
  harnesses/src/supercard_model.c harnesses/tests/supercard_model_test.c \
  -o build/harness/supercard-model-test
build/harness/supercard-model-test
cc -std=c11 -Wall -Wextra -Werror -no-pie -I2600gba \
  tests/tia_audio_test.c -o build/harness/tia-audio-test
build/harness/tia-audio-test
cc -std=c11 -Wall -Wextra -Werror -no-pie -I2600gba \
  tests/pogo_layout_test.c 2600gba/pogo_harness_layout.c -o build/harness/pogo-layout-test
build/harness/pogo-layout-test
cmake -S harnesses -B build/harness-cmake -G Ninja >/dev/null
cmake --build build/harness-cmake --target \
  ezflash-sd-model-test ezflash-psram-model-test ezflash-nor-model-test \
  pogo-hw-faults-test -j2 >/dev/null
build/harness-cmake/ezflash-sd-model-test
build/harness-cmake/ezflash-psram-model-test
build/harness-cmake/ezflash-nor-model-test
build/harness-cmake/pogo-hw-faults-test
python3 scripts/check-hardware-budgets.py

plugin="$PLUGIN_SOURCE_DIR/prototype.gba"
plugin_hash=$(sha256sum "$plugin" | awk '{print $1}')

bash scripts/build-fixture.sh
cmake -S harnesses -B build/harness-cmake -G Ninja
cmake --build build/harness-cmake --target mgba-core-smoke -j2
build/harness-cmake/mgba-core-smoke
bash scripts/run-mgba.sh "$PLUGIN_SOURCE_DIR/fixture.gba" 3
bash scripts/run-card-fixture.sh 3

echo "Plugin SHA-256: $plugin_hash"
echo "mGBA GBA core bus smoke and standalone/card fixture boots: passed"
echo "Plugin launch: skipped (PogoShell ABI absent)"
