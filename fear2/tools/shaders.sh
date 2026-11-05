#!/bin/bash
# The deko3d shader library and DKSH cache, from your own copy: the shader containers the game created on the console
# (src/fear2_shader_dump.cpp writes them to shaders_dump/ beside the NRO; copy that folder to fear2/out/shaders_dump/),
# translated ahead of time (shaders/build_library.sh) and compiled for the console's GPU, so the game never compiles a
# shader while it runs. Nothing here is committed.
#
#   fear2/tools/shaders.sh        -> fear2/out/shaders/fear2_shaders.dslib and shadercache_dksh.bin (copy beside the NRO)
#
# Needs the Vulkan SDK's dxc and spirv-val (VULKAN_BIN, see shaders/README.md).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$ROOT/fear2/out"
DUMP="$OUT/shaders_dump"
[ -d "$DUMP" ] || { echo "$DUMP not found: copy shaders_dump/ from beside the NRO on the SD card"; exit 1; }
# The variants the console compiled in the background in earlier sessions (tools/dksh_variants.py) go in the cache too.
VARIANTS="$ROOT/fear2/dksh_variants.txt"
[ -f "$VARIANTS" ] || : > "$VARIANTS"
# Live microcode the NRO could not identify (live_*.bin): joined to the constant tables whose own microcode the scan
# found overwritten (tools/graft_live.py), with the translator built by the previous run.
if ls "$DUMP"/live_*.bin >/dev/null 2>&1 && [ -x "$OUT/shaders/bin/ds_hlsl" ]; then
  python3 "$ROOT/fear2/tools/graft_live.py" "$DUMP" "$OUT/shaders/bin/ds_hlsl" "$ROOT/shaders/XenosRecomp/shader_common.h"
fi
DKSH=1 VARIANTES="$VARIANTS" "$ROOT/shaders/build_library.sh" "$DUMP" "$OUT/shaders"
ls -la "$OUT/shaders/fear2_shaders.dslib" "$OUT/shaders/shadercache_dksh.bin"
