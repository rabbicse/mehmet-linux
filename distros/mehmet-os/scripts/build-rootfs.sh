#!/bin/bash
# Put the files of Mehmet OS together, and pack them:
#   build/iso/live/system.squashfs  /        for the live system
#   build/iso/install/rootfs.img    /        the same files, for the hard disk
#   build/iso/install/bootfs.img    /boot    kernel and GRUB, for the hard disk

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

echo "1. Making the folders"
rm -rf build/rootfs build/bootfs
mkdir -p build/rootfs/bin build/rootfs/etc build/rootfs/dev build/rootfs/proc build/rootfs/sys build/rootfs/root build/rootfs/boot
mkdir -p build/bootfs/grub/i386-pc build/bootfs/grub/fonts
mkdir -p build/iso/live build/iso/install

echo "2. Filling / with programs and settings"
cp build/init build/rootfs/init
cp build/hello build/hello-py build/rootfs/bin/
for f in build/hello-go build/hello-rust; do   # only if they were built
    [ ! -f $f ] || cp $f build/rootfs/bin/
done
cp build/ls build/rootfs/bin/ls
cp build/splash build/rootfs/bin/splash
cp rootfs/fstab build/rootfs/etc/fstab
mkdir build/rootfs/etc/splash
cp build/background-*.raw build/name.raw build/tagline.raw build/bold.raw build/normal.raw build/rootfs/etc/splash/

echo "3. Filling /boot with the kernel and GRUB"
cp build/vmlinuz build/bootfs/vmlinuz
cp iso/installed.cfg build/bootfs/grub/grub.cfg
cp /usr/lib/grub/i386-pc/*.mod /usr/lib/grub/i386-pc/*.lst build/bootfs/grub/i386-pc/
cp /usr/share/grub/unicode.pf2 build/bootfs/grub/fonts/
cp build/splash.png build/bootfs/grub/splash.png

echo "4. Making system.squashfs, rootfs.img and bootfs.img"
# In the new system, only root may change these files. A Windows folder (WSL)
# cannot store such rights, so we first copy the files to a Linux folder.
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT        # delete it at the end, also after an error
cp -r build/rootfs build/bootfs "$TMP"
bash scripts/copy-python.sh "$TMP/rootfs"    # hello-py needs Python
chmod -R u=rwX,go=rX "$TMP"

# -all-root: the files belong to root in the packed system, not to you.
mksquashfs "$TMP/rootfs" build/iso/live/system.squashfs -noappend -all-root -quiet -no-progress

# fakeroot: the files belong to root in the images, not to you.
# mke2fs asks a question if the image is there already, so delete it first.
rm -f build/iso/install/rootfs.img build/iso/install/bootfs.img
fakeroot mke2fs -q -t ext4 -b 4096 -L MYROOT -E root_owner=0:0 -d "$TMP/rootfs" build/iso/install/rootfs.img 96M
fakeroot mke2fs -q -t ext4 -b 4096 -L MYBOOT -E root_owner=0:0 -d "$TMP/bootfs" build/iso/install/bootfs.img 64M

echo "Done!"
