# Changelog

Every NRO handed out raises `fear2/VERSION` (0.<build>.<fix>); the Homebrew Menu icon shows it.

## 0.14.1

- **Fixed alternating-frame HUD/post-process flicker (`fear2_app.h`)**: restored `nfsmw_dk_geometria_confianza` to `1` (was `2` in 0.14.0). F.E.A.R. 2 double-buffers dynamic post-process and Scaleform HUD vertex buffers across even/odd frames, so skipping checks on alternate frames could pin stale dynamic geometry on one frame parity until evicted. All major 0.14.0 gains (`LOCALREGS=1`, Early-Z with read-only stencil, double-buffered zero-copy swap, and partial submit 80) remain active.
- **Hardened partial submits & double-buffered lazy frontbuffer (`sdk-patches/0050`)**: rebinds `RenderDk` descriptor sets and disables the tiled cache immediately after `Nucleo::EnviarParcial()` so interleaved `Presentar` queue submissions cannot leave the wrong descriptor set bound, and tracks both double-buffered frontbuffer addresses in `frontal_obsoleta_[2]`.

## 0.14.0

- **CPU local register promotion (`LOCALREGS=1`)**: enabled `patch_local_regs.py` by default in `fear2/tools/codegen.sh` (verified `default.xex` has no guest `setjmp`/`longjmp`, and SEH unwind imports stay synced), promoting PowerPC registers from `ctx` memory into native AArch64 registers across all recompiled functions for major CPU gains with zero visual change.
- **Double-buffered zero-copy frontbuffer swap (`sdk-patches/0049`)**: tracks both alternating frontbuffers (`ultimo_frontal_` and `penultimo_frontal_`) so `nfsmw_nativo_frontal_perezoso` presents directly from the render target instead of copying 1280x720 every frame.
- **Early-Z with read-only stencil (`sdk-patches/0049`)**: enables `early_fragment_tests` for pixel shaders that discard when stencil test is enabled in read-only mode (all stencil ops `KEEP`, such as F.E.A.R. 2's lighting passes over the depth pre-pass).
- **Reduced GPU idle gap & ring-thread hashing (`fear2_app.h`)**: lowered partial submit threshold (`nfsmw_dk_envio_parcial = 80`) to overlap GPU work earlier in each frame, and enabled `nfsmw_dk_geometria_confianza = 2` to halve redundant hashing of static meshes verified unchanged for 16+ frames.

## 0.13.10

- Fixed first-person weapon and hands turning pitch black (`RGB 0,0,0`) when hit by the player's own shadow (`sdk-patches/0048`): skips stencil shadow masking on first-person viewmodel light passes (`PA_SU_POLY_OFFSET_FRONT_OFFSET <= -0.25`) while keeping all dynamic world/character shadows intact.

## 0.13.9

- Fixed Z-PASS shadow volumes corrupting stencil on the weapon and nearby surfaces (`sdk-patches/0047`): restricted `depthClampEnable` to Z-FAIL shadow volumes (`zfail != KEEP`) only, preventing Z-PASS geometry behind the camera (`Z < 0`) from clamping to `Z = 0` and falsely passing `Z < Z_weapon`.
- Restored geometry cache size (`nfsmw_dk_geometria_mb`) to `64` MB to save 32 MB of Switch GPU memory during level loads while keeping `1-TILE (FAST)`, manual vertex/UBO caching, disabled readbacks, and language selector active.

## 0.13.8

- Single-tile 1x rendering mode (`fear2_tiling.cpp`, `fear2_FillPresentParameters` hook): forces `FSAAOverride = 0`
  (`D3DMULTISAMPLE_NONE`) at 1280x720 so the engine natively uses 1 tile (720 EDRAM tiles <= 1024) instead of 2-tile
  2xMSAA predicated tiling. Since deko3d already renders 1x, visuals are identical while main-scene draws, clears,
  and partial resolves drop by roughly half. Stencil-only and depth-only rect clears are preserved under single-tile
  mode (`fear2_gpu.cpp`). Toggleable in settings (`RENDER MODE: 1-TILE / 2-TILE`).
- Manual vertex buffer & descriptor UBO caching (`sdk-patches/0046`): routes shader-fetched vertex storage buffers
  (`ranuras_manuales`) through `AlmacenGeometria` and per-work deduplication, expands the geometry cache to 96 MB, and
  precomputes/caches the manual vertex descriptor UBO once per vertex layout per work.
- Disabled unused GPU-to-CPU resolved texture readbacks (`nfsmw_nativo_leer_resueltas_texels = 0`, toggleable in
  settings) and disabled periodic debug auto-captures, auto-dumps, draw traces, and stack profiler by default to
  eliminate SD/GPU stutters.
- Language option in settings menu (`ENGLISH`, `JAPANESE`, `GERMAN`, `FRENCH`, `SPANISH`, `ITALIAN`, `POLISH`,
  `RUSSIAN`), wired through `XGetLanguage` (`sdk-patches/0045`) and `XCONFIG_USER_LANGUAGE`.
- Removed version text overlay from the `.nro` icon (`fear2/tools/make_icon.py`).

## 0.13.7

- First-person gun and hands no longer transparent / showing through each other: F.E.A.R. 2 draws the viewmodel with a
  constant depth bias of `-0.5`, and `deko3d`'s `dkCmdBufSetDepthBias` doubles `constantFactor` (OpenGL's 2-ULP rule
  on Maxwell), turning `-0.5` into `-1.0` and clamping the entire weapon and hands to `Z = 0`. Constant depth bias is
  now halved before passing to `deko3d` (`sdk-patches/0043`).
