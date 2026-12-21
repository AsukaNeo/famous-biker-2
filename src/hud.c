/* Hide HUD (Gameplay > View, or F7): the riding HUD (score, timer, trick
 * names, pop-ups) goes, for clean screenshots; the pause menu stays.
 *
 * The game's UI is a tree of script objects driven by command strings
 * (sub_00076D00, recomp_manual.c fb_script). The riding HUD is
 * InGameUI.Overlay and the trick text InGameUI.OverlayToggle, and the game
 * hides both itself with "SET InGameUI.Overlay.Visible {0}" and "SET
 * InGameUI.OverlayToggle.Visible {0}" (0x192E1C, 0x192DF4), when a ride
 * ends. It shows them again on its own now and then (back from the pause
 * menu, a challenge starting), so while hidden the hide is sent again every
 * few frames. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>

#include "gen/recomp_types.h"
#include "input/keyboard.h"
#include "gameplay.h"
#include "hud.h"

extern void fb_script(const char *fmt, ...);
extern int fb_riding(void);

#define REPEAT_FRAMES 10

static int s_hidden;                    /* what we last told the game */
static int s_count;

static void tell(int hide)
{
    fb_script("SET InGameUI.Overlay.Visible {%d}", !hide);
    fb_script("SET InGameUI.OverlayToggle.Visible {%d}", !hide);
}

void fb_hud_frame(void)
{
    int want;

    if (xbox_FramebufferKeyPresses(VK_F7))
        fb_hud_set_hidden(!fb_hud_hidden());
    want = fb_hud_hidden();
    if (!fb_riding()) {
        s_hidden = 0;                   /* a new ride shows its HUD */
        return;
    }
    if (want != s_hidden) {
        tell(want);
        s_hidden = want;
        s_count = 0;
        fprintf(stderr, "[HUD] %s\n", want ? "hidden" : "shown");
    } else if (want && ++s_count >= REPEAT_FRAMES) {
        tell(1);
        s_count = 0;
    }
}
