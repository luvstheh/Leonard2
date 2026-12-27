#!/bin/bash
# Linux : ./build.sh [reseau] [sortie]
set -e
cd "$(dirname "$0")"; net=$(realpath "${1:-reseau/meilleur.net}"); out=${2:-apprenti2}; s=$(mktemp --suffix=.S)
printf '.section .rodata\n.global NETDATA\n.global NETSIZE\n.balign 64\nNETDATA:\n.incbin "%s"\n1:\n.balign 8\nNETSIZE: .quad 1b-NETDATA\n.section .note.GNU-stack,"",@progbits\n' "$net" > "$s"
g++ -O3 -march=native -fno-math-errno -fno-trapping-math -std=c++20 src/*.cpp "$s" -o "$out" -pthread; rm -f "$s"
