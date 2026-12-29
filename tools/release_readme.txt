FAMOUS BIKER 2 {version}
A recompilation of Dave Mirra Freestyle BMX 2 for the original Xbox, running
natively on Windows.
https://github.com/AsukaNeo/famous-biker-2

ProQuest, Session, Free Ride and all ten levels play at 60 fps. Report
problems at
https://github.com/AsukaNeo/famous-biker-2/issues (describe what happened;
never attach game files).

WHAT YOU NEED
  - Your own copy of Dave Mirra Freestyle BMX 2 for the original Xbox, North
    American release: its disc image (.iso) or its files (default.xbe and the
    rest of the disc). Nothing from the game is included in this download.
  - Windows 10 or 11, 64-bit, and a graphics card with Vulkan 1.3 or
    Direct3D 11.
  - An Xbox-style controller is recommended.

FIRST START
  1. Unzip this folder anywhere you like (not Program Files).
  2. Double-click famous_biker_2.exe and choose your copy when it asks (or
     drop the disc image or game folder onto the exe). It checks that this is
     the supported release. A disc image is unpacked into the "game" folder
     here; a folder of game files is used where it is.
  3. Choose Play on the title card.

EXTRA LEVELS AND MUSIC
  Run fb_setup.exe and give it your own Aggressive Inline and BMX XXX (disc
  images or folders). 9 Aggressive Inline levels and 8 BMX XXX levels join
  Free Ride's level select after BMX 2's own (step right past the last
  level), and their 41 songs become soundtracks in the pause menu (Options >
  Music Soundtrack). With Every soundtrack on (Settings > Gameplay, on by
  default) they play in turn with BMX 2's own songs. The levels were never
  made for BMX 2, so expect rough spots. Leaving a game out in the setup
  removes what it added.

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
    screen. F12: screenshot. F7: hide or show the HUD.
  - The Gameplay tab: Every soundtrack, Shuffle, Song titles (the song and
    its artist in the corner when one starts) and Hide HUD.
  - HD textures: community HD packs made for the PS2 versions in PCSX2 work
    as they are. Unpack each into its own folder under texture_packs and
    switch it on in the Mods tab. Dave Mirra Freestyle BMX 2 (SLUS-20159)
    covers the game's own levels; Aggressive Inline (SLUS-20327) and BMX
    XXX (SLUS-20415) cover the imported ones. texture_maps.txt says which
    pack image replaces each texture.
    The packs are not included. Aggressive Inline and Dave Mirra 2 are by
    Bl4ckH4nd (on MediaFire), BMX XXX by mvp899 (gbatemp.net, "BMX XXX
    PCSX2 HD texture"); the README on GitHub links each one.
  - The game draws on your graphics card with Vulkan, and Direct3D 11 if
    Vulkan won't start. If the picture is wrong on your graphics card, choose
    Renderer: GPU (Direct3D 11), or Software, on the Graphics tab.
  - Shader, on the Graphics tab: RetroArch presets over the finished picture
    (CRT looks, FSR, sharpening). Off by default; see shaders\README.txt.
  - famousbiker2.ini, written next to the exe when you close the settings, holds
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
  glslang is compiled in for the Vulkan renderer (licenses folder).
  The Shader setting uses librashader (MPL-2.0), included unmodified as
  librashader.dll; where its source is, and its licence, are in the licenses
  folder. The shader presets keep their own licences (shaders\README.txt).
  msvcp140.dll, vcruntime140.dll and vcruntime140_1.dll are Microsoft's Visual
  C++ runtime, included unmodified.
