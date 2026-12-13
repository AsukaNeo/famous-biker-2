/*
 * Z-Axis level conversion for Famous Biker 2's setup (zaxis.h): a level from
 * the player's own Aggressive Inline or BMX XXX, written as an extra BMX 2
 * level in a mod. The C form of tools/levels/zaxis_to_dm2.py, which explains
 * each change. The chunk, file and LZO code is BMX After Dark's setup's (the
 * same engine, converted the other way).
 */
#include <windows.h>
#include <ctype.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zaxis.h"

/* ---- memory: everything a level needs, freed at once ------------------ */

typedef struct Block {
    struct Block *next;
    size_t used, cap;
    uint8_t data[1];
} Block;

typedef struct {
    Block  *blocks;
    void  **owned;               /* malloc'd buffers (files read) */
    int     nowned, capowned;
    jmp_buf fail;
    char   *err;
    size_t  errn;
} Ctx;

static void fail(Ctx *c, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(c->err, c->errn, fmt, ap);
    va_end(ap);
    longjmp(c->fail, 1);
}

static void *alloc(Ctx *c, size_t n)
{
    Block *b = c->blocks;
    n = (n + 15) & ~(size_t)15;
    if (!b || b->used + n > b->cap) {
        size_t cap = n > (4u << 20) ? n : (4u << 20);
        b = (Block *)malloc(sizeof *b + cap);
        if (!b)
            fail(c, "Out of memory.");
        b->next = c->blocks;
        b->used = 0;
        b->cap = cap;
        c->blocks = b;
    }
    b->used += n;
    return b->data + b->used - n;
}

static void own(Ctx *c, void *p)
{
    if (c->nowned == c->capowned) {
        int cap = c->capowned ? c->capowned * 2 : 16;
        void **grown = (void **)realloc(c->owned, (size_t)cap * sizeof *grown);
        if (!grown) {
            free(p);
            fail(c, "Out of memory.");
        }
        c->owned = grown;
        c->capowned = cap;
    }
    c->owned[c->nowned++] = p;
}

static void ctx_free(Ctx *c)
{
    while (c->blocks) {
        Block *b = c->blocks;
        c->blocks = b->next;
        free(b);
    }
    while (c->nowned)
        free(c->owned[--c->nowned]);
    free(c->owned);
    c->owned = NULL;
    c->capowned = 0;
}

/* ---- files -------------------------------------------------------------- */

int zx_make_dirs(const char *path)
{
    char p[MAX_PATH], *s;
    snprintf(p, sizeof p, "%s", path);
    for (s = p; *s; s++)
        if (*s == '/')
            *s = '\\';
    for (s = p + 3; *s; s++)
        if (*s == '\\') {
            *s = 0;
            CreateDirectoryA(p, NULL);
            *s = '\\';
        }
    CreateDirectoryA(p, NULL);
    return (GetFileAttributesA(p) & FILE_ATTRIBUTE_DIRECTORY) != 0
           && GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

int zx_write_file(const char *path, const void *data, size_t size)
{
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD wrote = 0;
    int ok;
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    ok = WriteFile(f, data, (DWORD)size, &wrote, NULL) && wrote == (DWORD)size;
    return CloseHandle(f) && ok;
}

void *zx_read_file(const char *path, size_t *size)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER sz;
    void *buf = NULL;
    DWORD got = 0;

    *size = 0;
    if (f == INVALID_HANDLE_VALUE)
        return NULL;
    if (GetFileSizeEx(f, &sz) && sz.QuadPart >= 0 && sz.QuadPart < (1LL << 31)
        && (buf = malloc(sz.QuadPart ? (size_t)sz.QuadPart : 1)) != NULL
        && ReadFile(f, buf, (DWORD)sz.QuadPart, &got, NULL) && got == (DWORD)sz.QuadPart)
        *size = (size_t)sz.QuadPart;
    else {
        free(buf);
        buf = NULL;
    }
    CloseHandle(f);
    return buf;
}

int zx_remove_tree(const char *path)
{
    char pattern[MAX_PATH], child[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    DWORD attr = GetFileAttributesA(path);

    if (attr == INVALID_FILE_ATTRIBUTES)
        return 1;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY) || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryA(path) : DeleteFileA(path);
    snprintf(pattern, sizeof pattern, "%s\\*", path);
    h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, ".."))
                continue;
            snprintf(child, sizeof child, "%s\\%s", path, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
                SetFileAttributesA(child, fd.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
            zx_remove_tree(child);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return RemoveDirectoryA(path);
}

static uint8_t *read_src(Ctx *c, ArSrc *s, const char *path, size_t *size)
{
    void *p = ar_src_read(s, path, size);
    if (!p)
        fail(c, "Could not read %s from the game.", path);
    own(c, p);
    return (uint8_t *)p;
}

static uint8_t *read_host(Ctx *c, const char *path, size_t *size)
{
    void *p = zx_read_file(path, size);
    if (!p)
        fail(c, "Could not read %s.", path);
    own(c, p);
    return (uint8_t *)p;
}

/* ---- chunks ------------------------------------------------------------- */

typedef struct Chunk Chunk;
typedef struct {
    Chunk *v;
    int    n, cap;
} List;

struct Chunk {
    char           tag[4];
    const uint8_t *data;
    uint32_t       size;
    int            cont;         /* a container: kids, not data */
    List           kids;
};

static int is(const Chunk *k, const char *tag)
{
    return !memcmp(k->tag, tag, 4);
}

static int is_container(const uint8_t *tag)
{
    static const char *const names[] = { "TGEO", "TGPT", "TMTB", "TGIN", "TIVC", "TIVU",
                                         "TIFN", "TIVN", "ZDYN", "ZPVS", "TXRC" };
    size_t i;
    for (i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!memcmp(tag, names[i], 4))
            return 1;
    return 0;
}

static void push(Ctx *c, List *l, const Chunk *k)
{
    if (l->n == l->cap) {
        int cap = l->cap ? l->cap * 2 : 8;
        Chunk *v = (Chunk *)alloc(c, (size_t)cap * sizeof *v);
        if (l->n)
            memcpy(v, l->v, (size_t)l->n * sizeof *v);
        l->v = v;
        l->cap = cap;
    }
    l->v[l->n++] = *k;
}

static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static int16_t s16(const uint8_t *p) { int16_t v; memcpy(&v, p, 2); return v; }
static double f32(const uint8_t *p) { float v; memcpy(&v, p, 4); return (double)v; }
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static void putf(uint8_t *p, double v) { float f = (float)v; memcpy(p, &f, 4); }

static void parse(Ctx *c, const uint8_t *d, size_t off, size_t end, List *out, int depth)
{
    if (depth > 64)
        fail(c, "Chunks nest too deeply.");
    while (off + 8 <= end) {
        Chunk k;
        uint32_t size = u32(d + off + 4);
        memset(&k, 0, sizeof k);
        memcpy(k.tag, d + off, 4);
        if (size > end - off - 8)
            fail(c, "A %.4s chunk runs past its parent.", k.tag);
        k.size = size;
        k.data = d + off + 8;
        if (is_container(d + off)) {
            k.cont = 1;
            parse(c, d, off + 8, off + 8 + size, &k.kids, depth + 1);
        }
        push(c, out, &k);
        off += 8 + (size_t)size;
    }
    if (off != end)
        fail(c, "%u stray bytes in a chunk.", (unsigned)(end - off));
}

static size_t list_size(const List *l)
{
    size_t n = 0;
    int i;
    for (i = 0; i < l->n; i++)
        n += 8 + (l->v[i].cont ? list_size(&l->v[i].kids) : l->v[i].size);
    return n;
}

static uint8_t *build(const List *l, uint8_t *p)
{
    int i;
    for (i = 0; i < l->n; i++) {
        const Chunk *k = &l->v[i];
        uint32_t size = (uint32_t)(k->cont ? list_size(&k->kids) : k->size);
        memcpy(p, k->tag, 4);
        put32(p + 4, size);
        p += 8;
        if (k->cont)
            p = build(&k->kids, p);
        else {
            memcpy(p, k->data, size);
            p += size;
        }
    }
    return p;
}

typedef struct {
    List           chunks;
    const uint8_t *tail;
    size_t         tailn;
    int            xxx;
} Form;

static void read_form(Ctx *c, const uint8_t *d, size_t n, const char *name, Form *f)
{
    uint32_t size;
    memset(f, 0, sizeof *f);
    if (n < 8 || memcmp(d, "FORM", 4))
        fail(c, "%s is not a level file of the expected kind.", name);
    size = u32(d + 4);
    if (size > n - 8)
        fail(c, "%s is cut short.", name);
    parse(c, d, 8, 8 + (size_t)size, &f->chunks, 0);
    f->tail = d + 8 + size;
    f->tailn = n - 8 - size;
}

static void write_form(Ctx *c, const char *path, const Form *f)
{
    size_t body = list_size(&f->chunks);
    uint8_t *out = (uint8_t *)alloc(c, 8 + body + f->tailn);
    memcpy(out, "FORM", 4);
    put32(out + 4, (uint32_t)body);
    build(&f->chunks, out + 8);
    if (f->tailn)
        memcpy(out + 8 + body, f->tail, f->tailn);
    if (!zx_write_file(path, out, 8 + body + f->tailn))
        fail(c, "Could not write %s.", path);
}

/* ---- BMX XXX's compression ----------------------------------------------- */

/* LZO1X, written from the format (the LZO libraries are GPL). */
static uint8_t *lzo1x(Ctx *c, const uint8_t *src, size_t srcn, size_t outn)
{
    uint8_t *out = (uint8_t *)alloc(c, outn ? outn : 1);
    size_t ip = 0, op = 0, t = 0;
    enum { LOOP, FIRST, MATCH, DONE } state = LOOP;

#define NEED(k) do { if (ip + (k) > srcn) fail(c, "Compressed data is cut short."); } while (0)
#define LIT(k) do { NEED(k); if (op + (k) > outn) fail(c, "Compressed data is longer than it says."); \
                    memcpy(out + op, src + ip, (k)); op += (k); ip += (k); } while (0)
#define COPY(pos, k) do { size_t _p = (pos), _k = (k); \
                    if (_p >= op || op + _k > outn) fail(c, "Compressed data is damaged."); \
                    while (_k--) out[op++] = out[_p++]; } while (0)
