#!/usr/bin/env bash
# Make build/initramfs.gz: the small first step of the live system.
# Run it after you change applications/live, applications/installer or
# rootfs/initramfs.list.

set -e              # stop at the first error
set -o pipefail     # also when the first command of a pipe fails
cd "$(dirname "$0")/.."    # go to the folder above scripts
mkdir -p build

echo "1. Compiling live and install"
gcc -static -O2 -Wall -o build/live applications/live/live.c
gcc -static -O2 -Wall -o build/install applications/installer/install.c

echo "2. Compiling the packing tool"
gcc -O2 -o build/gen_init_cpio linux-kernel-src/linux/scripts/gen_init_cpio.c

echo "3. Packing build/initramfs.gz"
build/gen_init_cpio rootfs/initramfs.list | gzip > build/initramfs.gz

echo "Done!"
