/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * The runtime diagnostics for indirect calls (recomp_icall_fail_log, recomp_icall_not_code_log, recomp_unimpl)
 * follow the toolkit's new-game template (xboxrecomp/templates/new-game/src/recomp_manual.c, MIT, (c) sp00nz).
 *
 * Hand-written replacements and wrappers for lifted NFS Underground 2 (Xbox) functions, and the runtime's
 * diagnostics for indirect calls.
 *
 * regen.sh passes THIS file to the lifter (--exclude-manual), which reads it by line shape:
 *   void sub_XXXXXXXX(void)               a function written by hand here
 *   extern void sub_XXXXXXXX_gen(void);   the lifted body is kept, renamed, and wrapped by the function above
 * and keeps the name of every sub_XXXXXXXX that appears anywhere in the file. Keep every override in this one
 * file, and keep those line shapes.
 *
 * Calling convention used here: thiscall has `this` in ecx, arguments on the guest stack, callee pops them;
 * cdecl callers pop. At entry [esp] is the guest return address and [esp+4] the first argument. A wrapper calls
 * the lifted body (sub_X_gen), which returns for the guest; a replacement must pop its own return address.
 * Memory means guest memory: MEM32(va) and friends. */
#define RECOMP_GENERATED_CODE
#include "recomp_funcs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include "nfsu2_game.h"
#include "kernel/nv2a_backend.h"
#include "kernel/xbox_memory_layout.h"

/* ---- the lifted functions this file replaces or wraps --------------------------------------------------------- */
/* Replaced: sub_002A7EE0, sub_002A9450 (CRT memmove), sub_0033518D (AC'97 channel reset). Wrapped: */

extern void sub_002E8F20_gen(void);   /* D3D wait for a fence */
extern void sub_002F1D80_gen(void);   /* D3D vblank handler */
extern void sub_002F22F0_gen(void);   /* D3D PGRAPH software-method handler */
extern void sub_00072F90_gen(void);   /* stream: read what is buffered */
extern void sub_0032EB65_gen(void);   /* DirectSound: post a command to the DSP */
extern void sub_000AEA90_gen(void);   /* render one frame: every view's projection, the 3D and the 2D passes */
extern void sub_00337EEC_gen(void);   /* XInputGetState(handle, state), stdcall */
extern void sub_001C6900_gen(void);   /* scenery: an object's size on a 640x480 screen */
extern void sub_0004B320_gen(void);   /* cosine of an angle word (the projection's vertical angle passes here) */
extern void sub_000A33F0_gen(void);   /* a view's projection and frustum */
extern void sub_0013A3C0_gen(void);   /* widescreen: move an FEng package's side objects outward */
extern void sub_001243C0_gen(void);   /* FEng object: offset every key of one animation track */
extern void sub_001890C0_gen(void);   /* game step from the frame time */
extern void sub_00189220_gen(void);   /* seed the random state at boot */
extern void sub_0004ADA0_gen(void);   /* the title's CPU counter read */
extern void sub_001FA720_gen(void);   /* the race world setup (load stage 6) */
extern void sub_0014AED0_gen(void);   /* a race's opponents and grid picked (the race starts) */
extern void sub_0004D8A0_gen(void);   /* ms since a counter stamp */
extern void sub_0004F0F0_gen(void);   /* profiling: a timed call */
extern void sub_002B1EA0_gen(void);   /* GetTickCount */
extern void sub_001842F0_gen(void);   /* seconds from the title's vblank count */
extern void sub_0004B150_gen(void);   /* random integer below n, global state */
extern void sub_0004B190_gen(void);   /* random float below x, global state */
extern void sub_0004B0D0_gen(void);   /* random integer below n, own state */
extern void sub_0004B100_gen(void);   /* random float below x, own state */

/* Lifted functions called from here (declared in recomp_funcs.h; named so that regen keeps their plain names):
 *   sub_0032BFF0 / sub_0032C012 DirectSound lock / unlock     sub_00334F97 AC'97 channel re-arm */

/* ---- runtime facilities with no public header ----------------------------------------------------------------- */

extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;
extern RECOMP_TLS uint32_t g_seh_ebp;

int  xbox_gil_suspend(void);
void xbox_gil_resume(int depth);
typedef uint8_t KIRQL;                 /* kernel.h: UCHAR */
KIRQL xbox_CurrentIrql(void);
KIRQL xbox_KfRaiseIrql(KIRQL new_irql);
void  xbox_KfLowerIrql(KIRQL new_irql);
void nv2a_pb_flip_retired(unsigned n);
void nv2a_pb_trap_lock(void);
void nv2a_pb_trap_unlock(void);
void nv2a_pb_trap_taken(void);

/* ---- guest addresses ------------------------------------------------------------------------------------------ */

#define D3D_DEVICE_PTR  0x002F7798u   /* the D3D device: +0x2C the fence sequence written, +0x30 the GPU semaphore */
#define NV2A            0xFD000000u
#define PGRAPH_NSOURCE  (NV2A + 0x400108u)
#define PGRAPH_TRAP_ADR (NV2A + 0x400704u)
#define PGRAPH_TRAP_DAT (NV2A + 0x400708u)
#define AC97_NABM_TABLE 0x00335DE0u   /* a channel's NABM block offset, by its index ([channel]) */
#define AC97_BASE       0xFEC00000u
#define FLOW_STATE      0x00428E34u   /* the game's flow: 3 front end, 6 race (docs/research/world-facts.md) */
#define STEP_COUNT      0x004289C0u   /* game steps so far */
#define VIDEO_FLAGS     0x003EA5DCu   /* XGetVideoFlags() as read at device creation; bit 0 widescreen */
#define WIDE_FENG       0x00406CD4u   /* byte: widescreen, for the FEng packages built from now on */
#define WIDE_WIDTH_2D   0x003996ACu   /* float 853: the 2D pass's width in widescreen */
#define WIDE_SCALE_LOAD 0x0035CA44u   /* float 576/853: the loading screen's 2D x scale in widescreen */

