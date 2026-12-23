#!/usr/bin/env bash
# Lesson 4 test: the whole installation, like a person would do it.
#   1. boot the ISO with an EMPTY disk, type "install vda", then poweroff
#   2. boot the disk ALONE (no ISO): "/" must be ext4 on disk, boot #1;
#      write a file, poweroff
#   3. boot the disk again: boot #2, and the file must still be there
#   4. boot with the ISO still attached: the ISO's menu must start the
#      installed system by default (boot #3)
# Commands are typed on the serial console, like test-poweroff.sh.
set -u
iso=$1
hdd=build/test-hdd.img
log=build/test-install.log
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

HDD_ARGS="-drive file=$hdd,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2"
ISO_ARGS="-drive file=$iso,format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1"

# start QEMU with the serial port on a pipe we can type into
start() {
    : > "$log"
    rm -f "$tmp/in"; mkfifo "$tmp/in"
    # shellcheck disable=SC2086
    timeout 120 qemu-system-x86_64 -accel kvm -accel tcg -m 256M $1 \
        -display none -serial stdio -no-reboot < "$tmp/in" > "$log" 2>&1 &
    qemu=$!
    exec 3> "$tmp/in"
}
# wait until the serial log contains TEXT (max SECONDS)
wait_for() {
    for _ in $(seq 1 $(( $2 * 2 ))); do
        grep -qF -- "$1" "$log" && return 0
        sleep 0.5
    done
    return 1
}
type_line() { printf '%s\n' "$1" >&3; }
stop() { type_line poweroff; wait "$qemu"; exec 3>&-; }
fail() { echo "FAIL: $1. Serial log tail:"; tail -20 "$log"; kill "$qemu" 2>/dev/null; exit 1; }

rm -f "$hdd"
truncate -s 256M "$hdd"

# ---- 1. install from the live ISO ------------------------------------
start "$HDD_ARGS $ISO_ARGS"
wait_for "for commands" 30 || fail "live ISO did not reach the prompt"
grep -qF "RAM (live system" "$log" || fail "live system does not say it runs from RAM"
type_line "install vda"
wait_for "Done! Mehmet Linux is installed" 60 || fail "install vda did not finish"
stop
echo "PASS: installed from the live ISO onto an empty disk"

# ---- 2. boot the disk alone ------------------------------------------
start "$HDD_ARGS"
wait_for "for commands" 30 || fail "installed disk did not boot"
grep -qF "on disk: files are kept (boot #1)" "$log" || fail "/ is not on the disk"
type_line "echo kept-after-reboot > /root/test.txt"
sleep 1
stop
echo "PASS: disk boots without the ISO, / is ext4 on /dev/vda1"

# ---- 3. boot again: the file and the boot counter survived ------------
start "$HDD_ARGS"
wait_for "for commands" 30 || fail "installed disk did not boot a second time"
grep -qF "(boot #2)" "$log" || fail "boot counter was not kept"
type_line "cat /root/test.txt"
wait_for "kept-after-reboot" 10 || fail "the file written before the reboot is gone"
stop
echo "PASS: files survive a reboot (boot #2, /root/test.txt kept)"

# ---- 4. ISO still attached: its menu must boot the installed disk ------
start "$HDD_ARGS $ISO_ARGS"
wait_for "for commands" 40 || fail "ISO + installed disk did not boot"
grep -qF "(boot #3)" "$log" || fail "the ISO menu did not boot the installed system"
stop
echo "PASS: with the ISO still in, its menu boots the installed disk (boot #3)"
rm -f "$hdd"
