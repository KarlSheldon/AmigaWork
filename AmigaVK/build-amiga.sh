#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${CROSS:=/opt/amiga/bin/m68k-amigaos-gcc}"
: "${AR:=/opt/amiga/bin/m68k-amigaos-ar}"
: "${RANLIB:=/opt/amiga/bin/m68k-amigaos-ranlib}"
export CROSS AR RANLIB
make clean
make host-test
make amiga
printf '\nBuilt files:\n'
ls -l AmigaVKDemo libAmigaVK.a
