#!/bin/bash
# Compile the kernel with the options in linux-kernel-src/my.config.
# Run it only after you change my.config. It takes a few minutes.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

OUT=$PWD/linux-kernel-src/kernel

if [ ! -f linux-kernel-src/linux/Makefile ]; then
    echo "The source code of Linux is missing (linux-kernel-src/linux)."
    echo "Download and unpack it first. The guide shows how."
    exit 1
fi

echo "1. Making the configuration"
make -C linux-kernel-src/linux O="$OUT" tinyconfig > /dev/null
cat linux-kernel-src/my.config >> "$OUT/.config"
make -C "$OUT" olddefconfig 2>&1 | grep -v "override: reassigning" || true

echo "2. Compiling (a few minutes)"
make -C "$OUT" -j"$(nproc)" bzImage

echo "3. Copying it to build/vmlinuz"
mkdir -p build
cp "$OUT/arch/x86/boot/bzImage" build/vmlinuz

echo "Done!"
