#!/bin/bash
# Start Mehmet Linux in a window.
#   bash scripts/run.sh live       the ISO only
#   bash scripts/run.sh install    the ISO and a hard disk: type "install vda"
#   bash scripts/run.sh disk       the hard disk only
# Add a size to try another screen, for example:
#   bash scripts/run.sh disk 1920x1080

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

ISO=build/tiny-linux.iso
DISK=build/disk.img
SIZE=${2:-1280x800}
QEMU="qemu-system-x86_64 -m 256M -vga none -device VGA,vgamem_mb=64,xres=${SIZE%x*},yres=${SIZE#*x}"

case "$1" in
live)
    $QEMU -no-reboot -cdrom $ISO
    ;;
install)
    # make an empty 512 MB disk, but only if there is none yet
    [ -f $DISK ] || truncate -s 512M $DISK
    $QEMU -no-reboot \
          -drive file=$DISK,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2 \
          -drive file=$ISO,format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1
    ;;
disk)
    # no -no-reboot here, so "reboot" really starts again
    $QEMU -drive file=$DISK,format=raw,if=virtio
    ;;
*)
    echo "Usage: bash scripts/run.sh live|install|disk [SIZE]"
    exit 1
    ;;
esac
