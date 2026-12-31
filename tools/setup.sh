#!/bin/sh
set -e
cd "$(dirname "$0")/.."
mkdir -p vendor && cd vendor

[ -d FreePSXBoot ] || git clone https://github.com/brad-lin/FreePSXBoot
(cd FreePSXBoot && git checkout -q 1976b3cadf1289d92eafd4a7eaf006b29c333c12 && cd builder && g++ -std=c++17 -I. -include cstring -w -o builder builder.cc)

[ -d pcsx_rearmed ] || git clone https://github.com/libretro/pcsx_rearmed
(cd pcsx_rearmed && git checkout -q e18c57469424764a191275868fa292da5899cb42 && git submodule update --init --depth 1 && make -f Makefile.libretro -j4 >/dev/null)
echo "setup done"
