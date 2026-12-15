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
extern void sub_001890C0_gen(void);   /* game step from the frame time */
extern void sub_00337EEC_gen(void);   /* XInputGetState(handle, state), stdcall */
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
