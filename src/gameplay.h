/* The Gameplay tab: options of Famous Biker 2's own (gameplay.c). */
#ifndef FB_GAMEPLAY_H
#define FB_GAMEPLAY_H

/* Register the tab. Before the settings are loaded. */
void fb_gameplay_init(void);

int  fb_music_every(void);      /* Music: every soundtrack */
int  fb_music_shuffle(void);    /* Music: shuffle */
int  fb_music_titles(void);     /* Music: song titles */
int  fb_hud_hidden(void);       /* View: hide HUD */
void fb_hud_set_hidden(int on);

#endif
