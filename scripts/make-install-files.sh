#!/usr/bin/env bash
# Prepare the files the installer (/bin/install) needs, inside the ISO:
#
#   build/isoroot/mehmet/rootfs.img   the INSTALLED system: a ready-made
#                                     ext4 filesystem, label MEHMET
#   build/isoroot/mehmet/boot.img     GRUB stage 1, goes into the MBR
#   build/isoroot/mehmet/core.img     GRUB stage 2, goes after the MBR
#
# /bin/install writes these onto the empty hard disk (lesson 4). We build
# them here, on the host, without root: mke2fs -d fills a filesystem
# image from a folder, no mount needed.
set -euo pipefail
cd "$(dirname "$0")/.."

OUT=build/isoroot/mehmet
STAGE=build/rootfs-disk             # the folder that becomes the partition
LABEL=MEHMET
GRUBLIB=/usr/lib/grub/i386-pc       # GRUB for BIOS PCs (package grub-pc-bin)

# ---- 1. the file tree of the installed system --------------------------
# Same programs as the live initramfs, plus /boot for GRUB and the kernel.
rm -rf "$STAGE"
mkdir -p "$STAGE"/{bin,etc,dev,proc,sys,root} \
         "$STAGE"/boot/grub/{fonts,themes/mehmet,i386-pc}
cp build/init                          "$STAGE/init"
cp build/hello                         "$STAGE/bin/hello"
cp rootfs/etc/os-release rootfs/etc/hostname "$STAGE/etc/"
cp build/kernel/arch/x86/boot/bzImage  "$STAGE/boot/vmlinuz"
cp iso/grub-installed.cfg              "$STAGE/boot/grub/grub.cfg"
cp iso/theme/*                         "$STAGE/boot/grub/themes/mehmet/"
cp /usr/share/grub/unicode.pf2         "$STAGE/boot/grub/fonts/"
# GRUB modules (drivers + commands) that GRUB loads with insmod
cp "$GRUBLIB"/*.mod "$GRUBLIB"/*.lst   "$STAGE/boot/grub/i386-pc/"
echo "Welcome! This file is on the hard disk. Try: echo hi > /root/note.txt" \
    > "$STAGE/root/README.txt"

# ---- 2. the ext4 image: as small as the files allow -------------------
# The installer grows it to the full partition size after copying.
used_kb=$(du -sk "$STAGE" | cut -f1)
size_mb=$(( used_kb / 1024 + 8 ))
mkdir -p "$OUT"
rm -f "$OUT/rootfs.img"
mke2fs -q -F -t ext4 -b 4096 -L $LABEL -E root_owner=0:0 -d "$STAGE" \
    "$OUT/rootfs.img" ${size_mb}M

# ---- 3. GRUB's two boot stages -----------------------------------------
# core.img holds just enough drivers to find the partition labelled
# MEHMET and read /boot/grub from it; the rest are modules in the partition.
cat > build/grub-early.cfg <<EOF
search --no-floppy --label $LABEL --set=root
set prefix=(\$root)/boot/grub
EOF
grub-mkimage -O i386-pc -o "$OUT/core.img" -c build/grub-early.cfg -p /boot/grub \
    biosdisk part_msdos ext2 search search_label
cp "$GRUBLIB/boot.img" "$OUT/boot.img"

echo "OK: installer files -> $OUT (system image ${size_mb} MiB)"