#define LENGTH(tt, base) do { if (!(tt)) { NEED(1); while (src[ip] == 0) { (tt) += 255; ip++; NEED(1); } \
                    (tt) += (base) + src[ip]; ip++; } } while (0)

    NEED(1);
    if (src[0] > 17) {
        t = src[0] - 17u;
        ip = 1;
        LIT(t);
        if (t >= 4)
            state = FIRST;
        else {
            NEED(1);
            t = src[ip++];
            state = MATCH;
        }
    }
    for (;;) {
        if (state == LOOP) {
            NEED(1);
            t = src[ip++];
            if (t >= 16) {
                state = MATCH;
                continue;
            }
            LENGTH(t, 15);
            t += 3;
            LIT(t);
            state = FIRST;
        }
        if (state == FIRST) {
            size_t back;
            NEED(1);
            t = src[ip++];
            if (t >= 16) {
                state = MATCH;
                continue;
            }
            NEED(1);
            back = (1 + 0x0800) + (t >> 2) + ((size_t)src[ip] << 2);
            ip++;
            if (back > op)
                fail(c, "Compressed data is damaged.");
            COPY(op - back, 3);
            state = DONE;
        }
        if (state == MATCH) {
            size_t back;
            if (t >= 64) {
                NEED(1);
                back = 1 + ((t >> 2) & 7) + ((size_t)src[ip] << 3);
                ip++;
                if (back > op)
                    fail(c, "Compressed data is damaged.");
                COPY(op - back, (t >> 5) + 1);
            } else if (t >= 32) {
                t &= 31;
                LENGTH(t, 31);
                NEED(2);
                back = 1 + ((size_t)(src[ip] | src[ip + 1] << 8) >> 2);
                ip += 2;
                if (back > op)
                    fail(c, "Compressed data is damaged.");
                COPY(op - back, t + 2);
            } else if (t >= 16) {
                size_t hi = (t & 8) << 11, d;
                t &= 7;
                LENGTH(t, 7);
                NEED(2);
                d = (size_t)(src[ip] | src[ip + 1] << 8) >> 2;
                ip += 2;
                if (hi + d == 0)
                    break;                              /* end of stream */
                back = hi + d + 0x4000;
                if (back > op)
                    fail(c, "Compressed data is damaged.");
                COPY(op - back, t + 2);
            } else {
                NEED(1);
                back = 1 + (t >> 2) + ((size_t)src[ip] << 2);
                ip++;
                if (back > op)
                    fail(c, "Compressed data is damaged.");
                COPY(op - back, 2);
            }
            state = DONE;
        }
        if (state == DONE) {
            if (ip < 2)
                fail(c, "Compressed data is damaged.");
            t = src[ip - 2] & 3u;
            if (t == 0) {
                state = LOOP;
                continue;
            }
            LIT(t);
            NEED(1);
            t = src[ip++];
            state = MATCH;
        }
    }
    if (op != outn)
        fail(c, "Compressed data: %u bytes out, %u expected.", (unsigned)op, (unsigned)outn);
#undef NEED
#undef LIT
#undef COPY
#undef LENGTH
    return out;
}

static void unwrap(Ctx *c, List *l)
{
    int i;
    for (i = 0; i < l->n; i++) {
        Chunk *k = &l->v[i];
        if (is(k, "ZLZO")) {
            List inner;
            uint32_t size;
            uint8_t *data;
            if (k->cont || k->size < 4)
                fail(c, "A compressed chunk is damaged.");
            size = u32(k->data);
            data = lzo1x(c, k->data + 4, k->size - 4, size);
            memset(&inner, 0, sizeof inner);
            parse(c, data, 0, size, &inner, 0);
            if (!inner.n)
                fail(c, "A compressed chunk is empty.");
            *k = inner.v[0];
        }
        if (k->cont)
            unwrap(c, &k->kids);
    }
}

/* BMX XXX's chunks that BMX 2 has no reader for. */
static void drop_xxx(List *l)
{
    static const char *const tags[] = { "TGFV", "ZFPH", "ZFPD", "ZFPT", "ZSCR", "ZSCD", "WSMC", "ZPEC" };
    int i, j, k = 0;
    for (i = 0; i < l->n; i++) {
        int gone = 0;
        for (j = 0; j < (int)(sizeof tags / sizeof tags[0]); j++)
            if (is(&l->v[i], tags[j]))
                gone = 1;
        if (gone)
            continue;
        if (l->v[i].cont)
            drop_xxx(&l->v[i].kids);
        l->v[k++] = l->v[i];
    }
    l->n = k;
}

