#!/bin/bash
# Make the files that the splash screen needs.
#   build/background.png    the background
#   build/splash.png        the same, but smaller: GRUB is slow with big pictures
#   build/background.raw    the same, for our splash program
#   build/tagline.raw       the line under the title
#   build/bold.raw          the letters, for the big title
#   build/normal.raw        the letters, for the messages
# Do you want your own background? Save it as iso/splash.png.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts
mkdir -p build

# The line under the title. Change it if you like!
TAGLINE="Simple. Fast. Free."

# The same numbers are at the top of splash.c.
BACK=1920x1080
CELL_W=128
CELL_H=160
TAG_W=1400
TAG_H=160

if [ -f iso/splash.png ]; then
    echo "Background: your picture, iso/splash.png"
    # Cut it to the right shape, and make it darker: then white text is easy to read.
    convert iso/splash.png -resize "$BACK^" -gravity center -extent $BACK \
            -fill black -colorize 40% -depth 8 PNG24:build/background.png
else
    echo "Background: drawing one"
    # dark blue, with a strong light behind the ring and a green-blue one below
    convert -size $BACK gradient:'#071a38'-'#030a18' \
            \( -define gradient:center=960,340 -define gradient:radii=1150,800 \
               radial-gradient:'#2a6fd0'-black -evaluate pow 1.8 \) \
            -compose screen -composite \
            \( -define gradient:center=960,1200 -define gradient:radii=1500,420 \
               radial-gradient:'#19b8cc'-black -evaluate pow 1.8 \) \
            -compose screen -composite \
            -depth 8 PNG24:build/background.png
fi

# A .raw file has no compression: 4 bytes for each dot. So our small
# program can use it without knowing what a PNG is.
convert build/background.png -depth 8 BGRA:build/background.raw
convert build/background.png -resize 960x540 -depth 8 PNG24:build/splash.png

# Make the letters as big as the picture allows.
echo "Tagline: $TAGLINE"
convert -background black -fill white -font DejaVu-Sans -pointsize 100 -kerning 6 \
        label:"$TAGLINE" -resize "${TAG_W}x$TAG_H>" \
        -gravity center -extent "${TAG_W}x$TAG_H" -depth 8 GRAY:build/tagline.raw

# All letters from space (32) to ~ (126), one below the other. They stand
# on a line that is 118 dots below the top of their cell.
draw_letters() {
    local args=() y=0 code letter
    for code in $(seq 32 126); do
        letter=$(printf "\\$(printf %03o "$code")")
        case $letter in            # these mean something special to convert
            '\') letter='\\' ;;
            '%') letter='%%' ;;
            '@') letter='\@' ;;
        esac
        args+=(-annotate "+4+$((y + 118))" "$letter")
        y=$((y + CELL_H))
    done
    convert -size "${CELL_W}x$y" xc:black -font "$2" -pointsize 112 -fill white \
            "${args[@]}" -depth 8 "GRAY:build/$1.raw"
}
echo "Letters"
draw_letters bold   DejaVu-Sans-Bold
draw_letters normal DejaVu-Sans
