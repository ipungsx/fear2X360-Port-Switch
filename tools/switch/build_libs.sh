#!/bin/bash
# After build_toolchain.sh: devkitA64's make rules, general-tools, switch-tools (elf2nro, nacptool), libnx and deko3d,
# built from their GitHub sources into $DEVKITPRO (default /opt/devkitpro).
#   tools/switch/build_libs.sh [work folder]
set -euo pipefail
WORK="${1:-$HOME/dkp-src}"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITA64/bin:$DEVKITPRO/tools/bin:$PATH"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"
cd "$WORK"
clone() { [ -d "$1" ] || git clone -q --depth 1 "$2" "$1"; }
clone devkita64-rules https://github.com/devkitPro/devkita64-rules.git
clone general-tools https://github.com/devkitPro/general-tools.git
clone switch-tools https://github.com/switchbrew/switch-tools.git
clone libnx https://github.com/switchbrew/libnx.git
clone deko3d https://github.com/devkitPro/deko3d.git
clone dekotools https://github.com/fincs/dekotools.git

echo "== rules"
make -C devkita64-rules install DESTDIR="" prefix="$DEVKITA64" >/dev/null 2>&1 || cp devkita64-rules/base_* devkita64-rules/*_rules "$DEVKITA64/" 2>/dev/null || true
for t in general-tools switch-tools; do
  echo "== $t"
  (cd $t && { [ -x configure ] || ./autogen.sh >/dev/null 2>&1 || autoreconf -fi >/dev/null 2>&1; } &&
   ./configure --prefix="$DEVKITPRO/tools" >/dev/null && make -j"$JOBS" >/dev/null && make install >/dev/null)
done
echo "== dekotools (dekodef, dekomme: deko3d needs them)"
(cd dekotools && meson setup b --prefix="$DEVKITPRO/tools" >/dev/null && ninja -C b install >/dev/null)
echo "== libnx"
make -C libnx/nx -j"$JOBS" >/tmp/libnx.log 2>&1 && make -C libnx/nx install >>/tmp/libnx.log 2>&1
echo "== deko3d"
make -C deko3d -j"$JOBS" >/tmp/deko3d.log 2>&1 && make -C deko3d install >>/tmp/deko3d.log 2>&1
ls "$DEVKITPRO/libnx/lib"