/* A level file with BMX XXX's chunks decompressed (they are otherwise AI's layout). */
static void read_level_form(Ctx *c, const uint8_t *d, size_t n, const char *name, Form *f)
{
    int i;
    read_form(c, d, n, name, f);
    for (i = 0; i < f->chunks.n; i++)
        if (is(&f->chunks.v[i], "ZLZO"))
            f->xxx = 1;
    if (f->xxx) {
        unwrap(c, &f->chunks);
        drop_xxx(&f->chunks);
        f->tailn = 0;                  /* stale buffer bytes past the FORM */
    }
}

/* Every leaf, depth first; fn rewrites one and returns 1, or returns 0. */
static int walk(Ctx *c, List *l, int (*fn)(Ctx *, Chunk *))
{
    int i, n = 0;
    for (i = 0; i < l->n; i++)
        n += l->v[i].cont ? walk(c, &l->v[i].kids, fn) : fn(c, &l->v[i]);
    return n;
}

static uint8_t *rewrite(Ctx *c, Chunk *k, uint32_t size)
{
    uint8_t *p = (uint8_t *)alloc(c, size ? size : 1);
    k->data = p;
    k->size = size;
    return p;
}

static const Chunk *first(const List *l, const char *tag)
{
    int i;
    for (i = 0; i < l->n; i++)
        if (is(&l->v[i], tag))
            return &l->v[i];
    return NULL;
}

#define SDPT_ENV   0x0C136653u
#define SDPT_PATH  0x06E53984u
#define SDPT_SPAWN 0x005846BEu

