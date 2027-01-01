#!/bin/bash
# Build the four hello programs: C, Go, Rust and Python.
# A language whose compiler is not installed is left out, with a message.

set -e                     # stop at the first error
cd "$(dirname "$0")/.."    # go to the folder above scripts
mkdir -p build
A=applications/hello

gcc -static -O2 -Wall -o build/hello $A/hello.c

rm -f build/hello-go build/hello-rust
if command -v go > /dev/null; then
    # CGO_ENABLED=0: no C library, so the program is static
    CGO_ENABLED=0 go build -ldflags="-s -w" -o build/hello-go $A/hello.go
else
    echo "hello-go is left out. To add it: sudo apt install -y golang-go"
fi
if command -v rustc > /dev/null; then
    # +crt-static does the same as -static for C
    rustc -O -C target-feature=+crt-static -C strip=symbols -o build/hello-rust $A/hello.rs
else
    echo "hello-rust is left out. To add it: sudo apt install -y rustc"
fi

# Python needs no compiler: the script itself is the program.
cp $A/hello.py build/hello-py
chmod +x build/hello-py
