# Porting notes: F.E.A.R. 2: Project Origin

F.E.A.R. 2 (Xbox 360, 2009, Monolith Productions / WBIE, LithTech Jupiter EX) on the Nintendo Switch as a homebrew
NRO. This file records the plan, what is known before the first run, and every problem met and what fixed it. The
reference for anything not repeated here is ds3-nx's `ds3/PORTING.md`, which this repository was made from.

## Status

| Step | State |
| --- | --- |
| Repository from ds3-nx: SDK submodule (rexglue-sdk-nx `f961303`), its 31 SDK patches (all apply), tools, renderer glue | done |
| Single-executable layout (no launcher DLL, no disc swap, no title update) | done |
| Host `rexglue` (v0.10.0 + Hell's Gate's codegen fixes + `host-patches/0001-dump-image`) | in progress |
| Codegen from `default.xex` | next |
| NRO links (devkitA64, on the user's machine) | |
| On the console: boot, shaders dumped, library and DKSH cache | |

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