/* The ELF (PJW) hash of an upper-cased name. */
static uint32_t name_hash(const char *s)
{
    uint32_t h = 0, g;
    for (; *s; s++) {
        h = (h << 4) + (uint8_t)toupper((unsigned char)*s);
        g = h & 0xF0000000u;
        if (g)
            h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

/* ---- collectibles --------------------------------------------------------- */

static int is_collectible(const Chunk *k)
{
    static const char *const prefixes[] = {
        "pickup", "coin", "animobj_pickup", "dynamics_letter_",
        "chip", "banana", "doughnut", "fourty", "lunchbox", "dollarsign",
        "bikepart", "boombox", "boom_box", "musicnote", "soundwave",
        "rotatebox", "innerglow", "outerglow", "checkpoint_", "ball_0" };
    const Chunk *head;
    char name[256];
    uint32_t at, n, i;
    if (!is(k, "TGIN") || !k->cont || !(head = first(&k->kids, "TGIH")) || head->cont)
        return 0;
    at = head->size == 112 ? 80 : 76;
    if (head->size <= at)
        return 0;
    for (n = 0; at + n < head->size && n < sizeof name - 1 && head->data[at + n]; n++)
        name[n] = (char)tolower(head->data[at + n]);
    name[n] = 0;
    for (i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++)
        if (!strncmp(name, prefixes[i], strlen(prefixes[i])))
            return 1;
    return 0;
}

/* ---- a level --------------------------------------------------------------- */

static int ext_is(const char *name, const char *ext)
{
    const char *dot = strrchr(name, '.');
    return dot && !_stricmp(dot, ext);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(((const ArSrcEntry *)a)->name, ((const ArSrcEntry *)b)->name);
}

/* ---- Aggressive Inline and BMX XXX into BMX 2 ---------------------------------- */

#define PLAIN_TYPE  0x08A7658Eu         /* BMX 2's TGTD/TGIT for "no type" */
#define STRIP_MAX   20                  /* BMX 2's own strips run 3..21 indices */

static int s_from_ai;                   /* the level being converted */

/* Surfaces (MATI word 7 in AI, 6 in BMX 2): Aggressive Inline 0 general, 1
 * wood, 2 metal, 3 pipe, 4 grass, 5 water, A brick and rock, D wet spot; BMX
 * 0 general, 1 metal, 2 wood, 3 sheet metal, 4 brick, 5 grass, 6 water, 7
 * shallow. BMX XXX numbers them as BMX 2 does. */
static uint32_t surface_from_ai(uint32_t v)
{
    switch (v) {
    case 1: return 2;
    case 2: return 1;
    case 3: return 3;
    case 4: return 5;
    case 5: return 6;
    case 0xA: return 4;
    case 0xD: return 7;
    default: return 0;
    }
}

/* MATI 160 -> 156 bytes: the texture id at word 1 dropped, one texture
 * stage at most, flags in the low nibble, the stage back to BMX 2's form
 * ([flags | blend << 8, w1, w2, w3, tex, 0, 0] from [1 | blend << 16,
 * flags | w1, w2, w3, tex, 1, 1]), with or without a texture: BMX 2 takes
 * bit 0 of its last word (byte 0x44) as "a texture handle at +0xA0" and
 * follows it (sub_000A8990). No stage: all zero. */
#define FB_BLEND_MARK 0x5A584200u   /* "ZXB" */

static int mati_back(Ctx *c, Chunk *k)
{
    uint32_t w[40], v[39];
    int i;
    if (!is(k, "MATI") || k->cont || k->size != 160)
        return 0;
    memcpy(w, k->data, 160);
    v[0] = w[0];
    for (i = 1; i < 39; i++)
        v[i] = w[i + 1];
    if (s_from_ai)
        v[6] = surface_from_ai(v[6]);
    v[0] &= 0xF;
    if (v[10] > 1)
        v[10] = 1;
    for (i = 18; i < 39; i++)
        v[i] = 0;
    if (v[10]) {
        /* The later games' stage: word 0 = 1 | blend << 16 (0 opaque, 1 alpha
         * test, 2 constant-alpha glass, 3 additive, 4 subtractive shadows and
         * stains, 5 alpha blend), word 1 bits 0/1 = clamp U/V. BMX 2 reads
         * only word 0: bits 10/12 clamp U/V and 0x20 alpha blend; words 1-3
         * are never read, so word 2 carries the blend for the game's [blend]
         * hook (FB_BLEND_MARK | BMX 2 blend mode, 0x10 = alpha test). */
        uint32_t *s = &v[11], clamp = s[1] & 3, x = 0, mode;
        if ((s[0] & 0xFF) == 1 && (s[6] & 3) == 1)
            x = (s[0] >> 16) & 0xF;
        mode = x == 2 || x == 5 ? 1 : x == 3 ? 2 : x == 4 ? 3 : 0;
        s[0] = 0x1C | (clamp & 1) << 10 | (clamp >> 1) << 12 | (mode ? 0x20 : 0);
        s[1] &= ~0xFFu;
        s[2] = FB_BLEND_MARK | mode | (x == 1 ? 0x10 : 0);
        s[5] = 0;
        s[6] = 0;
    } else
        for (i = 11; i < 18; i++)
            v[i] = 0;
    memcpy(rewrite(c, k, 156), v, 156);
    return 1;
}

/* TIVC/TIVN/TIVU/TIFN: a stream kept as a table of distinct values (TIDA)
 * and a u8 or u16 index per vertex or face (TII8/TII6), expanded to BMX 2's
 * flat TGVC/TGVN/TGVU/TGFN of `count` values. */
static int stream_of(const Chunk *k, const char **out, uint32_t *width)
{
    static const struct { const char *in, *out; uint32_t w; } s[] = {
        { "TIVC", "TGVC", 4 }, { "TIVN", "TGVN", 12 }, { "TIVU", "TGVU", 8 }, { "TIFN", "TGFN", 12 } };
    int i;
    for (i = 0; i < 4; i++)
        if (is(k, s[i].in)) {
            *out = s[i].out;
            *width = s[i].w;
            return 1;
        }
    return 0;
}

static Chunk expand(Ctx *c, const Chunk *k, const char *tag, uint32_t width, uint32_t count)
{
    const Chunk *table = k->cont ? first(&k->kids, "TIDA") : NULL;
    const Chunk *idx = NULL;
    Chunk out;
    uint32_t n, i, have, wide;
    uint8_t *p;
    if (k->cont && !(idx = first(&k->kids, "TII8")))
        idx = first(&k->kids, "TII6");
    if (!table || !idx || table->cont || idx->cont)
        fail(c, "A %.4s stream has no table or indices.", k->tag);
    wide = is(idx, "TII6");
    have = wide ? idx->size / 2 : idx->size;
    if (have > count)
        have = count;
    n = table->size / width;
    memset(&out, 0, sizeof out);
    memcpy(out.tag, tag, 4);
    p = rewrite(c, &out, have * width);
    for (i = 0; i < have; i++) {
        uint32_t j = wide ? u16(idx->data + 2 * i) : idx->data[i];
        if (j >= n)
            fail(c, "A %.4s stream's index runs past its %u values.", k->tag, (unsigned)n);
        memcpy(p + (size_t)i * width, table->data + (size_t)j * width, width);
    }
    return out;
}

/* TGFP records are [flags << 8 | material, a, b, c]. Aggressive Inline and
 * BMX XXX end some parts' lists with flag-0x33 records that are not faces:
 * they become degenerate faces on vertex 0, material 0; a face with a
 * material past the object's table takes material 0. */
static void faces_in_range(Ctx *c, Chunk *k, uint32_t mats, uint32_t verts)
{
    const uint8_t *old = k->data;
    uint8_t *p = rewrite(c, k, k->size);
    uint32_t o;
    memcpy(p, old, k->size);
    for (o = 0; o + 8 <= k->size; o += 8) {
        uint16_t a = u16(p + o + 2), b = u16(p + o + 4), d = u16(p + o + 6);
        uint16_t m = a > b ? a : b;
        if (d > m)
            m = d;
        if (m >= verts) {
            memset(p + o + 2, 0, 6);
            p[o] = 0;
        } else if (p[o] >= mats)
            p[o] = 0;
    }
}

/* TGFM: strips of [material << 8, count, indices...], each padded to a
 * dword, the first two indices flagged 0x8000; the material is the part's
 * own (0 .. TGPH's material count - 1), the strips in its order. Aggressive
 * Inline and BMX XXX join a material's triangles into one strip of up to
 * ~2000 indices; BMX 2's are at most 21, and a level of long ones runs its
 * heap dry while loading (Mullaly). Each is cut into strips of STRIP_MAX
 * that overlap by two and start on an even position, so every triangle
 * keeps its winding.
 *
 * BMX 2 makes a draw batch of each of the part's materials from its
 * strips; one with no strip -- the later games' parts have materials only
 * their faces use -- is left unset, and drawing it follows a wild pointer
 * (sub_000C1720). Such a material gets a strip of one degenerate triangle.
 * With p NULL, only counts; returns the strip count, the size in *bytes. */
static void strip_put(uint8_t *p, uint32_t *out, uint16_t mat, const uint8_t *ids, uint32_t len)
{
    uint32_t i;
    if (p) {
        put16(p + *out, mat);
        put16(p + *out + 2, (uint16_t)len);
        for (i = 0; i < len; i++)
            put16(p + *out + 4 + 2 * i, (uint16_t)((ids ? u16(ids + 2 * i) & 0x7FFF : 0) | (i < 2 ? 0x8000 : 0)));
        for (i = 4 + 2 * len; i & 3; i++)
            p[*out + i] = 0;
    }
    *out += (4 + 2 * len + 3) & ~3u;
}

static uint32_t strip_pieces(Ctx *c, const uint8_t *d, uint32_t size, uint32_t nmats, uint8_t *p,
                             uint32_t *bytes)
{
    uint32_t out = 0, n = 0, m;
    for (m = 0; m < 256; m++) {
        uint32_t o = 0, had = 0;
        while (o + 4 <= size) {
            uint16_t mat = u16(d + o);
            uint32_t count = u16(d + o + 2), q = 0;
            if (o + 4 + 2 * count > size)
                fail(c, "A strip runs past its part.");
            if ((uint32_t)(mat >> 8) == m)
                for (;;) {
                    uint32_t len = count - q < STRIP_MAX ? count - q : STRIP_MAX;
                    if (len >= 3) {
                        strip_put(p, &out, mat, d + o + 4 + 2 * q, len);
                        n++;
                        had = 1;
                    }
                    if (q + STRIP_MAX >= count)
                        break;
                    q += STRIP_MAX - 2;
                }
            o += 4 + 2 * count;
            o = (o + 3) & ~3u;
        }
        if (!had && m < nmats) {
            strip_put(p, &out, (uint16_t)(m << 8), NULL, 3);
            n++;
        }
    }
    *bytes = out;
    return n;
}

static uint32_t strips_short(Ctx *c, Chunk *k, uint32_t nmats)
{
    uint32_t need, n;
    uint8_t *p;
    strip_pieces(c, k->data, k->size, nmats, NULL, &need);
    p = (uint8_t *)alloc(c, need ? need : 1);
    n = strip_pieces(c, k->data, k->size, nmats, p, &need);
    k->data = p;
    k->size = need;
    return n;
}

/* A TGPT's children in BMX 2's terms and order. TGPH: flags (bit 0: indexed
 * streams; BMX 2 has none), faces << 16 | vertices, strips, materials << 16,
 * the part's id. */
static void part_back(Ctx *c, Chunk *part, uint32_t mats)
{
    static const char *const order[] = { "TGPH", "TGVP", "TGVN", "TGVC", "TGVU", "TGFP", "TGFN",
                                         "TGFM", "TGFE", "TGFT" };
    const Chunk *ph = first(&part->kids, "TGPH");
    Chunk have[10], *head, *fm, *fp;
    int got[10], i, j;
    uint32_t verts, faces;
    uint8_t *h;
    List kids;

    if (!ph || ph->cont || ph->size < 20)
        fail(c, "A part has no header.");
    verts = u16(ph->data + 4);
    faces = u16(ph->data + 6);
    memset(got, 0, sizeof got);
    for (i = 0; i < part->kids.n; i++) {
        const Chunk *k = &part->kids.v[i];
        Chunk x = *k;
        const char *tag;
        uint32_t width;
        if (stream_of(k, &tag, &width))
            x = expand(c, k, tag, width, !strcmp(tag, "TGFN") ? faces : verts);
        for (j = 0; j < 10; j++)
            if (!got[j] && !memcmp(x.tag, order[j], 4)) {
                have[j] = x;
                got[j] = 1;
            }
    }
    memset(&kids, 0, sizeof kids);
    for (j = 0; j < 10; j++)
        if (got[j])
            push(c, &kids, &have[j]);
    head = (Chunk *)first(&kids, "TGPH");
    h = rewrite(c, head, ph->size);
    memcpy(h, ph->data, ph->size);
    put32(h, 0);
    if ((fm = (Chunk *)first(&kids, "TGFM")) != NULL && !fm->cont)
        put32(h + 8, strips_short(c, fm, u32(ph->data + 12) >> 16));
    if ((fp = (Chunk *)first(&kids, "TGFP")) != NULL && !fp->cont)
        faces_in_range(c, fp, mats, verts);
    part->kids = kids;
}

/* TGFE/TGFT: Aggressive Inline's 24- and 28-byte edge and face records as
 * BMX 2's 8 ([w0, w2]) and 12 ([w0, 0, face type, 0x32, 0, 0]); AI's ground
 * type 0xD is BMX 2's 9. */
static int attrs_back(Ctx *c, Chunk *k)
{
    uint32_t head, entries, kind, width, count, new_w, r;
    size_t start;
    const uint8_t *old;
    uint8_t *p;
    int edges = is(k, "TGFE");
    if ((!edges && !is(k, "TGFT")) || k->cont || k->size < 8)
        return 0;
    head = u32(k->data);
    entries = u32(k->data + 4);
    kind = head & 0xF;
    width = (head >> 4) & 0x3FF;
    count = head >> 14;
    if (width != (edges ? 24u : 28u))
        return 0;
    new_w = edges ? 8 : 12;
    start = 8 + ((2 * (size_t)entries + 15) & ~(size_t)15);
    if (start > k->size || start + (size_t)count * width > k->size)
        fail(c, "A grind/vert table is cut short.");
    old = k->data;
    p = rewrite(c, k, (uint32_t)(start + (size_t)count * new_w));
    memcpy(p, old, start);
    put32(p, kind | (new_w << 4) | (count << 14));
    for (r = 0; r < count; r++) {
        const uint8_t *rec = old + start + (size_t)r * width;
        uint8_t *o = p + start + (size_t)r * new_w;
        memset(o, 0, new_w);
        put32(o, u32(rec));
        if (edges)
            put32(o + 4, u32(rec + 8));
        else {
            uint32_t t = u32(rec + 12);
            o[8] = (uint8_t)(t <= 3 ? t : t == 0xD ? 9 : 0);
            o[9] = 0x32;
        }
    }
    return 1;
}

/* TGCI: a collision tree with listed leaves (8 bytes: 0, 0, u16 count, u32
 * offset in u16s from the tree's start, into face lists after the nodes)
 * rebuilt with BMX 2's inline ones: node 8 bytes [kind, 0, split, child,
 * child], leaf [0, 0, u16 count] and its u16 faces padded to a dword;
 * children by their position in dwords. */
typedef struct {
    int            leaf;
    uint8_t        kind;
    int16_t        split;
    int            a, b;
    const uint8_t *faces;
    uint16_t       count;
    uint32_t       size;                /* in dwords, with its subtree */
} CiNode;

typedef struct {
    const uint8_t *data;
    size_t         size;
    CiNode        *v;
    int            n, cap;
} CiTree;

static int ci_listed(Ctx *c, CiTree *t, uint32_t i, int depth)
{
    size_t at = 4 * (size_t)i;
    int me;
    if (depth > 200 || at + 8 > t->size)
        fail(c, "A collision tree is damaged.");
    if (t->n == t->cap) {
        int cap = t->cap ? t->cap * 2 : 64;
        CiNode *v = (CiNode *)alloc(c, (size_t)cap * sizeof *v);
        if (t->n)
            memcpy(v, t->v, (size_t)t->n * sizeof *v);
        t->v = v;
        t->cap = cap;
    }
    me = t->n++;
    memset(&t->v[me], 0, sizeof t->v[me]);
    if (t->data[at] == 0) {
        uint16_t n = u16(t->data + at + 2);
        size_t off = 2 * (size_t)u32(t->data + at + 4);
        if (off + 2 * (size_t)n > t->size)
            fail(c, "A collision tree is damaged.");
        t->v[me].leaf = 1;
        t->v[me].faces = t->data + off;
        t->v[me].count = n;
        t->v[me].size = (4 + 2 * (uint32_t)n + 3) / 4;
    } else {
        int a, b;
        t->v[me].kind = t->data[at];
        t->v[me].split = s16(t->data + at + 2);
        a = ci_listed(c, t, u16(t->data + at + 4), depth + 1);
        b = ci_listed(c, t, u16(t->data + at + 6), depth + 1);
        t->v[me].a = a;
        t->v[me].b = b;
        t->v[me].size = 2 + t->v[a].size + t->v[b].size;
    }
    return me;
}

static void ci_inline(Ctx *c, const CiTree *t, int i, uint32_t at, uint8_t *out)
{
    const CiNode *n = &t->v[i];
    uint8_t *o = out + 4 * (size_t)at;
    if (n->leaf) {
        memset(o, 0, 4 * (size_t)n->size);
        put16(o + 2, n->count);
        memcpy(o + 4, n->faces, 2 * (size_t)n->count);
    } else {
        uint32_t ia = at + 2, ib = ia + t->v[n->a].size;
        if (ib > 0xFFFF)
            fail(c, "A collision tree is too big for BMX 2.");
        o[0] = n->kind;
        o[1] = 0;
        put16(o + 2, (uint16_t)n->split);
        put16(o + 4, (uint16_t)ia);
        put16(o + 6, (uint16_t)ib);
        ci_inline(c, t, n->a, ia, out);
        ci_inline(c, t, n->b, ib, out);
    }
}

static int tgci_back(Ctx *c, Chunk *k)
{
    CiTree t;
    uint32_t ident, size, total;
    uint8_t *p;
    if (!is(k, "TGCI") || k->cont || k->size < 8)
        return 0;
    ident = u32(k->data);
    size = u32(k->data + 4);
    if (size > k->size - 8)
        size = k->size - 8;
    memset(&t, 0, sizeof t);
    t.data = k->data + 8;
    t.size = size;
    ci_listed(c, &t, 0, 0);
    total = 4 * t.v[0].size;
    p = rewrite(c, k, 8 + total);
    put32(p, ident);
    put32(p + 4, total);
    ci_inline(c, &t, 0, 0, p + 8);
    return 1;
}

static int plain_type(Ctx *c, Chunk *k)
{
    if ((!is(k, "TGTD") && !is(k, "TGIT")) || k->cont || (k->size == 4 && u32(k->data) == PLAIN_TYPE))
        return 0;
    put32(rewrite(c, k, 4), PLAIN_TYPE);
    return 1;
}

/* Ids: BMX 2 numbers a level's objects and parts from one counter -- an
 * object (TGHD word 6) odd, its parts (TGPH word 4) the even numbers after
 * it -- and links them by number: an object's LODs (TGLO word 2: the LOD's
 * first part), its parts' collision trees (TGCI word 0) and every instance
 * of it (TGIH word 16). BMX XXX writes hashes there instead, which BMX 2
 * follows as numbers (a stall, the GPU's command stream wrecked); they are
 * renumbered, links and all. */
typedef struct {
    uint32_t *from, *to;
    int       n, cap;
} IdMap;

static void map_set(Ctx *c, IdMap *m, uint32_t from, uint32_t to)
{
    int i;
    for (i = 0; i < m->n; i++)
        if (m->from[i] == from) {
            m->to[i] = to;
            return;
        }
    if (m->n == m->cap) {
        int cap = m->cap ? m->cap * 2 : 64;
        uint32_t *f = (uint32_t *)alloc(c, (size_t)cap * 4), *t = (uint32_t *)alloc(c, (size_t)cap * 4);
        if (m->n) {
            memcpy(f, m->from, (size_t)m->n * 4);
            memcpy(t, m->to, (size_t)m->n * 4);
        }
        m->from = f;
        m->to = t;
        m->cap = cap;
    }
    m->from[m->n] = from;
    m->to[m->n++] = to;
}

static int map_get(const IdMap *m, uint32_t from, uint32_t *to)
{
    int i;
    for (i = 0; i < m->n; i++)
        if (m->from[i] == from) {
            *to = m->to[i];
            return 1;
        }
    return 0;
}

static IdMap s_objects;                 /* old object id -> new, for the .INS */

static void set_word(Ctx *c, Chunk *k, uint32_t at, uint32_t v)
{
    const uint8_t *old = k->data;
    uint8_t *p = rewrite(c, k, k->size);
    memcpy(p, old, k->size);
    put32(p + at, v);
}

static void renumber(Ctx *c, List *chunks)
{
    uint32_t n = 1;
    int i, j;
    memset(&s_objects, 0, sizeof s_objects);
    for (i = 0; i < chunks->n; i++) {
        Chunk *geo = &chunks->v[i];
        IdMap parts;
        uint32_t lowest = 0, v;
        if (!is(geo, "TGEO") || !geo->cont)
            continue;
        memset(&parts, 0, sizeof parts);
        for (j = 0; j < geo->kids.n; j++) {
            Chunk *pt = &geo->kids.v[j], *ph;
            if (!is(pt, "TGPT") || !pt->cont)
                continue;
            n++;
            if ((ph = (Chunk *)first(&pt->kids, "TGPH")) != NULL && !ph->cont && ph->size >= 20) {
                map_set(c, &parts, u32(ph->data + 16), n);
                set_word(c, ph, 16, n);
            }
            n++;
        }
        for (j = 0; j < parts.n; j++)
            if (!lowest || parts.to[j] < lowest)
                lowest = parts.to[j];
        for (j = 0; j < geo->kids.n; j++) {
            Chunk *k = &geo->kids.v[j];
            if (k->cont)
                continue;
            if (is(k, "TGHD") && k->size >= 28) {
                uint32_t obj = parts.n ? lowest - 1 : n;
                map_set(c, &s_objects, u32(k->data + 24), obj);
                set_word(c, k, 24, obj);
            } else if (is(k, "TGLO") && k->size >= 12) {
                set_word(c, k, 8, map_get(&parts, u32(k->data + 8), &v) ? v : lowest);
            } else if (is(k, "TGCI") && k->size >= 4) {
                set_word(c, k, 0, map_get(&parts, u32(k->data), &v) ? v : lowest);
            }
        }
        if (!parts.n)
            n += 2;
        if (n % 2 == 0)
            n++;
    }
}

static int relink(Ctx *c, Chunk *k)
{
    uint32_t v;
    if (!is(k, "TGIH") || k->cont || k->size < 68 || !map_get(&s_objects, u32(k->data + 64), &v))
        return 0;
    set_word(c, k, 64, v);
    return 1;
}

static int tgih_back(Ctx *c, Chunk *k)
{
    const uint8_t *old;
    uint8_t *p;
    if (!is(k, "TGIH") || k->cont || k->size != 112)
        return 0;
    old = k->data;
    p = rewrite(c, k, 108);
    memcpy(p, old, 76);
    memcpy(p + 76, old + 80, 32);
    return 1;
}

/* SDPT: the environment's fog 72 -> 64 bytes (far, near); path nodes 80
 * (AI, six links) or 104 (XXX) -> BMX 2's 100 (eleven links). */
static int sdpt_back(Ctx *c, Chunk *k)
{
    uint32_t kind;
    const uint8_t *old;
    uint8_t *p;
    if (!is(k, "SDPT") || k->cont || k->size < 0x2C)
        return 0;
    kind = u32(k->data + 4);
    old = k->data;
    if (kind == SDPT_ENV && k->size == 72) {
        p = rewrite(c, k, 64);
        memcpy(p, old, 56);
        memcpy(p + 56, old + 64, 4);            /* far */
        memcpy(p + 60, old + 60, 4);            /* near */
        return 1;
    }
    if (kind == SDPT_PATH && k->size == 80) {
        p = rewrite(c, k, 100);
        memset(p, 0, 100);
        memcpy(p, old, 80);
        return 1;
    }
    if (kind == SDPT_PATH && k->size == 104) {
        p = rewrite(c, k, 100);
        memcpy(p, old, 100);
        return 1;
    }
    return 0;
}

static int dm2_kind(uint32_t kind)
{
    return kind == SDPT_SPAWN || kind == 0x037B56C5u || kind == SDPT_PATH || kind == 0x0896A120u ||
           kind == SDPT_ENV;
}

/* AI's start: the instance of SCRIPTOBJ_PLAYERONE (TGIH word 15 its geometry
 * hash; rotation at 8 stored y, x, z, w; position at 24). */
typedef struct {
    int    found;
    float  pos[3], rot[4];
} AiStart;

static void ai_start(const List *ins, AiStart *s)
{
    uint32_t want = name_hash("SCRIPTOBJ_PLAYERONE");
    int i, j;
    memset(s, 0, sizeof *s);
    for (i = 0; i < ins->n && !s->found; i++) {
        const Chunk *obj = &ins->v[i];
        if (!is(obj, "TGIN") || !obj->cont)
            continue;
        for (j = 0; j < obj->kids.n; j++) {
            const Chunk *h = &obj->kids.v[j];
            if (is(h, "TGIH") && !h->cont && h->size >= 64 && u32(h->data + 60) == want) {
                float y, x, z, w;
                memcpy(&y, h->data + 8, 4);
                memcpy(&x, h->data + 12, 4);
                memcpy(&z, h->data + 16, 4);
                memcpy(&w, h->data + 20, 4);
                s->rot[0] = x; s->rot[1] = y; s->rot[2] = z; s->rot[3] = w;
                memcpy(s->pos, h->data + 24, 12);
                s->found = 1;
                break;
            }
        }
    }
}

/* BMX 2's start point: PLAYERONE, an SDPT of type SDPT_SPAWN [0x2C, kind,
 * name, 0, x y z, 0, rotation x y z w, 0]. */
static Chunk spawn_point(Ctx *c, const AiStart *s)
{
    Chunk k;
    uint8_t *p;
    memset(&k, 0, sizeof k);
    memcpy(k.tag, "SDPT", 4);
    p = rewrite(c, &k, 52);
    memset(p, 0, 52);
    put32(p, 0x2C);
    put32(p + 4, SDPT_SPAWN);
    put32(p + 8, name_hash("PLAYERONE"));
    memcpy(p + 16, s->pos, 12);
    memcpy(p + 32, s->rot, 16);
    return k;
}

/* TXPR (u32 flag, then an XPR0 resource; header size at +8, D3D format at
 * +0x18: format byte 1, mip count nibble 4, log2 width 5, log2 height 6) ->
 * TDDS (the flag, then a DDS file). Both games' textures are all DXTn. */
static int txpr_to_tdds(Ctx *c, Chunk *k)
{
    const uint8_t *x, *old;
    uint32_t hsize, fmt, code, mips, w, h, block, need = 0, mw, mh, top, m;
    const char *fourcc;
    uint8_t *p;
    if (!is(k, "TXPR") || k->cont || k->size < 4 + 0x1C)
        return 0;
    x = k->data + 4;
    if (memcmp(x, "XPR0", 4))
        fail(c, "A texture is not XPR0.");
    hsize = u32(x + 8);
    fmt = u32(x + 0x18);
    code = (fmt >> 8) & 0xFF;
    mips = (fmt >> 16) & 0xF;
    w = 1u << ((fmt >> 20) & 0xF);
    h = 1u << ((fmt >> 24) & 0xF);
    fourcc = code == 0x0C ? "DXT1" : code == 0x0E ? "DXT3" : code == 0x0F ? "DXT5" : NULL;
    if (!fourcc)
        fail(c, "A texture of format %02X.", (unsigned)code);
    block = code == 0x0C ? 8 : 16;
    if (!mips)
        mips = 1;
    for (m = 0, mw = w, mh = h; m < mips; m++) {
        need += (mw / 4 ? mw / 4 : 1) * (mh / 4 ? mh / 4 : 1) * block;
        mw = mw / 2 ? mw / 2 : 1;
        mh = mh / 2 ? mh / 2 : 1;
    }
    if ((size_t)hsize + need > (size_t)k->size - 4)
        fail(c, "A texture's data is cut short.");
    top = (w / 4 ? w / 4 : 1) * (h / 4 ? h / 4 : 1) * block;
    old = k->data;
    p = rewrite(c, k, 4 + 128 + need);
    memcpy(k->tag, "TDDS", 4);
    memcpy(p, old, 4);
    memset(p + 4, 0, 128);
    memcpy(p + 4, "DDS ", 4);
    put32(p + 8, 124);
    put32(p + 12, 0x000A1007u);                 /* caps, height, width, pixel format, linear size, mips */
    put32(p + 16, h);
    put32(p + 20, w);
    put32(p + 24, top);
    put32(p + 32, mips);
    put32(p + 80, 32);                          /* the pixel format: size, FOURCC */
    put32(p + 84, 4);
    memcpy(p + 88, fourcc, 4);
    put32(p + 112, 0x401008u);                  /* complex, texture, mipmap */
    memcpy(p + 132, old + 4 + hsize, need);
    return 1;
}

/* ---- a level ---------------------------------------------------------------- */

static void convert_geo(Ctx *c, Form *f)
{
    int i, j, m = 0;
    for (i = 0; i < f->chunks.n; i++) {
        Chunk *geo = &f->chunks.v[i];
        uint32_t mats = 0;
        if (!is(geo, "TGEO") || !geo->cont)
            continue;
        for (j = 0; j < geo->kids.n; j++)
            if (is(&geo->kids.v[j], "TMTB") && geo->kids.v[j].cont)
                mats += (uint32_t)geo->kids.v[j].kids.n;
        for (j = 0; j < geo->kids.n; j++)
            if (is(&geo->kids.v[j], "TGPT") && geo->kids.v[j].cont)
                part_back(c, &geo->kids.v[j], mats);
    }
    if (!s_from_ai)
        renumber(c, &f->chunks);
    walk(c, &f->chunks, mati_back);
    walk(c, &f->chunks, tgci_back);
    if (s_from_ai)
        walk(c, &f->chunks, attrs_back);
    walk(c, &f->chunks, plain_type);
    for (i = 0; i < f->chunks.n; i++)          /* BMX 2 reads objects and dynamics */
        if (is(&f->chunks.v[i], "TGEO") || is(&f->chunks.v[i], "ZDYN"))
            f->chunks.v[m++] = f->chunks.v[i];
    f->chunks.n = m;
}

static void convert_level(Ctx *c, ArSrc *src, const char *src_dir, const char *dst_dir,
                          const char *folder)
{
    ArSrcEntry *names;
    int n, i, pass, from_ai = 1;
    char path[MAX_PATH * 2], dst[MAX_PATH];
    const uint8_t *d;
    size_t size;
    AiStart start;

    names = ar_src_list(src, src_dir, &n);
    if (!names)
        fail(c, "The game has no folder %s.", src_dir);
    own(c, names);
    qsort(names, (size_t)n, sizeof *names, by_name);
    if (!zx_make_dirs(dst_dir))
        fail(c, "Could not create %s.", dst_dir);

    /* Which game it is (BMX XXX's files are compressed), and AI's start. */
    memset(&start, 0, sizeof start);
    for (i = 0; i < n; i++) {
        Form f;
        if (names[i].dir || !ext_is(names[i].name, ".INS"))
            continue;
        snprintf(path, sizeof path, "%s/%s", src_dir, names[i].name);
        d = read_src(c, src, path, &size);
        read_level_form(c, d, size, names[i].name, &f);
        from_ai = !f.xxx;
        if (from_ai)
            ai_start(&f.chunks, &start);
    }
    s_from_ai = from_ai;

    /* The .GEO first: the .INS follows its renumbered objects. */
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < n; i++) {
            const char *name = names[i].name;
            int geo = ext_is(name, ".GEO");
            Form f;
            if (names[i].dir || (pass == 0) != geo)
                continue;
            if (!(geo || ext_is(name, ".INS") || ext_is(name, ".DAT") || ext_is(name, ".TXR") ||
                  ext_is(name, ".ZIT")))
                continue;                           /* exporter logs, scripts: not needed */
            snprintf(path, sizeof path, "%s/%s", src_dir, name);
            if (ext_is(name, ".ZIT"))              /* the scene, by the folder's name */
                snprintf(dst, sizeof dst, "%s\\%s.ZIT", dst_dir, folder);
            else
                snprintf(dst, sizeof dst, "%s\\%s", dst_dir, name);
            d = read_src(c, src, path, &size);
            if (ext_is(name, ".ZIT")) {
                if (!zx_write_file(dst, d, size))
                    fail(c, "Could not write %s.", dst);
                continue;
            }
            read_level_form(c, d, size, name, &f);
            if (geo)
                convert_geo(c, &f);
            else if (ext_is(name, ".INS")) {
                int k, m = 0;
                walk(c, &f.chunks, tgih_back);
                if (!from_ai)
                    walk(c, &f.chunks, relink);
                walk(c, &f.chunks, plain_type);
                for (k = 0; k < f.chunks.n; k++)
                    if (!is_collectible(&f.chunks.v[k]))
                        f.chunks.v[m++] = f.chunks.v[k];
                f.chunks.n = m;
            } else if (ext_is(name, ".DAT")) {
                int k, m = 0, has_start = 0;
                uint32_t me = name_hash("PLAYERONE");
                walk(c, &f.chunks, sdpt_back);
                /* BMX 2's five data point kinds; no visibility sets. */
                for (k = 0; k < f.chunks.n; k++) {
                    const Chunk *e = &f.chunks.v[k];
                    if (!(is(e, "ZLIT") ||
                          (is(e, "SDPT") && !e->cont && e->size >= 12 && dm2_kind(u32(e->data + 4)))))
                        continue;
                    if (is(e, "SDPT") && u32(e->data + 4) == SDPT_SPAWN && u32(e->data + 8) == me)
                        has_start = 1;
                    f.chunks.v[m++] = *e;
                }
                f.chunks.n = m;
                if (!has_start && start.found) {
                    Chunk sp = spawn_point(c, &start);
                    push(c, &f.chunks, &sp);
                } else if (!has_start)
                    setup_log("    (no start point: the rider starts at the level's centre)");
            } else
                walk(c, &f.chunks, txpr_to_tdds);
            write_form(c, dst, &f);
        }
}

/* A line in the mod's levels.txt, "NAME | FOLDER", replacing one for the
 * same folder. */
static int add_level(const char *mod, const char *display, const char *folder)
{
    char path[MAX_PATH], line[1024], kept[64][512];
    int n = 0, i;
    FILE *f;

    snprintf(path, sizeof path, "%s\\levels.txt", mod);
    f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f) && n < 63) {
            char *bar, *s, *e;
            line[strcspn(line, "\r\n")] = 0;
            for (s = line; *s == ' ' || *s == '\t'; s++)
                ;
            if (!*s || line[0] == '#')
                continue;
            bar = strchr(line, '|');
            if (bar) {
                for (s = bar + 1; *s == ' ' || *s == '\t'; s++)
                    ;
                for (e = s + strlen(s); e > s && (e[-1] == ' ' || e[-1] == '\t'); e--)
                    ;
                if ((size_t)(e - s) == strlen(folder) && !_strnicmp(s, folder, strlen(folder)))
                    continue;
            }
            snprintf(kept[n++], sizeof kept[0], "%s", line);
        }
        fclose(f);
    }
    f = fopen(path, "w");
    if (!f)
        return 0;
    fprintf(f, "# Levels this mod adds to the level select (Freeride): NAME | FOLDER below assets/levels\n");
    for (i = 0; i < n; i++)
        fprintf(f, "%s\n", kept[i]);
    fprintf(f, "%s | %s\n", display, folder);
    return fclose(f) == 0;
}

