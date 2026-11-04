# Changelog

Every NRO handed out raises `fear2/VERSION` (0.<build>.<fix>); the Homebrew Menu icon shows it.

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