#define DUMMY_RETURN    0x001C69BEu   /* int3 padding: the return address of calls made from here */

/* Call a lifted function: push the arguments last to first, then a return address; cdecl callers drop them. */
static void guest_call_cdecl(void (*fn)(void), int nargs, const uint32_t *args)
{
    for (int i = nargs - 1; i >= 0; i--)
        PUSH32(esp, args[i]);
    PUSH32(esp, DUMMY_RETURN);
    fn();
    esp += 4u * (uint32_t)nargs;
}

/* ---- ICALL diagnostics (the runtime calls these) ---------------------------------------------------------------- */

/* Hand-written code reached by an indirect call (the runtime asks before it gives up). None yet. */
recomp_func_t recomp_lookup_manual(uint32_t va)
{
    (void)va;
    return (recomp_func_t)0;
}

void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n", va, (unsigned long long)g_icall_count);
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        uint32_t t = g_icall_trace[(g_icall_trace_idx - 16 + i) & 15];
        if (t)
            fprintf(stderr, "    [%2d] 0x%08X\n", i, t);
    }
    fflush(stderr);
}

/* A call through a pointer that is not code. Skipped; reported at the 1st, 10th, 100th ... hit of an address,
 * for at most 16 addresses. */
void recomp_icall_not_code_log(uint32_t va)
{
    static uint32_t seen[16];
    static uint64_t hits[16];
    static int used;
    int i;
    uint64_t n;

    for (i = 0; i < used && seen[i] != va; i++)
        ;
    if (i == used) {
        if (used == 16)
            return;
        seen[used] = va;
        hits[used++] = 0;
    }
    n = ++hits[i];
    while (n >= 10 && n % 10 == 0)
        n /= 10;
    if (n != 1)
        return;
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) (null or wild function pointer, "
                    "at call #%llu)\n", va, (unsigned long long)hits[i], (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* The lifter marks instructions it cannot translate; they run as no-ops. RECOMP_UNIMPL_TRAP=1 aborts at the first. */
void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *t = getenv("RECOMP_UNIMPL_TRAP");
    int trap = t && *t && *t != '0';

    if (printed < 50 || trap) {
        printed++;
        fprintf(stderr, "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X (a no-op; set "
                        "RECOMP_UNIMPL_TRAP=1 to stop here)\n", text, va);
        fflush(stderr);
    }
    if (trap)
        abort();
}

/* ---- CRT memmove ---------------------------------------------------------------------------------------------- */
/* Two copies of the MSVC CRT memmove (memcpy shares the body). Their tail and backward paths jump through tables
 * indexed by a register; lifted, a copy whose length is not a multiple of 4 and an overlapping backward copy lost
 * their tail. cdecl (dst, src, count), returns dst; esi and edi are left as they were. */
static void memmove_cdecl(void)
{
    eax = nfsu2_guest_memmove((uint8_t *)XBOX_PTR(0), MEM32(esp + 4), MEM32(esp + 8), MEM32(esp + 12));
    esp += 4;
}

void sub_002A7EE0(void) { memmove_cdecl(); }
void sub_002A9450(void) { memmove_cdecl(); }

/* ---- D3D: GPU fence, and the interrupt handlers --------------------------------------------------------------- */

/* stdcall (fence, flags). With the pushbuffer executor (RECOMP_PB_EXEC) the semaphore is handed over to it and the
 * lifted wait runs; without one the GPU is taken to be caught up. */
void sub_002E8F20(void)
{
    static int executor = -1;
    static uint32_t handed;
    uint32_t dev = MEM32(D3D_DEVICE_PTR), sem = dev ? MEM32(dev + 0x30) : 0;

    if (executor < 0)
        executor = getenv("RECOMP_PB_EXEC") != NULL;
    if (executor) {
        if (sem && sem != handed) {
            handed = sem;
            nv2a_pb_set_semaphore_target(sem);
            fprintf(stderr, "[D3D] GPU semaphore at 0x%08X\n", sem);
        }
        sub_002E8F20_gen();
        return;
    }
    if (sem)
        MEM32(sem) = MEM32(dev + 0x2C);
    eax = 0;
    esp += 12;
}

/* On the Xbox the vblank and PGRAPH handlers never interleave: both run at DISPATCH_LEVEL. Here the timer thread
 * and the game thread can both reach them. Raise the IRQL around them; the guest lock is released while raising,
 * or it deadlocks against the timer thread. Both are thiscall on the D3D block, whose +0x1BC counts retired
 * flips; it is read only after raising, or a retire by the other handler is counted twice and the executor's flip
 * index stays one off. */
typedef struct { int raised; KIRQL old; } IrqlRaise;

static IrqlRaise irql_enter(void)
{
    IrqlRaise r = { 0, 0 };
    if (xbox_CurrentIrql() < 2) {
        int depth = xbox_gil_suspend();
        r.old = xbox_KfRaiseIrql(2);
        r.raised = 1;
        xbox_gil_resume(depth);
    }
    return r;
}

static void irql_leave(IrqlRaise r)
{
    if (r.raised)
        xbox_KfLowerIrql(r.old);
}

void sub_002F1D80(void)
{
    uint32_t blk = ecx, before;
    IrqlRaise r = irql_enter();

    before = MEM32(blk + 0x1BC);
    nfsu2_steplock_vblank();
    xbox_Nv2aVblankTaken();
    ecx = blk;
    sub_002F1D80_gen();
    nv2a_pb_flip_retired(MEM32(blk + 0x1BC) - before);
    irql_leave(r);
}

/* Flip interval. D3D Present arrives as a NOP software method: address low half 0x0100, data (interval << 5) | 1,
 * interval 1/2/3 = 1/2/4 vblanks. The title asks for 2 in a race (30 fps) and 1 in the menus. The step lock (the
 * default) chooses each flip (nfsu2_steplock_flip); with the lock off the title's interval stays. */
static void pace_flip(void)
{
    uint32_t data = MEM32(PGRAPH_TRAP_DAT);
    if (nfsu2_steplock_on() && (data & 0x1F) == 1) {
        unsigned field = nfsu2_steplock_flip((data >> 5) & 7);
        MEM32(PGRAPH_TRAP_DAT) = (data & ~0xE0u) | (field << 5);
    }
}

void sub_002F22F0(void)
{
    uint32_t blk = ecx, before, source;
    IrqlRaise r = irql_enter();

    nv2a_pb_trap_lock();
    before = MEM32(blk + 0x1BC);
    source = MEM32(PGRAPH_NSOURCE);
    if (source && (MEM32(PGRAPH_TRAP_ADR) & 0xFFFF) == 0x0100)
        pace_flip();
    ecx = blk;
    sub_002F22F0_gen();
    nv2a_pb_flip_retired(MEM32(blk + 0x1BC) - before);
    if (source)
        nv2a_pb_trap_taken();
    nv2a_pb_trap_unlock();
    irql_leave(r);
}

/* ---- streams -------------------------------------------------------------------------------------------------- */

/* cdecl (stream). The original reads the pending count (+8) and the buffer descriptor (+0xC) before it takes the
 * stream's lock, while the stream thread may be filling them in; with guest threads running in parallel it then
 * reads through the allocator's fill 0xAAAAAAAA. Until the descriptor is a pointer, answer "no data" (0, which the
 * caller retries) and let the other guest threads run. */
void sub_00072F90(void)
{
    uint32_t stream = MEM32(esp + 4);

    if (stream && nfsu2_stream_not_ready(MEM32(MEM32(stream)), MEM32(stream + 8), MEM32(stream + 0xC))) {
        recomp_spin_yield();
        eax = 0;
        esp += 4;
        return;
    }
    sub_00072F90_gen();
}

/* ---- DirectSound ---------------------------------------------------------------------------------------------- */

/* thiscall. The lifted body posts a command at scratch+0x810 and waits for the DSP to clear it; there is no DSP,
 * so register that word with the runtime, which completes it. scratch = [[[ecx+8]+0x10]]. */
void sub_0032EB65(void)
{
    uint32_t obj = ecx, scratch = 0, p = obj ? MEM32(obj + 8) : 0;

    if (p && (p = MEM32(p + 0x10)))
        scratch = MEM32(p);
    if (scratch)
        xbox_ApuDspAckWord(scratch + 0x810);
    ecx = obj;
    sub_0032EB65_gen();
}

/* AC'97 channel reset, thiscall, no arguments. The original sets the reset bit (RR, bit 1) in the channel's NABM
 * control byte and then spins on a copy of it the compiler loaded once; here the reset completes at once. The rest
 * is the original's sequence (0x0033518D..0x003351FE), lock calls and register effects included. */
void sub_0033518D(void)
{
    uint32_t channel = ecx, frame, nabm;

    PUSH32(esp, g_ebp);
    frame = esp;
    g_ebp = g_seh_ebp = frame;
    PUSH32(esp, ecx);
    PUSH32(esp, ecx);
    MEM32(frame - 4) = 0;
    PUSH32(esp, esi);
    esi = channel;

    ecx = frame - 8;
    PUSH32(esp, 0x003351A1u);
    sub_0032BFF0();

    nabm = MEM32(AC97_NABM_TABLE + 4 * MEM32(channel));
    MMIO_WR8(nabm + AC97_BASE + 0x10Bu, 2);
    MMIO_WR8(nabm + AC97_BASE + 0x10Bu, MMIO_RD8(nabm + AC97_BASE + 0x10Bu) & ~2u);
    eax = nabm;
    ecx = MEM32(channel + 0x1C);
    MMIO_WR32(nabm + AC97_BASE + 0x100u, ecx);
    if (MEM32(channel) == 1) {
        eax = MEM32(channel + 0x28);
        MMIO_WR32(AC97_BASE + 0x17Cu, eax);
    }

    PUSH32(esp, 1);
    PUSH32(esp, 1);
    PUSH32(esp, MEM8(channel + 0x24));
    PUSH32(esp, MEM8(channel + 0x25));
    eax = MEM8(channel + 0x25);
    ecx = channel;
    g_ebp = g_seh_ebp = frame;
    PUSH32(esp, 0x003351F4u);
    sub_00334F97();

    ecx = frame - 8;
    g_ebp = g_seh_ebp = frame;
    PUSH32(esp, 0x003351FCu);
    sub_0032C012();

    POP32(esp, esi);
    esp = frame;
    POP32(esp, g_ebp);
    esp += 4;
}

/* ---- NFSU2_WATCH=<dir>: a dev tool for finding game facts ------------------------------------------------------
 * Once per rendered frame (game thread): logs each change of the flow state, and looks in <dir> for request files,
 * which it deletes: "snap" (its text is a label) writes the first 64 MB of guest memory to <dir>/<label>.bin; "shot"
 * takes an overlay shot (NFSU2_OVERLAY_SHOT); "key" presses the key it names; "f1" presses F1 (opens or closes the settings menu). "peek" (kept)
 * lists guest addresses, one a line, "A" or "A+off" (the word at A, then +off); their values are logged each frame
 * one of them changes. Off unless set. */
static double wall_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
}