int zx_port_level(ArSrc *src, int from_ai, const char *level, const char *folder,
                  const char *mod_dir, const char *display, const char *base_dir,
                  char *err, size_t errn)
{
    static Ctx c;                /* one level at a time */
    char src_dir[MAX_PATH], dst[MAX_PATH];
    ArSrcEntry *levels;
    int n, i;

    (void)from_ai;               /* the files tell: BMX XXX's are compressed */
    (void)base_dir;
    memset(&c, 0, sizeof c);
    c.err = err;
    c.errn = errn;
    if (setjmp(c.fail)) {
        ctx_free(&c);
        return 0;
    }
    levels = ar_src_list(src, "media/assets/levels", &n);
    if (!levels)
        fail(&c, "The game has no media/assets/levels folder.");
    own(&c, levels);
    for (i = 0; i < n; i++)
        if (levels[i].dir && !_stricmp(levels[i].name, level))
            break;
    if (i == n)
        fail(&c, "The game has no level %s.", level);
    snprintf(src_dir, sizeof src_dir, "media/assets/levels/%s", levels[i].name);
    snprintf(dst, sizeof dst, "%s\\media\\assets\\levels\\%s", mod_dir, folder);
    convert_level(&c, src, src_dir, dst, folder);
    if (!add_level(mod_dir, display, folder))
        fail(&c, "Could not write %s\\levels.txt.", mod_dir);
    ctx_free(&c);
    return 1;
}

