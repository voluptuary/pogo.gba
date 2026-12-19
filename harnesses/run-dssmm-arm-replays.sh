#!/usr/bin/env bash
# Run DSSMM's production-stub ARM replays against the pinned DSSMM checkout.
#
# The replays assemble real kernel routines (boot snapshot, cartridge return,
# plugin reset, WAITCNT patch, portable plugin adaptation) and execute them
# under Unicorn with only documented hardware seams modeled. They are
# host-side software evidence: not physical card, timing, or gameplay proof.
#
# DSSMM_SUPERFW_ROOT overrides the source tree (default: the pinned checkout
# restored under harnesses/third_party/dssmm/superfw). Point it at an 8.5.0
# checkout (kernel source commit b675fb7) to replay the exact kernel source.
set -euo pipefail

cd "$(dirname "$0")/.."
source work/offline/devkitpro/devkitarm.sh

status=0
for test in \
    test-pogo-adapters.py \
    test-pogo-boot-arm.py \
    test-pogo-return-arm.py \
    test-pogo-reset-arm.py \
    test-plugin-waitcnt-arm.py \
    test-superfw-save-bank-switch.py; do
    echo "=== $test"
    if python3 "harnesses/dssmm/$test"; then
        echo "PASS $test"
    else
        echo "FAIL $test"
        status=1
    fi
done
echo "=== test-superfw-directsave-cache.sh"
if bash harnesses/dssmm/test-superfw-directsave-cache.sh; then
    echo "PASS test-superfw-directsave-cache.sh"
else
    echo "FAIL test-superfw-directsave-cache.sh"
    status=1
fi
echo "=== test-flash-update.sh"
if bash harnesses/dssmm/test-flash-update.sh; then
    echo "PASS test-flash-update.sh"
else
    echo "FAIL test-flash-update.sh"
    status=1
fi
exit "$status"
