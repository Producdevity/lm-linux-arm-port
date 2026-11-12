# Luigi's Mansion

A native port of Luigi's Mansion for Linux AArch64 handhelds. The package holds no game code:
the first launch translates the game's code from your own disc with gc-recomp and
keeps the result in `luigismansion/cache`.

## Installation

Copy your disc image of Luigi's Mansion (USA, GLME01, revision 0) into `luigismansion/gamefiles`.
Accepted: `.iso`, `.gcm`, and `.rvz` as Dolphin saves it by default (Zstandard) or
uncompressed. RVZ images compressed with bzip2 or LZMA need converting again with
Dolphin's defaults, or to ISO.

Memory card A is kept in `luigismansion/saves/USA/Card A` as Dolphin GCI files.
Copy them to or from Dolphin's `GC/USA/Card A` folder to move saves between the two.
A card from an earlier version (`saves/memcard-a.raw`) is imported on first launch
and kept as `memcard-a.raw.imported`.

## Controls

The GameCube layout on the handheld's buttons. PortMaster's exit chord (usually Select + Start) quits.

## Notes

- Requires OpenGL ES 3.1 and glibc 2.27 or newer.
- `luigismansion/log.txt` holds the log of the last run.

## Thanks

- Function list: [Yasiki](https://github.com/Moddimation/Yasiki), the Luigi's Mansion decompilation (CC0).
- Rendering: Starlet (GPL-3.0). RVZ decompression: zstd (BSD).
