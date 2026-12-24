#!/bin/bash
# Start Mehmet Linux in a window.
#   bash scripts/run.sh live       the ISO only
#   bash scripts/run.sh install    the ISO and a hard disk: type "install vda"
#   bash scripts/run.sh disk       the hard disk only

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

ISO=build/tiny-linux.iso
DISK=build/disk.img
QEMU="qemu-system-x86_64 -m 256M -no-reboot"

case "$1" in
live)
    $QEMU -cdrom $ISO
    ;;
install)
    # make an empty 512 MB disk, but only if there is none yet
    [ -f $DISK ] || truncate -s 512M $DISK
    $QEMU -drive file=$DISK,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2 \
          -drive file=$ISO,format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1
    ;;
disk)
    $QEMU -drive file=$DISK,format=raw,if=virtio
    ;;
*)
    echo "Usage: bash scripts/run.sh live | install | disk"
    exit 1
    ;;
esac
