#!/bin/bash
# Choose the colours: read themes/NAME.theme and write build/theme.h for
# the programs.
#   bash scripts/make-theme.sh purple
# Without a name it takes $THEME, and without that: blue.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts

name=${1:-${THEME:-blue}}
if [ ! -f "themes/$name.theme" ]; then
    echo "There is no theme \"$name\". Choose one of these:"
    ls themes | sed 's/\.theme$//'
    exit 1
fi
. "themes/$name.theme"
mkdir -p build

new="/* Made by scripts/make-theme.sh from themes/$name.theme. Do not edit. */
#define THEME_NAME   \"$name\"
#define THEME_LIGHT  0x$LIGHT
#define THEME_DARK   0x$DARK
#define THEME_PALE   0x$PALE
#define THEME_SHADE  0x$SHADE
#define THEME_SCREEN_BACK \"$SCREEN_BACK\"
#define THEME_SCREEN_TEXT \"$SCREEN_TEXT\"
#define THEME_SCREEN_TITLE \"$LIGHT\""

# Write only when something changed, so make does not build for nothing.
if [ "$new" != "$(cat build/theme.h 2>/dev/null)" ]; then
    echo "$new" > build/theme.h
    echo "$name" > build/theme-name
fi
echo "Theme: $name"