static int take_file(const char *dir, const char *name, char *text, size_t cap)
{
    char path[600];
    FILE *f;
    size_t n = 0;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (access(path, F_OK) != 0)
        return 0;
    if ((f = fopen(path, "r")) != NULL) {
        n = fread(text, 1, cap - 1, f);
        fclose(f);
    }
    text[n] = 0;
    while (n && (text[n - 1] == '\n' || text[n - 1] == ' '))
        text[--n] = 0;
    unlink(path);
    return 1;
}

static unsigned s_lod_count[4];       /* sub_001C6900's counts for the [lod] line */
static float s_detail = 1.0f;          /* the detail factor in use this frame */

static void watch_frame(void)
{
    static int on = -1;
    static const char *dir;
    static unsigned frame;
    static uint32_t watch_flow = ~0u, last_nis;
    static double t0;
    static uint32_t peek_a[16], peek_off[16], peek_v[16];
    static int peek_n, peek_deref[16];
    char text[256];
    uint32_t flow;
    int changed = 0;

    if (on < 0) {
        dir = getenv("NFSU2_WATCH");
        on = dir && *dir;
        t0 = wall_s();
    }
    if (!on)
        return;
    frame++;
    flow = MEM32(FLOW_STATE);
    if (flow != watch_flow) {
        fprintf(stderr, "[watch] frame %u, %.1f s: flow %u -> %u, step %u\n", frame, wall_s() - t0, watch_flow, flow,
                MEM32(STEP_COUNT));
        watch_flow = flow;
    }
    if (MEM32(0x0038DBB0u) != last_nis) {   /* the race intro's camera sequence ("playing" word) */
        fprintf(stderr, "[watch] frame %u, %.1f s: NIS %u -> %u, step %u\n", frame, wall_s() - t0, last_nis,
                MEM32(0x0038DBB0u), MEM32(STEP_COUNT));
        last_nis = MEM32(0x0038DBB0u);
    }
    if (frame % 60 == 0) {
        fprintf(stderr, "[lod] frames %u-%u, detail x%.0f: scenery sizes > 1: %u original, %u scaled; >= 32: %u, %u\n",
                frame - 59, frame, s_detail, s_lod_count[0], s_lod_count[1], s_lod_count[2], s_lod_count[3]);
        memset(s_lod_count, 0, sizeof s_lod_count);
    }
    if (frame % 8 == 0) {
        if (take_file(dir, "snap", text, sizeof text)) {
            char path[600];
            FILE *f;
            snprintf(path, sizeof path, "%s/%s.bin", dir, text[0] ? text : "snap");
            if ((f = fopen(path, "wb")) != NULL) {
                fwrite((const void *)XBOX_PTR(0), 1, 0x04000000u, f);
                fclose(f);
            }
            fprintf(stderr, "[watch] frame %u, %.1f s: snapshot %s (flow %u, step %u)\n", frame, wall_s() - t0, path,
                    flow, MEM32(STEP_COUNT));
        }
#if defined(NFSU2_METAL)
        if (take_file(dir, "shot", text, sizeof text)) {
            nfsu2_dev_overlay('s');
            fprintf(stderr, "[watch] frame %u, %.1f s: shot (flow %u, step %u)\n", frame, wall_s() - t0, flow,
                    MEM32(STEP_COUNT));
        }
        if (take_file(dir, "key", text, sizeof text)) {   /* a key name for the overlay: Down, Right, Return ... */
            nfsu2_dev_key(text);
            fprintf(stderr, "[watch] frame %u: key %s\n", frame, text);
        }
        if (take_file(dir, "f1", text, sizeof text)) {
            nfsu2_dev_overlay('f');
            fprintf(stderr, "[watch] frame %u, %.1f s: F1 (flow %u, step %u)\n", frame, wall_s() - t0, flow,
                    MEM32(STEP_COUNT));
        }
#endif
    }
    if (frame % 30 == 1) {
        char path[600], line[64];
        FILE *f;
        snprintf(path, sizeof path, "%s/peek", dir);
        peek_n = 0;
        if ((f = fopen(path, "r")) != NULL) {
            while (peek_n < 16 && fgets(line, sizeof line, f)) {
                char *plus = strchr(line, '+');
                peek_a[peek_n] = (uint32_t)strtoul(line, NULL, 16);
                peek_deref[peek_n] = plus != NULL;
                peek_off[peek_n] = plus ? (uint32_t)strtoul(plus + 1, NULL, 16) : 0;
                if (peek_a[peek_n])
                    peek_n++;
            }
            fclose(f);
        }
    }
    for (int i = 0; i < peek_n; i++) {
        uint32_t a = peek_a[i], v;
        if (peek_deref[i]) {
            uint32_t p = a < 0x04000000u ? MEM32(a) : 0;
            v = p >= 0x10000u && p < 0x04000000u - peek_off[i] ? MEM32(p + peek_off[i]) : 0xDEADDEADu;
        } else {
            v = a < 0x04000000u ? MEM32(a) : 0;
        }
        changed |= v != peek_v[i];
        peek_v[i] = v;
    }
    if (changed) {
        fprintf(stderr, "[peek] frame %u step %u flow %u:", frame, MEM32(STEP_COUNT), flow);
        for (int i = 0; i < peek_n; i++) {
            float fv;
            memcpy(&fv, &peek_v[i], 4);
            fprintf(stderr, " %08X=%08X(%g)", peek_a[i] + peek_off[i], peek_v[i], fv);
        }
        fprintf(stderr, "\n");
    }
}

