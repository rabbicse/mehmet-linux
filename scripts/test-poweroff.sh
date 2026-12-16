#!/usr/bin/env bash
# Boot the ISO, wait for the shell prompt, type "poweroff" on the
# serial console, and check that the virtual machine really switches
# itself off (QEMU exits on its own instead of being killed).
set -u
iso=$1
log=build/test-poweroff.log
tmp=$(mktemp -d)
fifo=$tmp/serial-in
mkfifo "$fifo"
: > "$log"

timeout 40 qemu-system-x86_64 -m 256M \
    -drive file="$iso",format=raw,if=virtio,readonly=on \
    -display none -serial stdio -no-reboot < "$fifo" > "$log" 2>&1 &
qemu=$!
exec 3> "$fifo"                      # keep the serial input open

# Characters sent before /init opens the serial port are lost, so wait
# for the line printed just before the prompt instead of guessing a delay.
for _ in $(seq 1 60); do
    grep -q 'for commands' "$log" && break
    sleep 0.5
done
printf 'poweroff\n' >&3

wait "$qemu"
code=$?
exec 3>&-
rm -r "$tmp"

if [ $code -eq 0 ] && grep -q "reboot: Power down" "$log"; then
    echo "PASS: \"poweroff\" switched the machine off"
else
    echo "FAIL: machine did not power off (exit code $code). Serial log tail:"
    tail -15 "$log"
    exit 1
fi
