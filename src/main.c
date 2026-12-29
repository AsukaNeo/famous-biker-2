/**
 * Dave Mirra Freestyle BMX 2 (Xbox, 2001) - recompiled game entry point.
 *
 * Hosts the game's code, lifted to C by xboxrecomp: loads default.xbe, maps
 * it at its Xbox addresses, brings up the kernel replacement, the APU, USB
 * and the NV2A executor, then calls the lifted entry point.
 *
 * The supported release (tools.xbe_parser):
 *   Title:       Dave Mirra Freestyle BMX 2, North America, version 1
 *   Title ID:    0x41430001
 *   XDK:         XAPI 1.0.3911, D3D8 1.0.3925, DSOUND 1.0.3936 (D3D in its
 *                own section, not LTCG)
 *   Base addr:   0x00010000
 *   Entry point: 0x0006FBB3
 *   Sections:    26 (.text, D3D, D3DX, XGRPH, DSOUND, WMADEC*, BINK*, XPP, DOLBY)
 */

#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

/* xboxrecomp runtime headers */
#include <xbox/xboxrecomp.h>
#include "game_check.h"
#include "game_import.h"

/*
 * If xboxrecomp.h is not an umbrella header in your setup, include
 * the individual headers directly:
 *
 * #include "kernel.h"
 * #include "xbox_memory_layout.h"
 * #include "d3d8_xbox.h"
 * #include "dsound_xbox.h"
 * #include "xinput_xbox.h"
 */

/* ── Global register state (defined in xbox_memory_layout.c) ── */

/* RECOMP_TLS is not optional here. The runtime defines these thread-local, and
 * a plain `extern` referencing a __declspec(thread) variable does not resolve
 * to the calling thread's copy -- it resolves to the image's TLS template. The
 * host side then writes g_esp somewhere the generated code never reads, so the
 * guest starts with every register at zero and faults immediately, having
 * apparently ignored the setup that visibly ran. */
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp;
extern RECOMP_TLS uint32_t g_ebx, g_esi, g_edi;
extern RECOMP_TLS uint32_t g_seh_ebp;
/* x87 and SSE state. Global for the same reason the volatile GPRs are: one
 * guest routine can lift to several C functions, so a value written in one
 * body is read in the next. Defined in xbox_memory_layout.c like the rest of
 * the register file. */
extern RECOMP_TLS double g_fp_stack[8];
extern RECOMP_TLS int g_fp_top;
extern RECOMP_TLS uint16_t g_fp_control_word;
extern RECOMP_TLS uint32_t g_mxcsr;
extern RECOMP_TLS int g_fp_cmp;
extern RECOMP_TLS RecompXmm g_xmm0, g_xmm1, g_xmm2, g_xmm3;
extern RECOMP_TLS RecompXmm g_xmm4, g_xmm5, g_xmm6, g_xmm7;
extern ptrdiff_t g_xbox_mem_offset;

/* ── XBE Constants ─────────────────────────────────────────── */

/*
 * TODO: Set these from your xbe_parser output.
 * Run: py -3 -m tools.xbe_parser game/default.xbe
 */
#define YOUR_GAME_ENTRY_POINT   0x0006FBB3

/* Where the game's files (default.xbe and its media folder) are, found at
 * start-up rather than fixed at build time, so a build runs wherever it is
 * unpacked. The first of these that holds default.xbe wins:
 *   RECOMP_GAME_DIR          set by hand
 *   <exe folder>\game        a packaged build
 *   <exe folder>\..\..\game  build\Release\ in a checkout (build.bat)
 *   FB_FALLBACK_GAME_DIR     the toolkit's game_files, from CMake */
#ifndef FB_FALLBACK_GAME_DIR
#define FB_FALLBACK_GAME_DIR "..\\xboxrecomp\\game_files"
#endif
static char s_game_dir[MAX_PATH];
static char s_game_xbe[MAX_PATH];
#define YOUR_GAME_DIR           s_game_dir
#define YOUR_GAME_XBE_PATH      s_game_xbe

static int fb_try_game_dir(const char *dir)
{
    char xbe[MAX_PATH];
    if (!dir || !*dir)
        return 0;
    snprintf(xbe, sizeof xbe, "%s\\default.xbe", dir);
    if (GetFileAttributesA(xbe) == INVALID_FILE_ATTRIBUTES)
        return 0;
    if (!GetFullPathNameA(dir, MAX_PATH, s_game_dir, NULL))
        snprintf(s_game_dir, sizeof s_game_dir, "%s", dir);
    snprintf(s_game_xbe, sizeof s_game_xbe, "%s\\default.xbe", s_game_dir);
    return 1;
}

static int fb_find_game_dir(void)
{
    char exe[MAX_PATH], cand[MAX_PATH], *slash;
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    if ((slash = strrchr(exe, '\\')) != NULL)
        *slash = 0;
    if (fb_try_game_dir(getenv("RECOMP_GAME_DIR")))
        return 1;
    fb_game_import_remembered(exe, cand, sizeof cand);  /* a folder picked before */
    if (fb_try_game_dir(cand))
        return 1;
    snprintf(cand, sizeof cand, "%s\\game", exe);
    if (fb_try_game_dir(cand))
        return 1;
    snprintf(cand, sizeof cand, "%s\\..\\..\\game", exe);
    if (fb_try_game_dir(cand))
        return 1;
#ifdef FB_RELEASE
    return 0;                    /* only where a player keeps it */
#else
    return fb_try_game_dir(FB_FALLBACK_GAME_DIR);
#endif
}

/* The switches a playable run needs, which play.sh used to supply. Set
 * here so the exe works when started any other way; a variable already in
 * the environment wins, so play.sh, run.sh and RECOMP_X=0 still decide. */