/* ---- Detail distance -------------------------------------------------------------------------------------------
 * The game picks a model by an object's size on a 640x480 screen. Scenery: sub_001C6900 (cdecl: view, centre, radius)
 * returns that size (the view's 320 / tan(half the horizontal angle) x radius / distance, truncated); its only caller,
 * the instance drawer sub_001C69C0, draws nothing at 1 or less, then nothing under 16/17/23/32 (by flags and detail
 * level) and picks the model by the size. Cars: sub_0020BC50 and sub_00204D60 step down from the car's finest model
 * while its size (sub_00098370) is under the .rdata tables {120, 45, 20, 0} at 0x35EBA4 and {80, 40, 20, 0} at
 * 0x35EBB4; 18 at 0x35EBC4 is the same measure. NFSU2_DETAIL_DISTANCE (1 = the original, 2, 4, 6, 8) multiplies the
 * scenery size and divides the car values, so finer models hold that many times as far. Read every frame. */
#define CAR_LOD_TABLE 0x0035EBA4u
static const float k_car_lod[9] = {120.0f, 45.0f, 20.0f, 0.0f, 80.0f, 40.0f, 20.0f, 0.0f, 18.0f};
volatile float nfsu2_detail_distance = -1.0f;

static void detail_frame(void)
{
    static float applied = -1.0f;
    static int table_ok = -1;
    float k = nfsu2_detail_distance;

    if (k < 0.0f) {                                /* not set by the menu: the variable, else the original */
        k = nfsu2_detail_factor(getenv("NFSU2_DETAIL_DISTANCE"));
        nfsu2_detail_distance = k;
    }
    if (table_ok < 0) {
        table_ok = 1;
        for (int i = 0; i < 9; i++)
            table_ok &= MEMF(CAR_LOD_TABLE + 4u * (uint32_t)i) == k_car_lod[i];
        if (!table_ok)
            fprintf(stderr, "[detail] car tables not as expected: cars keep the original distances\n");
    }
    if (k != applied) {
        fprintf(stderr, "[detail] distance x%.0f%s\n", k, k == 1.0f ? " (original)" : "");
        if (table_ok)
            for (int i = 0; i < 9; i++)
                MEMF(CAR_LOD_TABLE + 4u * (uint32_t)i) = k_car_lod[i] / k;
        applied = k;
    }
    s_detail = k;
}

