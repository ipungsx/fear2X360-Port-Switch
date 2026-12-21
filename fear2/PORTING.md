# Porting notes: F.E.A.R. 2: Project Origin

F.E.A.R. 2 (Xbox 360, 2009, Monolith Productions / WBIE, LithTech Jupiter EX) on the Nintendo Switch as a homebrew
NRO. This file records the plan, what is known before the first run, and every problem met and what fixed it. The
reference for anything not repeated here is ds3-nx's `ds3/PORTING.md`, which this repository was made from.

## Status

| Step | State |
| --- | --- |
| Repository from ds3-nx: SDK submodule (rexglue-sdk-nx `f961303`), its 31 SDK patches (all apply), tools, renderer glue | done |
| Single-executable layout (no launcher DLL, no disc swap, no title update) | done |
| Host `rexglue` (v0.10.0 + Hell's Gate's codegen fixes + `host-patches/0001-dump-image`, clang 20, x86-64-v3) | builds |
| Codegen from `default.xex` | done: 2 rounds, 48 branch targets named, 0 left; 144 units; 247,055 stack accesses, 31,577 helper calls inlined |
| Toolchain from source (`tools/switch/build_toolchain.sh`, `build_libs.sh`): GCC 16.1.0, binutils 2.46, newlib, libnx, deko3d, dekotools, switch-tools | done |
| NRO links | done: `fear2.nro` 51.9 MB, 824 build steps, 44,723 recompiled functions |
| On the console: boot, shaders dumped, library and DKSH cache | boots (run 1); 452 distinct shaders found in memory (run 3); library: 147/151 VS, 243/301 PS |

## What is known about the game

