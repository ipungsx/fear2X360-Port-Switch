#!/bin/bash
# Build devkitA64 (binutils 2.46.0, GCC 16.1.0, devkitPro newlib) from source with devkitPro's own patches, for
# machines that cannot reach pkg.devkitpro.org. Sources come over git from GitHub mirrors; the patches from
# devkitPro/buildscripts. Result: $DEVKITPRO/devkitA64 (default /opt/devkitpro).
#
#   tools/switch/build_toolchain.sh [work folder]
#
# Needs: gcc, g++, make, texinfo, bison, flex, libgmp-dev, libmpfr-dev, libmpc-dev, libisl-dev, zlib1g-dev.
set -euo pipefail
WORK="${1:-$HOME/dkp-src}"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
PREFIX="$DEVKITPRO/devkitA64"
TARGET=aarch64-none-elf
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"
mkdir -p "$WORK" && cd "$WORK"

fetch() {  # dir url ref
  [ -f "$1/.fetched" ] && return
  rm -rf "$1"; mkdir -p "$1"
  git -C "$1" init -q; git -C "$1" remote add origin "$2"
  git -C "$1" fetch -q --depth 1 origin "$3"; git -C "$1" checkout -q FETCH_HEAD
  touch "$1/.fetched"
}
fetch buildscripts https://github.com/devkitPro/buildscripts.git HEAD
fetch binutils https://github.com/gnutools/binutils-gdb.git refs/tags/binutils-2_46
fetch gcc https://github.com/gcc-mirror/gcc.git refs/tags/releases/gcc-16.1.0
fetch newlib https://github.com/devkitPro/newlib.git HEAD

P=buildscripts/patches
for x in "binutils binutils-2.46.0-1" "gcc gcc-16.1.0-1" "newlib newlib-4.6.0.20260123-4"; do
  set -- $x
  [ -f "$1/.patched" ] && continue
  (cd "$1" && patch -p1 -s < "../$P/$2.patch")
  touch "$1/.patched"
done

export PATH="$PREFIX/bin:$PATH"
COMMON="--prefix=$PREFIX --target=$TARGET --disable-nls --disable-werror --with-pkgversion=devkitA64"

if [ ! -x "$PREFIX/bin/$TARGET-ld" ]; then
  rm -rf b-binutils; mkdir b-binutils; cd b-binutils
  ../binutils/configure $COMMON --enable-64-bit-bfd --disable-gdb --disable-gdbserver --disable-sim --disable-gprofng \
    --enable-lto --enable-plugins --enable-poison-system-directories > ../binutils.log
  make -j"$JOBS" >> ../binutils.log 2>&1 && make install-strip >> ../binutils.log 2>&1
  cd ..
fi

# The flags of devkitPro's build-gcc-stage1.sh for devkitA64.
GCC_OPTS="--target=$TARGET --prefix=$PREFIX --enable-languages=c,c++,lto --with-gnu-as --with-gnu-ld --with-gcc
  --enable-cxx-flags=-ffunction-sections --disable-libstdcxx-verbose --enable-poison-system-directories
  --enable-threads=posix --disable-win32-registry --disable-nls --disable-debug --disable-libmudflap --disable-libssp
  --disable-libgomp --disable-libstdcxx-pch --enable-libstdcxx-time=yes --enable-libstdcxx-filesystem-ts
  --with-newlib=yes --with-native-system-header-dir=/include --with-sysroot=$PREFIX/$TARGET --enable-lto
  --disable-tm-clone-registry --disable-__cxa_atexit --with-bugurl=https://devkitpro.org
  --with-march=armv8 --enable-multilib --with-pkgversion=devkitA64 --with-system-zlib"
export CFLAGS_FOR_TARGET="-O2 -ffunction-sections -fdata-sections"
export CXXFLAGS_FOR_TARGET="-O2 -ffunction-sections -fdata-sections"
if [ ! -f b-gcc/.stage1 ]; then
  rm -rf b-gcc; mkdir b-gcc; cd b-gcc
  ../gcc/configure $GCC_OPTS > ../gcc.log
  make -j"$JOBS" all-gcc >> ../gcc.log 2>&1 && make install-gcc >> ../gcc.log 2>&1
  touch .stage1; cd ..
fi
if [ ! -f b-newlib/.done ]; then
  rm -rf b-newlib; mkdir b-newlib; cd b-newlib
  ../newlib/configure --prefix="$PREFIX" --target=$TARGET --disable-newlib-supplied-syscalls --enable-newlib-mb \
    --disable-newlib-wide-orient --enable-newlib-register-fini > ../newlib.log
  make -j"$JOBS" >> ../newlib.log 2>&1 && make install >> ../newlib.log 2>&1
  touch .done; cd ..
fi
if [ ! -f b-gcc/.stage2 ]; then
  cd b-gcc
  make -j"$JOBS" all >> ../gcc.log 2>&1 && make install-strip >> ../gcc.log 2>&1
  touch .stage2; cd ..
fi
# GCC was configured before newlib's headers were installed, so its limits.h does not chain to newlib's (no PATH_MAX):
# put back the wrapper GCC makes when a target limits.h exists.
INC="$("$PREFIX/bin/$TARGET-gcc" -print-file-name=include)"
cat gcc/gcc/limitx.h gcc/gcc/glimits.h gcc/gcc/limity.h > "$INC/limits.h"
cp gcc/gcc/gsyslimits.h "$INC/syslimits.h"
"$PREFIX/bin/$TARGET-gcc" --version | head -1