/* cdecl (object, centre, radius): the object's size on screen. The size is scaled by the factor; the [lod] line of
 * NFSU2_WATCH counts the sizes over 1 (drawn) and at 32 or more (past every cut-off), as computed and as scaled. */
void sub_001C6900(void)
{
    float k = s_detail;
    int raw;
    sub_001C6900_gen();
    raw = (int)eax;
    eax = (uint32_t)nfsu2_detail_size(raw, k);
    s_lod_count[0] += raw > 1;
    s_lod_count[1] += (int)eax > 1;
    s_lod_count[2] += raw >= 32;
    s_lod_count[3] += (int)eax >= 32;
}

/* ---- Picture shape ---------------------------------------------------------------------------------------------
 * The title draws real 16:9 when the kernel's video flags say widescreen: it reads XGetVideoFlags once, at device
 * creation (sub_000A2680: [0x3EA5DC], byte [0x406CD4], the D3D widescreen present flag), and then, every frame:
 *   - each view's projection (sub_000A33F0): vertical angle = horizontal angle x 0.5625 (widescreen) or 0.75;
 *   - the 2D pass (sub_000AE590): x scale 576 / 853 (widescreen) or 576 / 640; the loading screen (sub_001C1920)
 *     576/853 from [0x35CA44];
 *   - FEng packages built while byte [0x406CD4] is set (the race HUD screens, Chyron_IG.fng) have their side objects
 *     moved outward by 106.67 (sub_0013A3C0).
 * Here one value, xbox_video_aspect() (4:3, 16:9 or the screen's), read every frame, drives all of them: at 4:3 the
 * title's own 4:3 (widescreen bit off), at 16:9 its own 16:9 (bit on, nothing changed), in between the same rules with
 * the shape's own numbers (vertical ratio 1 / shape, 2D width 480 x shape, HUD shift 320 x (shape x 3/4 - 1)). */
static double s_aspect = 16.0 / 9.0;   /* this frame's shape */
static int s_wide;                     /* this frame: widescreen rules on */

static void hud_reshift(double a);

static int is_16_9(double a) { return fabs(a - 16.0 / 9.0) < 1e-6; }

