#!/bin/bash
# Make the files that the splash screen needs.
#   build/background.png    the background
#   build/splash.png        the same, but smaller: GRUB is slow with big pictures
#   build/background-WxH.raw  the background for our splash program,
#                           one for each shape of screen
#   build/name.raw          the first line under the title
#   build/tagline.raw       the second line, smaller
#   build/bold.raw          the letters, for the big title
#   build/normal.raw        the letters, for the messages
# The colours come from the theme that make-theme.sh chose.
# Do you want your own background? Save it as iso/splash.png.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts
mkdir -p build
[ -f build/theme-name ] || bash scripts/make-theme.sh
. "themes/$(cat build/theme-name).theme"

# The two lines under the title, in Bangla: "Mehmet OS", and smaller
# "Open source, Linux, simple, free". Any language works. Choose a font
# that has its letters.
NAME="মেহমেত ওএস"
TAGLINE="ওপেন সোর্স  •  লিনাক্স  •  সহজ  •  স্বাধীন"
LINE_FONT="Noto Sans Bengali"

if [ -z "$(fc-list "$LINE_FONT")" ]; then
    echo "The font $LINE_FONT is missing."
    echo "Do this first: sudo apt install -y fonts-noto-core"
    exit 1
fi

# The same numbers are at the top of splash.c.
# The screen shapes: 4:3, 16:10, 16:9 and very wide.
SIZES="1280x960 1920x1200 1920x1080 2560x1080"
CELL_W=128
CELL_H=160
LINE_W=1400
LINE_H=160

# make_background WIDTH HEIGHT FILE: one background, drawn for this size.
make_background() {
    local w=$1 h=$2
    if [ -f iso/splash.png ]; then
        # Cut it to the right shape, and make it darker: then white text is easy to read.
        convert iso/splash.png -resize "${w}x$h^" -gravity center -extent ${w}x$h \
                -fill black -colorize 40% -depth 8 "PNG24:$3"
    else
        # dark at the edges, a light behind the ring and another one below
        convert -size ${w}x$h gradient:"#$BG_TOP-#$BG_BOTTOM" \
                \( -define gradient:center=$((w / 2)),$((h * 340 / 1080)) \
                   -define gradient:radii=$((w * 6 / 10)),$((h * 74 / 100)) \
                   radial-gradient:"#$GLOW-black" -evaluate pow 1.8 \) \
                -compose screen -composite \
                \( -define gradient:center=$((w / 2)),$((h * 1200 / 1080)) \
                   -define gradient:radii=$((w * 78 / 100)),$((h * 39 / 100)) \
                   radial-gradient:"#$GLOW_LOW-black" -evaluate pow 1.8 \) \
                -compose screen -composite \
                -depth 8 "PNG24:$3"
    fi
}

if [ -f iso/splash.png ]; then
    echo "Background: your picture, iso/splash.png"
else
    echo "Background: drawing one"
fi
make_background 1920 1080 build/background.png     # for GRUB

# A .raw file has no compression: 4 bytes for each dot. So our small
# program can use it without knowing what a PNG is.
rm -f build/background*.raw
for size in $SIZES; do
    echo "Background: $size"
    make_background ${size%x*} ${size#*x} "build/background-$size.png"
    convert "build/background-$size.png" -depth 8 "BGRA:build/background-$size.raw"
    rm "build/background-$size.png"
done
convert build/background.png -resize 960x540 -depth 8 PNG24:build/splash.png

# In Bangla, letters join and change their shape. "convert" cannot do that,
# but Pango can: it also draws the text in the windows of Ubuntu.
draw_line() {
    echo "Line: $2"
    pango-view -q --font="$LINE_FONT $3" --text="$2" --dpi=96 --margin=0 \
               --foreground=white --background=black -o "build/$1.png"
    convert "build/$1.png" -trim +repage -resize "${LINE_W}x130" -background black \
            -gravity center -extent "${LINE_W}x$LINE_H" -depth 8 "GRAY:build/$1.raw"
}
draw_line name    "$NAME"    "Bold 100"
draw_line tagline "$TAGLINE" "100"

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
