<p align="center">
  <img src="assets/famous-biker-2-wordmark.png" alt="Famous Biker 2" width="720">
</p>

<p align="center">
  <b><i>Dave Mirra Freestyle BMX 2</i> for the original Xbox, recompiled to run natively on Windows.</b><br>
  You bring your own copy of the game.
</p>

<p align="center">
  <a href="https://github.com/AsukaNeo/famous-biker-2/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/AsukaNeo/famous-biker-2?label=download&color=e8141e"></a>
  <img alt="Platform: Windows" src="https://img.shields.io/badge/platform-Windows-blue">
  <img alt="Original: Xbox" src="https://img.shields.io/badge/original-Xbox-107C10">
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-lightgrey"></a>
</p>

<p align="center">
  <a href="https://decompbuddy.com/games/dave-mirra-freestyle-bmx-2-famous-biker-2-xbox"><img alt="Listed on Decomp Buddy" src="https://decompbuddy.com/badge.svg"></a>
  <a href="https://decompbuddy.com/games/dave-mirra-freestyle-bmx-2-famous-biker-2-xbox?install"><img alt="Install With Decomp Buddy" src="https://decompbuddy.com/install-button.svg"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a>
  &nbsp;·&nbsp; <a href="#controls-and-settings">Settings</a>
  &nbsp;·&nbsp; <a href="#if-something-goes-wrong">Troubleshooting</a>
  &nbsp;·&nbsp; <a href="CHANGELOG.md">Changelog</a>
  &nbsp;·&nbsp; <a href="https://github.com/AsukaNeo/famous-biker-2/issues/new/choose">Report a bug</a>
  &nbsp;·&nbsp; <a href="#more-from-me">More from me</a>
  &nbsp;·&nbsp; <a href="https://ko-fi.com/asukaneo">Support on Ko-fi</a>
</p>

