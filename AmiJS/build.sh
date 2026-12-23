#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT=${1:-"$ROOT/build"}
CC=${CC:-m68k-amigaos-gcc}
NDK_FLAG=
if [ -n "${NDK_INCLUDE:-}" ]; then
    NDK_FLAG="-I$NDK_INCLUDE"
fi
mkdir -p "$OUT"
COMMON="-std=c99 -Wall -Wextra -Wno-unused-parameter -O2 -m68040"
"$CC" $COMMON -msoft-float -noixemul "$ROOT/mujs/main.c" "$ROOT/mujs/one.c" -lm -o "$OUT/AmiJS.soft.exe"
"$CC" $COMMON -m68881 -noixemul "$ROOT/mujs/main.c" "$ROOT/mujs/one.c" -lm -o "$OUT/AmiJS.fpu.exe"
"$CC" -std=c99 -Wall -Wextra -Werror -O2 -m68040 -msoft-float -noixemul $NDK_FLAG "$ROOT/launcher.c" -o "$OUT/AmiJS.exe"
printf '%s\n' "Built AmiJS.exe, AmiJS.soft.exe, and AmiJS.fpu.exe in $OUT"
