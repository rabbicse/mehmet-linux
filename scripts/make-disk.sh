#!/usr/bin/env bash
# Build build/mehmet-disk.img: a hard disk with Mehmet Linux INSTALLED on
# a partition, the way Ubuntu or Windows sit on a disk.
#
#   LBA 0          MBR: GRUB boot.img (440 bytes of code) + partition table
#   LBA 1..~60     GRUB core.img (in the empty gap before partition 1)
#   LBA 2048..end  partition 1, ext4, label MEHMET:
#                    /boot/vmlinuz  /boot/initramfs.cpio.gz  /boot/grub/...
#
# Normally `grub-install /dev/sdX` does this, but it needs root. We build
# every piece by hand, without root, so you can see each step.
set -euo pipefail
cd "$(dirname "$0")/.."

OUT=build/mehmet-disk.img
STAGE=build/diskroot            # the files that go INTO the partition
SIZE_MB=64
PART_START=2048                 # sectors (x 512 bytes = 1 MiB), the usual
LABEL=MEHMET
GRUBLIB=/usr/lib/grub/i386-pc   # GRUB for BIOS PCs (package grub-pc-bin)

# ---- 1. Files of the partition -----------------------------------------
rm -rf "$STAGE"
mkdir -p "$STAGE/boot/grub/fonts" "$STAGE/boot/grub/themes/mehmet" "$STAGE/boot/grub/i386-pc"
cp build/kernel/arch/x86/boot/bzImage   "$STAGE/boot/vmlinuz"
cp build/initramfs.cpio.gz              "$STAGE/boot/initramfs.cpio.gz"
cp iso/grub.cfg                         "$STAGE/boot/grub/grub.cfg"
cp iso/theme/*                          "$STAGE/boot/grub/themes/mehmet/"
cp /usr/share/grub/unicode.pf2          "$STAGE/boot/grub/fonts/"
# GRUB modules (drivers + commands) GRUB loads later with insmod
cp "$GRUBLIB"/*.mod "$GRUBLIB"/*.lst    "$STAGE/boot/grub/i386-pc/"

# ---- 2. GRUB core.img: the part that can read a filesystem ---------------
# boot.img (440 bytes) is too small to understand partitions or ext4, so
# it only loads core.img from the sectors right after the MBR. core.img
# holds just enough drivers to find our partition by its label and read
# /boot/grub from it. Everything else comes from the partition.
cat > build/grub-early.cfg <<EOF
search --no-floppy --label $LABEL --set=root
set prefix=(\$root)/boot/grub
EOF
grub-mkimage -O i386-pc -o build/core.img -c build/grub-early.cfg -p /boot/grub \
    biosdisk part_msdos ext2 search search_label
CORE_SECTORS=$(( ($(stat -c %s build/core.img) + 511) / 512 ))
[ "$CORE_SECTORS" -lt "$PART_START" ] || { echo "core.img too big"; exit 1; }

# ---- 3. An empty disk with an MBR partition table -------------------------
rm -f "$OUT"
truncate -s ${SIZE_MB}M "$OUT"          # a 64 MiB file full of zeros
# one Linux partition (type 83), marked bootable (*), from 1 MiB to the end
printf 'label: dos\nstart=%d, type=83, bootable\n' $PART_START | sfdisk -q "$OUT"

# ---- 4. Format the partition as ext4 and copy the files in ----------------
# mke2fs -d fills the new filesystem from a folder: no mount, no root.
# -E offset= tells it the partition starts 1 MiB into the disk file.
mke2fs -q -F -t ext4 -L $LABEL -d "$STAGE" -E offset=$((PART_START * 512)) \
    "$OUT" $(( SIZE_MB * 1024 - PART_START / 2 ))k

# ---- 5. Install GRUB: the two dd's grub-install would do -------------------
# boot.img -> LBA 0, only its first 440 bytes: bytes 440-511 hold the
# partition table and the 55AA signature, which we must keep.
dd if="$GRUBLIB/boot.img" of="$OUT" bs=440 count=1 conv=notrunc status=none
# core.img -> LBA 1. boot.img loads LBA 1 by default; the first sector of
# core.img then loads the rest (LBA 2...) - its sector list already says so.
dd if=build/core.img of="$OUT" bs=512 seek=1 conv=notrunc status=none

echo "OK: installed disk -> $OUT"
sfdisk -l "$OUT" | sed -n '/Device/,$p'