static void picture_frame(void)
{
    static double said;
    static int boot_wide = -1;
    static uint32_t width_2d, scale_load;   /* the title's own 853 and 576/853 */
    double a = xbox_video_aspect();

    if (boot_wide < 0) {
        boot_wide = (MEM32(VIDEO_FLAGS) & 1u) != 0;
        width_2d = MEM32(WIDE_WIDTH_2D);
        scale_load = MEM32(WIDE_SCALE_LOAD);
    }
    if (!boot_wide)                    /* the device was made 4:3 (RECOMP_WIDESCREEN=0): leave the title alone */
        return;
    s_aspect = a;
    s_wide = a > 4.0 / 3.0 + 1e-6;
    MEM32(VIDEO_FLAGS) = s_wide ? MEM32(VIDEO_FLAGS) | 1u : MEM32(VIDEO_FLAGS) & ~1u;
    MEM8(WIDE_FENG) = (uint8_t)s_wide;
    if (is_16_9(a)) {
        MEM32(WIDE_WIDTH_2D) = width_2d;
        MEM32(WIDE_SCALE_LOAD) = scale_load;
    } else {
        MEMF(WIDE_WIDTH_2D) = (float)(480.0 * a);
        MEMF(WIDE_SCALE_LOAD) = (float)(576.0 / (480.0 * a));
    }
    if (a != said) {
        if (said != 0.0)
            hud_reshift(a);
        said = a;
        fprintf(stderr, "[picture] %.3f: %s\n", a, !s_wide ? "the title's 4:3" : is_16_9(a) ? "the title's 16:9"
                                                     : "the title's widescreen rules at this shape");
    }
}

/* Wide view (overlay row "Wide view", NFSU2_WIDE_VIEW: 0 the title's own widescreen, 1 Hor+, the default).
 * The title's own widescreen is Vert-: the 4:3 horizontal angle, less vertical. Hor+ keeps the title's 4:3 vertical
 * angle at every shape and a horizontal angle whose tangent grows by shape x 3/4.
 * The projection builder reads the camera's angle word ([[view+0x40]+0xC4], 65536 a turn) twice: at 0x000A34EC for
 * the horizontal angle (word x 1.1 for player views x 0.5) and at 0x000A351B for the vertical one (word x ratio x 0.5).
 * The word is widened for the first read and put back before the second, where the ratio is the title's 4:3 one; the
 * focal length used for detail (sub_000A33A0 at 0x000A35A5) reads the original word. Read on every projection. */
volatile int nfsu2_wide_view = 1;

static int hor_plus(void)
{
    static int said = -1;
    int on = nfsu2_wide_view != 0;
    if (on != said) {
        said = on;
        fprintf(stderr, "[picture] wide view: %s\n", on ? "Hor+ (the 4:3 vertical angle at every shape)"
                                                        : "the title's own (Vert-)");
    }
    return on;
}

static uint32_t s_hp_cam;              /* Hor+: the camera whose angle word is widened in this projection, or 0 */
static uint16_t s_hp_word;             /* its own word */

static int player_view(uint32_t type) { return type == 1 || type == 2 || (type >= 4 && type <= 7); }

/* The vertical angle's cosine, called from the projection builder (return 0x000A3518) after the title has stored its
 * vertical ratio at [ebp+0xC] (0.5625 or 0.75, x 0.5 split screen, x 1.21 player views; types 9 and 10 a fixed 0.6),
 * which it reads again at 0x000A3531. Between 16:9 and 4:3 the widescreen ratio is scaled to 1 / shape; under Hor+
 * it is the title's 4:3 ratio, worked out as the title does, and the camera's word is put back. */
void sub_0004B320(void)
{
    if (MEM32(esp) == 0x000A3518u && s_wide) {
        uint32_t view = MEM32(g_ebp + 8), type = view ? MEM32(view + 4) : 0;
        if (s_hp_cam) {
            float k = 0.75f;
            if (MEM32(0x003EA648u) == 3u)
                k *= MEMF(0x003408BCu);
            if (player_view(type))
                k *= MEMF(0x0034A978u);
            MEMF(g_ebp + 0xC) = k;
            MEM16(s_hp_cam + 0xC4) = s_hp_word;
            s_hp_cam = 0;
        } else if (!is_16_9(s_aspect) && type != 9 && type != 10) {
            MEMF(g_ebp + 0xC) = nfsu2_wide_ratio(MEMF(g_ebp + 0xC), s_aspect);
        }
    }
    sub_0004B320_gen();
}

/* thiscall (view, ...): the view's matrix block in ecx, projection at +0x40 (m00 +0x40, m11 +0x54). NFSU2_WATCH logs
 * each view type's m00 / m11 when they change (a proof tool for the shapes). */
