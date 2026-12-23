#!/bin/sh
# Rebuild CPython 3.11.18 for AmigaOS 3.x, 68040+ and hardware FPU.
# Requires source/Python-3.11.18.tgz and the complete AMIGA-PORT.patch from the package.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
WORK=${1:-"$ROOT/build"}
AMIGA_PREFIX=${AMIGA_PREFIX:-/opt/amiga}
JOBS=${JOBS:-2}
VERSION=3.11.18
ARCHIVE="$ROOT/source/Python-$VERSION.tgz"
PATCH="$ROOT/AMIGA-PORT.patch"
EXPECTED=5f62711b12470fd435f83f1451c1b1ef4a179aebc715c716874b0967567d814e
MATH_LIB="$AMIGA_PREFIX/m68k-amigaos/lib/libm020/libm881/libm.a"
printf '%s  %s\n' "$EXPECTED" "$ARCHIVE" | sha256sum -c -
mkdir -p "$WORK"
WORK=$(CDPATH= cd -- "$WORK" && pwd)
if [ -n "${BUILD_PYTHON:-}" ]; then NATIVE_PYTHON=$BUILD_PYTHON; else
 rm -rf "$WORK/native"; tar -xzf "$ARCHIVE" -C "$WORK"; mv "$WORK/Python-$VERSION" "$WORK/native"
 cd "$WORK/native"; ./configure --without-ensurepip --disable-test-modules; make -j "$JOBS" python
 NATIVE_PYTHON="$WORK/native/python"
fi
rm -rf "$WORK/target"; tar -xzf "$ARCHIVE" -C "$WORK"; mv "$WORK/Python-$VERSION" "$WORK/target"
cd "$WORK/target"; patch -p1 --no-backup-if-mismatch < "$PATCH"
touch configure Python/frozen_modules/getpath.h
export PATH="$AMIGA_PREFIX/bin:$PATH" PKG_CONFIG=/usr/bin/false
CC='m68k-amigaos-gcc -mcrt=ixemul' CXX='m68k-amigaos-g++ -mcrt=ixemul' AR='m68k-amigaos-ar' RANLIB='m68k-amigaos-ranlib' READELF='m68k-amigaos-readelf' CFLAGS='-O2 -m68040 -m68881 -fgnu89-inline -fno-strict-aliasing' CPPFLAGS="-I$WORK/target/Amiga/include" LDFLAGS='-m68040 -m68881 -mcrt=ixemul' MACHDEP_OBJS='Amiga/amiga_compat.o' ./configure --host=m68k-amigaos --build=x86_64-pc-linux-gnu --with-build-python="$NATIVE_PYTHON" --prefix=/PROGDIR --disable-shared --without-ensurepip --disable-test-modules --without-readline --disable-ipv6 --with-libm="$MATH_LIB" ac_cv_file__dev_ptmx=no ac_cv_file__dev_ptc=no ac_cv_sizeof_wchar_t=4 ac_cv_header_ieeefp_h=no ac_cv_header_libintl_h=no ac_cv_func_getgroups=no ac_cv_func_setgroups=no ac_cv_func_localtime_r=no ac_cv_func_gmtime_r=no ac_cv_type_socklen_t=yes
cp Modules/Setup.stdlib Modules/Setup.local
sed -i '0,/^\*shared\*$/s//*static*/' Modules/Setup.local
grep -q '^\*static\*$' Modules/Setup.local
make -j "$JOBS" python
make python
for symbol in math _socket _decimal _pickle binascii pyexpat; do m68k-amigaos-nm python | grep -q " _PyInit_${symbol}\$"; done
grep -a -q '\$STACK:1048576' python
! grep -q '^#define socklen_t ' pyconfig.h
cp python "$ROOT/python"
cp libpython3.11.a "$ROOT/libpython3.11.a"
sha256sum "$ROOT/python" "$ROOT/libpython3.11.a"
