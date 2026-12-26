# Luigi's Mansion Linux ARM

Luigi's Mansion running natively on Linux ARM handhelds through
[PortMaster](https://portmaster.games). On the first launch
[gekko-recomp](https://github.com/Producdevity/gekko-recomp) translates the game's
code from your own disc into ARM code and saves it on the device.
[Starlet](https://github.com/Producdevity/starlet) draws the game and reads the
disc.

<p align="center"><img src="docs/screenshot.jpg" alt="Luigi's Mansion running on a handheld" width="480"></p>

You need your own copy of the game: USA (`GLME01`, revision 0) as an ISO, GCM
or RVZ image. Install steps and controls are in the
[package README](packaging/ports/luigismansion/README.md).

This is an unofficial fan project, not affiliated with Nintendo.

## Status

Playable on Allwinner H700 handhelds under muOS and KNULLI. It has also booted
on ROCKNIX and on AmberELEC (R36S). Scripted runs get through Boolossus into
Area 4 with saves made by the game. The King Boo fight and the ending work in a
scripted run on a PC, but haven't been played on a handheld yet.

The game runs at 30 fps on the console. An RG35XX-H holds 30 fps in nearly
every room, with short dips to about 25.

## Layout

- `config`: the game's recompiler configuration and Yasiki's function list.
- `src`: the port's entry point, options, game fixes and second-screen map.
- `third_party/gc-recomp`: the pinned recompiler and runtime, with Starlet and
  the [settings menu and performance overlay](https://github.com/Producdevity/sbc-port-overlay)
  inside it. `-DGC_RECOMP_DIR=/path` builds against another checkout.
- `packaging/ports/luigismansion`: the PortMaster launcher and package files.
- `tools/package-portmaster.sh`: builds the PortMaster zip.

## Build

Clone with the submodules:

```sh
git clone --recurse-submodules https://github.com/Producdevity/lm-linux-arm-port.git
```

Cross-compile with clang and a Debian bullseye arm64 sysroot that has the SDL2
and GLES 3 development files:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=third_party/gc-recomp/cmake/aarch64-linux.cmake \
  -DGC_SYSROOT=<sysroot> -DGC_CLANG=<clang> -DGC_CLANGXX=<clang++> -DGC_LLD=<ld.lld> \
  -DSTARLET_GLES_INCLUDE_DIR=<sysroot>/usr/include \
  -DSTARLET_GLES_LIBRARY=<sysroot>/usr/lib/aarch64-linux-gnu/libGLESv2.so
cmake --build build --target luigi
```

## Package

```sh
tools/package-portmaster.sh build dist
```

`dist/luigismansion.zip` installs like any PortMaster port.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GPL-3.0, see [LICENSE](LICENSE). gekko-recomp and Starlet are GPL-3.0, the
function list from [Yasiki](https://github.com/Moddimation/Yasiki), the Luigi's
Mansion decompilation, is CC0, and the Zstandard decoder is BSD. Details are in
[THIRD_PARTY.md](THIRD_PARTY.md). Code translated from your disc stays the
game's and isn't covered by this license.