- NRO icon extracted from `default.xex`'s embedded XDBF title icon (`fear2/tools/make_icon.py`), author set to
  `Ipungsx`.
- Added unregistered indirect call target `0x8239DAF0` to `fear2/codegen/names.toml`.
- Expanded settings menu (`ZL + ZR + Minus`) to 17 scrollable graphics & performance options (shadows, post-process,
  decals, particles, mipmaps, early Z-test, occlusion queries, color/depth compression, duplicate clear skip, gamma
  ramp, frame rate caps down to 20 FPS, GPU clock, texture filtering, FPS counter, audio buffer, vibration) with a
  larger 58x15 overlay canvas (`sdk-patches/0044`).

## 0.13.6

- First-person gun and hands showing through each other: the renderer uploaded each shader's constants only up to the
  last register its table declares, while the translator reads the registers a table leaves out straight from the
  constant buffer. The synthesized and partially-declared shaders read stale bone and projection rows. All registers
  are uploaded now.

## 0.13.5

- Bullet holes as light squares: the 0.13.3 workaround (depth EQUAL drawn as LEQUAL) let the wall's light passes
  light the decals too. Off again (the real cause was the stencil-only clears, fixed in 0.13.4).
- The depth bias and the viewport depth range the game sets are logged once each, to find why decals draw over the
  first-person gun (`sdk-patches/0042`).

## 0.13.4

- The real cause of the see-through walls and gun: before each light's shadow volumes the game clears only the stencil
  (a Direct3D clear with depth write off), and the emulated clear reset the scene's depth too, 16 times a frame. Now
  a stencil-only clear leaves depth alone (`sdk-patches/0041`).
- Depth clamp for stencil shadow volumes, so their far ends are not cut by the far plane (`sdk-patches/0040`).

## 0.13.3

- Gun, hands and walls seen through in patches: the colour passes draw with depth test EQUAL over a depth pre-pass,
  and the two passes' depths are not always bit-equal here. EQUAL without a depth write is drawn as LEQUAL
  (`sdk-patches/0039`, cvar `deko_z_igual_como_menor_igual`). Found with a frame dump (ZL + ZR + Left).

## 0.13.2

- Walls seen through again in 0.13.1: the 24- and 27-word shaders are not only Direct3D's clears, the game draws its
  depth passes with them too (700k draws per 10 s, no color target, no PS). A clear is now told by its shape (a rect
  list over the whole surface), whether its shader is identified or not, and the shaders are identified for the
  depth passes. Live vertex shaders are synthesized (no borrowed literal constants) rather than grafted.

## 0.13.1

- Blurred, smeared picture in 0.13.0: two of the shaders grafted from live microcode were Direct3D's own clear
  shaders. Identified, their clears became ordinary draws (rejected by the renderer: rect lists) and the scene was
  never cleared. They are left unidentified again, so the clears are emulated as before, and kept out of grafting.

## 0.13.0 (build 13)

- The last unidentified vertex shaders: three microcodes made the 3 million draws per 10 s without a VS. Two were
  joined to their tables (`graft_live.py`); the 258-word skinned depth-pass shader has no container anywhere in the
  dumps, so a container is synthesized for it (empty constant table, one input per fetch, one output per export, as
  the translator asks). That pass lays down the scene's depth: without it walls let the next room through and the gun
  showed only its lighting layers.
