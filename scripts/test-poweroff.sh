#!/usr/bin/env bash
# Boot the ISO, type "poweroff" on the serial console, and check that the
# virtual machine really switches itself off (QEMU exits on its own).
set -u
iso=$1
log=build/test-poweroff.log
start=$(date +%s)
{ sleep 8; printf "poweroff\n"; sleep 20; } | \
    timeout 30 qemu-system-x86_64 -m 256M -cdrom "$iso" \
        -display none -serial stdio -no-reboot > "$log" 2>&1
code=$?
secs=$(( $(date +%s) - start ))
if [ $code -eq 0 ] && grep -q "reboot: Power down" "$log"; then
    echo "PASS: \"poweroff\" switched the machine off"
else
    echo "FAIL: machine did not power off (exit code $code). Serial log tail:"
    tail -15 "$log"
    exit 1
fi
