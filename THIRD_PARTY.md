# Third-party material

## config/GLME01.symbols.txt

Function names and addresses of Luigi's Mansion (USA, GLME01), copied unchanged from
`config/GLME01/symbols.txt` of Yasiki, the Luigi's Mansion decompilation:

- Source: https://github.com/Moddimation/Yasiki
- Revision: 00b26266e09a2f889f4c86b39a5922eb65ebb5c7
- License: CC0 1.0 Universal (the repository's `license` file), shipped as
  `licenses/LICENSE.yasiki.txt` (`config/LICENSE.yasiki.txt` here)

The port uses the list only to find function boundaries when it translates the game's code
from the player's disc. It contains no game code.

## Linked libraries

- gekko-recomp (recompiler, runtime and frontend): GPL-3.0, `licenses/LICENSE.gc-recomp.txt` in the package.
- Starlet (GameCube/Wii GX renderer): GPL-3.0, `licenses/LICENSE.starlet.txt` in the package.
- [sbc-port-overlay](https://github.com/Producdevity/sbc-port-overlay) (settings menu and performance overlay, through gekko-recomp): MIT,
  `licenses/LICENSE.sbc-port-overlay.txt` in the package. It includes the [Spleen](https://github.com/fcambus/spleen)
  font: BSD-2-Clause, `licenses/LICENSE.spleen.txt` in the package.
- zstd (Zstandard decompression, through Starlet's `third_party/zstd`, v1.5.6): BSD,
  `licenses/LICENSE.zstd.txt` in the package.
- SDL2, OpenGL ES and the C/C++ runtime come from the device and are not shipped.
