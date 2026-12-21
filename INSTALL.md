# Instalasi fear2-nx (F.E.A.R. 2 untuk Nintendo Switch)

> Status: sudah bisa dimainkan di Nintendo Switch. Lihat `CHANGELOG.md` untuk daftar pembaruan dan `fear2/PORTING.md`
> untuk catatan teknis.

Tidak ada berkas jadi yang dibagikan: kode game, shader, dan NRO dibuat di komputer Anda **dari salinan game milik
Anda sendiri**.

## Kebutuhan

| Apa | Rincian |
| --- | --- |
| Nintendo Switch | Custom firmware **Atmosphère** dengan Homebrew Menu |
| microSD | Kosong sekitar **6 GB**, exFAT atau FAT32 (berkas terbesar ±1,7 GB) |
| Folder game | Isi disc F.E.A.R. 2 Xbox 360 yang sudah diekstrak: `default.xex`, `default.archcfg`, empat `.Arch01`, `Game/`, `LowViolence/` |
| Komputer | Windows dengan **WSL2 (Ubuntu)**, atau Linux/macOS; ruang kosong ±15 GB, internet |

## Langkah 1. Alat (sekali saja)

Di WSL2/Ubuntu:

```sh
sudo apt install cmake ninja-build python3 git clang \
  libasound2-dev libxcursor-dev libxi-dev libxrandr-dev libxss-dev libxtst-dev libxkbcommon-dev \
  libwayland-dev libgtk-3-dev libpulse-dev libdbus-1-dev libudev-dev libgl-dev libx11-xcb-dev
```

Lalu devkitPro untuk Debian/Ubuntu (https://devkitpro.org/wiki/devkitPro_pacman), kemudian:

```sh
sudo dkp-pacman -S switch-dev deko3d
```

Dan Vulkan SDK (https://vulkan.lunarg.com) untuk `dxc` dan `spirv-val`.

## Langkah 2. Siapkan berkas game untuk SD

Dari WSL, drive `D:` terlihat sebagai `/mnt/d`:

```sh
git clone --recursive https://github.com/ipungsx/fear2X360-Port-Switch.git fear2-nx
cd fear2-nx
python3 fear2/tools/stage_sd.py --game /mnt/d/fear2 -o sd/switch/fear2-nx
```

## Langkah 3. Build

```sh
fear2/tools/build.sh /mnt/d/fear2
```

Hasilnya `fear2/out/sw/fear2.nro`. Salin ke `sd/switch/fear2-nx/fear2-nx.nro` (atau jalankan dengan
`SD=sd/switch/fear2-nx`), lalu salin isi folder `sd/` ke microSD.

## Langkah 4. Shader (setelah jalan pertama)

Jalan pertama tanpa pustaka shader akan menulis semua shader game ke `shaders_dump/` di samping NRO (layar bisa hitam
pada jalan ini). Salin folder itu ke `fear2/out/shaders_dump/` di komputer, jalankan `build.sh` lagi, lalu salin
`fear2_shaders.dslib` dan `shadercache_dksh.bin` ke samping NRO.

## Menjalankan

Tahan **R** saat membuka game apa saja (mode title takeover), pilih Homebrew Menu, lalu fear2-nx. Mode applet (dari
album) tidak punya cukup memori. Log ada di `sdmc:/switch/fear2-nx/logs/`: kirimkan log itu saat melaporkan masalah.
