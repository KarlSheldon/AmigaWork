#!/bin/sh
# Rebuild Lua 5.5.1 for AmigaOS 3.1 / 68040+ / hardware FPU.
set -eu
VERSION=5.5.1
ARCHIVE="lua-$VERSION.tar.gz"
SOURCE="lua-$VERSION"
SHA256=1c4b4068d67061f2a2231ad2b5422e77acea1487ea9890f6320af614f4373dce
TOOLPREFIX=${TOOLPREFIX:-/opt/amiga/bin}
if [ ! -f "$ARCHIVE" ]; then curl -L --fail -R -O "https://www.lua.org/ftp/$ARCHIVE"; fi
printf '%s  %s\n' "$SHA256" "$ARCHIVE" | sha256sum -c -
rm -rf "$SOURCE"
tar xzf "$ARCHIVE"
patch -d "$SOURCE" -p1 < AMIGA-PORT.patch
make -C "$SOURCE" amiga AMIGA_CC="$TOOLPREFIX/m68k-amigaos-gcc" AMIGA_AR="$TOOLPREFIX/m68k-amigaos-ar" AMIGA_RANLIB="$TOOLPREFIX/m68k-amigaos-ranlib"
cp "$SOURCE/src/lua" "$SOURCE/src/luac" "$SOURCE/src/liblua.a" .
printf '\nBuilt ./lua, ./luac, and ./liblua.a\n'
