# ValEngine on a Mac

ValEngine also runs on Macs with Apple silicon, as an application of its own: no Windows, no Wine. The game is the same code, and only what is under it
changes:

| | Windows | Mac |
| --- | --- | --- |
| Graphics | Direct3D 11 | the same calls, turned into Metal by [DXMT](https://github.com/3Shain/dxmt) |
| Shaders | `d3dcompiler` | [vkd3d-shader](https://gitlab.winehq.org/wine/vkd3d) |
| Sound | XAudio2 | AudioToolbox |
| Mouse | raw input | raw input, without the acceleration of macOS |
| Videos of the rhythm mode | Media Foundation | AVFoundation |
| Letters | Segoe UI | the font of macOS |
| Updates | inside the game | by hand |

What is not the same: the limiter of the sound, searching skins in pinyin, and updating from the game. There are no settings of VALORANT to import either. It was
only tried on one Mac, with an M4 and macOS 27.

## Play

You need:

- a Mac with Apple silicon and macOS 14 or newer
- the files of VALORANT: the folder `ShooterGame/Content/Paks` of an installed game. There is no VALORANT for the Mac, so they come from elsewhere
- the key and the type mappings of that version, as on Windows. This project does not provide either

Build it as below. `mac/package.sh` leaves a folder in `build/package`, and its `install.sh` puts the game in `~/Games/ValEngine` and its icon in
Applications. Fill in `~/Games/ValEngine/.env` with the key, the mappings (`VAL_MAPPINGS`) and the folder of the game (`VAL_PAKS`), and open **ValEngine**. The
first time it reads the maps, the weapons and the sounds, as on Windows.

The application is not signed with a certificate of Apple.

## Build

You need the Command Line Tools, [Homebrew](https://brew.sh), the .NET 10 SDK and about 4 GB. Xcode is not needed.

```bash
brew install cmake ninja meson llvm@15 bison spirv-headers
mac/deps.sh                  # DXMT and vkd3d-shader, once
make -C mac -j8 test         # the tests of the rules
make -C mac -j8 game
mac/extractor.sh
mac/package.sh
```

`make -C mac test` needs none of the packages. `make -C mac mac-test` tests the sound, the videos and the files of the Mac, and needs `mac/deps.sh` and `ffmpeg`.

## Where things are

- `src/platform/mac`: the window, the keyboard and the mouse, the sound, the videos and the files
- `mac/include`: what the code uses of the headers of Windows
- `mac/*.patch`: the changes to DXMT and vkd3d-shader
- `src/platform/*.h`: the little that both systems do in different ways. On Windows they are the same calls as before
- `mac/Makefile` takes the lists of files from `CMakeLists.txt`, so a new file needs nothing else

The random numbers of the drills, the bots and the recoil are turned into places and times as the library of Microsoft does it (`src/platform/dice.h`), so
the same seed gives the same drill on both.
