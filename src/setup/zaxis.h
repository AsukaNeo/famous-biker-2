/*
 * Z-Axis level hooks for Famous Biker 2's setup (fb_setup.exe): a level from
 * the player's own Aggressive Inline or BMX XXX as an extra BMX 2 level in a
 * mod (zaxis.c, the C form of tools/levels/zaxis_to_dm2.py).
 */
#ifndef FB_ZAXIS_H
#define FB_ZAXIS_H

#include <stddef.h>
#include "setup_src.h"

/* Progress lines for the player (setup.c). */
void setup_log(const char *fmt, ...);

/* Level `level` (a folder in media/assets/levels of `src`; from Aggressive
 * Inline or BMX XXX, both AI's layout, when from_ai) into mod folder `mod_dir` as the
 * added level `folder`, called `display` on the level select, and listed in
 * the mod's levels.txt. `base_dir` is the player's BMX 2: the start point
 * template and the animation libraries a level needs come from it. 1 on
 * success; 0 with a reason in err. */
int zx_port_level(ArSrc *src, int from_ai, const char *level, const char *folder,
                  const char *mod_dir, const char *display, const char *base_dir,
                  char *err, size_t errn);

/* The added levels' list for the level select, from every mod's
 * levels.txt: the number of levels (0: none), or -1 with a reason in err. */
int zx_build_scene(const char *mods_dir, const char *base_dir, char *err, size_t errn);

/* Folder helpers the setup shares. */
int zx_make_dirs(const char *path);
int zx_write_file(const char *path, const void *data, size_t size);
void *zx_read_file(const char *path, size_t *size);
int zx_remove_tree(const char *path);

#endif /* FB_ZAXIS_H */
