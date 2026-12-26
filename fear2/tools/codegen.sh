#!/bin/bash
# Generate the recompiled C++ of F.E.A.R. 2: Project Origin (Xbox 360) from your own default.xex, and its memory image.
# Nothing here is committed: the output is fear2/out/codegen/. (Adapted from ds3-nx's tools/codegen.sh, GPL-3.0.)
#
#   fear2/tools/codegen.sh <game folder with default.xex [and default.xexp]>
#   fear2/tools/codegen.sh --host        (only build the host rexglue tool)
#
# F.E.A.R. 2 has a single executable: default.xex (originally Loki_Xenon_F.exe, image 0x82000000, entry 0x8215FC30)
# is the game itself, not a launcher, so there is one generated tree (generated/default), as in Dead Space 2's port.
# A title update (default.xexp) is applied when it sits beside it.
#
# Steps (each skipped when already done):
#   1. ReXGlue SDK v0.10.0 for the host (only its `rexglue` tool is used), with Hell's Gate's codegen fixes
#      (https://github.com/florinp93/hells-gate-recomp, fetched at a pinned commit, never copied: it has no license
#      file) and ours (host-patches/: dump the loaded image). The build tree is removed afterwards.
#   2. The manifest: default.xex as the entry point, with codegen/names.toml (branch-target hints and the names of the
#      functions the Switch code hooks).
#   3. rexglue codegen. Branches to addresses that are no function entry stop the build and are listed as names.toml
#      entries to add (ADD_UNRESOLVED=1 adds them); run again. The traps left become gotos / tail calls
#      (patch_branch_traps.py).
#   4. CPU passes from ds3-nx / gears2-nx: patch_stack_access.py, patch_inline_calls.py and, with LOCALREGS=1,
#      patch_local_regs.py (off by default until the game runs as it is: every guest setjmp/longjmp must be known).
set -euo pipefail

if [ $# -ne 1 ]; then
  sed -n '2,24p' "$0" | sed 's/^# \{0,1\}//'
  exit 1
fi
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$ROOT/fear2/out"
CG="$OUT/codegen"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN)}"
LOCALREGS="${LOCALREGS:-1}"

HELLS_GATE_COMMIT="3ce3993b0f03c77353f8f10fdcd982160c9a2d18"   # 2026-10-16, v0.8.4-beta (as ds3-nx)
REXGLUE_TAG="v0.10.0"
# default.xex this build was tested with (SHA-256; fear2/PORTING.md, "Files"). Others are tried with a warning.
TESTED=""

if command -v sha256sum >/dev/null; then sha() { sha256sum "$1" | cut -d' ' -f1; }
else sha() { shasum -a 256 "$1" | cut -d' ' -f1; }; fi
mkdir -p "$OUT"