void sub_000A33F0(void)
{
    static int watch = -1;
    static uint32_t seen[32][2];
    uint32_t m = ecx, view = MEM32(esp + 4), type, cam;

    if (watch < 0)
        watch = getenv("NFSU2_WATCH") != NULL;
    type = view ? MEM32(view + 4) : 99;
    cam = view ? MEM32(view + 0x40) : 0;
    s_hp_cam = 0;
    if (hor_plus() && s_wide && cam && type != 9 && type != 10) {
        double mult = player_view(type) ? 1.1f : 1.0;
        s_hp_word = MEM16(cam + 0xC4);
        MEM16(cam + 0xC4) = nfsu2_hor_plus_word(s_hp_word, mult, s_aspect);
        s_hp_cam = cam;
    }
    sub_000A33F0_gen();
    if (s_hp_cam) {                    /* not put back by the vertical read: put back here */
        MEM16(s_hp_cam + 0xC4) = s_hp_word;
        s_hp_cam = 0;
    }
    if (watch && type < 32 && (MEM32(m + 0x40) != seen[type][0] || MEM32(m + 0x54) != seen[type][1])) {
        seen[type][0] = MEM32(m + 0x40);
        seen[type][1] = MEM32(m + 0x54);
        fprintf(stderr, "[proj] view type %u: m00 %08X (%.6f) m11 %08X (%.6f), picture %.3f\n", type, seen[type][0],
                MEMF(m + 0x40), seen[type][1], MEMF(m + 0x54), s_aspect);
    }
}

/* The widescreen HUD shift. The title moves the side objects of a few FEng packages (HUD_SingleRace.fng,
 * Chyron_IG.fng, ...) once, when they are built: sub_0013A3C0 (cdecl, package name) walks the package's objects and
 * offsets each one's position track by -106.67 (left of the centre) or +106.67 (right) through sub_001243C0
 * (return 0x0013A4E9). Here the offset is this shape's 320 x (shape x 3/4 - 1) (the title's own 106.67 at 16:9), and
 * a package already on screen is moved again by the difference when the shape changes, so the Picture row is live. */
typedef struct { uint32_t name, pkg; float applied; } HudPackage;
static HudPackage s_hud[8];
static int s_hud_n;
static float s_hud_move;               /* the offset the running sub_0013A3C0 applies */

/* The loaded package of this name, or 0: sub_0013A230 (cdecl), the title's own lookup at the start of sub_0013A3C0. */
static uint32_t hud_package(uint32_t name)
{
    uint32_t arg = name;
    guest_call_cdecl(sub_0013A230, 1, &arg);
    return eax;
}

/* thiscall (track, vector, relative) on an FEng object. */
void sub_001243C0(void)
{
    if (MEM32(esp) == 0x0013A4E9u) {
        uint32_t v = MEM32(esp + 8);
        float x = MEMF(v), want = x < 0.0f ? -s_hud_move : s_hud_move;
        if (MEMF(v) != want)
            MEMF(v) = want;
    }
    sub_001243C0_gen();
}

static void hud_text(uint32_t name, char *text, int cap)
{
    int i = 0;
    for (; i < cap - 1 && name && MEM8(name + i); i++)
        text[i] = (char)MEM8(name + i);
    text[i] = 0;
}

/* cdecl (package name), called by the title while byte [0x406CD4] is set. */
void sub_0013A3C0(void)
{
    uint32_t name = MEM32(esp + 4), pkg = hud_package(name);
    char text[40];
    int i;

    s_hud_move = nfsu2_wide_shift(s_aspect);
    for (i = 0; i < s_hud_n && s_hud[i].name != name; i++)
        ;
    if (i < 8) {
        s_hud[i].name = name;
        s_hud[i].pkg = pkg;
        s_hud[i].applied = s_hud_move;
        s_hud_n += i == s_hud_n;
    }
    hud_text(name, text, sizeof text);
    fprintf(stderr, "[picture] HUD package %s: side objects moved out by %.2f\n", text, s_hud_move);
    sub_0013A3C0_gen();
}

/* A shape change: move the packages on screen by the difference. A package built again since (another address)
 * without the title's call was built at 4:3 and has no offset. */
static void hud_reshift(double a)
{
    float want = nfsu2_wide_shift(a);
    for (int i = 0; i < s_hud_n; i++) {
        uint32_t pkg = hud_package(s_hud[i].name), arg = s_hud[i].name;
        float applied = pkg == s_hud[i].pkg ? s_hud[i].applied : 0.0f;
        char text[40];
        if (!pkg || fabsf(want - applied) < 0.01f)
            continue;
        s_hud_move = want - applied;
        guest_call_cdecl(sub_0013A3C0_gen, 1, &arg);
        s_hud[i].pkg = pkg;
        s_hud[i].applied = want;
        hud_text(s_hud[i].name, text, sizeof text);
        fprintf(stderr, "[picture] HUD package %s on screen: moved by %.2f more (now %.2f)\n", text, s_hud_move, want);
    }
}

/* ---- frame and pad --------------------------------------------------------------------------------------------- */

/* cdecl, no arguments: one rendered frame. */
void sub_000AEA90(void)
{
    watch_frame();
    detail_frame();
    picture_frame();
    sub_000AEA90_gen();
}


/* ---- game clock: the step lock and its proof tools (nfsu2_steplock.c) ------------------------------------------ */

/* The game step (cdecl, the frame time in seconds at [esp+4]). The step lock gives the main loop's steps the Xbox's
 * frame time; NFSU2_STEP_LOCK=0 leaves the argument as measured. */
void sub_001890C0(void)
{
    uint32_t from = MEM32(esp);
    float dt = MEMF(esp + 4), use = nfsu2_steplock_dt(dt, from);

    if (use != dt)
        MEMF(esp + 4) = use;
    sub_001890C0_gen();
    nfsu2_steplock_after_step();
}

/* NFSU2_PAD_STEPS: the script replaces what the title reads, on its own thread. Then the settings menu's pause press. */
void sub_00337EEC(void)
{
    uint32_t state = MEM32(esp + 8);
    sub_00337EEC_gen();
    if (eax == 0) {
        nfsu2_steplock_pad_state(state);
        nfsu2_pause_pad_state(state);
    }
}

