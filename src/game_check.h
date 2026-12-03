/*
 * The game check: the program runs only on the player's own copy of the
 * supported Dave Mirra Freestyle BMX 2 release (North American, title 41430001, version 1).
 * The recompiled code is tied to that exact program, and the download holds
 * no game files, so a release build checks default.xbe before it starts.
 */
#ifndef FB_GAME_CHECK_H
#define FB_GAME_CHECK_H

#include <stddef.h>

/* The project's name: windows, messages, the saves folder. The ini and the
 * window title come from RECOMP_APP_NAME in CMakeLists.txt. */
#define FB_APP "Famous Biker 2"

/* SHA-1 of the supported default.xbe. build.bat checks the same value. */
#define FB_XBE_SHA1 "ded77855b325e5720fc9eb022862110f0f14ad6f"

/* 1 if `xbe` (the whole default.xbe, `size` bytes) is the supported release.
 * `found` receives its SHA-1 as 40 lower-case hex digits (empty if it could
 * not be computed); it must hold 41 characters. */
int fb_game_check(const void *xbe, size_t size, char found[41]);

#endif /* FB_GAME_CHECK_H */
