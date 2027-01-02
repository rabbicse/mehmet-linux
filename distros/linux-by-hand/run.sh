#!/bin/bash
# run.sh: start a virtual PC.  bash run.sh boot|kernel|live|usb|install|disk
set -e                  # stop at the first error
cd "$(dirname "$0")"

PC="qemu-system-x86_64 -m 512M"
DISK="-drive format=raw,if=virtio,file=disk.img"

case "$1" in
    boot)    qemu-system-x86_64 -drive format=raw,file=boot.bin ;;      # Part 1
    kernel)  $PC -kernel vmlinuz -initrd initramfs.gz -append quiet ;;  # Parts 1-3
    live)    $PC -cdrom linux-by-hand.iso ;;                            # Part 4
    usb)     $PC -device qemu-xhci -device usb-kbd \
                 -drive if=none,id=stick,format=raw,file=linux-by-hand.iso \
                 -device usb-storage,drive=stick,bootindex=1 ;;         # Part 4
    install) [ -f disk.img ] || truncate -s 1G disk.img                 # Part 5
             $PC $DISK -cdrom linux-by-hand.iso -boot d ;;
    disk)    $PC $DISK ;;                                               # Parts 5-6
    *)       echo "Usage: bash run.sh boot|kernel|live|usb|install|disk"; exit 1 ;;
esac