/* The caller's caller, for the probes: the return address in the caller's frame, when ebp holds a guest frame and
 * that word is a return address into the title's code (it follows a call rel32 or a call through a register or
 * memory); else 0. */
static uint32_t caller_ret(void)
{
    uint32_t f = g_ebp, r;
    if (f < 0x10000u || f >= 0x04000000u - 8)
        return 0;
    r = MEM32(f + 4);
    if (r < 0x00011006u || r >= 0x002E61E0u)
        return 0;
    if (MEM8(r - 5) == 0xE8 || MEM8(r - 2) == 0xFF || MEM8(r - 3) == 0xFF || MEM8(r - 6) == 0xFF)
        return r;
    return 0;
}

/* The title's CPU counter (sub_0004ADA0, no arguments, eax). In a race the reads that feed game state follow the
 * steps (the step clock); NFSU2_PROBE lists every reader. */
void sub_0004ADA0(void)
{
    uint32_t from = MEM32(esp);
    nfsu2_steplock_probe(2, from, caller_ret());
    sub_0004ADA0_gen();
    eax = nfsu2_steplock_clock(eax, from, esi);
}

/* A race starts: its opponents and grid are picked with the game's random numbers (sub_0010F660, called from the
 * race-mode starters sub_0014B1F0 ... sub_0014BF50). NFSU2_SEED seeds here. */
void sub_0014AED0(void)
{
    nfsu2_steplock_race_pick();
    sub_0014AED0_gen();
}

/* The race world setup (thiscall, from the load's stage 6 in sub_0018B840): the step lock's fixed point. */
void sub_001FA720(void)
{
    nfsu2_steplock_race_setup();
    sub_001FA720_gen();
}

void sub_0004D8A0(void) { nfsu2_steplock_probe(4, MEM32(esp), caller_ret()); sub_0004D8A0_gen(); }
void sub_0004F0F0(void) { nfsu2_steplock_probe(5, MEM32(esp), caller_ret()); sub_0004F0F0_gen(); }
void sub_002B1EA0(void) { nfsu2_steplock_probe(6, MEM32(esp), caller_ret()); sub_002B1EA0_gen(); }
void sub_001842F0(void) { nfsu2_steplock_probe(7, MEM32(esp), caller_ret()); sub_001842F0_gen(); }

/* NFSU2_PROBE: who draws random numbers in a race, and from which state ([0x38E094], or a state of its own). */
void sub_0004B150(void)
{
    uint32_t from = MEM32(esp);
    int own = nfsu2_steplock_draw_begin(from);
    nfsu2_steplock_probe(1, from, caller_ret());
    sub_0004B150_gen();
    if (own) nfsu2_steplock_draw_end();
}

void sub_0004B190(void)
{
    uint32_t from = MEM32(esp);
    int own = nfsu2_steplock_draw_begin(from);
    nfsu2_steplock_probe(1, from, caller_ret());
    sub_0004B190_gen();
    if (own) nfsu2_steplock_draw_end();
}
void sub_0004B0D0(void) { nfsu2_steplock_probe(3, MEM32(esp), MEM32(esp + 8)); sub_0004B0D0_gen(); }
void sub_0004B100(void) { nfsu2_steplock_probe(3, MEM32(esp), MEM32(esp + 8)); sub_0004B100_gen(); }

/* The random state is seeded once at boot from the CPU counter (+0x12345678). NFSU2_SEED (a proof tool) sets it
 * again when a race starts loading (nfsu2_steplock.c); here only the boot seed is logged. */
void sub_00189220(void)
{
    sub_00189220_gen();
    if (getenv("NFSU2_PROBE"))
        fprintf(stderr, "[probe] boot random state %08X\n", MEM32(0x0038E094u));
}


/* ==== Car reflections: the cube faces the title redraws each frame =============================================
 * The title keeps a schedule of 4 rows of 6 flags (count at 0x39CE18, rows of 24 bytes from 0x39CE20, static data)
 * and each rendered frame takes row (frame counter [0x3EA5E8] mod count): a face whose flag is set is redrawn this
 * frame, the others keep an older picture. The disc's rows redraw faces 1-3 every frame and faces 0, 4 and 5 every
 * other frame. "Every frame" (Settings > Car Reflections) sets every flag; the other choices put the disc's rows
 * back. Called from the options (nfsu2_options_game.c), after the XBE is in memory; the game thread reads the rows
 * once per frame, so a change shows from the next frame. */
#define REFL_ROW_COUNT 0x0039CE18u
#define REFL_ROWS      0x0039CE20u
#define REFL_ROWS_MAX  16

void nfsu2_refl_faces_every_frame(int on)
{
    static uint32_t disc[REFL_ROWS_MAX * 6];
    static uint32_t rows = 0xFFFFFFFFu;
    if (rows == 0xFFFFFFFFu) {                       /* first call: keep the disc's rows */
        rows = MEM32(REFL_ROW_COUNT);
        if (rows > REFL_ROWS_MAX)
            rows = 0;
        for (uint32_t i = 0; i < rows * 6; i++)
            disc[i] = MEM32(REFL_ROWS + 4 * i);
    }
    for (uint32_t i = 0; i < rows * 6; i++)
        MEM32(REFL_ROWS + 4 * i) = on ? 1u : disc[i];
}