- Memory scan off by default (`fear2_shader_scan`): each round took 8-9 s of a core. Unknown live microcode is still
  written (once per shader, no cost).

## 0.12.0 (build 12)

- Walls seen through and the gun and hands transparent: a multisampled draw whose vertex shader was not identified
  was taken for a Direct3D clear when its window scissor covered the surface, and F.E.A.R. 2 draws its whole scene
  multisampled, so about 1,000 full-surface clears of depth and color ran each frame. Only Direct3D's clear shape (a
  rect list) is taken for one now. Also a large GPU saving.
- Settings menu (ZL + ZR + Minus): frame rate cap (the game's 45, 40 or 30), texture filtering (trilinear or 2x to 16x
  anisotropic), FPS counter, handheld GPU clock (307, 384, 460 MHz), audio buffer (53, 107, 160 ms), vibration. Kept in
  `fear2_opciones.txt` beside the NRO.
- Shaders the library lacks are written from what the GPU loads (`shaders_dump/live_*.bin`) and joined offline to the
  constant tables whose own microcode the memory scan found overwritten (`fear2/tools/graft_live.py`).
- Shader library: 8,522 containers, 4,465 compiled; its limit raised from 4,096 to 16,384 shaders.

## 0.11.0 (build 11)

- Skinned models (characters, hands and weapons, vehicles): blend indices are float inputs now (`sdk-patches/0037`).
  F.E.A.R. 2 stores them as normalized bytes and its shaders scale them by 255 and 3 to find the bone rows; as
  integer inputs they were scaled twice, the bone rows fell outside the array and the vertices collapsed to a point.
- Right half of the screen darker: the second tile's depth resolve now lands in the first tile's texture, as color
  did since 0.6 (`sdk-patches/0038`).
- Gameplay sound: 20 audio frames queued (107 ms) instead of 10; the game's audio thread is late when the CPU is busy.
- Shader library from the second gameplay dump: 6,317 containers, 3,434 compiled.

## 0.10.0 (build 10)

- Shader library from the first level's dump (4,275 containers): 2,422 shaders compiled, up from 1,402.
- Translator fixes for F.E.A.R. 2's shaders: vector predicate pushes and MAXA on single components; light volumes
  declared 2D but fetched 3D; 1D fetches as a row of a 2D texture; samplers missing from the constant table bound by
  register; loop counts missing from the constant table read from the GPU's loop constants.
- The 32 loop constants are passed to shaders in the shared constant block (`sdk-patches/0036`, 40 float4 now).

## 0.9.0 (build 9)

- Fixes the crash while loading a checkpoint. The game's inflate (zlib) routine, `sub_826E3978`, had its block-type
  switch recompiled with 2 of its 4 cases: the codegen's table detection took an unrelated `clrlwi` for the bound.
  The first dynamic-Huffman block (type 2) hit the "case out of range" trap. The table is now given in
  `fear2/codegen/names.toml` (`[[entrypoint.switch_tables]]`).

## 0.8.0 (build 8)

- Guest thread stacks twice the size the game asks for (at least 64 KB) with 64 KB guards
  (`sdk-patches/0035`, cvar `pila_invitado_factor`): loading a checkpoint stopped at a trap in `sub_826E3978`, a
  switch whose index read from the stack changed between two reads, which looked like another thread writing into that stack (it was not: see 0.9.0).
  Each stack is logged (`[hilos]`).

## 0.7.0 (build 7)

- Shader scan runs while playing (with the library loaded), for 30 minutes: the first level's walls and characters
  were missing from the library and were skipped, leaving only fire on black.
- k_10_11_11 normals and tangents into float shader inputs, decoded in the shader (`sdk-patches/0034`).
- Icon with the version number; version kept in `fear2/VERSION`.

## Builds 1-6 (shown as 0.0.1)

- 6: the second half of the 2-tile scene resolves into the same texture (`sdk-patches/0033`): full-width picture.
- 5: 2X-multisampled scene drawn at 1x (it was doubled in height: top half, zoomed).
- 4: 226 hidden functions named; first shader library (452 distinct shaders from the memory scan).
- 3: shader containers collected from guest memory (`fear2_shader_scan.cpp`); no `pthread_detach` on libnx.
- 1-2: first boot: menus, saves, audio and videos, black screen (no shaders yet).
- Repository created from ds3-nx: SDK submodule, SDK patches, build scripts, renderer glue, adapted to F.E.A.R. 2's
  single `default.xex`.
