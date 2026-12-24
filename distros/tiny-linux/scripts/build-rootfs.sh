#!/bin/bash
# Make build/iso/install/rootfs.img: the files of the installed system.
# Run it after you change init, hello, the kernel or iso/installed.cfg.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

echo "1. Making the folders"
mkdir -p build/rootfs/bin build/rootfs/dev build/rootfs/proc build/rootfs/sys build/rootfs/root
mkdir -p build/rootfs/boot/grub/i386-pc
mkdir -p build/iso/install

echo "2. Copying the programs, the kernel and the menu"
cp build/init build/rootfs/init
cp build/hello build/rootfs/bin/hello
cp build/vmlinuz build/rootfs/boot/vmlinuz
cp iso/installed.cfg build/rootfs/boot/grub/grub.cfg

echo "3. Copying GRUB's modules"
cp /usr/lib/grub/i386-pc/*.mod /usr/lib/grub/i386-pc/*.lst build/rootfs/boot/grub/i386-pc/

echo "4. Making build/iso/install/rootfs.img"
rm -f build/iso/install/rootfs.img
mke2fs -q -t ext4 -L MYLINUX -E root_owner=0:0 -d build/rootfs build/iso/install/rootfs.img 64M

echo "Done!"
