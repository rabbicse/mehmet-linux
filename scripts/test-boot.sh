#!/usr/bin/env bash
# Boot something in QEMU headless and check its serial output.
# Usage: scripts/test-boot.sh "<qemu disk args>" "<expected text>" [seconds]
set -u
args=$1
expect=$2
secs=${3:-4}
log=build/test-serial.log
: > "$log"
# shellcheck disable=SC2086
timeout "$secs" qemu-system-x86_64 $args \
    -display none -serial file:"$log" -no-reboot >/dev/null 2>&1
if grep -qF "$expect" "$log"; then
    echo "PASS: \"$expect\""
else
    echo "FAIL: expected \"$expect\". Serial output was:"
    cat "$log"
    exit 1
fi