static void fb_default_env(void)
{
    static const char *const defaults[][2] = {
        /* The game relaunches itself at boot, and the first copy waits for it:
         * let that copy's GPU thread rest instead of polling a core away. */
        { "RECOMP_GPU_IDLE",        "1" },
        { "RECOMP_GDLOCK",          "1" },   /* ISR/DPC vs raised IRQL */
        /* One guest thread at a time, as on the console's single CPU: the
         * loading-screen thread runs below normal priority and must not draw
         * while the main thread waits in D3D's BlockOnFence. */
        { "RECOMP_GUEST_LOCK",      "1" },
        { "RECOMP_VBLANK",          "1" },   /* the intro waits on vblank */
        { "RECOMP_AC97_READY",      "1" },   /* APU: audio, voice stops */
        { "RECOMP_HEAP_RECLAIM",    "1" },
        { "RECOMP_USB",             "1" },
        { "RECOMP_USB_PADS",        "1" },
        { "RECOMP_USB_NDP",         "4" },   /* pad on the player 1 port */
        { "RECOMP_USB_PORT",        "2" },
        { "RECOMP_KEYBOARD",        "1" },
        { "RECOMP_PB_EXEC",         "1" },   /* the NV2A executor draws */
        { "RECOMP_FB_WINDOW",       "1" },
        { "RECOMP_PRESENT_ON_CLEAR","1" },
        /* Levels at 60 rather than 35-45. Each frame the game spins on last
         * frame's visibility tests (sub_000C0720 polling D3D's
         * GetVisibilityTestResult, sub_000DC070) before it begins this
         * frame's, so the frame waits on the GPU walker early on. Three
         * things shortened that wait, and all three are needed:
         *  - the flush kick answered at once, not when the walker gets to it;
         *  - the walker one flip ahead of the vblank schedule, so the last
         *    frame's tests are done by the time the game asks (flips stay at
         *    one a vblank: the game's clock is unchanged);
         *  - visibility tests counted without draining the GPU at each one
         *    ([vq1], the toolkit's default now; RECOMP_VIS_SYNC=1 undoes it). */
        { "RECOMP_KICK_TRAP",       "1" },
        { "RECOMP_GPU_FLIP_AHEAD",  "1" },
        /* The game draws its picture in 448 of its 640x480 buffers' rows
         * (clears and depth are 448) and never clears the rest. Below row
         * 448 there was stale memory in the menus and lens-flare spill in
         * levels (the flares draw with a full 480-row clip). Show 448 rows,
         * black below, as a TV's overscan mostly hid them. */
        { "RECOMP_PRESENT_DRAWN_ROWS", "448" },
    };
    size_t i;
    for (i = 0; i < sizeof defaults / sizeof defaults[0]; i++)
        if (!getenv(defaults[i][0]))
            _putenv_s(defaults[i][0], defaults[i][1]);

    /* The renderer: the GPU back end, Vulkan unless [display] renderer=gpu
     * picks Direct3D 11 (the back end falls back to Direct3D 11 itself if
     * Vulkan won't start), or the CPU with renderer=software.
     * Settled here, before anything asks, because the back end is chosen
     * once. The ini is the one the window reads (fb_present.c): RECOMP_INI,
     * then the working directory, then beside the exe. FB_PB_BACKEND_SET
     * marks a value set here rather than by you: a copy started by "Restart
     * now" inherits it and must read the ini again. */
    if (getenv("FB_PB_BACKEND_SET")) {
        _putenv_s("RECOMP_PB_BACKEND", "");
        _putenv_s("FB_PB_BACKEND_SET", "");
    }
    if (!getenv("RECOMP_PB_BACKEND")) {
        char ini[MAX_PATH], val[32], *slash;
        const char *v = getenv("RECOMP_INI");
        DWORD a;
        ini[0] = 0;
        if (v && *v)
            snprintf(ini, sizeof ini, "%s", v);
        else {
            if (GetCurrentDirectoryA(sizeof ini, ini))
                strncat(ini, "\\famousbiker2.ini", sizeof ini - strlen(ini) - 1);
            a = GetFileAttributesA(ini);
            if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) {
                GetModuleFileNameA(NULL, ini, MAX_PATH);
                if ((slash = strrchr(ini, '\\')) != NULL)
                    *slash = 0;
                strncat(ini, "\\famousbiker2.ini", sizeof ini - strlen(ini) - 1);
            }
        }
        GetPrivateProfileStringA("display", "renderer", "vulkan", val, sizeof val, ini);
        _putenv_s("RECOMP_PB_BACKEND", !_stricmp(val, "software") ? "cpu"
                                       : !_stricmp(val, "gpu") || !_stricmp(val, "d3d11")
                                       ? "d3d11" : "vulkan");
        _putenv_s("FB_PB_BACKEND_SET", "1");

        /* [display] frame_rate: the game's frame rate, 60 (the console's)
         * or more, up to 240. It sets the guest vblank (RECOMP_VBLANK_HZ),
         * which D3D presents on, and recomp_manual.c lowers the game's
         * shortest frame step to match so it runs at the right speed. */
        /* frame_rate=display: the monitor's own refresh rate, with the
         * guest vblank locked to its real vertical blank
         * (RECOMP_VBLANK_SYNC), so each frame is shown for exactly one
         * refresh. A fixed rate the display does not divide judders. */
        if (!getenv("RECOMP_VBLANK_HZ")) {
            char fr[16];
            int fps;
            GetPrivateProfileStringA("display", "frame_rate", "60", fr, sizeof fr, ini);
            if (!_stricmp(fr, "display")) {
                DEVMODEA dm;
                memset(&dm, 0, sizeof dm);
                dm.dmSize = sizeof dm;
                fps = EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm)
                      ? (int)dm.dmDisplayFrequency : 60;
                if (!getenv("RECOMP_VBLANK_SYNC"))
                    _putenv_s("RECOMP_VBLANK_SYNC", "1");
                fprintf(stderr, "[BOOT] frame rate: the display's, %d Hz\n", fps);
            } else {
                fps = atoi(fr);
            }
            if (fps >= 60 && fps <= 240 && fps != 60) {
                snprintf(val, sizeof val, "%d", fps);
                _putenv_s("RECOMP_VBLANK_HZ", val);
            }
        }
        /* [game] unlock_all: every level, bike and rider from a fresh save,
         * as the game's own unlock-everything cheat gives them
         * (recomp_manual.c). On by default; 0 plays ProQuest as shipped. */
        if (!getenv("FB_UNLOCK_ALL")) {
            char u[8];
            GetPrivateProfileStringA("game", "unlock_all", "1", u, sizeof u, ini);
            _putenv_s("FB_UNLOCK_ALL", u[0] == '0' ? "0" : "1");
        }
    }
}

/* The launcher: a title card with Play, Settings and Exit to Windows before
 * the game starts (xboxrecomp fb_present.c). Every start opens it, in
 * a developer build too, except a scripted run (watchdog or live pad set);
 * RECOMP_LAUNCHER=1 or 0 says otherwise. The renderer picked there replaces the ini's, unless you
 * set RECOMP_PB_BACKEND yourself. */
#ifndef FB_VERSION
#define FB_VERSION "dev"
#endif

/* Copy a folder's files and subfolders into another, leaving files already
 * there alone. Small trees only: the game's saves. */
