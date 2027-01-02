#!/bin/bash
# setup.sh: the commands that Parts 1 to 3 type by hand. Run it once.
set -e                  # stop at the first error
cd "$(dirname "$0")"

if [ ! -d linux-7.4 ]; then
    echo "Downloading the kernel source (165 MB)"
    curl -fLO https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-7.4.tar.xz
    tar -xf linux-7.4.tar.xz
fi
gcc -O2 -o gen_init_cpio linux-7.4/scripts/gen_init_cpio.c
nasm -f bin boot.asm -o boot.bin
bash build-kernel.sh
bash python.sh
bash build.sh
