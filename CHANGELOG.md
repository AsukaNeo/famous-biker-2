# Changelog

What changed in each download. The [Releases](https://github.com/AsukaNeo/famous-biker-2/releases)
page has the zips.

## 1.3.0 (2026-12-30)

- **New menus.** The title card is a list on a slanted panel with the logo on
  the right: Play, Update (when there is one), Settings, More Ports and Exit
  to Windows. The settings tabs run across the top, so LB and RB move left and
  right along them. The text fits itself to the window, and the settings are
  regrouped.
- Changes made in game are saved when you close the menu.
- Fixed the title card being skipped when Enter or A was still held from
  starting the game, and keys pressed quickly in the menus getting lost.
- The About tab shows every row again; the last ones had been cut off.
- **Smoother motion.** Each frame now goes on screen at an even beat. Before,
  it was shown as soon as it was drawn, so busy scenes looked uneven even at
  a steady 60 fps.
- **Less CPU use.** The game restarts itself when it starts up, and the copy
  left waiting used a whole CPU core all the time you played.
- **Sound** meant for the centre speaker plays in both ears.
- **New logo, title card and icon.**
- **F10 and Back+Start open the settings from the title card** too, not only in
  play.
- **Starts on a clean Windows.** The Microsoft runtime files the game needs are
  now in the zip.
- Fixed a rare black screen or freeze at start-up, and sound that could clip
  when many voices played at once.
- A damaged disc image is now refused with a message, instead of leaving files
  out.
- Can be set up and updated by RecompLauncher. Started from there, the game
  leaves updates to it.
- On Intel graphics, a workaround for small light squares flickering on some
  surfaces. Not tested on an Intel card yet.

## 1.2.1 (2026-12-25)

- **Update button.** The title card shows when a newer release is out and can
  download and install it for you, keeping your settings. Settings > System >
  Updates: Notify (the default), Auto or Off. This version is the last one you
  need to fetch by hand.
- **Sharper HUD and menus** when the HUD upscaling setting is on: it now
  covers the HUD, menu and font textures in play, not only some of them.
- **Fewer hitches on Vulkan.** New effects are prepared on other CPU cores,
  and the ones you've met are remembered on your PC and prepared at the next
  start.
- **Sound filters follow the game.** The game's own low-pass and equalizer
  settings are applied.
- **Fixed a possible sound freeze** when a sound stopped at just the wrong
  moment, and made 3D sound take less CPU time.
- **Steadier long sessions.** The game's memory could run out of bookkeeping
  after tens of thousands of small allocations.
- Several smaller kernel and audio fixes from upstream toolkit work.

## 1.2.0 (2026-12-22)

- **HD textures.** The community HD texture packs made for the PS2 versions in
  PCSX2 now work as downloaded. Unpack a pack into its own folder under
  `texture_packs`, then switch it on in the Mods tab. Nothing needs
  converting. The *Dave Mirra Freestyle BMX 2* pack covers the game's own
  levels, and the *Aggressive Inline* and *BMX XXX* packs cover the levels
  imported from those games. Together they replace about 2,750 textures, and a
  texture without a clear match keeps its original look. The packs aren't
  included: the README links each one and credits its maker. The game ships
  `texture_maps.txt`, which says which pack image replaces each texture.
- **Logs for bug reports survive a restart.** Each start moves the previous
  `xbox_kernel.log` into `logs`, keeping the last 20.
- **The screen stays awake while you play.** Windows no longer blanks the
  screen or sleeps during pad-only play or long movies.
- Two toolkit fixes from upstream: files opened for reading are shared with
  other programs, and the audio thread runs at the highest priority.

## 1.1.0 (2026-12-21)

- **A Gameplay tab** in the settings (F10), saved in the ini and never in
  the game's saves:
  - **Every soundtrack**, on by default: when a song ends, the next one can
    come from any soundtrack, so the imported *Aggressive Inline* and *BMX
    XXX* songs play in turn with BMX 2's own instead of waiting to be picked
    in the pause menu.
  - **Shuffle**: a random order, each song once before any repeats.
  - **Song titles**, on by default: the song and its artist in the corner
    for a few seconds when one starts.
  - **Hide HUD**, or **F7** as you ride: no score, timer or trick names. The
    pause menu still shows.
- **More artists for the imported songs**: three *Aggressive Inline* songs
  that had only a title now have their artist. Run `fb_setup.exe` again to
  update an import made before.

## 1.0.0 (2026-12-13)

The first full release.

- **Vulkan is the default renderer.** It needs a little less of the CPU
  and GPU than Direct3D 11, which helps on lower-spec PCs, and it's the
  way towards Linux. Direct3D 11 is still under Settings > Graphics >
  Renderer (`renderer=gpu` in the ini), and the game falls back to it if
  Vulkan won't start. An ini that already says `renderer=gpu` keeps
  Direct3D 11. Building it yourself doesn't need the Vulkan SDK.
- **Levels and music from Aggressive Inline and BMX XXX.** `fb_setup.exe`
  converts your own copies: 9 levels from *Aggressive Inline* and 8 from
  *BMX XXX* join Freeride's level select after BMX 2's own, and their
  41 songs become two soundtracks in the pause menu. Their shadows and
  stains draw blended as in the games they came from.
- **New menus.** The title card is a row of buttons under the logo, and
  the settings are a sidebar of categories (Display, Graphics, Controls,
  System, About) with a description of the selected setting beside it.
  Switches and sliders show their state at a glance, and the button
  prompts follow what you're holding: Xbox, PlayStation or the keyboard.
  All of AsukaNeo's ports share this layout. The About tab links the
  other ports and the Ko-fi page.
- **Render scale up to 8x** the Xbox resolution (5120x3840).
- **SMAA and FSR 1.** Anti-aliasing (Settings > Graphics) offers SMAA
  beside FXAA, and the window filter adds FSR 1, AMD's upscaler.
- **Sharper HUD and menus at high resolutions.** HUD and menu upscaling
  (Graphics tab) redraws the game's 2D art 2x or 4x larger with
  Super-xBR, in the background, so nothing stutters.
- **Brightness** on the Graphics tab, 50% to 150%.
- **RetroArch shaders.** The Shader setting runs presets from the
  `shaders` folder over the finished picture: CRT looks (crt-lottes,
  crt-hyllian, crt-beans-fast and more), scanlines, FSR, adaptive-sharpen
  and NVIDIA NIS, through librashader.
- **Fewer first-time stutters.** Compiled shaders and Vulkan pipelines are
  kept in a `shadercache` folder.
- **Renderer fixes:** alpha-tested cut-outs keep their shape in the
  distance, and bloom passes read a properly averaged image at high render
  resolutions.
- **Smoother frame generation**, with sharper edges and a steadier HUD.
- **Hitch log:** a frame that stays on screen far longer than usual gets a
  `[HITCH]` line in `xbox_kernel.log`, with the time.
- **No more piled-up copies when the game sits idle.** Left at the title
  screen, the game restarts itself every few minutes. Each
  restart used to leave the old copy waiting in the background with about
  550 MB of memory; now only the newest copy stays, and closing it ends them all.
- **Vulkan visibility tests** keep their results: the game runs hundreds a
  frame, and a slot is no longer reused while the GPU still has it.

## 0.9.1-beta (2026-12-11)

- Built on xboxrecomp v0.19.0: 32 worker stacks, each new thread at its
  own interrupt level, FPU state saved and restored, and the 32-bit divide
  reading its divisor once.
- Four recompiler fixes from apexJCL's blinx2 fork: atomic `xchg` with
  memory, zero-flag joins, shifts by a zero count, and read-modify-write
  reading memory once.
- Sound voices that DirectSound drops from its list are put back, so the
  game can't wait forever on one (upstream PR #402 by moff3tt).
- 16-bit surfaces are cleared with the right colour (upstream PR #410 by
  ThePhilosophicalOne).

## 0.9.0-beta (2026-12-03)

The first beta: intros, menus, ProQuest, Session and Free Ride, audio,
saving and loading, at 60 fps on a Direct3D 11 renderer up to 4x the
Xbox resolution. A title card with settings, the F10 settings menu,
frame rates above 60 and frame generation, a controller with rumble or
the keyboard, and every level, bike and rider unlocked from the start.