static void fb_copy_tree(const char *from, const char *to)
{
    char pattern[MAX_PATH], src[MAX_PATH], dst[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    CreateDirectoryA(to, NULL);
    snprintf(pattern, sizeof pattern, "%s\\*", from);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
            continue;
        snprintf(src, sizeof src, "%s\\%s", from, fd.cFileName);
        snprintf(dst, sizeof dst, "%s\\%s", to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            fb_copy_tree(src, dst);
        else
            CopyFileA(src, dst, TRUE);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int fb_has_files(const char *dir)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int any = 0;
    snprintf(pattern, sizeof pattern, "%s\\*", dir);
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    do
        any = strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..");
    while (!any && FindNextFileA(h, &fd));
    FindClose(h);
    return any;
}

/* Saves beside the game, never in a user-data folder: the game, the
 * settings and the saves move together. A "saves" folder next to the "game"
 * folder (beside the exe in a download, the checkout's root in a developer
 * build; beside the exe when the game was picked from elsewhere) holds the title's E:\UDATA and E:\TDATA (RECOMP_SAVE_DIR, which moves just
 * those); the Xbox's partition images (5 GB, sparse) and caches, which the
 * game rebuilds on its own, stay in old_dir on this machine. [game] saves in
 * famousbiker2.ini names another folder (relative to the exe), and a
 * RECOMP_SAVE_DIR you set wins. Where the exe's folder can't be written
 * (Program Files), the saves stay in old_dir as before. Saves an earlier
 * version left in old_dir are copied over once. */
/* The folder [game] <key> in famousbiker2.ini names (relative to the folder
 * that holds "game", or absolute), def when it names none -- made if missing.
 * 1 when it can be written to (a file can be dropped in it), else 0: it sits
 * somewhere read-only such as Program Files. */
static int fb_portable_dir(const char *key, const char *def, char *dir, size_t n)
{
    char exe_dir[MAX_PATH], ini[MAX_PATH], want[MAX_PATH];
    char probe[MAX_PATH], *slash;
    char base[MAX_PATH];
    HANDLE f;

    GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
    if ((slash = strrchr(exe_dir, '\\')) != NULL)
        *slash = 0;
    snprintf(ini, sizeof ini, "%s\\famousbiker2.ini", exe_dir);
    /* The folder that holds "game", else the exe's. */
    snprintf(base, sizeof base, "%s", exe_dir);
    if (s_game_dir[0]) {
        char g[MAX_PATH];
        snprintf(g, sizeof g, "%s", s_game_dir);
        if ((slash = strrchr(g, '\\')) != NULL && !_stricmp(slash + 1, "game")) {
            *slash = 0;
            snprintf(base, sizeof base, "%s", g);
        }
    }
    GetPrivateProfileStringA("game", key, def, want, sizeof want, ini);
    if (want[0] == '\\' || (want[0] && want[1] == ':'))
        snprintf(dir, n, "%s", want);
    else
        snprintf(dir, n, "%s\\%s", base, want);

    CreateDirectoryA(dir, NULL);
    snprintf(probe, sizeof probe, "%s\\.write-test", dir);
    f = CreateFileA(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                    FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    CloseHandle(f);
    return 1;
}

#ifdef FB_RELEASE
/* The Xbox's partition images (5 GB, sparse), its cache partition and the
 * T:/U: folders, in a "data" folder beside the game, so nothing is left in
 * %LOCALAPPDATA% and the whole install moves as one folder. All of it is safe
 * to delete: the game rebuilds it. [game] data in famousbiker2.ini names
 * another folder. Where that can't be written, old_dir as before (returned).
 * T:/U: content an earlier version left in old_dir is copied over once; its
 * cache is not -- the game rebuilds that. */
static const char *fb_portable_data(const char *old_dir)
{
    static char dir[MAX_PATH];
    char from[MAX_PATH], to[MAX_PATH];
    static const char *const subs[] = { "TitleData", "UserData" };
    size_t i;

    if (!fb_portable_dir("data", "data", dir, sizeof dir)) {
        fprintf(stderr, "[BOOT] data: %s is not writable; using %s\n",
                dir, old_dir ? old_dir : "the default folder");
        return old_dir;
    }
    for (i = 0; old_dir && i < sizeof subs / sizeof subs[0]; i++) {
        snprintf(from, sizeof from, "%s\\%s", old_dir, subs[i]);
        snprintf(to, sizeof to, "%s\\%s", dir, subs[i]);
        if (fb_has_files(from) && !fb_has_files(to)) {
            fb_copy_tree(from, to);
            fprintf(stderr, "[BOOT] data: copied %s to %s\n", from, to);
        }
    }
    if (old_dir && GetFileAttributesA(old_dir) != INVALID_FILE_ATTRIBUTES)
        fprintf(stderr, "[BOOT] data: %s is no longer used; it can be deleted "
                "once your saves are in the saves folder\n", old_dir);
    fprintf(stderr, "[BOOT] data: %s\n", dir);
    return dir;
}
#endif

static void fb_portable_saves(const char *old_dir)
{
    char dir[MAX_PATH], from[MAX_PATH], to[MAX_PATH];
    static const char *const subs[] = { "UDATA", "TDATA" };
    size_t i;

    if (getenv("RECOMP_SAVE_DIR") && *getenv("RECOMP_SAVE_DIR"))
        return;
    if (!fb_portable_dir("saves", "saves", dir, sizeof dir)) {
        fprintf(stderr, "[BOOT] saves: %s is not writable; keeping them in %s\n",
                dir, old_dir ? old_dir : "the default folder");
        return;
    }

    for (i = 0; old_dir && i < sizeof subs / sizeof subs[0]; i++) {
        snprintf(from, sizeof from, "%s\\%s", old_dir, subs[i]);
        snprintf(to, sizeof to, "%s\\%s", dir, subs[i]);
        if (fb_has_files(from) && !fb_has_files(to)) {
            fb_copy_tree(from, to);
            fprintf(stderr, "[BOOT] saves: copied %s to %s\n", from, to);
        }
    }
    _putenv_s("RECOMP_SAVE_DIR", dir);
    fprintf(stderr, "[BOOT] saves: %s\n", dir);
}

/* Mods: each folder in "mods" beside the "game" folder (beside the exe
 * when the game was picked from elsewhere) is laid over the game folder
 * (RECOMP_MODS, xboxrecomp kernel_path.c), files there replacing the game's
 * at the same path. Folders are taken in name order, the first holding a
 * file winning; one whose name starts with '_' is skipped, which turns a mod
 * off. The imported levels are a mod (fb_setup), listed by its
 * levels.txt. As BMX After Dark's and Aggro Royale's. */
static void fb_mods(void)
{
    char exe_dir[MAX_PATH], base[MAX_PATH], pattern[MAX_PATH], list[2048], *slash;
    WIN32_FIND_DATAA fd;
    HANDLE h;

    if (getenv("RECOMP_MODS"))
        return;
    GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
    if ((slash = strrchr(exe_dir, '\\')) != NULL)
        *slash = 0;
    snprintf(base, sizeof base, "%s", exe_dir);
    if (s_game_dir[0]) {
        char g[MAX_PATH];
        snprintf(g, sizeof g, "%s", s_game_dir);
        if ((slash = strrchr(g, '\\')) != NULL && !_stricmp(slash + 1, "game")) {
            *slash = 0;
            snprintf(base, sizeof base, "%s", g);
        }
    }
    snprintf(pattern, sizeof pattern, "%s\\mods\\*", base);
    list[0] = 0;
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.'
                || fd.cFileName[0] == '_')
            continue;
        if (strlen(list) + strlen(base) + strlen(fd.cFileName) + 8 >= sizeof list)
            break;
        if (list[0])
            strcat(list, ";");
        strcat(list, base);
        strcat(list, "\\mods\\");
        strcat(list, fd.cFileName);
        fprintf(stderr, "[BOOT] mod: %s\n", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (list[0])
        _putenv_s("RECOMP_MODS", list);
}

/* ── Soundtracks ───────────────────────────────────────────── */

/* The game plays Xbox custom soundtracks -- the ones a console ripped from
 * CDs to its hard disk -- through XAPI's soundtrack database, E:\TDATA\
 * FFFE0000\MUSIC\ST.DB, each song MUSIC\<soundtrack id %04x>\<song id
 * %08x>.WMA. So more music needs no change to the game: at each start this
 * writes that database into the saves' TDATA, one soundtrack per mod that
 * lists songs in a soundtrack.txt ("name: <soundtrack>", then "<file> |
 * <title> | <artist>" per line; fb_setup writes the Aggressive Inline and
 * Dave Mirra 2 ones). The song files are hard links where the volume
 * allows, else copies. As Aggro Royale's ar_soundtracks.
 *
 * ST.DB is 512-byte blocks: block 0 the header, block 1 + i soundtrack i,
 * block 0x65 + g song group g of six songs. */
#define ST_MAX_SONGS  84 * 6
#define ST_MAX_TRACKS 16

typedef struct { char path[MAX_PATH]; WCHAR name[32]; uint32_t ms; char title[96], artist[96]; } FbSong;
typedef struct { WCHAR name[32]; int first, count; } FbTrack;

static FbSong  s_st_song[ST_MAX_SONGS];
static int      s_st_nsongs;
static FbTrack s_st_track[ST_MAX_TRACKS];
static int      s_st_ntracks;

/* A WMA's length from its ASF File Properties object, in ms; 0 if unknown. */
static uint32_t fb_wma_ms(const char *path)
{
    static const unsigned char fp_guid[16] = { 0xA1, 0xDC, 0xAB, 0x8C, 0x47, 0xA9, 0xCF, 0x11,
                                               0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65 };
    unsigned char d[8192];
    uint32_t n, i, off = 30, ms = 0;
    size_t got;
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    got = fread(d, 1, sizeof d, f);
    fclose(f);
    if (got < 30)
        return 0;
    memcpy(&n, d + 24, 4);
    for (i = 0; i < n && off + 24 <= got; i++) {
        uint64_t size, play, preroll;
        memcpy(&size, d + off + 16, 8);
        if (!memcmp(d + off, fp_guid, 16) && off + 24 + 64 <= got) {
            memcpy(&play, d + off + 24 + 40, 8);       /* 100 ns units */
            memcpy(&preroll, d + off + 24 + 56, 8);    /* ms */
            ms = (uint32_t)(play / 10000 - preroll);
        }
        if (size < 24)
            break;
        off += (uint32_t)size;
    }
    return ms;
}

/* "Title - Artist" when it fits the database's 31 characters, else the title. */
static void fb_song_name(WCHAR out[32], const char *title, const char *artist)
{
    char both[160];
    snprintf(both, sizeof both, "%s by %s", title, artist);   /* DM2's font has no hyphen */
    MultiByteToWideChar(CP_ACP, 0, artist && *artist && strlen(both) <= 31 ? both : title,
                        -1, out, 32);
    out[31] = 0;
}

static void fb_add_song(const char *path, const char *title, const char *artist)
{
    FbSong *s;
    if (s_st_nsongs >= ST_MAX_SONGS || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
        return;
    s = &s_st_song[s_st_nsongs++];
    snprintf(s->path, sizeof s->path, "%s", path);
    fb_song_name(s->name, title, artist);
    snprintf(s->title, sizeof s->title, "%s", title);
    snprintf(s->artist, sizeof s->artist, "%s", artist ? artist : "");
    s->ms = fb_wma_ms(path);
}

/* The song-title card (music.c): a custom song's name as the game keeps it
 * back to its whole title and artist, as UTF-8. 0 if it is none of ours.
 * The game drops what its font lacks ("N.E.R.D." comes back "NERD", and
 * brackets go), so the names are matched on their letters and digits. */
static void fb_to_utf8(const char *in, char *out, size_t n)
{
    WCHAR w[128];
    MultiByteToWideChar(CP_ACP, 0, in, -1, w, 128);
    w[127] = 0;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL);
}

int fb_song_lookup(const char *name, char *title, size_t tn, char *artist, size_t an)
{
    int i, j, k;
    for (i = 0; i < s_st_nsongs; i++) {
        const WCHAR *w = s_st_song[i].name;
        for (j = k = 0;; j++, k++) {
            while (w[j] && !(w[j] < 0x80 && isalnum(w[j])))
                j++;
            while (name[k] && !isalnum((unsigned char)name[k]))
                k++;
            if (!w[j] || !name[k] || w[j] != (unsigned char)name[k])
                break;
        }
        if (!w[j] && !name[k]) {
            fb_to_utf8(s_st_song[i].title, title, tn);
            fb_to_utf8(s_st_song[i].artist, artist, an);
            return 1;
        }
    }
    return 0;
}

static char *fb_trim(char *s)
{
    char *e;
    while (*s == ' ' || *s == '\t')
        s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n'))
        *--e = 0;
    return s;
}

/* One mod's soundtrack.txt: its songs appended, its soundtrack named. */
static void fb_read_soundtrack(const char *mod_dir)
{
    char path[MAX_PATH], line[512];
    FILE *f;
    FbTrack *t;

    snprintf(path, sizeof path, "%s\\soundtrack.txt", mod_dir);
    if (!(f = fopen(path, "r")) || s_st_ntracks >= ST_MAX_TRACKS) {
        if (f) fclose(f);
        return;
    }
    t = &s_st_track[s_st_ntracks];
    memset(t, 0, sizeof *t);
    t->first = s_st_nsongs;
    {
        const char *slash = strrchr(mod_dir, '\\');
        MultiByteToWideChar(CP_ACP, 0, slash ? slash + 1 : mod_dir, -1, t->name, 32);
    }
    while (fgets(line, sizeof line, f)) {
        char *l = fb_trim(line), *title, *artist, *bar;
        if (!*l || *l == '#')
            continue;
        if (!_strnicmp(l, "name:", 5)) {
            MultiByteToWideChar(CP_ACP, 0, fb_trim(l + 5), -1, t->name, 32);
            t->name[31] = 0;
            continue;
        }
        if (!(bar = strchr(l, '|')))
            continue;
        *bar = 0;
        title = bar + 1;
        artist = "";
        if ((bar = strchr(title, '|')) != NULL) {
            *bar = 0;
            artist = fb_trim(bar + 1);
        }
        snprintf(path, sizeof path, "%s\\%s", mod_dir, fb_trim(l));
        for (bar = path; *bar; bar++)
            if (*bar == '/') *bar = '\\';
        fb_add_song(path, fb_trim(title), artist);
    }
    fclose(f);
    t->count = s_st_nsongs - t->first;
    if (t->count) {
        fprintf(stderr, "[BOOT] soundtrack \"%S\": %d songs\n", t->name, t->count);
        s_st_ntracks++;
    }
}

static void fb_soundtracks(void)
{
    const char *user = getenv("RECOMP_SAVE_DIR"), *mods = getenv("RECOMP_MODS");
    char music[MAX_PATH], path[MAX_PATH], dir[MAX_PATH];
    static unsigned char db[(0x65 + ST_MAX_SONGS / 6 + 1) * 512];
    int i, k, ngroups = 0;
    FILE *f;

    if (!user || !*user)
        return;
    s_st_nsongs = s_st_ntracks = 0;
    while (mods && *mods) {
        const char *end = strchr(mods, ';');
        size_t n = end ? (size_t)(end - mods) : strlen(mods);
        if (n && n < sizeof dir) {
            memcpy(dir, mods, n);
            dir[n] = 0;
            fb_read_soundtrack(dir);
        }
        mods = end ? end + 1 : NULL;
    }
    snprintf(music, sizeof music, "%s\\TDATA", user);
    CreateDirectoryA(music, NULL);
    strcat(music, "\\FFFE0000");
    CreateDirectoryA(music, NULL);
    strcat(music, "\\MUSIC");
    snprintf(path, sizeof path, "%s\\ST.DB", music);
    if (!s_st_nsongs) {
        DeleteFileA(path);      /* no mod music: the game's own soundtrack only */
        return;
    }
    CreateDirectoryA(music, NULL);
    for (i = 0; i < s_st_ntracks; i++)
        if (s_st_track[i].count > 32) {
            fprintf(stderr, "[BOOT] soundtrack \"%S\": %d songs, the first 32 kept\n",
                    s_st_track[i].name, s_st_track[i].count);
            s_st_track[i].count = 32;
        }

    memset(db, 0, sizeof db);
    for (i = 0; i < s_st_ntracks; i++) {
        FbTrack *t = &s_st_track[i];
        uint32_t *rec = (uint32_t *)(db + (1 + i) * 512), total = 0;
        uint32_t id = (uint32_t)i + 1;
        WCHAR *name = (WCHAR *)(db + (1 + i) * 512 + 352);

        ((uint32_t *)db)[3 + i] = id;            /* header: soundtrackIds[] */
        snprintf(dir, sizeof dir, "%s\\%04x", music, id);
        CreateDirectoryA(dir, NULL);
        rec[0] = 0x21371;
        rec[1] = id;
        rec[2] = (uint32_t)t->count;
        for (k = 0; k < t->count; k++) {
            FbSong *s = &s_st_song[t->first + k];
            int g = k / 6, j = k % 6;
            uint32_t song_id = (id << 16) | (uint32_t)k;
            uint32_t *grp;
            if (j == 0) {
                if (0x65 + ngroups >= (int)(sizeof db / 512))
                    break;
                rec[3 + g] = (uint32_t)ngroups;
                grp = (uint32_t *)(db + (0x65 + ngroups) * 512);
                grp[0] = 0x31073;
                grp[1] = id;
                grp[2] = (uint32_t)ngroups;
                ngroups++;
            }
            grp = (uint32_t *)(db + (0x65 + rec[3 + g]) * 512);
            grp[4 + j] = song_id;
            grp[10 + j] = s->ms;
            memcpy((WCHAR *)(grp + 16) + j * 32, s->name, 32 * sizeof(WCHAR));
            total += s->ms;
            snprintf(path, sizeof path, "%s\\%08x.WMA", dir, song_id);
            {
                WIN32_FILE_ATTRIBUTE_DATA a, b;
                int same = GetFileAttributesExA(path, GetFileExInfoStandard, &a)
                        && GetFileAttributesExA(s->path, GetFileExInfoStandard, &b)
                        && a.nFileSizeLow == b.nFileSizeLow && a.nFileSizeHigh == b.nFileSizeHigh;
                if (!same) {
                    DeleteFileA(path);
                    if (!CreateHardLinkA(path, s->path, NULL))
                        CopyFileA(s->path, path, FALSE);
                }
            }
        }
        rec[3 + 84] = total;
        memcpy(name, t->name, 32 * sizeof(WCHAR));
    }
    ((uint32_t *)db)[0] = 1;                       /* header: version */
    ((uint32_t *)db)[1] = (uint32_t)s_st_ntracks;
    ((uint32_t *)db)[2] = (uint32_t)s_st_ntracks + 1;
    ((uint32_t *)db)[103] = (uint32_t)ngroups;     /* next song group id */
    snprintf(path, sizeof path, "%s\\ST.DB", music);
    if ((f = fopen(path, "wb")) != NULL) {
        fwrite(db, 1, (size_t)(0x65 + ngroups) * 512, f);
        fclose(f);
        fprintf(stderr, "[BOOT] soundtracks: %d, %d songs\n", s_st_ntracks, s_st_nsongs);
    }
}


extern void xbox_LauncherRun(const char *version);
extern void xbox_LauncherVersion(const char *version);
extern int xbox_FramebufferWindowGpu(void);

static void fb_launcher(void)
{
    const char *v = getenv("RECOMP_LAUNCHER");
    int on = v ? strcmp(v, "0") != 0 : !getenv("RECOMP_WATCHDOG_SECS") && !getenv("RECOMP_PAD_LIVE");
    xbox_LauncherVersion(FB_VERSION);    /* the About page, with or without the title card */
    /* The game restarts itself once at boot to come back "launched from a
     * title" (the toolkit's relaunch, kernel_bridge.c [rl1]): that copy is
     * the game the player already chose to start, so no second title card. */
    if (!on || getenv("RECOMP_RELAUNCHED"))
        return;
    xbox_LauncherRun(FB_VERSION);
    if (getenv("FB_PB_BACKEND_SET")) {
        int gpu = xbox_FramebufferWindowGpu();      /* 0 software, 1 D3D11, 2 Vulkan */
        _putenv_s("RECOMP_PB_BACKEND", gpu == 2 ? "vulkan" : gpu ? "d3d11" : "cpu");
    }
}

/* ── Forward declarations ──────────────────────────────────── */

static BOOL load_xbe(const char *path, void **out_data, size_t *out_size);

/* Recompiled entry point (generated by recomp pipeline) */
extern void xbe_entry_point(void);

/* ── VEH crash handler ─────────────────────────────────────── */

/*
 * Vectored Exception Handler for crash diagnostics.
 *
 * When the recompiled game hits an access violation, this handler prints
 * the faulting address, all Xbox register values, and a native stack trace.
 * This is your primary debugging tool during bring-up.
 *
 * Customize this for your game:
 *   - Add game-specific address checks (GPU register probes, etc.)
 *   - Add dumps of game-specific globals (heap handles, state flags)
 *   - Add SEH simulation if your game uses __try/__except
 */
/* Name the guest function a fault happened in, and recover the call chain.
 *
 * Recompiled code faults as ordinary native code, so the exception record
 * carries a host RIP and nothing else -- there is no guest program counter to
 * report, and the host address changes every build. Two things recover the
 * guest view:
 *
 *   - every generated function is a real symbol in the image (sub_005A03C0
 *     and so on), so the linker's PDB already maps host address back to guest
 *     function. dbghelp turns an anonymous RIP into that name.
 *
 *   - every lifted call pushes its guest return address onto the guest stack
 *     before jumping, so the stack still holds the chain. Scanning up from esp
 *     for values inside the code sections recovers it.
 *
 * ponytail: the stack scan is a scan, not a frame walk -- these are FPO frames
 * with no reliable ebp chain, so there is nothing to walk. It over-reports,
 * since addresses from returned-from calls linger below esp, but naming the
 * guest function is the whole question at a fault.
 *
 * Requires linking dbghelp and keeping the .pdb beside the .exe.
 */
static void print_guest_context(void *rip)
{
    /* SYMBOL_INFO is variable-length: the name is written past the struct, so
     * it must be over-allocated with MaxNameLen set to the slack. */
    char buf[sizeof(SYMBOL_INFO) + 256];
    SYMBOL_INFO *sym = (SYMBOL_INFO *)buf;
    DWORD64 disp = 0;

    memset(buf, 0, sizeof(buf));
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;
    if (SymFromAddr(GetCurrentProcess(), (DWORD64)(uintptr_t)rip, &disp, sym))
        fprintf(stderr, "  in %s+0x%llX\n",
                sym->Name, (unsigned long long)disp);

    if (g_xbox_mem_offset && g_esp) {
        const uint32_t *sp =
            (const uint32_t *)((uintptr_t)g_xbox_mem_offset + g_esp);
        int shown = 0, i;
        fprintf(stderr, "  guest stack (return addresses, innermost first):\n");
        for (i = 0; i < 256 && shown < 24; i++) {
            uint32_t v = sp[i];
            if (v > g_xbox_code_lo && v < g_xbox_code_hi) {
                fprintf(stderr, "    [esp+%-4d] 0x%08X\n", i * 4, v);
                shown++;
            }
        }
        /* When the frame is gone, say so, and fall back on what is left.
         *
         * A fault inside a block copy leaves no return address in range: the
         * copy is a host memmove and its caller's frame is further up than
         * this reaches. Worse, a copy that ran past its buffer overwrites the
         * stack itself, so the list comes out empty exactly when it is most
         * needed -- and an empty list under a promising heading reads like
         * "nothing to see" rather than "the evidence is destroyed". */
        if (!shown)
            fprintf(stderr, "    (no return addresses in range)\n");

        /* Everything below only pays for itself when the scan came back
         * empty. A crash where the chain was recovered already says what
         * happened, and burying that under another twenty lines makes the
         * common report worse to read. */
        if (!shown) {
            uint32_t k;

            /* The indirect-call history, which the stack cannot overwrite.
             * recomp_manual.c prints this too, but only from
             * recomp_icall_fail_log -- a page fault inside a block copy
             * never reaches that path, and this is the same information by
             * the route the fault actually took.
             *
             * Declared here rather than included: main.c does not pull in
             * recomp_types.h, and recomp_manual.c spells it the same way. */
            extern volatile uint32_t g_icall_trace[16];
            extern volatile uint32_t g_icall_trace_idx;

            fprintf(stderr, "  recent ICALL targets:");
            for (k = 0; k < 16; k++)
                fprintf(stderr, " %08X",
                        g_icall_trace[(g_icall_trace_idx + k) & 15]);
            fprintf(stderr, "\n");

            /* The frame unfiltered. The pointers and lengths handed to
             * whatever faulted live here and look nothing like code, so the
             * filter above drops exactly what is wanted. On the crash this
             * was written for, one of these words was the end of the mapped
             * RAM mirror -- which is what identified the fault as a copy
             * running off its buffer rather than a stray pointer. */
            for (i = 0; i < 20; i++)
                fprintf(stderr, "    raw[esp+%-4d] 0x%08X\n", i * 4, sp[i]);
        }
    }
}

/* The emulated APU.
 *
 * Two entry points that had no callers anywhere in the tree. apu_mmio_hook.c
 * documents apu_hook_handle_mmio as "called from VEH in main.c" and no main.c
 * called it; apu_decode_and_handle's first line is `if (!g_apu_state) return
 * false` and nothing assigned g_apu_state. So with RECOMP_AC97_READY set the
 * APU's registers were unmapped to be trapped, and every trap was then
 * declined and surfaced as an access violation on the first register
 * DirectSound touched.
 *
 * Declared rather than included so this does not depend on src/apu being on
 * the include path. */
typedef struct MCPXAPUState MCPXAPUState;
extern MCPXAPUState *mcpx_apu_init_standalone(uint8_t *ram_ptr);
extern MCPXAPUState *g_apu_state;

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS ep)
{
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        uintptr_t fault_addr = ep->ExceptionRecord->ExceptionInformation[1];

        /*
         * GPU register probe at 0xFD000000 range.
         * Some games probe NV2A registers directly. On real hardware this
         * returns GPU state; here we just skip the instruction.
         * TODO: Implement mini x86-64 decoder for instruction skipping,
         * or connect to the xbox_nv2a library for proper handling.
         */
        if (fault_addr >= 0xFD000000 && fault_addr < 0xFE000000) {
            return EXCEPTION_CONTINUE_SEARCH;
        }

        /* Trapped hardware registers (APU, USB OHCI) -> their models,
         * through the toolkit's dispatcher (v0.14). "Handled" means the
         * access was decoded and the instruction stepped over, so
         * execution resumes instead of unwinding. */
        if (xbox_VehMmioFault(ep))
            return EXCEPTION_CONTINUE_EXECUTION;

        fprintf(stderr, "[CRASH] Access violation at RIP=0x%llX, fault addr=0x%llX (%s)\n",
            (unsigned long long)ep->ContextRecord->Rip,
            (unsigned long long)fault_addr,
            ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read");
        fprintf(stderr, "  Xbox regs: eax=0x%08X ecx=0x%08X edx=0x%08X esp=0x%08X\n",
            g_eax, g_ecx, g_edx, g_esp);
        fprintf(stderr, "  Xbox regs: ebx=0x%08X esi=0x%08X edi=0x%08X\n",
            g_ebx, g_esi, g_edi);
        fprintf(stderr, "  Xbox VA of fault: 0x%08X\n",
            (uint32_t)(fault_addr - (uintptr_t)g_xbox_mem_offset));
        {                                               /* [cr3] for sym.py */
            uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
            fprintf(stderr, "  image base 0x%llX, rip rva 0x%llX\n",
                    (unsigned long long)base,
                    (unsigned long long)(ep->ContextRecord->Rip - base));
            fflush(stderr);
        }
        print_guest_context((void *)ep->ContextRecord->Rip);
        /*
         * TODO: Add game-specific diagnostics here. Examples:
         *
         * Dump CRT heap handle:
         *   uint32_t heap = *(uint32_t *)((uint8_t *)g_xbox_mem_offset + HEAP_HANDLE_VA);
         *   fprintf(stderr, "  CRT heap handle: 0x%08X\n", heap);
         *
         * Dump game state:
         *   uint32_t state = *(uint32_t *)((uint8_t *)g_xbox_mem_offset + GAME_STATE_VA);
         *   fprintf(stderr, "  Game state: %u\n", state);
         */

        /* Print native stack return addresses for debugging. The exe loads
         * wherever ASLR puts it, so test against the real image range and
         * print RVAs ("rip rva" so sym.py < log resolves them too). [cr3] */
        {
            uintptr_t *sp = (uintptr_t *)ep->ContextRecord->Rsp;
            uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
            IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base +
                                   ((IMAGE_DOS_HEADER *)base)->e_lfanew);
            uintptr_t end = base + nt->OptionalHeader.SizeOfImage;
            int shown = 0;
            fprintf(stderr, "  Native stack (first 8 return addrs):\n");
            for (int i = 0; i < 256 && shown < 8; i++) {
                if (sp[i] >= base && sp[i] < end) {
                    fprintf(stderr, "    [%d] rip rva 0x%llX\n", i,
                            (unsigned long long)(sp[i] - base));
                    shown++;
                }
            }
        }
        fflush(stderr);
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

/* ── WinMain ───────────────────────────────────────────────── */

/* The stall report.
 *
 * From AgesGT Offline. When no frame has arrived for FB_STALL_SECS (10),
 * write famousbiker2_stall-<pid>.txt (per process: the title relaunches
 * itself) with every thread's stack as image offsets and the recent indirect
 * calls, once per stall. tools/debug/stall.py names the offsets through the
 * link map. Bring-up: the game sometimes stops drawing for good. */
#include <tlhelp32.h>

extern uint32_t xbox_FramebufferWindowLastFrameMs(void);

static void fb_stall_report(FILE *f, DWORD quiet_ms)
{
    extern volatile uint32_t g_icall_trace[16];
    extern volatile uint32_t g_icall_trace_idx;
    uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    uintptr_t end = base + nt->OptionalHeader.SizeOfImage;
    DWORD self = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te;
    SYSTEMTIME now;
    int k;

    GetLocalTime(&now);
    fprintf(f, "Famous Biker 2 stall report, %04u-%02u-%02u %02u:%02u:%02u: no frame for %lu ms\n",
            now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, quiet_ms);
    fprintf(f, "recent ICALL targets:");
    for (k = 0; k < 16; k++)
        fprintf(f, " %08X", g_icall_trace[(g_icall_trace_idx + k) & 15]);
    fprintf(f, "\n");
    if (snap == INVALID_HANDLE_VALUE)
        return;
    te.dwSize = sizeof te;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        HANDLE h;
        CONTEXT ctx;
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == self)
            continue;
        h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
        if (!h)
            continue;
        memset(&ctx, 0, sizeof ctx);
        ctx.ContextFlags = CONTEXT_CONTROL;
        if (SuspendThread(h) != (DWORD)-1) {
            if (GetThreadContext(h, &ctx)) {
                /* The stack is scanned, not unwound: old return addresses
                 * come out too, so read it as "what is on this stack". */
                uintptr_t *sp = (uintptr_t *)ctx.Rsp;
                MEMORY_BASIC_INFORMATION mbi;
                size_t words = 0, i;
                int shown = 0;
                if (VirtualQuery(sp, &mbi, sizeof mbi))
                    words = ((uintptr_t)mbi.BaseAddress + mbi.RegionSize - (uintptr_t)sp) / sizeof *sp;
                if (words > 0x1000)
                    words = 0x1000;
                fprintf(f, "thread %lu: rip", te.th32ThreadID);
                if (ctx.Rip >= base && ctx.Rip < end)
                    fprintf(f, " +%llX", (unsigned long long)(ctx.Rip - base));
                else
                    fprintf(f, " %p", (void *)ctx.Rip);
                fprintf(f, " | stack");
                for (i = 0; i < words && shown < 48; i++)
                    if (sp[i] >= base && sp[i] < end) {
                        fprintf(f, " +%llX", (unsigned long long)(sp[i] - base));
                        shown++;
                    }
                fprintf(f, "\n");
            }
            ResumeThread(h);
        }
        CloseHandle(h);
    }
    CloseHandle(snap);
}

static DWORD WINAPI fb_stall_thread(LPVOID unused)
{
    const char *v = getenv("FB_STALL_SECS");
    DWORD limit = (DWORD)(v ? atoi(v) : 10) * 1000u;
    int reported = 0;
    (void)unused;
    if (!limit)
        return 0;
    for (;;) {
        uint32_t last;
        DWORD quiet;
        Sleep(1000);
        last = xbox_FramebufferWindowLastFrameMs();
        if (!last)
            continue;                       /* no frame yet: still starting */
        quiet = GetTickCount() - last;
        if (quiet < limit) {
            reported = 0;
            continue;
        }
        if (reported)
            continue;
        reported = 1;
        {
            char name[64];
            FILE *f;
            snprintf(name, sizeof name, "famousbiker2_stall-%lu.txt", GetCurrentProcessId());
            f = fopen(name, "a");
            if (f) {
                fb_stall_report(f, quiet);
                fclose(f);
            }
            fprintf(stderr, "[STALL] no frame for %lu ms: stall report written\n", quiet);
            fflush(stderr);
        }
    }
}

/* Each start keeps the last play's xbox_kernel.log as logs\xbox_kernel.1.log,
 * up to 20 plays back, so a log for a bug report isn't lost to the next
 * start. Run before xbox_kernel_init, which opens the log afresh. And while
 * the game runs, Windows mustn't blank the screen or sleep: pad-only play
 * and long movies send no input it counts. (Both ideas from ClydeyEXE's
 * uc2-recomp, MIT; written here.) */
static void port_session_start(void)
{
    char from[64], to[64];
    int i;
    if (GetFileAttributesA("xbox_kernel.log") != INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryA("logs", NULL);
        DeleteFileA("logs\\xbox_kernel.20.log");
        for (i = 19; i >= 1; i--) {
            snprintf(from, sizeof from, "logs\\xbox_kernel.%d.log", i);
            snprintf(to, sizeof to, "logs\\xbox_kernel.%d.log", i + 1);
            MoveFileA(from, to);
        }
        MoveFileA("xbox_kernel.log", "logs\\xbox_kernel.1.log");
    }
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow)
{
    void *xbe_data = NULL;
    size_t xbe_size = 0;

    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    /* Unbuffered output for immediate visibility during debugging */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

#ifdef FB_RELEASE
    /* Work in the exe's own folder whatever a shortcut's "Start in" says, so
     * the files written relative to it (xbox_kernel.log, screenshots\,
     * famousbiker2.ini) stay in the install's folder. A path the exe was
     * opened with is made absolute first. */
    {
        static char opened[MAX_PATH];
        char exe_dir[MAX_PATH], *slash;
        if (__argc > 1 && GetFullPathNameA(__argv[1], MAX_PATH, opened, NULL))
            __argv[1] = opened;
        GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
        if ((slash = strrchr(exe_dir, '\\')) != NULL) {
            *slash = 0;
            SetCurrentDirectoryA(exe_dir);
        }
    }
#endif

    printf("=== " FB_APP " ===\n");
    printf("Loading XBE...\n");

    /* Install VEH handler (first handler in chain) */
    /* Load symbols up front rather than from inside the handler: at fault
     * time the process is already in a bad way, and SymInitialize
     * allocates. Failure is not fatal -- the handler prints no name. */
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
    AddVectoredExceptionHandler(1, veh_handler);

    /* Step 1: Load XBE */
    fb_default_env();
    {
        /* A downloaded build has no game yet. A disc image, default.xbe or
         * the game's folder dropped onto the exe is set up first; with no
         * game found, the player is asked for one (game_import.c). */
        char exe_dir[MAX_PATH], dir[MAX_PATH], arg[MAX_PATH], *slash;
        DWORD attr = INVALID_FILE_ATTRIBUTES;
        int found = 0;
        arg[0] = 0;
        if (__argc > 1) {
            snprintf(arg, sizeof arg, "%s", __argv[1]);
            attr = GetFileAttributesA(arg);
            fprintf(stderr, "[BOOT] opened with %s%s\n", arg,
                    attr == INVALID_FILE_ATTRIBUTES ? " (not found)" : "");
        }
        /* A folder: its default.xbe, used in place like a chosen one. */
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            strncat(arg, "\\default.xbe", sizeof arg - strlen(arg) - 1);
            attr = GetFileAttributesA(arg);
        }
        GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
        if ((slash = strrchr(exe_dir, '\\')) != NULL)
            *slash = 0;
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)
            && fb_game_import(exe_dir, arg, dir, sizeof dir))
            found = fb_try_game_dir(dir);
        if (!found && !fb_find_game_dir()
            && fb_game_import(exe_dir, NULL, dir, sizeof dir))
            fb_try_game_dir(dir);
    }
    if (!s_game_dir[0]) {
        MessageBoxA(NULL, "Could not find the game files.\n\n"
                    FB_APP " needs your own copy of Dave Mirra Freestyle BMX 2 (original "
                    "Xbox, North American release). Put its files (default.xbe and "
                    "its media folder) in a folder named 'game' next to this program, "
                    "or set RECOMP_GAME_DIR.",
                    FB_APP, MB_ICONERROR);
        return 1;
    }
    fprintf(stderr, "[BOOT] game files: %s\n", s_game_dir);
    fb_mods();
    if (!load_xbe(YOUR_GAME_XBE_PATH, &xbe_data, &xbe_size)) {
        MessageBoxA(NULL, "Failed to load default.xbe from the game folder.",
                    FB_APP, MB_ICONERROR);
        return 1;
    }
    printf("XBE loaded: %zu bytes\n", xbe_size);
    {
        char found[41], msg[768];
        if (!fb_game_check(xbe_data, xbe_size, found)) {
            snprintf(msg, sizeof msg,
                     "This is not the supported Dave Mirra Freestyle BMX 2 release.\n\n"
                     FB_APP " runs only on your own copy of Dave Mirra Freestyle BMX 2 "
                     "for the original Xbox, North American release (title "
                     "41430001, version 1). No game files are included with it.\n\n"
                     "Found:    %s\nExpected: %s\n\nGame folder: %s",
                     found[0] ? found : "(could not be read)", FB_XBE_SHA1, s_game_dir);
            MessageBoxA(NULL, msg, FB_APP, MB_ICONERROR);
            free(xbe_data);
            return 1;
        }
    }
    {
        /* The Acclaim and Z-Axis logos and the intro, for "Skip intro
         * movies" ([game] skip_intros). The menu background and the rider
         * movies still play. Skipped with Start once playing, as in Aggro
         * Royale, until it is known how this game takes a missing movie. */
        extern void xbox_PathSetIntroMovies(const char *names);
        extern void xbox_PathSetIntroSkipByPress(int on);
        xbox_PathSetIntroMovies("ACCLAIM.BIK;ZAXIS.BIK;INTRO.BIK");
        xbox_PathSetIntroSkipByPress(1);
        {
            /* [game] skip_intros has to be known before the first logo. */
            extern void xbox_FramebufferSettingsLoad(void);
            extern void fb_gameplay_init(void);     /* gameplay.c: the Gameplay tab */
            fb_gameplay_init();
            xbox_FramebufferSettingsLoad();
        }
    }
    fb_launcher();

    /* Step 2: Initialize Xbox memory layout */
    printf("Initializing Xbox memory layout...\n");
    if (!xbox_MemoryLayoutInit(xbe_data, xbe_size)) {
        MessageBoxA(NULL, "Failed to initialize Xbox memory layout.\n"
                    "The required virtual address range may be unavailable.",
                    "Recomp", MB_ICONERROR);
        free(xbe_data);
        return 1;
    }

    g_xbox_mem_offset = xbox_GetMemoryOffset();
    printf("Xbox memory mapped. Offset: 0x%llX\n", (unsigned long long)g_xbox_mem_offset);

    /* Bring up the emulated APU.
     *
     * Gated on the same variable that unmaps its registers, because the two
     * halves are useless apart: a trap with no model declines every access,
     * and a model nothing traps into never sees a register. The APU walks
     * Xbox physical RAM to find voice buffers, so it gets the guest RAM
     * base. */
    if (getenv("RECOMP_AC97_READY")) {
        g_apu_state = mcpx_apu_init_standalone((uint8_t *)xbox_GetMemoryBase());
        fprintf(stderr, "[BOOT] emulated APU %s\n",
                g_apu_state ? "up" : "FAILED to initialise");
    }

    /* Step 3: Initialize Xbox kernel */
    printf("Initializing Xbox kernel replacement...\n");
    port_session_start();
    xbox_kernel_init();

    /* Step 4: Set game directory for file I/O path translation */
    {
        extern void xbox_path_init(const char *game_dir, const char *save_dir);
        const char *save_dir = NULL;
        /* The Xbox's partition images and caches (5 GB sparse, rebuilt by
         * the game on its own): beside the game in a release build
         * (fb_portable_data); under the game's own name in %LOCALAPPDATA%,
         * not the toolkit's shared xboxrecomp folder, in a developer build.
         * The saves themselves beside the game (fb_portable_saves), in
         * every build. */
        static char cache_root[MAX_PATH];
        const char *local = getenv("LOCALAPPDATA");
        if (local && *local) {
            snprintf(cache_root, sizeof cache_root, "%s\\" FB_APP, local);
            save_dir = cache_root;
        }
#ifdef FB_RELEASE
        {
            const char *old_dir = save_dir;
            save_dir = fb_portable_data(old_dir);
            fb_portable_saves(old_dir);
        }
#else
        fb_portable_saves(save_dir);
#endif
        fb_soundtracks();
        xbox_path_init(YOUR_GAME_DIR, save_dir);
    }

    /* Step 5: Initialize kernel bridge (thunk table in Xbox memory) */
    printf("Initializing kernel bridge...\n");
    xbox_kernel_bridge_init();
	{
        extern void xbox_OhciInit(void);
        xbox_OhciInit();   /* no-op unless RECOMP_USB is set */
    }

    /* Step 6: Initialize stack */
    g_esp = XBOX_STACK_TOP;

    /*
     * TODO: Pre-initialize CRT globals if needed.
     *
     * Many Xbox games use the MSVC CRT. The CRT's __heap_init sets up a
     * heap descriptor at a game-specific address. You may need to
     * pre-initialize __active_heap to avoid small-block heap issues:
     *
     *   uint32_t *active_heap = (uint32_t *)((uint8_t *)g_xbox_mem_offset + ACTIVE_HEAP_VA);
     *   *active_heap = 1;  // 1 = system heap (HeapAlloc), avoids SBH init
     *
     * Find ACTIVE_HEAP_VA by searching the disassembly for __heap_init
     * or by looking for the CRT's __active_heap global in the data section.
     */

    printf("\n=== Initialization complete ===\n");
    printf("Entry point: 0x%08X\n", YOUR_GAME_ENTRY_POINT);
    printf("ESP: 0x%08X\n", g_esp);

    /* Build the flat dispatch table before the guest runs.
     *
     * Without this recomp_lookup falls back to a binary search over the
     * whole function table -- roughly log2(n) branches on *every*
     * indirect call, which for a 45,000-function C++ title is about 16
     * every time the game goes through a vtable. Half-Life 2 spent most
     * of its static initialisation inside recomp_lookup for exactly this
     * reason, and it read as a hang.
     *
     * Optional by design: if the allocation fails the search still works,
     * so a failure is worth one line and not a fatal error. */
    if (!recomp_dispatch_init())
        fprintf(stderr, "[BOOT] flat dispatch unavailable; "
                        "indirect calls will use the binary search\n");

    /* D3D's BlockOnFence (sub_000E4F40) spins until the dword the GPU writes
     * reaches the fence it waits for. This D3D (3925) lays the device out
     * differently from 4627's (Aggro Royale, Deathrow: +0x30 / +0x34):
     * device = MEM32(0x000F2890), the fence it last submitted at +0x1C, and
     * the pointer to the GPU-written word at +0x3F0. Mirror one into the
     * other. */
    xbox_Nv2aMirrorFence(0x000F2890, 0x1C, 0x3F0);
    /* D3D's swap throttle (sub_000DEB80): frames completed at +0x2518 must
     * come within two of frames submitted at +0x2B60, else it spins on a
     * 400-iteration delay loop (sub_000E49E0). Only the GPU moves completed;
     * the pushbuffer is executed at submit, so completed is submitted. */
    xbox_Nv2aMirrorCounter(0x000F2890, 0x2B60, 0x2518);

    /* Arm the hang watchdog. Does nothing unless RECOMP_WATCHDOG_SECS is set,
     * and must be called from this thread -- the guest registers it samples are
     * thread-local, so it has to be handed the copies belonging to the thread
     * that runs guest code.
     *
     * Not optional boilerplate: without this call RECOMP_WATCHDOG_SECS is
     * silently inert, and the one diagnostic that tells a hang from slowness
     * does nothing while appearing to be set. */
    xbox_WatchdogStart();
    CreateThread(NULL, 0, fb_stall_thread, NULL, 0, NULL);
    {
        extern void fb_manual_init(void);   /* recomp_manual.c */
        fb_manual_init();
        extern void fb_music_start(void);   /* music.c: the song-title card */
        fb_music_start();
    }

    /* Step 7: Call the recompiled entry point */
    printf("\nStarting game...\n");
    fflush(stdout);

    xbe_entry_point();

    printf("\nGame returned. Cleaning up...\n");

    /* Cleanup */
    xbox_kernel_shutdown();
    xbox_MemoryLayoutShutdown();
    free(xbe_data);

    return 0;
}

/* ── XBE Loading ───────────────────────────────────────────── */

static BOOL load_xbe(const char *path, void **out_data, size_t *out_size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "Cannot open XBE: %s\n", path);
        return FALSE;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0) {
        fclose(f);
        return FALSE;
    }

    void *data = malloc((size_t)size);
    if (!data) {
        fclose(f);
        return FALSE;
    }

    if (fread(data, 1, (size_t)size, f) != (size_t)size) {
        free(data);
        fclose(f);
        return FALSE;
    }

    fclose(f);
    *out_data = data;
    *out_size = (size_t)size;
    return TRUE;
}

/* Console entry point (for debugging -- lets you see printf output) */
int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return WinMain(GetModuleHandle(NULL), NULL, GetCommandLineA(), SW_SHOW);
}
