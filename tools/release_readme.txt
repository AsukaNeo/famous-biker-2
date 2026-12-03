FAMOUS BIKER 2 {version}
A recompilation of Dave Mirra Freestyle BMX 2 for the original Xbox, running
natively on Windows.
https://github.com/AsukaNeo/famous-biker-2

This is a BETA. ProQuest, Session, Free Ride and all ten levels play at 60 fps,
but expect rough edges. Report problems at
https://github.com/AsukaNeo/famous-biker-2/issues (describe what happened;
never attach game files).

WHAT YOU NEED
  - Your own copy of Dave Mirra Freestyle BMX 2 for the original Xbox, North
    American release: its disc image (.iso) or its files (default.xbe and the
    rest of the disc). Nothing from the game is included in this download.
  - Windows 10 or 11, 64-bit, and a graphics card with Direct3D 11.
  - An Xbox-style controller is recommended.

FIRST START
  1. Unzip this folder anywhere you like (not Program Files).
  2. Double-click famous_biker_2.exe and choose your copy when it asks (or
     drop the disc image or game folder onto the exe). It checks that this is
     the supported release. A disc image is unpacked into the "game" folder
     here; a folder of game files is used where it is.
  3. Choose Play on the title card.

EVERYTHING UNLOCKED
  Every level, bike and rider is open from a fresh save, as the game's own
  unlock-everything cheat gives them. To play ProQuest as shipped instead, put
  this in famousbiker2.ini next to the exe:
      [game]
      unlock_all=0

KNOWN PROBLEMS
  - 4:3 only for now: there is no widescreen setting yet.
  - Two-player modes are untested.

SETTINGS AND SAVES
  - F10 or Back+Start: settings (render resolution, frame rate, filtering,
    controls), with Exit to Windows. F11 or Alt+Enter: windowed / full
    screen. F12: screenshot.
  - famousbiker2.ini, written next to the exe when you save settings, holds
    them. Deleting it goes back to the defaults.
  - The game saves from Options > Save Game. Saves are kept in the "saves"
    folder here; copy it to keep them when you update.

LEGAL
  Famous Biker 2 is MIT-licensed open source (see the licenses folder). It is
  an independent fan project, not affiliated with Acclaim, Z-Axis, Dave Mirra
  or Microsoft. It contains no game data and works only with your own copy.
  Parts of the xboxrecomp toolkit compiled into it are LGPL-2.1 (from xemu);
  their source is available at https://github.com/sp00nznet/xboxrecomp and
  this project's patch at https://github.com/AsukaNeo/famous-biker-2.
