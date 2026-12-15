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
/* None yet (migration step T2): the NFSU2 overrides are written from the fact sheets in step T5. */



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
