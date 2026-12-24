#!/bin/bash
# Make the two ext4 filesystems of the installed system:
#   build/iso/install/rootfs.img    /        programs and settings
#   build/iso/install/bootfs.img    /boot    kernel and GRUB

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

echo "1. Making the folders"
rm -rf build/rootfs build/bootfs
mkdir -p build/rootfs/bin build/rootfs/etc build/rootfs/dev build/rootfs/proc build/rootfs/sys build/rootfs/root build/rootfs/boot
mkdir -p build/bootfs/grub/i386-pc
mkdir -p build/iso/install

echo "2. Filling / with programs and settings"
cp build/init build/rootfs/init
cp build/hello build/rootfs/bin/hello
cp rootfs/fstab build/rootfs/etc/fstab

echo "3. Filling /boot with the kernel and GRUB"
cp build/vmlinuz build/bootfs/vmlinuz
cp iso/installed.cfg build/bootfs/grub/grub.cfg
cp /usr/lib/grub/i386-pc/*.mod /usr/lib/grub/i386-pc/*.lst build/bootfs/grub/i386-pc/

echo "4. Making rootfs.img and bootfs.img"
rm -f build/iso/install/rootfs.img build/iso/install/bootfs.img
mke2fs -q -t ext4 -b 4096 -L MYROOT -E root_owner=0:0 -d build/rootfs build/iso/install/rootfs.img 64M
mke2fs -q -t ext4 -b 4096 -L MYBOOT -E root_owner=0:0 -d build/bootfs build/iso/install/bootfs.img 64M

echo "Done!"
