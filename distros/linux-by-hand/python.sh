#!/bin/bash
# python.sh: copy Python from Ubuntu into the folder "system"
set -e                  # stop at the first error
cd "$(dirname "$0")"      # the folder of this script

# the name of your Python, for example python3.14
V=$(/usr/bin/python3 -c 'import sys; print("python%d.%d" % sys.version_info[:2])')

# 1. the interpreter
mkdir -p system/bin system/usr/bin system/usr/lib
cp /usr/bin/$V system/usr/bin/python3
ln -sf /usr/bin/python3 system/bin/python3

# 2. its library, without the big parts that we don't need
rm -rf system/usr/lib/$V
cp -r /usr/lib/$V system/usr/lib/
cd system/usr/lib/$V
rm -rf test idlelib tkinter ensurepip config-*
find . -name __pycache__ -prune -exec rm -rf {} +
cd - > /dev/null        # back to the folder of this script

# 3. the C libraries that the interpreter borrows
for file in $(ldd /usr/bin/$V | grep -o '/[^ ]*'); do
    mkdir -p system$(dirname $file)
    cp -L $file system$file
done

du -sh system
