#!/bin/bash
# build.sh: build the live system, the installed system and the ISO
set -e                  # stop at the first error
cd "$(dirname "$0")"      # the folder of this script
mkdir -p system/bin system/dev system/proc system/sys system/root system/boot

echo "1. Compiling the programs"
gcc -static -O2 -s -Wall -o system/init init.c disks.c screen.c
gcc -static -O2 -s -Wall -o system/bin/splash splash.c
gcc -static -O2 -s -Wall -o system/bin/install install.c
gcc -static -O2 -s -Wall -o system/bin/ls ls.c
gcc -static -O2 -s -Wall -o system/bin/hello hello.c
CGO_ENABLED=0 go build -ldflags="-s -w" -o system/bin/hello-go hello.go
rustc -O -C target-feature=+crt-static -C strip=symbols -o system/bin/hello-rust hello.rs
cp hello.py system/bin/hello-py
chmod +x system/bin/hello-py

echo "2. Packing the live system"
(
    ./gen_init_cpio files.list
    cd system
    find . | cpio -o -H newc -R 0:0 --quiet
) | gzip > initramfs.gz

echo "3. Filling the partitions of the installed system"
rm -rf disk-root disk-boot iso
mkdir -p iso/install disk-boot/grub
cp -a system disk-root                  # root: the same files as the live system
rm disk-root/bin/install                # but without the installer
mkdir -p disk-root/etc
cp fstab disk-root/etc/
cp vmlinuz disk-boot/                   # boot: the kernel and GRUB
cp installed.cfg disk-boot/grub/grub.cfg
cp -r /usr/lib/grub/i386-pc disk-boot/grub/
mke2fs -q -t ext4 -b 4096 -L LBHROOT -d disk-root iso/install/root.img 80M
mke2fs -q -t ext4 -b 4096 -L LBHBOOT -d disk-boot iso/install/boot.img 32M
truncate -s 128M swap.tmp               # swap: only its first 4096 bytes
mkswap -q swap.tmp
head -c 4096 swap.tmp > iso/install/swap.img
rm swap.tmp

echo "4. Preparing GRUB for the disk"
cp /usr/lib/grub/i386-pc/boot.img iso/install/stage1.img
grub-mkimage -O i386-pc -o iso/install/stage2.img -c early.cfg -p /grub \
    biosdisk part_gpt ext2 search search_label

echo "5. Making the ISO"
mkdir -p iso/boot/grub
cp vmlinuz initramfs.gz iso/boot/
cp grub.cfg iso/boot/grub/
grub-mkrescue -o linux-by-hand.iso iso 2> iso.log

echo "The ISO is ready: linux-by-hand.iso"
