## Notes

Thanks to everyone who worked on [Yasiki](https://github.com/Moddimation/Yasiki) (CC0), the
Luigi's Mansion decompilation this port takes its function list from. The game's code is translated
by [gekko-recomp](https://github.com/Producdevity/gekko-recomp) (GPL-3.0), drawn by
[Starlet](https://github.com/Producdevity/starlet) (GPL-3.0), and RVZ images are read with zstd (BSD).

This is an unofficial fan project, not affiliated with Nintendo. Report problems as a
[GitHub issue](https://github.com/Producdevity/lm-linux-arm-port/issues) and attach
`luigismansion/log.txt` from the run where it happened.

The port needs OpenGL ES 3.1 and glibc 2.27 or newer.

## Installation

1. Get a disc image of your own copy of Luigi's Mansion (USA, `GLME01`, revision 0) as `.iso`, `.gcm`
   or `.rvz`. An RVZ has to use Dolphin's default compression (Zstandard) or none; convert bzip2 and
   LZMA images again with Dolphin.
2. Copy it into `luigismansion/gamefiles`.
3. Launch Luigi's Mansion. The first launch translates the game's code and keeps the result in
   `luigismansion/cache`.

## Saves

Memory card A is in `luigismansion/saves/USA/Card A` as Dolphin GCI files. Copy them to or from
Dolphin's `GC/USA/Card A` folder to move saves between the two.

A card from an earlier version (`saves/memcard-a.raw`) is imported on the first launch and kept as
`memcard-a.raw.imported`.

## Controls

Buttons are named by position, because handhelds print different labels on them.

| Button | GameCube control |
|--|--|
| Bottom face button | A |
| Left face button | B |
| Right face button | X |
| Top face button | Y |
| L1, L2 | L |
| R2 | R |
| R1 | Z |
| D-Pad | D-Pad |
| Left stick | Control stick |
| Right stick | C stick |
| Start | Start |
| Menu (Guide) | Settings menu and performance overlay |
| Start + Select | Quit |

The game rumbles if the firmware offers the handheld's motor to games.

## Options

The settings menu has a Game tab:

- **Right stick up**: aim the Poltergust down as on the GameCube, or up. It also turns the view of the
  Game Boy Horror's look-around mode, on both sticks.
- **Flashlight button**: hold B to keep the flashlight off as on the GameCube, or press B to switch it
  off and on.

The game's own options have a Sidestep control style, where the left stick moves Luigi without turning
him.

## Second screen

On a handheld with two screens, such as the Anbernic RG DS, the second screen shows the Game Boy Horror
map of Luigi's floor. Cleared rooms are lit and Luigi's room is marked. Tap the arrows to look at
another floor; after 5 seconds the map returns to Luigi's floor.

## Compile

Source and build instructions:
[lm-linux-arm-port](https://github.com/Producdevity/lm-linux-arm-port) (GPL-3.0).
