#!/usr/bin/env bash
# Compile init and pack the files of the live system into build/initramfs.gz.
# Run it after you change applications/init/init.c or rootfs/initramfs.list.

set -e              # stop at the first error
set -o pipefail     # also when the first command of a pipe fails
cd "$(dirname "$0")/.."    # go to tiny-linux, the folder above scripts
mkdir -p build

echo "1. Compiling init"
gcc -static -O2 -Wall -o build/init applications/init/init.c

echo "2. Compiling the packing tool"
gcc -O2 -o build/gen_init_cpio linux-kernel-src/linux/scripts/gen_init_cpio.c

echo "3. Packing build/initramfs.gz"
build/gen_init_cpio rootfs/initramfs.list | gzip > build/initramfs.gz

echo "Done!"