> [!NOTE]
> Version 1.1. The menus, ProQuest, Session and Free Ride play at a steady 60
> fps, and every level is unlocked from the start. Widescreen isn't there yet.
> If you hit something, please
> [open an issue](https://github.com/AsukaNeo/famous-biker-2/issues/new/choose).

## About

*Dave Mirra Freestyle BMX 2* (2001) was Z-Axis's second BMX game, ten levels
from Woodward Camp to Greenville, NC, on the same engine as *Aggressive
Inline*. **Famous Biker 2** turns the game's own Xbox code into C and compiles
it for a modern PC, so it runs natively, no emulator, with higher resolutions
and frame rates on top. Nothing from the game is included here.

## What you get

The intros, menus, ProQuest, Session and Free Ride play at 60 fps, with audio
and saves.

### Enhancements

- Up to 5120x3840 instead of 640x480
- 60, 120 or your display's refresh rate, plus optional frame generation
- Anisotropic filtering, sharpening, FXAA or SMAA, FSR 1, HUD upscaling, brightness and RetroArch shaders
- Windowed or fullscreen
- Every level, bike and rider from the start (optional)
- Saves in a `saves` folder next to the exe
- HD textures: the PS2 versions' community HD packs work as downloaded, on the extra levels too (see [HD textures](#hd-textures))

### In progress and known issues

- Widescreen: 4:3 only for now
- Short dips into the 50s in the busiest spots
- Two-player modes are untested
- It has only been tested on an NVIDIA GeForce RTX 5080. Reports from other graphics cards are very welcome.

## Getting started

**What you need:**

- *Dave Mirra Freestyle BMX 2* for the original Xbox, the **North American
  release**, as a disc image (`.iso`) or its files (`default.xbe` and the rest
  of the disc)
- 64-bit Windows 10 or 11 and a graphics card that does Vulkan 1.3 or Direct3D 11
- About 4 GB of free disk space if you start from a disc image, which is
  unpacked next to the exe

Only this release works, because Famous Biker 2 is built from its exact
program. You can check your copy before downloading:

| | |
|---|---|
| Region | North America, version 1 |
| Title ID | 41430001 |
| `default.xbe` SHA-1 | `ded77855b325e5720fc9eb022862110f0f14ad6f` |

**Then:**

1. Grab the latest `FamousBiker2-…-windows-x64.zip` from
   [Releases](https://github.com/AsukaNeo/famous-biker-2/releases) and
   unzip it wherever you like (not Program Files).
2. Run `famous_biker_2.exe` and point it at your disc image or `default.xbe`,
   or drop either onto the exe. It checks that it's the right release first. A
   disc image is unpacked into a `game` folder next to the exe; a folder of
   game files is used where it is.
3. You'll land on the title card: Play, Settings or Exit.

To update, unzip the new version over the old one. Your saves and settings stay
put.

## Extra levels and music

Run `fb_setup.exe` and give it your own *Aggressive Inline* and *BMX XXX*:
their levels join Freeride's level select after BMX 2's own, and their music
becomes a soundtrack in the pause menu.

- **9 from *Aggressive Inline***: Tutorial, Movie Lot, Industrial, Civic
  Center, Boardwalk, Cannery, Airfield, Museum, Zoo
- **8 from *BMX XXX***: Rampage Park, UGP Roots Jam, The Dam, Mancos, Mullaly
  Park, Launch Pad, Sheep Hills, Syracuse
- **41 songs**: 13 from *Aggressive Inline* and 28 from *BMX XXX*, each game as
  its own soundtrack (Pause > Options > Music Soundtrack). With **Every
  soundtrack** on (the Gameplay tab, on by default), they play in turn with
  BMX 2's own songs, with no need to pick them

In Freeride, step right past BMX 2's last level (where the Park Editor was;
the main menu still has it) to the imported levels, nine to a page. Step left
off a page's first level to go back. They play as free rides. The levels were
never designed for BMX 2; they work because the three games share one engine,
so expect rough spots, such as black patches on some floors. Their level
select picture and description are placeholders for now. Nothing of either
game comes with Famous Biker 2: the setup converts your own copies, and
leaving a game out in the setup removes what it added.

## HD textures

Community HD texture packs made for the PS2 versions in PCSX2 work as they are, with nothing to convert. The game ships `texture_maps.txt`, which says which pack image replaces each of its textures. The imported levels use their own games' packs:

| Pack | PS2 serial | Covers |
|---|---|---|
| [*Dave Mirra Freestyle BMX 2*](https://www.mediafire.com/file/14jk0oolynppq79/Dave_Mirra__Freestyle_BMX_2.7z/file) by Bl4ckH4nd | SLUS-20159 | The game's own levels |
| [*Aggressive Inline*](https://www.mediafire.com/file/5dqv5zhmnyeo3zb/Aggressive_Inline.7z/file) by Bl4ckH4nd | SLUS-20327 | The Aggressive Inline levels |
| [*BMX XXX*](https://gbatemp.net/threads/bmx-xxx-pcsx2-hd-texture.665814/) by mvp899 (download in the description of the video the thread links) | SLUS-20415 | The BMX XXX levels |

Unpack each pack into a folder of its own under `texture_packs` next to the exe (the layout inside doesn't matter), then switch it on in the Mods tab. Together the three replace about 2,800 textures; a texture without a clear match keeps its original look. The packs aren't part of this port; thanks to their makers for them. The map was made with [`tools/hdpack_match.py`](tools/hdpack_match.py), which matches pictures by shape, colour and structure and refuses anything unclear.

## Everything unlocked

Every level, bike and rider is open from a fresh save, the same as the game's
own unlock-everything cheat. To earn them in ProQuest as the game shipped, add
this to `famousbiker2.ini` next to the exe:

```ini
[game]
unlock_all=0
```

## Controls and settings

Any Xbox-style controller works, with rumble. The keyboard works too.

Press **F10** (or **Back+Start** on a pad) at any time for the settings menu. Everything is there, including the controls for your pad or keyboard, and it's saved in `famousbiker2.ini` next to the game. **F11** switches between windowed and fullscreen, and **F12** takes a screenshot. **F7** hides the HUD.

## If something goes wrong

**Windows or my antivirus warns about the exe.** The exe isn't code signed, so
SmartScreen may say it's from an unknown publisher (More info → Run anyway).
Windows 11's Smart App Control blocks unsigned programs outright, so you'd have
to turn it off. You can always [build it yourself](#building-it-yourself).

**"Not the supported release".** Only the North American release works,
because Famous Biker 2 is built from that exact program.

**It won't start, or it crashes.** Open an
[issue](https://github.com/AsukaNeo/famous-biker-2/issues) and attach
`xbox_kernel.log`, which sits next to `famous_biker_2.exe`. Each start replaces
it, so grab it before you run the game again. If the picture freezes, a
`famousbiker2_stall-….txt` report is written there too after ten seconds;
attach that as well. Please don't attach game files.

**The picture looks wrong.** Try Renderer: Direct3D 11, then Software, on the
Graphics tab, and say which ones show it when you report it.

**I want to go back to the default settings.** Delete `famousbiker2.ini`.

**Where are my saves?** In the `saves` folder next to the exe. The game saves
from Options → Save Game. Copy the folder along when you move or update.

## Building it yourself

You need [Build Tools for Visual Studio 2022](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022)
with **Desktop development with C++**, [CMake](https://cmake.org/download/),
[Python 3.8+](https://www.python.org/downloads/) with `capstone`
(`py -3 -m pip install capstone`) and [Git for Windows](https://git-scm.com/download/win).

1. Clone this repository, and next to it the toolkit at its supported version,
   with this project's patch:
   ```bash
   git clone --branch v0.19.0 https://github.com/sp00nznet/xboxrecomp.git
   cd xboxrecomp && git apply ../famous-biker-2/patches/xboxrecomp-local.patch
   ```
2. Put your game in `famous-biker-2/game` (`default.xbe` and the rest of the
   disc's files).
3. In Git Bash, in `famous-biker-2`: `./lift.sh` turns the game's code into C
   in `src/recomp/gen/`. It is made from your copy and never committed.
4. `cmake -S . -B build -A x64`, then
   `cmake --build build --config Release --target famous_biker_2`.
5. Run `build/Release/famous_biker_2.exe`.

The Vulkan SDK isn't needed: without it, CMake downloads the Vulkan headers and
glslang for the Vulkan renderer. `-DXBOXRECOMP_VULKAN=OFF` builds Direct3D 11
only.

For testing, `./run.sh <name>` runs the build with its log in
`logs/<name>.log`, and `RECOMP_PAD_SCRIPT` drives it with scripted pad
presses. The scripts in `tools/debug` read a stall report (`stall.py`) and a
profile (`prof_report.py`, `prof_slot.py`). Release zips come from
`tools/make_release.py`, which builds with `FB_RELEASE=ON` and checks that no
piece of the game's program is inside the exe.

## More from me

All of my other ports are listed on my [GitHub page](https://github.com/AsukaNeo).
If you'd like to support them, you can buy me a coffee on
[Ko-fi](https://ko-fi.com/asukaneo).

## Credits

- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nz and
  contributors, the base this project is built on
- **[xemu](https://github.com/xemu-project/xemu)**, the reference for Xbox
  hardware behaviour
- aknavj's [xboxrecomp fork](https://github.com/aknavj/xboxrecomp), for the
  Direct3D 11 back end, and apexJCL's, for the square stick
- AMD's FidelityFX CAS
- **[Aggro Royale](https://github.com/AsukaNeo/aggro-royale)**, the
  *Aggressive Inline* port this one follows, and
  **[Exonerated](https://github.com/AsukaNeo/Exonerated)**

Licences and details for all of these are in [NOTICE](NOTICE).

## AI assistance

AI (**Claude Opus 5.5**) was used as a development assistant for the intensely time-consuming recompilation work, to make this project a reality sooner. Human-made decompilation projects are the gold standard. View the use of AI in this project in whatever way feels most appropriate to you.

## Legal

Famous Biker 2 is an unofficial, free fan project. It isn't affiliated with,
endorsed by or sponsored by Acclaim, Z-Axis, Dave Mirra or Microsoft. *Dave
Mirra Freestyle BMX 2* and Xbox belong to their owners and are named only to
say what this works with. No logo from the game is used; the Famous Biker 2
logo was made for this project.

**This repo** holds no game code, data or assets: only original source,
scripts and a patch against xboxrecomp.

**The download** holds the program, which contains code translated from the
game's executable, and no textures, models, sound, music, movies or disc files.
It does nothing without your own copy of the game, which it checks at every
start. Please don't ask for game files or disc images, and don't share them.

The MIT licence ([LICENSE](LICENSE), [NOTICE](NOTICE)) covers this project's
own code. The software comes as is, without warranty of any kind.

<p align="center">
  <img src="assets/asukaneo-mark.png" alt="AsukaNeo" width="96">
</p>
