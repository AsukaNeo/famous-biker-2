/*
 * The music: every soundtrack, shuffle, and the song-title card.
 *
 * The game keeps its soundtracks in a list ([0x301EB0]: a head pointer,
 * each node's first word the next node, the soundtrack 0x10 past it). One
 * is its own, "DMF-BMX2 Soundtrack", from MUSIC.ZSD; the others are the
 * Xbox custom soundtracks in ST.DB, which main.c writes for the imported
 * music. A soundtrack holds its song count at +0x48 and its songs from
 * +0x4C, 0x80 bytes each: the name, then at +0x40 the artist. The game's own
 * songs are named by string keys ("$KSTR_SONGINFO_0_SONGNAME"); the custom
 * ones by the names in ST.DB.
 *
 * Playing (sub_00064D60, once a frame): the soundtrack playing is
 * [0x2B99DC] and the song in it [0x2B98FC] (0xFF before the first). When the
 * song's voice ([0x2B99E0], its state byte at +2) has stopped (1), or a song
 * was asked for ([0x1B7E6E], 0xFF for none), and the pause between songs
 * ([0x2B99E4], frames) is over, it plays the song asked for; with none asked,
 * the level's own first song, or the next song of the same soundtrack if
 * the game moves on ([0x1B7E6F]; else it repeats the song). That is only
 * while [0x1B7E44] is 2 and [0x1B7E48] is 0 to 2.
 *
 * Every soundtrack and shuffle step in just before that, by asking for a
 * song themselves, and switching the soundtrack playing if it is in another
 * one. So the game takes its own "song asked for" path.
 *
 * The card: a thread watches the song playing and shows each new one's
 * title and artist. The game's own songs are looked up in its string table
 * ([0x2BD620]: a word, a count, then { key hash, offset } pairs, the text
 * at the table plus the offset), with the game's own hash of the key
 * (sub_0007C0A0, which reads letters through the upper-case table at
 * 0x1BCBFF).
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gen/recomp_types.h"
#include "game_options.h"
#include "gameplay.h"
#include "music.h"

extern int fb_song_lookup(const char *name, char *title, size_t tn, char *artist, size_t an);

#define ST_LIST      0x301EB0u
#define ST_PLAYING   0x2B99DCu
#define SONG_ASKED   0x1B7E6Eu
#define SONG_NOW     0x2B98FCu
#define MOVES_ON     0x1B7E6Fu
#define MUSIC_MODE   0x1B7E44u
#define MUSIC_SUB    0x1B7E48u
#define SONG_PAUSE   0x2B99E4u
#define VOICE        0x2B99E0u
#define STRINGS      0x2BD620u
#define UPPER        0x1BCBFFu
#define MAX_TRACKS   32
#define MAX_SONGS    1024

typedef struct { uint32_t st; int first, count; } Track;

static uint8_t  s_played[MAX_SONGS];    /* shuffle: played since the last round */
static int      s_played_total;
static uint32_t s_rng;

/* The soundtracks in the game's order, each with its songs' place in the
 * run of all of them. */
static int tracks(Track *t, int *total)
{
    uint32_t node = MEM32(ST_LIST) ? MEM32(MEM32(ST_LIST)) : 0;
    int n = 0, sum = 0, guard = 0;
    while (node && n < MAX_TRACKS && guard++ < 64) {
        uint32_t st = node + 0x10, c = MEM32(st + 0x48);
        if (c && c < 256 && sum + (int)c <= MAX_SONGS) {
            t[n].st = st;
            t[n].first = sum;
            t[n].count = (int)c;
            sum += (int)c;
            n++;
        }
        node = MEM32(node);
    }
    *total = sum;
    return n;
}

