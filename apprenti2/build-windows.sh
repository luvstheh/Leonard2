#!/bin/bash
# Versions Windows (PC classique et Snapdragon) avec Zig : pip install ziglang
set -e
cd "$(dirname "$0")"; net=$(realpath "${1:-reseau/meilleur.net}"); out=${2:-dist}; mkdir -p "$out"; d=$(mktemp -d)
printf '#include <cstddef>\nalignas(64) extern const unsigned char NETDATA[]={\n#embed "%s"\n};\nextern const size_t NETSIZE=sizeof(NETDATA);\n' "$net" > "$d/net.cpp"
F="-O3 -std=c++20 -fno-math-errno -fno-trapping-math -Wno-c23-extensions -static -s"
python3 -m ziglang c++ -target x86_64-windows-gnu -mcpu=x86_64_v3 $F src/*.cpp "$d/net.cpp" -o "$out/apprenti2-pc.exe"
python3 -m ziglang c++ -target aarch64-windows-gnu -mcpu=oryon_1 $F src/*.cpp "$d/net.cpp" -o "$out/apprenti2-snapdragon.exe"
mkdir -p "$out/cerveau"; cp "$net" "$out/cerveau/meilleur.net"; cp windows/* "$out/"; rm -rf "$d"