# 1. Host ReXGlue
HOST="$OUT/rexglue-host"
BIN="$HOST/out/$(uname -s | tr '[:upper:]' '[:lower:]' | sed 's/darwin/mac/')-$(uname -m | sed 's/x86_64/amd64/;s/aarch64/arm64/')"
REXGLUE="$BIN/rexglue"
if [ ! -x "$REXGLUE" ]; then
  HG="$OUT/hells-gate-recomp"
  if [ "$(git -C "$HG" rev-parse HEAD 2>/dev/null)" != "$HELLS_GATE_COMMIT" ]; then
    echo "== Hell's Gate $HELLS_GATE_COMMIT (its ReXGlue patch)"
    rm -rf "$HG"; mkdir -p "$HG"
    git -C "$HG" init -q
    git -C "$HG" remote add origin https://github.com/florinp93/hells-gate-recomp.git
    git -C "$HG" fetch -q --depth 1 origin "$HELLS_GATE_COMMIT"
    git -C "$HG" checkout -q FETCH_HEAD
  fi
  SRC="$OUT/rexglue-host-src"
  if [ ! -d "$SRC/.git" ]; then
    echo "== ReXGlue $REXGLUE_TAG (host)"
    git clone -q --branch "$REXGLUE_TAG" --depth 1 https://github.com/rexglue/rexglue-sdk.git "$SRC"
    git -C "$SRC" submodule update --init --recursive --depth 1 -j 8
  fi
  for p in "$HG/patches/sdk/rexglue-sdk-v0.10.0.patch" "$ROOT"/fear2/host-patches/*.patch; do
    if git -C "$SRC" apply --reverse --check "$p" 2>/dev/null; then continue; fi
    echo "== host patch: $(basename "$p")"
    git -C "$SRC" apply "$p"
  done
  echo "== build rexglue (host, several minutes)"
  # On x86-64 the SDK's byte-swap code uses SSSE3/AVX intrinsics: build for x86-64-v3 (any CPU since ~2013).
  ARCH_FLAGS=""
  # std::expected needs clang 19 or later with GCC's libstdc++: take the newest clang installed.
  HOST_CC=clang; HOST_CXX=clang++
  for v in 22 21 20 19; do command -v clang++-$v >/dev/null && { HOST_CC=clang-$v; HOST_CXX=clang++-$v; break; }; done
  [ "$(uname -m)" = x86_64 ] && ARCH_FLAGS="-march=x86-64-v3"
  cmake -S "$SRC" -B "$SRC/out/host" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$HOST_CC" -DCMAKE_CXX_COMPILER="$HOST_CXX" -DREXGLUE_USE_VULKAN=ON \
    -DCMAKE_C_FLAGS="$ARCH_FLAGS" -DCMAKE_CXX_FLAGS="$ARCH_FLAGS" > "$OUT/rexglue-host.log"
  cmake --build "$SRC/out/host" --target rexglue -j "$JOBS" >> "$OUT/rexglue-host.log"
  BUILT="$SRC/out/$(basename "$BIN")"
  [ -x "$BUILT/rexglue" ] || BUILT="$(dirname "$(find "$SRC/out" -type f -name rexglue -perm -u+x | head -1)")"
  [ -x "$BUILT/rexglue" ] || { echo "rexglue was not built (see $OUT/rexglue-host.log)"; exit 1; }
  rm -rf "$HOST"; mkdir -p "$(dirname "$BIN")"
  mv "$BUILT" "$BIN"
  rm -rf "$SRC" "$HG"
  if [ "$(uname -s)" = Darwin ]; then
    for p in $(otool -l "$REXGLUE" | awk '/LC_RPATH/{getline; getline; print $2}'); do
      install_name_tool -rpath "$p" @executable_path "$REXGLUE" 2>/dev/null || true
    done
    codesign -f -s - "$REXGLUE" 2>/dev/null || true
  fi
fi
# Its shared libraries sit beside it (Linux: no rpath to that folder).
export LD_LIBRARY_PATH="$BIN${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
if [ "$1" = --host ]; then
  echo "rexglue: $REXGLUE"
  exit 0
fi

GAME=$(cd "$1" && pwd)
[ -f "$GAME/default.xex" ] || { echo "$GAME/default.xex not found"; exit 1; }
FILES="default.xex"
[ -f "$GAME/default.xexp" ] && FILES="$FILES default.xexp"
if [ -n "$TESTED" ] && ! printf '%s\n' "$TESTED" | grep -qx "$(sha "$GAME/default.xex")"; then
  echo "warning: default.xex is not one this build was tested with (see fear2/PORTING.md); trying anyway"
fi

# 2. Project folder: the executable (copied: codegen refuses a link out of its game root) and the manifest.
mkdir -p "$CG/game"
for f in $FILES; do cmp -s "$GAME/$f" "$CG/game/$f" || cp "$GAME/$f" "$CG/game/$f"; done
python3 - "$ROOT/fear2/codegen/names.toml" "$CG/fear2_manifest.toml" <<'PY'
import sys
names, out = open(sys.argv[1]).read(), sys.argv[2]
new = ('[project]\nname = "fear2"\nsdk_version = "0.10.0"\ngame_root = "game"\n\n'
       '[entrypoint]\nfile_path = "game/default.xex"\nout_directory_path = "generated/default"\nincludes = []\n\n'
       + names)
try:
    if open(out).read() == new:
        sys.exit(0)
except OSError:
    pass
open(out, 'w').write(new)
PY
# A name the SDK already defines as __imp__<name> would replace the game's function with that stub.
for n in $(sed -n 's/^name = "\(.*\)"$/\1/p' "$ROOT/fear2/codegen/names.toml"); do
  if grep -rqE "__imp__$n\b" "$ROOT/sdk/src" "$ROOT/sdk/include" 2>/dev/null; then
    echo "codegen/names.toml: the SDK already defines __imp__$n; pick another name"; exit 1
  fi
done

# 3. Codegen (re-run only when an input changed) and 4. the passes.
STAMP="$CG/inputs.sha"
INPUTS=$( (cat "$CG"/game/* "$CG/fear2_manifest.toml" "$REXGLUE" \
  "$ROOT"/fear2/tools/patch_branch_traps.py "$ROOT"/fear2/tools/patch_stack_access.py \
  "$ROOT"/fear2/tools/patch_inline_calls.py "$ROOT"/fear2/tools/patch_local_regs.py
  echo "localregs=$LOCALREGS check=${PLR_CHECK:-0}"
  NAMES=$(sed -n 's/^name = "\(.*\)"$/\1/p' "$CG/fear2_manifest.toml" | paste -sd'|' -)
  cat $(find "$ROOT/fear2/src" "$ROOT/sdk/src" "$ROOT/sdk/include" -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \
    -o -name '*.cc' -o -name '*.inc' \) -not -path '*/codegen/*' 2>/dev/null | sort) | grep -oE "\b(sub_[0-9A-F]{8}|${NAMES:-sub_})\b" | sort -u) \
  | sha /dev/stdin)
M=default
if [ "$(cat "$STAMP" 2>/dev/null)" != "$INPUTS" ] || [ ! -f "$CG/generated/$M/sources.cmake" ]; then
  echo "== codegen"
  ST="$CG/staging"
  rm -rf "$ST"; mkdir -p "$ST"
  cp "$CG/fear2_manifest.toml" "$ST/"
  ln -s ../game "$ST/game"
  (cd "$ST" && REX_DUMP_IMAGE="$CG/image.bin" "$REXGLUE" --force codegen fear2_manifest.toml > "$CG/codegen.log" 2>&1) || {
    tail -20 "$CG/codegen.log"; exit 1; }
  UNRESOLVED=$(grep -oE 'Unresolved (b target|function|conditional branch to) 0x[0-9A-Fa-f]{8}' "$CG/codegen.log" | grep -oE '0x[0-9A-Fa-f]{8}' | sort -u || true)
  NAMES_FILE="$ROOT/fear2/codegen/names.toml"
  : > "$CG/unresolved.toml"
  NEW=0
  for a in $UNRESOLVED; do
    A=$(echo "${a#0x}" | tr '[:lower:]' '[:upper:]')
    grep -q "^\[entrypoint.functions.0x$A\]" "$NAMES_FILE" && continue
    NEW=$((NEW + 1))
    printf '[entrypoint.functions.0x%s]\nname = "unresolved_target_%s"\n' "$A" "$A" >> "$CG/unresolved.toml"
    if [ "${ADD_UNRESOLVED:-0}" = 1 ]; then
      printf '\n[entrypoint.functions.0x%s]\nname = "unresolved_target_%s"\n' "$A" "$A" >> "$NAMES_FILE"
    fi
  done
  if [ "$NEW" != 0 ]; then
    echo "codegen: $NEW branch targets that are no function (see $CG/codegen.log, $CG/unresolved.toml)."
    if [ "${ADD_UNRESOLVED:-0}" = 1 ]; then echo "added to fear2/codegen/names.toml: run again (new ones can appear)"
    else echo "add them to fear2/codegen/names.toml (ADD_UNRESOLVED=1 does it) and run again"; fi
    exit 1
  fi
  echo "== unresolved-branch traps"
  (cd "$ST" && python3 "$ROOT/fear2/tools/patch_branch_traps.py" generated/$M/*.cpp) > "$CG/patch_branch_traps.log" || {
    cat "$CG/patch_branch_traps.log"; exit 1; }
  head -1 "$CG/patch_branch_traps.log"
  echo "== generated-code passes for the CPU"
  (cd "$ST" && python3 "$ROOT/fear2/tools/patch_stack_access.py" generated/$M/*.cpp) > "$CG/patch_stack_access.log"
  tail -1 "$CG/patch_stack_access.log"
  (cd "$ST" && python3 "$ROOT/fear2/tools/patch_inline_calls.py" "$ROOT/fear2/src" "$ROOT/sdk/src" "$ROOT/sdk/include" \
    -- generated/$M/fear2_recomp.*.cpp) > "$CG/patch_inline_calls.log"
  tail -1 "$CG/patch_inline_calls.log" | cut -c1-160
  if [ "$LOCALREGS" = 1 ]; then
    (cd "$ST" && PLR_MAP="$CG/patch_local_regs.check.map" python3 "$ROOT/fear2/tools/patch_local_regs.py" \
      generated/$M/fear2_inline_helpers.h "$ROOT/fear2/src" "$ROOT/sdk/src" "$ROOT/sdk/include" \
      -- generated/$M/fear2_recomp.*.cpp) > "$CG/patch_local_regs.log" 2>&1 || { tail -20 "$CG/patch_local_regs.log"; exit 1; }
    tail -1 "$CG/patch_local_regs.log"
  fi
  # Copy only the files whose text changed, so Ninja rebuilds few units after a small change.
  python3 - "$ST/generated/$M" "$CG/generated/$M" <<'PY'
import filecmp, os, shutil, sys
new, old = sys.argv[1:]
os.makedirs(old, exist_ok=True)
names = set(os.listdir(new)); changed = 0
for n in sorted(names):
    a, b = os.path.join(new, n), os.path.join(old, n)
    if not os.path.isfile(b) or not filecmp.cmp(a, b, shallow=False):
        shutil.copy2(a, b); changed += 1
for n in set(os.listdir(old)) - names:
    os.remove(os.path.join(old, n))
print(f"generated/{os.path.basename(old)}: {changed} of {len(names)} files changed")
PY
  rm -rf "$ST"
  echo "$INPUTS" > "$STAMP"
fi
echo "codegen: $(ls "$CG"/generated/$M/*.cpp | wc -l | tr -d ' ') files in $CG/generated/$M"
for f in $FILES; do echo "$f: $(sha "$GAME/$f")"; done
