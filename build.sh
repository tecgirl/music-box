#!/bin/sh
# Music Box v1.9.0 - builds firmware/build/musicbox.fwsc, the package the page installs.
# Linux x86-64, or a Mac with Docker or Podman running. Everything fetched is pinned and checked by fm1-base's own script.
#   ./build.sh                 a development build
#   ./build.sh --release 1.9.0
set -eu
cd "$(dirname "$0")"
PIN=a40f9e8d9f907b8fb741e09f60bc1379c7a21ae1        # fm1-base, 26 December 2026
[ -d base/.git ] || git clone https://github.com/charlesvestal/fm1-base base
git -C base checkout -q "$PIN"
git -C base submodule update --init --recursive
base/tools/setup_toolchain.sh --only jieli,ac79-sdk
python3 -c "import PIL" 2>/dev/null || { echo "Pillow is needed: pip3 install pillow"; exit 1; }
python3 base/tools/build.py firmware "$@"
ls -l firmware/build/*.fwsc
