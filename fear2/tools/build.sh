#!/bin/bash
# Build fear2-nx.nro with devkitPro's toolchain on Linux, WSL2 (Windows) or a Mac. Adapted from ds3-nx's build_mac.sh.
#
# Once:
#   1. devkitPro (https://devkitpro.org/wiki/Getting_Started), then:  sudo dkp-pacman -S switch-dev deko3d
#      On WSL2 (Ubuntu): install devkitPro's pacman for Debian/Ubuntu, not the Windows installer.
#   2. cmake, ninja, python3, git, clang (Ubuntu: sudo apt install cmake ninja-build python3 git clang, plus the SDL
#      build dependencies the host rexglue tool needs: libasound2-dev libxcursor-dev libxi-dev libxrandr-dev ...)
#   3. The Vulkan SDK (https://vulkan.lunarg.com/, for dxc and spirv-val: the shaders)
#
# Then, from the repository root, with your game folder (the one holding default.xex):
#   fear2/tools/build.sh <game folder>        e.g. fear2/tools/build.sh /mnt/d/fear2   (WSL sees D:\ as /mnt/d)
# It generates the code (tools/codegen.sh), the shaders (tools/shaders.sh, once the console has dumped them into
# shaders_dump/ beside the NRO and you copied that folder to fear2/out/shaders_dump/) and the NRO:
#   fear2/out/sw/fear2.nro                    -> sdmc:/switch/fear2-nx/fear2-nx.nro
#   fear2/out/shaders/fear2_shaders.dslib     -> beside it
#   fear2/out/shaders/shadercache_dksh.bin    -> beside it
# SD=<folder> also copies those three there when they changed.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
[ $# -eq 1 ] || { sed -n '2,19p' "$0" | sed 's/^# \{0,1\}//'; exit 1; }
GAME="$1"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"

[ -x "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-g++" ] || { echo "devkitA64 not found in $DEVKITPRO (step 1)"; exit 1; }
[ -f "$DEVKITPRO/libnx/lib/libdeko3d.a" ] || { echo "deko3d not installed: sudo dkp-pacman -S deko3d"; exit 1; }

cd "$ROOT"
if [ ! -f sdk/CMakeLists.txt ]; then
  echo "== sdk submodule"
  git submodule update --init sdk
fi
if [ ! -f sdk/thirdparty/uam/uam_api.h ]; then
  echo "== Switch third-party sources"
  (cd sdk && python3 tools/switch_setup.py)
fi

# Fixes to the SDK that the game needs and that are not upstream yet (fear2/sdk-patches/), in order. Several touch the
# same files, so a patch already applied cannot always be recognised by reverse-applying it alone once a later one is
# on top: what was applied is recorded in fear2/out/sdk-patches.applied (name and hash). A patch not recorded is
# applied, or recorded if it is already there (reverse-applies).
APPLIED="$ROOT/fear2/out/sdk-patches.applied"
mkdir -p "$ROOT/fear2/out"
touch "$APPLIED"
for p in "$ROOT"/fear2/sdk-patches/*.patch; do
  [ -f "$p" ] || continue
  entry="$(basename "$p") $(sha256sum "$p" | cut -d' ' -f1)"
  grep -qxF "$entry" "$APPLIED" && continue
  if git -C sdk apply --check "$p" 2>/dev/null; then
    echo "== sdk patch: $(basename "$p")"
    git -C sdk apply "$p"
  elif git -C sdk apply --reverse --check "$p" 2>/dev/null; then
    echo "== sdk patch already applied: $(basename "$p")"
  else
    echo "sdk patch $(basename "$p") does not apply to sdk/ (changed by hand, or an older version of it applied?)"
    exit 1
  fi
  echo "$entry" >> "$APPLIED"
done

# sdk/tools/switch_setup.py copied the SDK's Switch overlay (sdk/switch/overlay/: FFmpeg's configuration) into
# sdk/thirdparty/ before the patches above; a patch that changes the overlay (0009, the VP6 decoder) is copied again.
(cd sdk/switch/overlay && find . -type f) | while read -r f; do
  cmp -s "sdk/switch/overlay/$f" "sdk/thirdparty/$f" || { cp "sdk/switch/overlay/$f" "sdk/thirdparty/$f"; echo "== overlay: $f"; }
done

"$ROOT/fear2/tools/codegen.sh" "$GAME"
if [ -d fear2/out/shaders_dump ] && { [ ! -f fear2/out/shaders/shadercache_dksh.bin ] || [ "${SHADERS:-0}" = 1 ]; }; then
  "$ROOT/fear2/tools/shaders.sh"
fi

# Configure only the first time (or with RECONFIGURE=1): afterwards Ninja re-runs CMake by itself when a CMake file
# changes.
if [ ! -f fear2/out/sw/build.ninja ] || [ "${RECONFIGURE:-0}" = 1 ]; then
  echo "== configure"
  cmake -S fear2 -B fear2/out/sw -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/tools/switch/cmake/switch-devkitA64.cmake" \
    -DREXSDK_DIR="$ROOT/sdk" -DFEAR2_CODEGEN_DIR="$ROOT/fear2/out/codegen" -DREXGLUE_SWITCH_DEKO3D=ON
fi

# The mirror of the generated tree (tools/prepare_tree.py) is made at configure time: refreshed here as well, for files
# the codegen passes add (fear2_inline_helpers.h) and changes to the Switch PCH (tools/make_nx_pch.py).
for m in default; do python3 fear2/tools/prepare_tree.py fear2/out/codegen/generated/$m fear2/out/sw/generated_nx/$m | tail -1; done

echo "== build ($JOBS jobs)"
cmake --build fear2/out/sw -j "$JOBS"
ls -la fear2/out/sw/fear2.nro
ls -la fear2/out/shaders/fear2_shaders.dslib fear2/out/shaders/shadercache_dksh.bin 2>/dev/null ||
  echo "no shader library yet: the first start on the console dumps the game's shaders (INSTALL.md)"
# Every NRO's ELF is kept, named by the NRO's SHA-256 (first 16 digits): the console's rex_perfil.log and rex_crash.log
# give image offsets, and only the ELF of the very NRO that ran turns them into names.
mkdir -p fear2/out/elf
cp fear2/out/sw/fear2 "fear2/out/elf/$(sha256sum fear2/out/sw/fear2.nro | cut -c1-16).elf"
if [ -n "${SD:-}" ]; then
  mkdir -p "$SD"
  for f in sw/fear2.nro:fear2-nx.nro shaders/fear2_shaders.dslib:fear2_shaders.dslib \
           shaders/shadercache_dksh.bin:shadercache_dksh.bin; do
    [ -f "fear2/out/${f%%:*}" ] || continue
    cmp -s "fear2/out/${f%%:*}" "$SD/${f##*:}" || { cp "fear2/out/${f%%:*}" "$SD/${f##*:}"; echo "== copied ${f##*:} to $SD"; }
  done
fi