static uint32_t rnd(void)
{
    if (!s_rng)
        s_rng = GetTickCount() | 1;
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

void fb_music_frame(void)
{
    Track t[MAX_TRACKS];
    int nt, total, i, lo, hi, now_g = -1, pick = -1, every, shuffle;
    uint32_t voice, sub, st_now;
    uint8_t now;

    every = fb_music_every();
    shuffle = fb_music_shuffle();
    if (!every && !shuffle)
        return;
    sub = MEM32(MUSIC_SUB);
    voice = MEM32(VOICE);
    if (MEM32(MUSIC_MODE) != 2 || sub > 2 || !voice || MEM32(SONG_PAUSE) > 1
        || MEM8(voice + 2) != 1 || MEM8(SONG_ASKED) != 0xFF)
        return;                         /* the game will not change songs now */
    now = MEM8(SONG_NOW);
    if (now == 0xFF && !shuffle)
        return;                         /* the level's own first song */
    if (now != 0xFF && !MEM8(MOVES_ON))
        return;                         /* set to repeat the song */
    nt = tracks(t, &total);
    if (!nt)
        return;
    st_now = MEM32(ST_PLAYING);
    lo = 0;
    hi = total;
    for (i = 0; i < nt; i++)
        if (t[i].st == st_now) {
            if (now != 0xFF)
                now_g = t[i].first + now % t[i].count;
            if (!every) {
                lo = t[i].first;
                hi = t[i].first + t[i].count;
            }
        }
    if (shuffle) {
        int left = 0, k;
        if (total != s_played_total) {
            memset(s_played, 0, sizeof s_played);
            s_played_total = total;
        }
        for (k = lo; k < hi; k++)
            if (!s_played[k] && k != now_g)
                left++;
        if (!left) {                    /* every song has played: a new round */
            memset(s_played + lo, 0, (size_t)(hi - lo));
            for (k = lo; k < hi; k++)
                if (k != now_g)
                    left++;
            if (!left)
                return;
        }
        left = (int)(rnd() % (uint32_t)left);
        for (k = lo; k < hi; k++)
            if (!s_played[k] && k != now_g && left-- == 0) {
                pick = k;
                break;
            }
        s_played[pick] = 1;
    } else {
        pick = now_g < 0 ? 0 : (now_g + 1) % total;
    }
    for (i = 0; i < nt; i++)
        if (pick >= t[i].first && pick < t[i].first + t[i].count) {
            MEM32(ST_PLAYING) = t[i].st;
            MEM8(SONG_ASKED) = (uint8_t)(pick - t[i].first);
            return;
        }
}

/* ── The card ──────────────────────────────────────────────── */

static uint32_t key_hash(const char *s)
{
    uint32_t h = 0, hi;
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c >= 'a' && c <= 'z')
            c = MEM8(UPPER + c);
        h = (h << 4) + c;
        hi = h & 0xF0000000u;
        if (hi)
            h ^= hi >> 24;
        h &= ~hi;
    }
    return h;
}

/* The game's text for a string key ("$KSTR_..."), or NULL. */
static const char *game_string(const char *key)
{
    uint32_t t = MEM32(STRINGS), n, h, i;
    if (!t)
        return NULL;
    if (*key == '$')
        key++;
    h = key_hash(key);
    n = MEM32(t + 4);
    for (i = 0; i < n && i < 100000; i++)
        if (MEM32(t + 8 + i * 8) == h)
            return (const char *)XBOX_PTR(t + MEM32(t + 12 + i * 8));
    return NULL;
}

/* The game's 8-bit text (Windows-1252) as UTF-8 for the card. */
static void to_utf8(const char *in, char *out, int n)
{
    WCHAR w[128];
    MultiByteToWideChar(1252, 0, in, -1, w, 128);
    w[127] = 0;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL);
}

static void show(uint32_t st, int song)
{
    char name[65], title[192], artist[192];
    const char *a, *b;
    memcpy(name, (const void *)XBOX_PTR(st + 0x4C + song * 0x80), 64);
    name[64] = 0;
    if (name[0] == '$') {               /* one of the game's own */
        char key[80];
        a = game_string(name);
        memcpy(key, (const void *)XBOX_PTR(st + 0x8C + song * 0x80), 64);
        key[64] = 0;
        b = key[0] == '$' ? game_string(key) : NULL;
        to_utf8(a ? a : name, title, sizeof title);
        to_utf8(b ? b : "", artist, sizeof artist);
    } else if (!fb_song_lookup(name, title, sizeof title, artist, sizeof artist)) {
        to_utf8(name, title, sizeof title);
        artist[0] = 0;
    }
    xbox_FramebufferShowNowPlaying(title, artist, 5000);
    fprintf(stderr, "[MUSIC] now playing: %s%s%s\n", title, artist[0] ? " - " : "", artist);
}

static DWORD WINAPI watch_thread(LPVOID unused)
{
    uint32_t last_st = 0, last_pause = 0;
    int last_song = -1;
    (void)unused;
    for (;;) {
        uint32_t st, pause;
        int song;
        Sleep(200);
        st = MEM32(ST_PLAYING);
        song = MEM8(SONG_NOW);
        pause = MEM32(SONG_PAUSE);
        /* A song starting sets the pause to 120 frames: that, or a change
         * of song, is a new one (a repeated song is the same song again). */
        if (song != 0xFF && st && (st != last_st || song != last_song || pause > last_pause)) {
            uint32_t c = MEM32(st + 0x48);
            if (MEM32(MUSIC_MODE) == 2 && c && c < 256 && fb_music_titles())
                show(st, song % (int)c);
        }
        last_st = st;
        last_song = song;
        last_pause = pause;
    }
}

void fb_music_start(void)
{
    HANDLE h = CreateThread(NULL, 0, watch_thread, NULL, 0, NULL);
    if (h)
        CloseHandle(h);
}
