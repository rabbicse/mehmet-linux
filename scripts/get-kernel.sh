#!/usr/bin/env bash
# Download and unpack the Linux kernel source into sources/
# Usage: scripts/get-kernel.sh [version]     (default: 7.3.9)
set -euo pipefail
cd "$(dirname "$0")/.."

VER=${1:-7.3.9}
MAJOR=${VER%%.*}
TAR=sources/linux-$VER.tar.xz
URL=https://cdn.kernel.org/pub/linux/kernel/v$MAJOR.x/linux-$VER.tar.xz

mkdir -p sources
if [ ! -f "$TAR" ]; then
    echo ">> downloading $URL"
    curl -fL --progress-bar -o "$TAR.part" "$URL"
    mv "$TAR.part" "$TAR"
fi

echo ">> verifying checksum against kernel.org sha256sums.asc"
curl -fsL "https://cdn.kernel.org/pub/linux/kernel/v$MAJOR.x/sha256sums.asc" \
    | grep " linux-$VER.tar.xz\$" | sed "s#linux-$VER.tar.xz#$TAR#" | sha256sum -c -

if [ ! -f "sources/linux-$VER/Makefile" ]; then
    echo ">> unpacking (slow on NTFS, be patient)"
    tar -xf "$TAR" -C sources
fi
echo ">> kernel source ready: sources/linux-$VER"