/* mods\!levels-scene\media\Scene.txt: the player's BMX 2 Scene.txt with a
 * scene named FOLDER for every level in every mod's levels.txt, put before
 * its closing END; the level select's imported pages load it by that name
 * (src/recomp_manual.c [lvl]). ("!" sorts first, so the game takes this
 * Scene.txt over any other mod's.) Removed when no level is added. */
#define SCENE_MOD "!levels-scene"

int zx_build_scene(const char *mods_dir, const char *base_dir, char *err, size_t errn)
{
    char path[MAX_PATH], line[1024], folders[128][32], *text, *end, *out, mod_dir[MAX_PATH];
    size_t size, len;
    int n = 0, i;
    FILE *f;
    WIN32_FIND_DATAA fd;
    HANDLE h;

    snprintf(mod_dir, sizeof mod_dir, "%s\\" SCENE_MOD, mods_dir);
    snprintf(path, sizeof path, "%s\\*", mods_dir);
    h = FindFirstFileA(path, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.' ||
                fd.cFileName[0] == '_' || fd.cFileName[0] == '!')
                continue;
            snprintf(path, sizeof path, "%s\\%s\\levels.txt", mods_dir, fd.cFileName);
            f = fopen(path, "r");
            if (!f)
                continue;
            while (fgets(line, sizeof line, f) && n < 128) {
                char *bar = strchr(line, '|'), *s, *e;
                if (line[0] == '#' || !bar)
                    continue;
                for (s = bar + 1; *s == ' ' || *s == '\t'; s++)
                    ;
                for (e = s; *e && *e != ' ' && *e != '\t' && *e != '\r' && *e != '\n'; e++)
                    ;
                if (e > s && (size_t)(e - s) < sizeof folders[0]) {
                    memcpy(folders[n], s, (size_t)(e - s));
                    folders[n++][e - s] = 0;
                }
            }
            fclose(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    if (!n) {
        zx_remove_tree(mod_dir);
        return 0;
    }
    {
        char from[MAX_PATH];
        snprintf(from, sizeof from, "%s\\media\\Scene.txt", base_dir);
        text = zx_read_file(from, &size);
    }
    if (!text) {
        snprintf(err, errn, "Dave Mirra 2 has no media\\Scene.txt.");
        return -1;
    }
    for (end = text + size; end > text && (end[-1] == '\r' || end[-1] == '\n' || end[-1] == ' ' ||
                                           end[-1] == '\t' || end[-1] == 0); end--)
        ;
    if (end - text < 3 || _strnicmp(end - 3, "END", 3)) {
        free(text);
        snprintf(err, errn, "Dave Mirra 2's Scene.txt does not end with END.");
        return -1;
    }
    end -= 3;
    len = (size_t)(end - text);
    out = malloc(size + (size_t)n * 160 + 64);
    if (!out) {
        free(text);
        snprintf(err, errn, "Out of memory.");
        return -1;
    }
    memcpy(out, text, len);
    len += (size_t)sprintf(out + len, "// imported levels\r\n");
    for (i = 0; i < n; i++)
        len += (size_t)sprintf(out + len, "SCENE\r\n{\r\n\tNAME\t\"%s\"\r\n"
                               "\tFILE\t\"assets\\levels\\%s\\%s.ZIT\"\r\n}\r\n", folders[i], folders[i], folders[i]);
    len += (size_t)sprintf(out + len, "\r\nEND\r\n");
    free(text);
    snprintf(path, sizeof path, "%s\\media", mod_dir);
    zx_make_dirs(path);
    snprintf(path, sizeof path, "%s\\media\\Scene.txt", mod_dir);
    i = zx_write_file(path, out, len);
    free(out);
    if (!i) {
        snprintf(err, errn, "Could not write %s.", path);
        return -1;
    }
    return n;
}
