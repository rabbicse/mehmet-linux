#!/bin/bash
# build-kernel.sh: compile the kernel with the options in my.config
set -e                  # stop at the first error
cd "$(dirname "$0")"      # the folder of this script

make -C linux-7.4 O=$PWD/kernel tinyconfig
cat my.config >> kernel/.config
make -C kernel olddefconfig
make -C kernel -j$(nproc) bzImage
cp kernel/arch/x86/boot/bzImage vmlinuz
ls -lh vmlinuz
