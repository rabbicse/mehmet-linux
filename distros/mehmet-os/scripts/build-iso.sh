#!/bin/bash
# Build everything and put it in build/mehmet-os-amd64.iso.
# Run it after ANY change (only the kernel is not compiled here).
# Add a theme to choose other colours: bash scripts/build-iso.sh purple

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

# Stop with a clear message if something is missing.
if [ ! -f build/vmlinuz ]; then
    echo "The kernel is not compiled yet (build/vmlinuz is missing)."
    echo "Do this first: bash scripts/build-kernel.sh"
    exit 1
fi
for t in convert fakeroot pango-view mksquashfs; do
    if ! command -v $t > /dev/null; then
        echo "The program $t is missing."
        echo "Do this first: sudo apt install -y imagemagick fakeroot pango1.0-tools fonts-noto-core squashfs-tools"
        exit 1
    fi
done
for f in iso/grub.cfg iso/installed.cfg iso/early.cfg rootfs/fstab; do
    if [ ! -f "$f" ]; then
        echo "Missing file: $f"
        exit 1
    fi
done

echo "=== Colours ==="
bash scripts/make-theme.sh "$@"

echo "=== Programs ==="
gcc -static -O2 -Wall -Ibuild -o build/init applications/init/init.c
bash scripts/build-hello.sh
gcc -static -O2 -Wall -o build/ls applications/ls/ls.c
gcc -static -O2 -Wall -Ibuild -o build/splash applications/splash/splash.c -lm

echo "=== Pictures ==="
bash scripts/make-pictures.sh

echo "=== First step of the live system ==="
bash scripts/build-initramfs.sh
mkdir -p build/iso/boot/grub build/iso/install
cp build/vmlinuz build/initramfs.gz build/iso/boot/
cp iso/grub.cfg build/iso/boot/grub/grub.cfg
cp build/splash.png build/iso/boot/grub/splash.png

echo "=== The system: for the ISO and for the hard disk ==="
bash scripts/build-rootfs.sh

echo "=== GRUB for the hard disk ==="
grub-mkimage -O i386-pc -o build/iso/install/core.img -c iso/early.cfg -p /grub biosdisk part_gpt ext2 search search_label
cp /usr/lib/grub/i386-pc/boot.img build/iso/install/boot.img

echo "=== ISO ==="
grub-mkrescue -o build/mehmet-os-amd64.iso build/iso

echo "All done! The ISO is build/mehmet-os-amd64.iso"
