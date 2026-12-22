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
  <a href="https://github.com/AsukaNeo/famous-biker-2/releases/latest"><b>Download</b></a>
  &nbsp;·&nbsp; <a href="#getting-started">Getting started</a>
  &nbsp;·&nbsp; <a href="#settings">Settings</a>
  &nbsp;·&nbsp; <a href="#if-something-goes-wrong">Troubleshooting</a>
  &nbsp;·&nbsp; <a href="CHANGELOG.md">Changelog</a>
  &nbsp;·&nbsp; <a href="https://github.com/AsukaNeo/famous-biker-2/issues/new/choose">Report a bug</a>
  &nbsp;·&nbsp; <a href="#more-ports">More ports</a>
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

| | Xbox | Famous Biker 2 |
|---|---|---|
| Resolution | 640x480 | Up to 5120x3840 |
| Frame rate | 60 | 60, 120 or your display's refresh rate, plus optional frame generation |
| Image options | None | Anisotropic filtering, sharpening, FXAA or SMAA, FSR 1, HUD upscaling, brightness and RetroArch shaders |
| Display | Your TV | Windowed or fullscreen |
| Controls | Xbox pad | Any Xbox-style controller with rumble, or the keyboard |
| Unlocks | Earned in ProQuest | Every level, bike and rider from the start (optional) |
| Saves | The console's hard drive | A `saves` folder next to the exe |

## Status

- ✅ Intros, menus, ProQuest, Session and Free Ride, audio, saving and loading
- ✅ GPU renderer, Vulkan or Direct3D 11, up to 8x the Xbox's resolution
- ✅ 60 fps in all ten levels, with short dips into the 50s in the busiest spots
- ✅ A title card with settings, and an F10 settings menu over the game
- 🚧 Widescreen: 4:3 only for now
- 🚧 Two-player modes: untested

It has only been tested on an NVIDIA GeForce RTX 5080. Reports from other
graphics cards are very welcome.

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

## Everything unlocked

Every level, bike and rider is open from a fresh save, the same as the game's
own unlock-everything cheat. To earn them in ProQuest as the game shipped, add
this to `famousbiker2.ini` next to the exe:

```ini
[game]
unlock_all=0
```

## Controls

Any Xbox-style controller works and plays as player 1. On the keyboard:
**Enter** = Start, **Backspace** = Back, **Z X C V** = A B X Y, **Q E** = White
and Black, **1 3** = the triggers, **WASD** = left stick, **IJKL** = right
stick, **arrow keys** = d-pad.

| Key | What it does |
|---|---|
| F10, or Back+Start | Settings menu |
| F7 | Hide or show the HUD |
| Alt+Enter or F11 | Windowed or fullscreen |
| F12 | Screenshot |

## Settings

Press **F10**, or **Back+Start** on the pad, at any time, or choose Settings on
the title card:

- **Fullscreen**, **VSync**, **Scale** (fit, integer or stretch) and the
  **Filter** used to scale the picture to your window
- **Renderer**: Vulkan (the default) or Direct3D 11 on the GPU, or the
  console's way on the CPU. If Vulkan won't start, the game uses Direct3D 11
- **Render resolution**: up to 8x the Xbox's (5120x3840)
- **Anisotropic filtering** up to 16x, **Sharpening** (AMD FidelityFX CAS),
  **Anti-aliasing** (FXAA or SMAA), and **FSR 1** as the window filter
- **HUD and menu upscaling**, which redraws the game's 2D art 2x or 4x larger
  with Super-xBR, and **Brightness**
- **Shader**: RetroArch presets over the finished picture (CRT looks, FSR,
  sharpening), from the `shaders` folder
- **Frame generation** and an **FPS counter**
- **Rumble**, an extra **stick dead zone** for worn sticks, and **square
  stick**, which stretches a modern pad's diagonals to the corners the way the
  original Xbox pad reached them
- **Take screenshot**, **Save settings**, **Exit to Windows**
- The **Gameplay** tab, all saved in the ini and never in the game's saves:
  - **Every soundtrack** (on by default): when a song ends, the next can come
    from any soundtrack, BMX 2's own and the imported ones. Off keeps to the
    one picked in the pause menu.
  - **Shuffle**: the songs in a random order, each once before any repeats.
  - **Song titles** (on by default): the song and its artist in the corner
    for a few seconds when one starts.
  - **Hide HUD**, or **F7** as you ride: no score, timer or trick names, for
    clean screenshots. The pause menu still shows.

Settings that only take effect when the game starts offer a restart.
Everything is saved to `famousbiker2.ini` next to the exe. The frame rate is
set there too:

```ini
[display]
frame_rate=60        ; 60 (the console's), up to 240, or display (your monitor's refresh rate)
```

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

## More ports

The other Xbox games I've recompiled to run natively on Windows. Each one
needs your own copy of the game.

| Port | Plays |
|---|---|
| [Exonerated](https://github.com/AsukaNeo/Exonerated) | *Deathrow* |
| [Aggro Royale](https://github.com/AsukaNeo/aggro-royale) | *Aggressive Inline* |
| [BMX After Dark](https://github.com/AsukaNeo/bmx-after-dark) | *BMX XXX* |
| [AgesGT Offline](https://github.com/AsukaNeo/agesgt-offline) | *Sega GT Online* |
| [Titanium Legion](https://github.com/AsukaNeo/titanium-legion) | *Steel Battalion* (alpha in progress: the first mission plays) |
| [IronWing](https://github.com/AsukaNeo/ironwing) | *GunValkyrie* (beta) |
| [Swords to a Gunfight 2](https://github.com/AsukaNeo/swordstoagunfight2) | *Unreal Championship 2* (beta) |

All of them, new ones included, are listed at
[github.com/AsukaNeo](https://github.com/AsukaNeo). In the game,
**Settings > About** has the same links.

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

## Support

If you'd like to support this and the other ports, you can buy me a coffee on
[Ko-fi](https://ko-fi.com/asukaneo).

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
