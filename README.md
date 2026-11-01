# fear2-nx

F.E.A.R. 2: Project Origin (Xbox 360) on the Nintendo Switch, natively. It is not an emulator: the game's PowerPC code
is statically recompiled to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk), built for the Switch as a
homebrew NRO, and frames are drawn by a native deko3d renderer from the game's translated shaders. The repository is
made from [ds3-nx](https://github.com/VasilkovND/ds3-nx), the Dead Space 3 port, and uses the same Switch fork of the
SDK ([rexglue-sdk-nx](https://github.com/nx-mod/rexglue-sdk-nx)).

> [!NOTE]
> You need your own copy of the game. This repository contains no game data or game code: the code, the shaders and
> the NRO are all made on your own computer from your copy.

**Status: early bring-up, not playable yet.** See [fear2/PORTING.md](fear2/PORTING.md) for every step and problem.

## Layout

| Folder | Contents |
| --- | --- |
| `fear2/` | The game project: CMake, Switch glue (`src/`), build scripts (`tools/`), codegen names and hints (`codegen/`), SDK patches (`sdk-patches/`, from ds3-nx) and host-tool patches (`host-patches/`) |
| `shaders/` | Shader toolchain: Xenos microcode -> HLSL -> SPIR-V -> shader library and DKSH cache |
| `sdk/` | **Submodule** -> `rexglue-sdk-nx` (`switch` branch, pinned at `f961303`, the commit ds3-nx's patches target) |
| `tools/switch/cmake/` | `switch-devkitA64.cmake`, the CMake toolchain file for devkitA64 |

## Build

Linux or WSL2 on Windows (a Mac works too): devkitA64, libnx and deko3d from [devkitPro](https://devkitpro.org)
(`sudo dkp-pacman -S switch-dev deko3d`), CMake, Ninja, Python 3, clang and the [Vulkan SDK](https://vulkan.lunarg.com).
Step by step (Indonesian): [INSTALL.md](INSTALL.md).

```sh
git clone --recursive <this repository> fear2-nx && cd fear2-nx
python3 fear2/tools/stage_sd.py --game /mnt/d/fear2 -o sd/switch/fear2-nx
fear2/tools/build.sh /mnt/d/fear2
```

## SD card

```
sdmc:/switch/fear2-nx/
    fear2-nx.nro             fear2/out/sw/fear2.nro
    fear2_shaders.dslib      fear2/out/shaders/ (once made)
    shadercache_dksh.bin     fear2/out/shaders/ (once made)
    game/                    your game folder (default.xex, *.Arch01, default.archcfg, Game/, ...)
```

Start it in title takeover (hold R while starting any game, then the Homebrew Menu): applet mode lacks the memory.

## Legal

Unofficial fan port with no affiliation to Warner Bros. Interactive Entertainment or Monolith Productions. You provide
your own legally obtained copy of the game. No prebuilt files are distributed: the NRO contains code recompiled from
the game and the shader library holds the game's own shaders, so both are made on your own computer and are never
committed here (`.gitignore`). Running homebrew requires custom firmware, which violates Nintendo's terms.

Source code is GPL-3.0 ([LICENSE](LICENSE)); SDK changes BSD-3-Clause; shader translator changes MIT. Credits:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
