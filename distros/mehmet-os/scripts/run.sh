#!/bin/bash
# Start Mehmet OS in a window.
#   bash scripts/run.sh live       from the ISO: try it, or install it
#   bash scripts/run.sh install    the same
#   bash scripts/run.sh disk       from the hard disk, without the ISO
# The hard disk is a file, build/disk.img. It is always connected.
# The picture grows with the window (zoom-to-fit).
# A very wide monitor gets a wide screen (2560x1016), others get 1280x800.
# Add a size to try another screen, for example:
#   bash scripts/run.sh disk 1920x1080

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

ISO=build/mehmet-os-amd64.iso
DISK=build/disk.img
# Is the monitor very wide (more than 2 times as wide as high)?
usual_size() {
    local w h
    read -r w h < <(xrandr --current 2>/dev/null | sed -n 's/^ *\([0-9]*\)x\([0-9]*\) .*\*.*/\1 \2/p' | head -1)
    if [ -n "$h" ] && [ "$w" -gt $((h * 2)) ]; then
        echo 2560x1016
    else
        echo 1280x800
    fi
}
SIZE=${2:-$(usual_size)}
QEMU="qemu-system-x86_64 -m 256M -display gtk,zoom-to-fit=on -vga none -device VGA,vgamem_mb=64,xres=${SIZE%x*},yres=${SIZE#*x}"

# Is there a system on the hard disk? A disk that can start a PC has the
# bytes 55 AA at the end of its first 512 bytes.
installed() {
    [ -f $DISK ] && [ "$(od -An -tx1 -j510 -N2 $DISK)" = " 55 aa" ]
}

case "$1" in
live|install)
    # make an empty 512 MB disk, but only if there is none yet
    [ -f $DISK ] || truncate -s 512M $DISK
    $QEMU -no-reboot \
          -drive file=$DISK,format=raw,if=none,id=hdd -device virtio-blk-pci,drive=hdd,bootindex=2 \
          -drive file=$ISO,format=raw,if=none,id=iso,readonly=on -device virtio-blk-pci,drive=iso,bootindex=1
    ;;
disk)
    if ! installed; then
        echo "There is no system on the hard disk ($DISK) yet."
        echo "Do this first: bash scripts/run.sh live, and choose Install in the menu"
        exit 1
    fi
    # no -no-reboot here, so "reboot" really starts again
    $QEMU -drive file=$DISK,format=raw,if=virtio
    ;;
*)
    echo "Usage: bash scripts/run.sh live|install|disk [SIZE]"
    exit 1
    ;;
esac
