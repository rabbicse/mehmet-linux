#!/bin/bash
# Make the splash pictures.
#   iso/splash.png    the picture. Replace it with your own if you like!
#   build/boot.raw    the same, with "Starting ..."
#   build/off.raw     the same, with "Goodbye!"

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts
mkdir -p build

# Draw a picture, but only if there is none yet.
if [ ! -f iso/splash.png ]; then
    echo "Drawing iso/splash.png"
    convert -size 1024x768 gradient:'#4b1248'-'#12061f' \
            -gravity center -font DejaVu-Sans-Bold -fill white \
            -pointsize 76 -annotate +0-60 'MEHMET LINUX' \
            -font DejaVu-Sans -fill '#e8a48c' \
            -pointsize 26 -annotate +0+20 'built by hand' \
            -depth 8 PNG24:iso/splash.png
fi

# The .raw files have no compression: 4 bytes for each pixel. So our
# small splash program can show them without knowing what a PNG is.
echo "Making the pictures for GRUB, boot and power off"
convert iso/splash.png -resize '1024x768!' -depth 8 PNG24:build/splash.png
for name in "boot Starting ..." "off Goodbye!"; do
    convert build/splash.png -gravity north -font DejaVu-Sans -fill white \
            -pointsize 24 -annotate +0+640 "${name#* }" \
            -depth 8 "BGRA:build/${name%% *}.raw"
done