| | |
| --- | --- |
| Executable | `default.xex` 10.8 MB, XEX2, encrypted and compressed; original name `Loki_Xenon_F.exe` |
| Image | base `0x82000000`, entry `0x8215FC30`, stack 256 KB |
| XDK | 2.0.7645 (XAPILIB, XBOXKRNL, LIBCMT, D3D9, D3DX9, XGRAPHC, XNET, XAUD, X3DAUD, XMP, XONLINE, XHV) |
| Data | LithTech archives listed in `default.archcfg` as `d:\` paths: Layer01 (1.77 GB), Layer02 (1.47 GB), LayerA (533 MB), LayerL (313 B, a low-violence switch; `LowViolence/` holds the other one) |
| Videos | `Game/**/*.vib` (Bink); many are 4-byte placeholders |
| `autoexec.cfg` | `DisableMaterialsFromFile 1`, `MaxFPS 45` |

**Differences from Dead Space 3.** One executable: `default.xex` is the game, as in Dead Space 2's port, so there is
one generated tree (`generated/default`) and hooks build with it. No disc swap and no title update in the user's dump.
Different engine: none of ds3-nx's game-specific hooks (RenderWare Audio mixer, EA thread priorities, the scene-size
address) apply; `fear2_resolution` keeps the menu but its address is 0 until found. Videos are Bink, not VP6:
`sdk-patches/0009-ffmpeg-vp6` stays harmless, and a Bink decoder (FFmpeg has one) is to be checked on the first run.

### Files (SHA-256)

| File | SHA-256 |
| --- | --- |
| `default.xex` (user's dump) | `a58a5fc03b8b91f2f3ca787da37089f1d78f08b36cb127699214362e03d3ec69` |

## Plan for the first runs

1. Codegen: resolve the branch targets the analysis misses (`ADD_UNRESOLVED=1`), find the game's setjmp/longjmp
   (LIBCMT) and name them, then the gaps between functions (`find_code_gaps.py`).
2. Boot on the console: expect the ds3-nx list (memory mappings, unregistered indirect calls, XHV/XONLINE stubs).
3. Shaders: first start dumps them, `tools/shaders.sh` builds the library and DKSH cache.
4. Renderer: Jupiter EX is a deferred renderer too; start from ds3-nx's notes on clears, resolves and 16-bit targets.
5. CPU: profile, then `LOCALREGS=1`; the 45 FPS cap is raised or lowered to 30 for the Switch.

## Log

- 2026-11-01: repository created from ds3-nx (`06670fd`). Codegen script and CMake reduced to one module; app glue
  checks the game folder (`game/` beside the NRO); `stage_sd.py` rewritten for an extracted folder.
- 2026-11-02: toolchain built from source (the devkitPro package server is unreachable here); GCC's limits.h had to
  be regenerated to chain to newlib's (PATH_MAX), and deko3d needs dekotools' dekodef/dekomme. First NRO links
  (SHA-256 f001e8c677ae426e...). Not run yet: run 1 is the user's.
- Run 1 (build 1, user's console, firmware 22.1.0, title takeover, CPU 1326 MHz): **the game runs**. Boot, VFS,
  saves (Profile.ltp created), XMA audio and the menu music all work; 28-43 swaps/s with videos (m01.vib) streaming.
  Black screen: every draw skipped, "VS not identified" (10,298 of 11,966 in the first 10 s, then 83,636 of 88,590),
  `shaders: 0 loads ... objects 0`, and no `shaders_dump/`, because `fear2_shader_dump.cpp` is off (names.toml has no
  D3DDevice_Create*Shader). F.E.A.R. 2's code has no `lis 0x102A` (its D3D does not check the container magic), so
  the create functions are not found by that constant. Build 2: `fear2_shader_scan.cpp` walks the committed guest
  heaps at 8 s and every 15 s and writes every container (0x102A1100/01, sane sizes and offsets) to shaders_dump/
  with the hook's names and hash, so tools/shaders.sh works unchanged. Host shader tools ready here (dxc 1.9, spirv-val).
- Run 2 (build 2): std::terminate at start, "Function not implemented", from `fear2::shader_scan::Start`:
  `std::thread::detach()` (libnx has no pthread_detach). Two starts, same crash. Build 3 keeps the thread object
  for the life of the process instead of detaching it.
- Run 3 (build 3): the memory scan wrote 2,439 containers in about 3.5 minutes of play (1,829 in the first scan),
  up to 780k draws per 10 s, and 10 indirect calls to unregistered code. Build 4: the 226 gaps between functions
  (`find_code_gaps.py`) and the indirect targets named in names.toml; codegen converged in 4 rounds (45, 26, 11, 2).
- Library from run 3's dump: three problems. (1) The scanner named every file backwards: bit 0 *clear* is a pixel
  shader (XenosRecomp: `isPixelShader = (flags & 1) == 0`), so DXC compiled each with the other stage's profile
  (SV_Position in a ps, SV_IsFrontFace in a vs). Fixed in the scanner; the dump was renamed. (2) F.E.A.R. 2's
  constant tables leave out many booleans and registers: XenosRecomp now takes an undeclared CF boolean's bit from
  the runtime's packing (b0-b15 per stage, pixel << 16) and an undeclared or relatively addressed register from the
  stage's constant buffer. (3) The 2,439 containers are only 452 shaders (by their virtual part): the rest are copies
  whose physical part (the microcode) was already reused when the scan read them, and decode as garbage (vertex fetches
  at addresses past the code, `bad_alloc`). Every one of those has an intact twin, and identification is by microcode,
  so they just drop out. Result: 1,670 translated, 1,402 compiled; 147 of 151 VS and 243 of 301 PS covered; DKSH cache
  2,657 programs. Left: DXC errors from the translator (`tfetchND` overloads, brace balance in some jump layouts,
  undeclared sampler and interpolator names).
- Run 4 (build 4 + library): **first picture**, at 40 FPS in the menu, but only the top half of the scene, stretched
  to the full height. F.E.A.R. 2 draws its scene 2X-multisampled in two 672x720 tiles (predicated tiling: window
  offset 0 and -608, resolves of 640x720 each); ds3-nx's renderer drew every multisampled draw scaled up onto the 1x
  surface it aliases (Dead Space 2's 4X quarter-rate trick), which doubled the scene's height while the resolves read
  it at 1x. Build 5: multisampled draws are drawn at 1x; the old scaling is behind `fear2_msaa_cuarto` (4X only).
  Direct3D's own clears keep theirs. Also a trap in sub_826E3978 (a switch whose index, read twice from the same
  stack slot, came back different the second time: another thread wrote this thread's stack). To watch.
- Run 5 (build 5): full height now, but only the left half of the screen. The second tile's resolve goes to the
  first one's base moved by 0x13000, the tiled offset of texel (608, 0) at pitch 1280: D3D moves the base to the
  32-texel tile at the tile's window x and copies from x 32 of its EDRAM (texel 640). The renderer keys resolved
  textures by base, so the right half went to a texture nobody samples. Build 6 (`sdk-patches/0033`): a resolve to a
  base with no texture, inside one of the same pitch and height at a tile corner, is copied into that texture there.
- Run 7 (0.7.0): loading the checkpoint stops at a `brk` in sub_826E3978 (switch case out of range), the same place
  as run 4's crash, both with r1 = 7018EDF0. The index is read twice from r1+144 within a dozen instructions and the
  second read is out of range after the first was checked: something else writes this stack. 0.8.0: guest stacks
  get twice the requested size (minimum 64 KB) and 64 KB guards, and every stack range is logged, so a crash now
  tells which thread's stack sits next to it.
- Run 8 (0.8.0): same trap, now with r1 = 7026EDF0 at the top of its 512 KB stack, so not a neighbour's overflow.
  The `brk` is shared by two traps (GCC merges them) and x4 = 8 shows the first switch was in range: the trap came
  from the second, `switch (r7)` at bctr 826E4A3C, the inflate block type (btype = bits & 3). Its table has 4
  entries (826E4A50/60/78/88) after `cmplwi r8,3`; codegen kept 2, because the scan back from the bctr went past the
  block's start to `clrlwi r7,r8,31` (a 1-bit mask on the same register) and took it as a definitive bound. A
  dynamic-Huffman block (type 2) traps. 0.9.0 gives the table in names.toml. Of the game's 502 switches only this one
  disagrees with its bounds check (two others are fallback entries that start mid-function; their parent's switch is
  whole). The detection itself (FunctionScanner bounds: a clrlwi beyond a found cmpli) is to be fixed in the host
  rexglue. 0.8.0's larger stacks are kept: harmless, and the `[hilos]` lines are useful.
- Run 9 (0.9.0): checkpoint loads; the first level plays with most of the world black: 2.36 M draws skipped without
  a VS and 1.9 M without a PS per 10 s. Its scan wrote 2,456 containers. Correction to run 3's note: grouping by the
  virtual part (constant tables) undercounts, since many shaders share one table; the copies whose microcode was
  reused are recognised by fetches at addresses past their code instead (335 of the 348 decoded FETCH rejections).
  0.10.0: library from 4,275 containers, 2,422 compiled, after translator fixes (PRED_SET*_PUSHv and MAXAv operands,
  3D and 1D fetches on 2D-declared samplers, undeclared samplers, undeclared loop counts from SHADER_CONSTANT_LOOP_*
  passed in the shared block, sdk-patches/0036). The rest of the DXC failures are mostly broken copies (garbage
  control flow closing main early).
- Run 10 (0.10.0): the first level is lit and textured. Left: (1) skinned meshes collapse to a point: blend indices
  were uint4 inputs while F.E.A.R. 2 fetches them normalized (k_8_8_8_8) and multiplies by 255*3 itself; now float4
  in the translator and the renderer (sdk-patches/0037). (2) Right half darker: tile 2's depth resolve (1E4BC000 +
  0x13000) made a texture of its own; the tile-corner search now serves depth resolves too (sdk-patches/0038).
  (3) Choppy sound: 150-450 audout requests per 10 s found no data with the CPU at ~270% of 3 cores; 20 frames
  queued. 2.2 M draws per 10 s still have no VS (all have a PS).
- Run 11 (0.11.0): skinning fixed. Left: transparent gun and hands, walls seen through. Cause: EmulateClear took any
  multisampled draw without an identified VS and with the window scissor at 8192 for Direct3D's clear (a Dead Space
  rule); F.E.A.R. 2's whole scene is multisampled, so its unidentified draws became ~1,000 full-surface depth and
  color clears per frame (325k per 10 s). Now only a rect list is (Direct3D's clear shape). The unidentified VS are
  mostly containers whose microcode the scan found overwritten; 0.12.0 writes the live microcode of what it cannot
  identify (live_*.bin) and fear2/tools/graft_live.py joins it to the table the translator accepts. The library
  passed ds_shader_library's 4,096-shader limit (now 16,384). Settings menu rewritten for F.E.A.R. 2.
- Run 12 (0.12.0): still 3.07 M draws per 10 s without a VS and 298k emulated clears, but only three microcodes are
  behind them (PS n-1: depth passes). The live dump wrote 5: two VS (24, 27 words) and a PS were grafted to tables
  of their size; the 258-word skinned VS and a 15-word one have no container of their size in 10,548, so
  graft_live.py synthesizes one: an empty XDK constant table, no definitions (D3D uploads the literals with the
  constants), inputs added one per "FETCH sin elemento" the translator reports (generic usages; the renderer reads
  format and offset from the live fetch) and outputs per "sin interpolador @rN". 0.13.0 also turns the memory scan
  off by default.
- Run 13 (0.13.0): 0 draws without a VS, but 0 emulated clears and 131k renderer rejections (cause 108: rect
  lists): the 24- and 27-word VS grafted from live microcode (and a 15-word one) are Direct3D's clear shaders. Their
  draws, unidentified, were the clears; identified, they were drawn as geometry and rejected, and the scene was never
  cleared (smeared, blurred frames). 0.13.1 drops those grafts and graft_live.py excludes them by name.
- Run 14 (0.13.1): clears back (88k per 10 s), but 700k draws per 10 s skipped without a VS: the 24-word (no
  color target) and 27-word (pitch 320) VS draw depth passes as well as clears. 0.13.2: EmulateClear for any
  full-surface rect list whatever its VS (the renderer cannot draw rect lists anyway), and the small VS identified
  again, now synthesized: a grafted table brings definitions whose literals are read out of the live code.
- Run 15 (0.13.2), with a frame dump: the depth pre-pass works (the resolved depth shows the gun solid), but the
  colour stages show the gun and walls with holes. The trace has 184 draws with depthctl 00700222/00700223: EQUAL, no
  write, over the pre-pass. 0.13.3 draws EQUAL-without-write as LEQUAL (sdk-patches/0039).
- Run 16 (0.13.3), second frame dump: unchanged. The frame is a depth pre-pass, additive light passes (EQUAL), then
  per light: a stencil clear (rect list, depthctl 00008701: stencil REPLACE, depth write off), shadow volumes
  (1871C793 / E07C0793, two-sided, z-pass and z-fail) and the light where stencil = 0 (00700223). EmulateClear took
  the stencil clear for a depth clear ("msaa 1, mode 5: z=400->FFFFFF00"): the scene's depth went to far 16 times a
  frame, so later light passes drew whatever was behind the walls. 0.13.4: a stencil-only clear (bit 31 of the copy
  control, dkCmdBufClearDepthStencil without depth; sdk-patches/0041), and depth clamp on shadow volumes (0040).
- Run 17 (0.13.4), frame dump: walls fixed. The frame: tile 1 (draws 107-282) and tile 2 (283-484), each a pre-pass
  (world VS n2158, skinned gun/hands n3191, opaque, LEQUAL write), light passes (n3508 / n5210, additive, EQUAL),
  shadow volumes, decals (n1068/ps n2188, multiply, LEQUAL), then the HUD (Scaleform, 517+). The gun's depth is a
  constant (no banding in the dump): the view model at a fixed depth. Decals draw over it, and the bullet holes came
  out as light squares: the decal PS blends to white where its DXT1 has no hole, and the 0.13.3 LEQUAL workaround let
  the wall's additive light passes reach the decal quads (they are a hair in front). 0.13.5 turns it off and logs the
  game's depth biases and viewport depth ranges.
- Run 18 (0.13.5): decals fixed. The gun: the hand is seen through the pistol (one depth for the whole view model).
  The game sets no depth bias or viewport depth range for it (logged: only scale 1 offset 0). Cause: the renderer
  uploads constants up to EntradaShader::constantes_bytes, the last declared register, but undeclared registers are
  read by number (0.6's translator fallback, and the synthesized containers have no table at all), so they held
  stale values. 0.13.6: constantes_bytes is the whole stage (256 / 224 registers).
- Run 19 (0.13.6), frame dump: gun and hands still clamped to Z = 0 (solid black in 05_1E4BC000) and showing through
  each other / glowing white in additive light passes (06_1E124000). The 0042 log caught the real cause: the game sets
  `PA_SU_POLY_OFFSET_FRONT_OFFSET = -0.5` for the viewmodel, `dibujos.cpp` passed `-0.5 * ((1<<24)-1) = -8388607.5` to
  `dkCmdBufSetDepthBias`, and `deko3d` doubles `constantFactor` (`PolygonOffsetUnits = constantFactor * 2.0f`, OpenGL's
  2-ULP rule on Maxwell), turning `-0.5` into `-1.0` and clamping every viewmodel pixel to `Z = 0`. 0.13.7 halves the
  constant depth bias (`sdk-patches/0043`), registers `0x8239DAF0` in `names.toml`, extracts the XDBF title icon
  (`ns=2, id=0x8000`) from `default.xex` with author `Ipungsx`, and expands the settings menu to 17 scrollable graphics
  and performance options (`sdk-patches/0044`).
- 0.13.8 (lossless performance & language): hooked `sub_8210C578` (`fear2_FillPresentParameters`, `fear2_tiling.cpp`)
  to force `FSAAOverride = 0` (`D3DMULTISAMPLE_NONE`), dropping EDRAM usage from 1440 to 720 tiles (<= 1024) so
  `sub_82109D80`/`sub_8210CB58` switch natively to single-tile 1280x720 rendering without predicated tiling (~half the
  draws, clears, and resolves with identical 1x visuals); preserved single-tile stencil/depth rect clears in
  `fear2_gpu.cpp`; cached manual vertex storage buffers and precomputed descriptor UBOs (`sdk-patches/0046`); raised
  geometry cache to 96 MB; disabled unused resolved texture readbacks (`nfsmw_nativo_leer_resueltas_texels = 0`) and
  periodic debug captures/dumps/stack-profiler by default; wired `XGetLanguage` to `user_language` (`sdk-patches/0045`)
  with a `LANGUAGE` option in the settings menu; removed version text from the NRO icon.
