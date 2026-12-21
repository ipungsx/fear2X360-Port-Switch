# fear2-nx

F.E.A.R. 2: Project Origin (Xbox 360) on the Nintendo Switch, natively. It is not an emulator: the game's PowerPC code
is statically recompiled to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk), built for the Switch as a
homebrew NRO, and frames are drawn by a native deko3d renderer from the game's translated shaders.

> [!NOTE]
> You need your own copy of the game. This repository contains no game data or game code: the code, the shaders and
> the NRO are all made on your own computer from your copy.

**Status: playable** (see [CHANGELOG.md](CHANGELOG.md) for release history and [fear2/PORTING.md](fear2/PORTING.md) for technical notes).

## Preview

<p align="center">
  <img src="docs/preview-menu.jpg" alt="F.E.A.R. 2 NX Main Menu" width="420" />
  <img src="docs/preview-gameplay.jpg" alt="F.E.A.R. 2 NX Gameplay" width="420" />
</p>

## Features

- Native PowerPC-to-AArch64 static recompilation (`default.xex`) with deko3d rendering, XMA audio, saves, and achievements.
- Single-tile 1x rendering mode (`1280x720`), cached manual vertex buffers & descriptor UBOs, and 96 MB geometry cache for improved stock-clock performance without sacrificing visual quality.
- In-game settings menu (**ZL + ZR + Minus**): render mode (`1-TILE` / `2-TILE`), language selector, frame rate cap, handheld GPU clock, texture filtering, shadows, post-process, decals, particles, early Z-test, occlusion queries, FPS counter, audio buffer, and vibration.

## Layout

| Folder | Contents |
| --- | --- |
| `fear2/` | The game project: CMake, Switch glue (`src/`), build scripts (`tools/`), codegen names and hints (`codegen/`), SDK patches (`sdk-patches/`) and host-tool patches (`host-patches/`) |
| `shaders/` | Shader toolchain: Xenos microcode -> HLSL -> SPIR-V -> shader library and DKSH cache |
| `sdk/` | **Submodule** -> `rexglue-sdk-nx` (`switch` branch, pinned at `f961303`) |
| `tools/switch/cmake/` | `switch-devkitA64.cmake`, the CMake toolchain file for devkitA64 |

## Build

Linux or WSL2 on Windows (a Mac works too): devkitA64, libnx and deko3d from [devkitPro](https://devkitpro.org)
(`sudo dkp-pacman -S switch-dev deko3d`), CMake, Ninja, Python 3, clang and the [Vulkan SDK](https://vulkan.lunarg.com).
Step by step (Indonesian): [INSTALL.md](INSTALL.md).

```sh
git clone --recursive https://github.com/ipungsx/fear2X360-Port-Switch.git fear2-nx && cd fear2-nx
python3 fear2/tools/stage_sd.py --game /path/to/fear2 -o sd/switch/fear2-nx
fear2/tools/build.sh /path/to/fear2
```

## SD card

```
sdmc:/switch/fear2-nx/
    fear2-nx.nro             fear2/out/sw/fear2.nro
    fear2_shaders.dslib      fear2/out/shaders/ (once made)
    shadercache_dksh.bin     fear2/out/shaders/ (once made)
    game/                    your game folder (default.xex, *.Arch01, default.archcfg, Game/, ...)
```

Start it in title takeover (hold R while starting any game, then open the Homebrew Menu): applet mode lacks the memory. Press **ZL + ZR + Minus** in-game to open the settings menu.

## Credits

- **[Ipungsx](https://github.com/ipungsx)** — F.E.A.R. 2: Project Origin Switch port, rendering/depth fixes, single-tile 1x & performance optimizations, and in-game settings menu.
- **[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)** (Tom Clay) & **[Xenia](https://xenia.jp)** (Ben Vanik and contributors) — Xbox 360 static recompilation runtime and kernel.
- **[rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx)** (nx-mod) & **[NFSMW-NX](https://github.com/StevensND/nfsmw-nx)** (StevensND) — Nintendo Switch (Horizon) layer, deko3d renderer, and shader tools.
- **[ds3-nx / ds2-nx / dantes-inferno-nx / gears2-nx](https://github.com/VasilkovND)** (VasilkovND) — Base Switch project layout, codegen pipeline, and SDK patches adapted for F.E.A.R. 2.
- **[XenosRecomp](https://github.com/hedge-dev/XenosRecomp)** (hedge-dev and contributors) — Xenos shader microcode to HLSL translator.
- **[devkitPro](https://devkitpro.org)** (`devkitA64`, `libnx`, `deko3d`, `uam`) and **[Hell's Gate](https://github.com/florinp93/hells-gate-recomp)** (florinp93) — Switch toolchain and codegen fixes.

Full license details and third-party libraries are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal

Unofficial fan port with no affiliation to Warner Bros. Interactive Entertainment or Monolith Productions. You provide
your own legally obtained copy of the game. No prebuilt files are distributed: the NRO contains code recompiled from
the game and the shader library holds the game's own shaders, so both are made on your own computer and are never
committed here (`.gitignore`). Running homebrew requires custom firmware, which violates Nintendo's terms.

Source code is GPL-3.0 ([LICENSE](LICENSE)); SDK changes BSD-3-Clause; shader translator changes MIT.
