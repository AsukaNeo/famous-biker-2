/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

#include "gen/recomp_types.h"   /* thread-local register model (replaces a plain extern) */
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
extern ptrdiff_t g_xbox_mem_offset;


/* ── Manual function overrides ─────────────────────────────── */

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    (void)xbox_va;
    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[NULLCALL] ret=%08X arg0=%08X eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X ebx=%08X"
                    " esp=%08X\n", (unsigned)MEM32(g_esp), (unsigned)MEM32(g_esp+4), (unsigned)g_eax,
            (unsigned)g_ecx, (unsigned)g_edx, (unsigned)g_esi, (unsigned)g_edi, (unsigned)g_ebx, (unsigned)g_esp);
    { uint32_t o = g_esi - 16; int q; if (o < 0x08000000u) { fprintf(stderr, "[NULLOBJ] esi-16:");
      for (q = 0; q < 80; q++) fprintf(stderr, "%s%02X", (q%16==0)?"\n  ":" ", (unsigned)MEM8(o+q));
      fprintf(stderr, "\n"); } }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
#include <stdlib.h>

int xbox_gdlock_insn(const char *text, uint32_t va);   /* gd1 */
void recomp_unimpl(const char *text, uint32_t va)
{
    if (xbox_gdlock_insn(text, va)) return;   /* gd1: cli/sti */
    static int printed;
    const char *trap = getenv("RECOMP_UNIMPL_TRAP");
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_UNIMPL_TRAP=1 to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

/* ── Famous Biker 2 overrides ───────────────────────────────── */

/* sub_001848DC: XAPI's XInputGetState(handle, XINPUT_STATE *), in XPP.
 * Packet number from handle+8, the report from handle+0x14, 0x48F when the
 * device is gone. FB_XINPUT_TRACE=1 traces it (input bring-up): one line
 * each time the result, the packet number's movement or the buttons change. */
extern void sub_001848DC_gen(void);
static int s_xinput_trace = -1;
void sub_001848DC(void)
{
    static uint32_t last_rc = 0xFFFFFFFFu, last_btn = 0xFFFFFFFFu, last_pkt;
    static int calls;
    uint32_t handle = MEM32(g_esp + 4), state = MEM32(g_esp + 8);
    uint32_t rc, pkt, btn;

    sub_001848DC_gen();
    if (s_xinput_trace <= 0)
        return;
    rc = g_eax;
    pkt = MEM32(state);
    btn = MEM32(state + 4);
    calls++;
    if (rc != last_rc || btn != last_btn || (calls % 600) == 0) {
        fprintf(stderr, "[XINPUT] call %d handle %08X rc %u packet %u%s buttons %08X\n",
                calls, handle, rc, pkt, pkt != last_pkt ? " (moved)" : " (same)", btn);
        last_rc = rc;
        last_btn = btn;
    }
    last_pkt = pkt;
}

/* Called from main.c before the game starts: hooks that need the guest
 * memory mapped go here. Nothing yet. */
#include <windows.h>
/* FB_FENCE_PROBE=1: D3D's fence fields every 3 s, bring-up only. */
static DWORD WINAPI fence_probe(LPVOID unused)
{
    (void)unused;
    for (;;) {
        uint32_t dev = MEM32(0x000F2890), ptr = 0, gpu = 0;
        Sleep(3000);
        if (dev >= 0x10000 && dev < 0x04000000) {
            ptr = MEM32(dev + 0x3F0);
            if ((ptr >= 0x10000 && ptr < 0x04000000) || (ptr >= 0x80000000u && ptr < 0x84000000u))
                gpu = MEM32(ptr);
            fprintf(stderr, "[FENCE] dev %08X submitted(+1C) %08X ptr(+3F0) %08X gpu %08X"
                            " +2518 %u +2B60 %u\n", dev, MEM32(dev + 0x1C), ptr, gpu,
                    MEM32(dev + 0x2518), MEM32(dev + 0x2B60));
        }
    }
    return 0;
}

/* sub_000DC070: D3D's GetVisibilityTestResult(index, &count, &stamp), which
 * answers 0x88760828 (D3DERR_TESTINCOMPLETE) until the GPU has written the
 * report. sub_000C0720 spins on it for last frame's tests before it begins
 * this frame's. Bring-up timing, FB_VIS_PROBE=1: how long the spins last and
 * where the pushbuffer stood when each began -- written by the CPU (dev+0),
 * kicked (DMA_PUT) and consumed by the walker (DMA_GET). */
extern void sub_000DC070_gen(void);
static int s_vis_probe = -1;
void sub_000DC070(void)
{
    static int spinning;
    static LARGE_INTEGER f, t0, last_rep;
    static uint32_t wr0, put0, get0;
    static double sum_ms, max_ms;
    static unsigned episodes, unkicked, behind, long_ones;

    sub_000DC070_gen();
    if (s_vis_probe <= 0)
        return;
    if (g_eax == 0x88760828u) {
        if (!spinning) {
            uint32_t dev = MEM32(0x000F2890);
            spinning = 1;
            QueryPerformanceCounter(&t0);
            wr0 = MEM32(dev) & 0x03FFFFFFu;
            put0 = MEM32(0xFD800040u);
            get0 = MEM32(0xFD800044u);
        }
        return;
    }
    if (spinning) {
        LARGE_INTEGER t;
        double ms;
        spinning = 0;
        QueryPerformanceCounter(&t);
        if (!f.QuadPart) { QueryPerformanceFrequency(&f); last_rep = t; }
        ms = (double)(t.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
        sum_ms += ms;
        if (ms > max_ms) max_ms = ms;
        episodes++;
        if (wr0 != put0) unkicked++;
        if (get0 != put0) behind++;
        if (ms > 2.0 && long_ones++ < 40)
            fprintf(stderr, "[VISPROBE] spin %.2f ms: written %08X kicked %08X walker %08X\n",
                    ms, wr0, put0, get0);
        if (t.QuadPart - last_rep.QuadPart > 2 * f.QuadPart) {
            fprintf(stderr, "[VISPROBE] 2 s: %u spins, %.1f ms spinning (max %.2f);"
                            " %u began with commands unkicked, %u with the walker behind\n",
                    episodes, sum_ms, max_ms, unkicked, behind);
            last_rep = t;
            sum_ms = max_ms = 0;
            episodes = unkicked = behind = 0;
        }
    }
}

/* FB_DS_PROBE=1, bring-up: DirectSound's timer list (the hang on the level
 * select). sub_0012E623 is DSOUND's auto-IRQL: it raises to DISPATCH only
 * when fs:[0x24] says the thread is below it. sub_0012F6C4 inserts a timer
 * into the sorted list at this+0x65C, walking it until it meets the head. */
extern void sub_0012E623_gen(void);
extern void sub_0012F6C4_gen(void);
extern void sub_0012EF00_gen(void);
extern int xbox_IrqlCurrent(void);
static int s_ds_probe = -1;
static volatile LONG s_ds_bad;
static struct { const char *op; uint32_t node, list; unsigned long tid; int irql; } s_ds_ring[32];
static volatile LONG s_ds_n;
static void ds_note(const char *op, uint32_t node, uint32_t list)
{
    LONG i = InterlockedIncrement(&s_ds_n) & 31;
    s_ds_ring[i].op = op; s_ds_ring[i].node = node; s_ds_ring[i].list = list;
    s_ds_ring[i].tid = GetCurrentThreadId(); s_ds_ring[i].irql = xbox_IrqlCurrent();
}
/* Walk the list at head: 0 if it comes back to the head with each node's
 * back link right. */
static int ds_bad(uint32_t head, int *count)
{
    uint32_t p = MEM32(head), prev = head;
    int n = 0;
    while (p != head) {
        if (n >= 1024 || p < 0x10000 || p >= 0x08000000u) { *count = n; return 1; }
        if (MEM32(p + 4) != prev) { *count = n; return 2; }
        prev = p; p = MEM32(p); n++;
    }
    *count = n;
    return MEM32(head + 4) != prev ? 3 : 0;
}
static void ds_check(const char *op, uint32_t node, uint32_t head)
{
    int n, why;
    ds_note(op, node, head);
    if (s_ds_bad || !head)
        return;
    why = ds_bad(head, &n);
    if (why && InterlockedExchange(&s_ds_bad, 1) == 0) {
        LONG k, last = s_ds_n;
        uint32_t q = MEM32(head);
        int j;
        fprintf(stderr, "[DSPROBE] head %08X: next %08X prev %08X; walk:", head, MEM32(head), MEM32(head + 4));
        for (j = 0; j < 6 && q >= 0x10000 && q < 0x08000000u; j++) {
            fprintf(stderr, " %08X(n %08X p %08X)", q, MEM32(q), MEM32(q + 4));
            q = MEM32(q);
        }
        fprintf(stderr, "\n[DSPROBE] this %08X:", head - 0x65C);
        for (j = 0; j < 0x6A0; j += 4)
            fprintf(stderr, "%s%08X", (j % 32) ? " " : "\n  ", MEM32(head - 0x65C + j));
        fprintf(stderr, "\n");
        fprintf(stderr, "[DSPROBE] list %08X broken after %s of %08X (%s at node %d), tid %lu IRQL %d\n",
                head, op, node, why == 1 ? "no way back" : why == 2 ? "back link" : "head back link",
                n, GetCurrentThreadId(), xbox_IrqlCurrent());
        for (k = last - 31; k <= last; k++) {
            int i = k & 31;
            if (s_ds_ring[i].op)
                fprintf(stderr, "    %s %08X list %08X tid %lu IRQL %d\n", s_ds_ring[i].op,
                        s_ds_ring[i].node, s_ds_ring[i].list, s_ds_ring[i].tid, s_ds_ring[i].irql);
        }
        fflush(stderr);
    }
}
void sub_0012E623(void)
{
    if (s_ds_probe > 0) {
        static volatile LONG said;
        int kpcr = MEM8(XBOX_FS_BASE + 0x24), cur = xbox_IrqlCurrent();
        if ((kpcr >= 2) != (cur >= 2) && InterlockedIncrement(&said) <= 20)
            fprintf(stderr, "[DSPROBE] auto-irql: fs:[0x24]=%d but IRQL %d, tid %lu fs %08X\n",
                    kpcr, cur, GetCurrentThreadId(), (unsigned)XBOX_FS_BASE);
    }
    sub_0012E623_gen();
}
/* thiscall (ecx = this), one argument: the timer. */
void sub_0012F6C4(void)
{
    uint32_t self = g_ecx, node = MEM32(g_esp + 4);
    if (s_ds_probe > 0)
        ds_check("pre-insert", node, self + 0x65C);
    sub_0012F6C4_gen();
    if (s_ds_probe > 0)
        ds_check("insert", node, self + 0x65C);
}
void sub_0012EF00(void)
{
    uint32_t self = g_ecx, node = MEM32(g_esp + 4);
    if (s_ds_probe > 0)
        ds_check("pre-remove", node, self + 0x65C);
    sub_0012EF00_gen();
    if (s_ds_probe > 0)
        ds_check("remove", node, self + 0x65C);
}

/* Everything unlocked ([game] unlock_all, FB_UNLOCK_ALL=1), as the game's
 * own "unlock everything" cheat gives it. The cheats are typed on the main
 * menu and checked by bmxCheckCheat (sub_000113B0) against the ten codes at
 * 0x1A0B9C; code 7 is the one that unlocks everything. For each of the 17
 * riders (records 0x458 bytes apart, the fields below from 0x31E5D0) it
 * sets the ProQuest stage to 5, the bike stage to 2, nine dwords of unlock
 * flags to 1 and the unlock bit of each of the 10 levels (0x44 apart from
 * +0x11A); and it clears the locked bit of the two hidden riders. This does
 * the same once a second to anything below that, so a new or loaded save is
 * unlocked as soon as it exists and progress beyond it is never lowered.
 * The cheat also zeroes five dwords at +0x3CA, which this leaves alone. */
#define FB_RIDERS          17
#define FB_RIDER_STRIDE    0x458u
#define FB_RIDER_PROGRESS  0x31E5D0u
static DWORD WINAPI unlock_thread(LPVOID unused)
{
    unsigned applied = 0;
    (void)unused;
    for (;;) {
        int r, i, changed = 0;
        Sleep(1000);
        for (r = 0; r < FB_RIDERS; r++) {
            uint32_t p = FB_RIDER_PROGRESS + (uint32_t)r * FB_RIDER_STRIDE;
            if (MEM8(p) < 5) { MEM8(p) = 5; changed = 1; }
            if (MEM8(p + 1) < 2) { MEM8(p + 1) = 2; changed = 1; }
            for (i = 0; i < 9; i++)
                if (MEM32(p + 4 + 4 * i) == 0) { MEM32(p + 4 + 4 * i) = 1; changed = 1; }
            for (i = 0; i < 10; i++)
                if (!(MEM8(p + 0x11A + 0x44 * i) & 1)) { MEM8(p + 0x11A + 0x44 * i) |= 1; changed = 1; }
        }
        if (MEM32(0x322694) & 1) { MEM32(0x322694) &= ~1u; changed = 1; }
        if (MEM32(0x322AEC) & 1) { MEM32(0x322AEC) &= ~1u; changed = 1; }
        if (changed && applied++ < 8) {
            fprintf(stderr, "[FB] unlock_all: levels, bikes and riders set\n");
            fflush(stderr);
        }
    }
    return 0;
}

/* [lvl] Imported levels: Aggressive Inline's and BMX XXX's, converted into a
 * mod by tools/levels/zaxis_to_dm2.py. Its levels.txt lists them, one
 * "Name | FOLDER" a line; its media/Scene.txt adds a scene named FOLDER.
 *
 * The level select is a script toggler (MainMenu.SelectLevel, uilib.zal)
 * whose value, 0-10 in Freeride (Root.CurrentRideType 3; 10 the Park
 * Editor), a dozen native functions read through the 11-byte level tables
 * at 0x1A0890 and 0x1A089C -- no room for more values. So the values stay
 * and the imported levels come in pages after BMX 2's own (see below). On
 * an imported page the native code still sees a stock level (its stats,
 * its level number), while bmxmenuLevelStats (sub_00011C70, which writes
 * the name, the text and the picture) is followed by the imported level's
 * name, and the scene the game then loads, "Level%02d" (sub_0002C800
 * through sub_0007D5B0), is the imported one's. Freeride only: the other
 * ride types keep their stock list. Root.CurrentLevel and Root.CurrentRideType are
 * bound to 0x1CAE30 and 0x1CAE38 (sub_00014000's sub_0007C760 calls). */
#define FB_CUR_LEVEL     0x1CAE30u
#define FB_RIDE_TYPE     0x1CAE38u
#define FB_SCRIPT_ROOT   0x2BD004u
#define FB_RIDE_FREE     3u       /* Root.CurrentRideType: Freeride */
#define FB_PAGE          9         /* imported levels a page */

typedef struct { char name[64], folder[32]; } FbImported;
static FbImported s_imported[100];
static int s_imported_count = -1;
static int s_page;

static void imported_load(void)
{
    const char *mods = getenv("RECOMP_MODS");
    s_imported_count = 0;
    while (mods && *mods) {
        const char *end = strchr(mods, ';');
        size_t n = end ? (size_t)(end - mods) : strlen(mods);
        char path[512], line[256];
        FILE *f;
        if (n && n < sizeof path - 16) {
            memcpy(path, mods, n);
            strcpy(path + n, "\\levels.txt");
            if ((f = fopen(path, "r")) != NULL) {
                int before = s_imported_count;
                while (fgets(line, sizeof line, f) && s_imported_count < 100) {
                    char name[64], folder[32], *c;
                    if (line[0] == '#' || sscanf(line, " %63[^|]| %31[^| \t\r\n]", name, folder) != 2)
                        continue;
                    n = strlen(name);
                    while (n && (name[n - 1] == ' ' || name[n - 1] == '\t'))
                        name[--n] = 0;
                    for (c = name; *c; c++)          /* the script's quotes and braces */
                        if (*c == '"' || *c == '{' || *c == '}')
                            *c = '\'';
                    snprintf(s_imported[s_imported_count].name, 64, "%s", name);
                    snprintf(s_imported[s_imported_count].folder, 32, "%s", folder);
                    s_imported_count++;
                }
                fclose(f);
                if (s_imported_count > before)
                    fprintf(stderr, "[FB] %d imported levels (%s)\n", s_imported_count - before, path);
            }
        }
        mods = end ? end + 1 : NULL;
    }
}

static int imported_count(void)
{
    if (s_imported_count < 0)
        imported_load();
    return s_imported_count;
}

/* Runs one script command, as the game's own code does (sub_00076D00 with
 * the script root), from a buffer on the guest stack. */
extern void sub_00076D00(void);
void fb_script(const char *fmt, ...)
{
    uint32_t save = g_esp, buf;
    va_list ap;
    g_esp -= 0x240;
    buf = g_esp + 0x20;
    va_start(ap, fmt);
    vsnprintf((char *)XBOX_PTR(buf), 0x200, fmt, ap);
    va_end(ap);
    if (getenv("FB_LVL_TRACE")) { fprintf(stderr, "[FB] script: %s\n", (char *)XBOX_PTR(buf)); fflush(stderr); }
    g_esp -= 4; MEM32(g_esp) = buf;
    g_esp -= 4; MEM32(g_esp) = MEM32(FB_SCRIPT_ROOT);
    g_esp -= 4; MEM32(g_esp) = 0x00011CBAu;     /* as the original's call */
    sub_00076D00();
    g_esp = save;
}


/* Pages: the toggler runs 0-10 in Freeride, 10 being the Park Editor (the
 * main menu has its own). With imported levels, stepping onto 10 from BMX 2's
 * last level turns to the first imported page instead. An imported page puts
 * its nine levels on 1-9: stepping onto 0 turns back a page, onto 10 (or
 * past its last level) forward, and past the last page round to BMX 2's
 * first level. (The toggler's WrapAround cannot be set from a script here:
 * the property's setter crashes, sub_00094420.) */
static int imported_on_page(void)
{
    int v = (int)MEM32(FB_CUR_LEVEL), k = (s_page - 1) * FB_PAGE + v - 1;
    return s_page > 0 && v >= 1 && v <= FB_PAGE && k < s_imported_count ? k : -1;
}

extern void sub_00011C70_gen(void);
void sub_00011C70(void)
{
    /* The original pops its return address (and any argument) off the
     * guest stack: the stack is left as it leaves it, and a second call
     * puts back what the first popped. */
    uint32_t entry = g_esp, after, popped[4];
    int n, v, pages, k, want, i;
    for (i = 0; i < 4; i++)
        popped[i] = MEM32(entry + 4 * i);
    sub_00011C70_gen();
    after = g_esp;
    n = imported_count();
    if (!n)
        return;
    if (MEM32(FB_RIDE_TYPE) != FB_RIDE_FREE) {
        s_page = 0;
        return;
    }
    v = (int)MEM32(FB_CUR_LEVEL);
    pages = 1 + (n + FB_PAGE - 1) / FB_PAGE;
    if (getenv("FB_LVL_TRACE")) { fprintf(stderr, "[FB] level select: value %d page %d (stack %+d)\n", v, s_page, (int)(after - entry)); fflush(stderr); }
    want = v;
    if (s_page == 0) {
        if (v == FB_PAGE + 1) {                       /* the Park Editor's place */
            s_page = 1;
            want = 1;
        }
    } else {
        int last = n - (s_page - 1) * FB_PAGE;      /* the page's last value */
        if (last > FB_PAGE)
            last = FB_PAGE;
        if (v == 0) {
            s_page--;
            want = FB_PAGE;                           /* a full page, or BMX 2's last level */
        } else if (v > last) {
            if (++s_page == pages) {
                s_page = 0;
                want = 0;
            } else
                want = 1;
        }
    }
    if (want != v) {
        MEM32(FB_CUR_LEVEL) = (uint32_t)want;
        fb_script("SET MainMenu.SelectLevel.CurValue {%d}", want);
        g_esp = entry;
        for (i = 0; i < 4 && entry + 4 * (uint32_t)i < after; i++)
            MEM32(entry + 4 * i) = popped[i];
        sub_00011C70_gen();
        g_esp = after;
    }
    if ((k = imported_on_page()) >= 0) {
        fb_script("SET MainMenu.SelectLevel.Frame.LevelName.Text {\"%s\"}", s_imported[k].name);
        fb_script("SET MainMenu.SelectLevel.TextScroll.Text {\"Imported level %d of %d. Free riding.\"}", k + 1, n);
        fb_script("SET MainMenu.SelectLevel.LevelModel.Material {\"Levels.level10\"}");
    }
    g_esp = after;
}

/* sub_0007D5B0(name): starts loading the scene `name`. "LevelNN" from the
 * level select, while an imported level is showing, is that level's. */
extern void sub_0007D5B0_gen(void);
void sub_0007D5B0(void)
{
    uint32_t arg = MEM32(g_esp + 4);
    char *name = arg ? (char *)XBOX_PTR(arg) : NULL;
    int k;
    if (name && strlen(name) == 7 && !strncmp(name, "Level", 5) &&
        MEM32(FB_RIDE_TYPE) == FB_RIDE_FREE && imported_count() && (k = imported_on_page()) >= 0) {
        fprintf(stderr, "[FB] imported level %d: %s (scene %s in place of %s)\n",
                k, s_imported[k].name, s_imported[k].folder, name);
        fflush(stderr);
        snprintf(name, 32, "%s", s_imported[k].folder);
    }
    sub_0007D5B0_gen();
}

/* [blend] Imported levels' blend modes. sub_000A8240 decodes a MATI's
 * texture stages into the material (cdecl: material, file words): from stage
 * word 0 only clamp U/V and 0x20 = alpha blend (blend mode byte +0x48 = 1,
 * +8 bit 2). BMX 2's renderer (sub_000A8990) also has mode 2 (src alpha +
 * one, additive) and 3 (reverse subtract one/one), which the later games use
 * for lights and for shadow/stain decals; no BMX 2 file can ask for them, so
 * drawn as alpha blend those decals came out as black patches. fb_setup's
 * converter puts the later game's blend in stage word 2, which BMX 2 never
 * reads: 0x5A5842 ("ZXB") << 8 | mode, 0x10 = alpha test. */
#define FB_BLEND_MARK 0x5A584200u
extern void sub_000A8240_gen(void);
void sub_000A8240(void)
{
    uint32_t mat = MEM32(g_esp + 4), file = MEM32(g_esp + 8), w2, mode;
    sub_000A8240_gen();
    if (!mat || !file || !MEM32(file + 0x28))
        return;
    w2 = MEM32(file + 0x34);
    if ((w2 & 0xFFFFFF00u) != FB_BLEND_MARK)
        return;
    mode = w2 & 3;
    if (mode) {
        MEM8(mat + 0x48) = (uint8_t)mode;
        MEM32(mat + 8) |= 4;
    }
    if (w2 & 0x10)
        MEM32(mat + 8) |= 2;
}

void fb_manual_init(void)
{
    {
        const char *v = getenv("FB_VIS_PROBE");
        s_vis_probe = v && *v == '1';
        v = getenv("FB_DS_PROBE");
        s_ds_probe = v && *v == '1';
        v = getenv("FB_XINPUT_TRACE");
        s_xinput_trace = v && *v == '1';
    }
    {
        const char *u = getenv("FB_UNLOCK_ALL");
        if (u && *u == '1')
            CreateThread(NULL, 0, unlock_thread, NULL, 0, NULL);
    }
    const char *e = getenv("FB_FENCE_PROBE");
    if (e && *e == '1')
        CreateThread(NULL, 0, fence_probe, NULL, 0, NULL);
}

/* [gp] The Gameplay tab's per-frame parts. sub_00064D60 is the music's
 * update, run once a frame on the game's thread in every mode (the main
 * loop's last call): Hide HUD and the music's every soundtrack and shuffle
 * (hud.c, music.c) run just before it. */
#include "hud.h"
#include "music.h"

/* Riding: no in-game frame up (pause, results, challenge cards; the frame's
 * handler is [0x298E50], set by sub_00048800) and the ride's clock running
 * ([0x262C28], 0 while one is up). */
int fb_riding(void)
{
    return MEM32(0x298E50u) == 0 && MEM32(0x262C28u) != 0;
}

extern void sub_00064D60_gen(void);
void sub_00064D60(void)
{
    uint32_t a = g_eax, c = g_ecx, d = g_edx;
    fb_hud_frame();
    fb_music_frame();
    g_eax = a; g_ecx = c; g_edx = d;
    sub_00064D60_gen();
}
