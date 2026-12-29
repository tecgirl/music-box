#!/bin/sh
# Music Box v3.1.1 - builds firmware/build/musicbox.fwsc, the package the page installs.
# Linux x86-64, or a Mac with Docker or Podman running. Everything fetched is pinned and checked by fm1-base's own script.
#   ./build.sh                 a development build
#   ./build.sh --release 3.1.1
set -eu
cd "$(dirname "$0")"
PIN=a40f9e8d9f907b8fb741e09f60bc1379c7a21ae1        # fm1-base, 26 December 2026
[ -d base/.git ] || git clone https://github.com/charlesvestal/fm1-base base
git -C base checkout -q "$PIN"
git -C base submodule update --init --recursive
# Music Box's own update screen: only the drawing. The part that writes the flash is fm1-base's, untouched.
cp firmware/loader/ldr_screen.c firmware/loader/ldr_art.h base/bsp/loader/
t=$(mktemp -d)
cc -std=c11 -O1 -Wall -Wextra -Werror -Wno-unused-function -o "$t/screen" tests/test_update_screen.c
"$t/screen"
base/tools/setup_toolchain.sh --only jieli,ac79-sdk
python3 -c "import PIL" 2>/dev/null || { echo "Pillow is needed: pip3 install pillow"; exit 1; }
python3 base/tools/build.py firmware "$@"
# An FM-1 takes an update program of 20,000 bytes at most (bsp/chip/ota.c: 0x4E00 and its head), and refuses a bigger one
n=$(wc -c < firmware/build/loader/ota.bin | tr -d ' ')
echo "update program: $n of 20000 bytes"
[ "$n" -le 19600 ] || { rm -f firmware/build/*.fwsc; echo "The update program is too big for an FM-1 to take."; exit 1; }
ls -l firmware/build/*.fwsc
