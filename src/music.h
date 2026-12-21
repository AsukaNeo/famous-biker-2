/* The music: every soundtrack, shuffle and the song-title card (music.c). */
#ifndef FB_MUSIC_H
#define FB_MUSIC_H

void fb_music_frame(void);      /* on the game's thread, before its music update */
void fb_music_start(void);      /* the card's watcher */

#endif
