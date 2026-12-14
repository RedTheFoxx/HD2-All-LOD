#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p scripts
"${ZIG:-zig}" cc -target x86-windows-gnu -shared -O2 -s -mstackrealign -Wall -Wextra -Werror HD2.CharacterLOD.c -ladvapi32 -o scripts/HD2.CharacterLOD.dll
mv scripts/HD2.CharacterLOD.dll scripts/HD2.CharacterLOD.asi
