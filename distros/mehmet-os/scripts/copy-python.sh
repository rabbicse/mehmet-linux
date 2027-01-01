#!/bin/bash
# Copy Python from this computer into a folder that becomes "/":
#   bash scripts/copy-python.sh FOLDER

set -e                     # stop at the first error
ROOT=${1:?Usage: bash scripts/copy-python.sh FOLDER}

# the name of your Python, for example python3.14
V=$(/usr/bin/python3 -c 'import sys; print("python%d.%d" % sys.version_info[:2])')

# 1. the interpreter
mkdir -p "$ROOT/usr/bin" "$ROOT/usr/lib" "$ROOT/bin"
cp "/usr/bin/$V" "$ROOT/usr/bin/python3"
ln -sf /usr/bin/python3 "$ROOT/bin/python3"

# 2. its library, without the big parts that we don't need
cp -r "/usr/lib/$V" "$ROOT/usr/lib/"
(
    cd "$ROOT/usr/lib/$V"
    rm -rf test idlelib tkinter ensurepip config-*
    find . -name __pycache__ -prune -exec rm -rf {} +
)

# 3. the C libraries that the interpreter borrows
for file in $(ldd "/usr/bin/$V" | grep -o '/[^ ]*'); do
    mkdir -p "$ROOT$(dirname "$file")"
    cp -L "$file" "$ROOT$file"
done
