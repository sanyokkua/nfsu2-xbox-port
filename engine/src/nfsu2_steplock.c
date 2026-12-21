/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * The game clock: the Xbox step lock and its proof tools (off unless their variable is set).
 * docs/research/step-lock-30.md has the study, docs/research/step-lock-60.md the 60 fps groundwork.
 *
 * The title's step (sub_001890C0) turns a frame time in seconds into a step of whole 1/3600 s ticks, carrying the
 * rounding remainder (measured against the 1/4000 s game clock) into the next step. The main loop (sub_0018A8C0)
 * measures that frame time with the CPU counter over one whole loop iteration, so on the Mac it follows the host.
 *
 * Modes (read at start; the settings menu can switch 30 <-> 60 between races, see adopt_mode):
 *   30 (default)           every main-loop step gets the Xbox's frame time: the title's flip interval in NTSC
 *                          vblanks, 2 in a race = 1001/30000 s, 1 in the front end = 1001/60000 s. Flips are paced to
 *                          the vblanks the steps owe (nfsu2_lock_flip). The title's own arithmetic turns that into
 *                          120/121 ticks in a race, exactly as on a console that never misses a frame.
 *   60 (NFSU2_FPS60=1, or NFSU2_STEP_LOCK=60)  research: every step 1 NTSC vblank, flipped every vblank. The title's
 *                          floor makes every step 60 ticks. Changes the game (docs/research/step-lock-60.md).
 *   NFSU2_STEP_LOCK=0      test switch: the title's own wall-clock frame time and flip interval.
 * Steps of the loading ticker (sub_0018A6A0, a vblank-counted step while the title waits for a load) keep their
 * frame time: they are vblank-based on the Xbox too.
 *
 * Proof tools:
 *   NFSU2_STEP_LOG=<file>  one line per step: step index, caller, flow, race step, the frame time the title got, its
 *                          ticks, step and clocks, the random state and every racer; after '|' the parts that depend
 *                          on the host (vblank count, wall time). Compare runs with: cut -d'|' -f1
 *   NFSU2_PAD_STEPS=<script>  pad 1 input by race step: "step:buttons:steps,...", buttons as RECOMP_PAD_SCRIPT's. In a
 *                          race it replaces what XInputGetState returns, on the game's thread.
 *   NFSU2_PAD_RECORD=<file>  write pad 1 as the title reads it, one line each time it changes: game step, race step
 *                          (-1 outside a race), then the 18 bytes of XINPUT_GAMEPAD in hex. For replaying a person's
 *                          drive in tests.
 *   NFSU2_PAD_REPLAY=<file>  play such a file back instead of the pad: outside a race by game step, in a race by race
 *                          step (exact under the step lock).
 *   NFSU2_SEED=<hex>       the random state [0x38E094] set to this value when a race starts loading (proof tool).
 *   NFSU2_PROBE=1          print each call site that draws random numbers or reads a clock in a race (first time,
 *                          with the race step and whether it is the step's thread).
 *   NFSU2_STALL=<r>:<ms>   sleep that long after race step r (a deterministic host hitch, for proofs).
 *   NFSU2_MEMDUMP=<dir>:<step>,<step>...  guest RAM at those race steps, for finding state (diagnostic).
 *   NFSU2_FLIP_STATS=1     every 600 flips: the flip interval in vblanks (histogram) and in wall ms (p50/p95/max).
 *   NFSU2_SHOTS=<stem>:<step>,<step>...  the picture of those race steps as <stem>_r<step>.bmp (the renderer writes it
 *                          at the next flip, with the RECOMP_GL_DUMP_SURF targets), for before/after comparisons.
 *   NFSU2_FREEZE=<r>       freeze and tweak, for render bugs: stop the game before the step after race step r (the
 *                          picture NFSU2_SHOTS's r shows; use with NFSU2_PAD_REPLAY to get there) and redraw the last
 *                          frame the GPU received every 1/60 s (the executor replays its methods, without fences, traps
 *                          and flip counters), so draw controls show at once.
 *   NFSU2_DEBUG_CTL=<file> the control file, read again whenever it changes (also while running). One key=value a line:
 *                          renderer: hide=, only=, pick= <draw indices, a-b ranges>; match=shp:<stage word hex>;
 *                          view=final|v0|v1|t0|t1|t2|t3|fog|a|white (that input instead of the combiner's result);
 *                          blend=, ztest=, zwrite=, fog= <0|1>; vconst=<idx>:x,y,z,w; dump=<file> (the next frame's
 *                          draw list: index, prim, counts, stage word, vp slot, targets, blend, depth, fog, textures,
 *                          attribute pointers; consts=<idx list> adds those vertex constants). view and the
 *                          overrides act on the picked or matched draws, else all.
 *                          once per change: poke=<guest addr hex>:<bytes hex>; shot=<stem> (<stem>.bmp); step=1 (one
 *                          step, then hold again); run=1 (go on). Draw indices count from 0 in each frame.
 *
 * The hooks (nfsu2_hooks.c) call in from the game thread (step, flip, pad, clock reads) and the vblank handler. */
#include "nfsu2_game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/stat.h>

#include <xbox/xboxrecomp.h>

#define G32(va) (*(volatile uint32_t *)((uint8_t *)xbox_GetMemoryOffset() + (uint32_t)(va)))
#define GF(va)  (*(volatile float *)((uint8_t *)xbox_GetMemoryOffset() + (uint32_t)(va)))

/* ---- guest addresses (see docs/research/step-lock-30.md) ------------------------------------------------------ */
#define FLOW_STATE      0x00428E34u   /* 3 front end, 4/5 loading a race, 6 racing, 7 leaving it */
#define STEP_PLAYBACK   0x00428948u   /* != 0: steps come from a recorded stream, not the frame time */
#define STEP_TICKS      0x004289B4u   /* step, 1/3600 s */
#define STEP_SECONDS    0x00428A0Cu   /* step, seconds (float) */
#define STEP_COUNT      0x004289C0u
#define GAME_CLOCK      0x00428A20u   /* 1/4000 s */
#define CLOCK_60HZ      0x003A4C58u
#define STEP_CARRY      0x004289BCu   /* float: what the last step's rounding left over */
#define STEP_ACC_60HZ   0x004289B8u   /* float: sub_00184150's remainder below 1/60 s */
#define STEP_FLOOR      0x00428EE8u   /* float: the shortest step, seconds */
#define RANDOM_STATE    0x0038E094u   /* the game's random numbers (sub_0004B150, sub_0004B190) */
#define TITLE_VBLANKS   0x004289ACu   /* the title's vblank count (sub_00098E20) */
#define COUNTER_SHIFT   0x003E434Cu   /* sub_0004ADA0's counter = CPU counter >> this */
#define COUNTER_MS      0x003E3EB0u   /* float: ms per CPU count */
#define RET_MAIN_LOOP   0x0018A9F0u   /* sub_001890C0 called by the main loop sub_0018A8C0 */
#define RET_LOAD_TICKER 0x0018A735u   /* ... by the loading ticker sub_0018A6A0 */

static int  s_init, s_lock, s_mult = 1, s_forced;
static uint32_t s_sound_state = 0x5EED5EEDu, s_saved_state;   /* the sound code's random state (below) */
static uint32_t s_clock_reads;           /* this step's step-clock reads */
static uint32_t s_clock_vblanks;         /* NTSC vblanks of main-loop steps since the race setup */
#define SOUND_SLOTS 512
static uint32_t s_sound_obj[SOUND_SLOTS], s_sound_last[SOUND_SLOTS];   /* sub_0006D910: object -> step clock */
static void s_clock_vblanks_reset(void)
{
    s_clock_vblanks = 0;
    s_clock_reads = 0;
    memset(s_sound_obj, 0, sizeof s_sound_obj);
}
volatile int nfsu2_fps60_want = -1;   /* the settings menu: 0 = 30 fps, 1 = the 60 fps tweak; -1 = not set */
static FILE *s_log;
static Nfsu2Lock s_pace;
static int  s_title_xvb = 1;          /* the title's last flip interval, in NTSC (Xbox) vblanks */
static volatile long long s_vblanks;  /* vblank handler calls */
static unsigned long long s_steps;
static long s_race_step = -1;         /* main-loop steps since the race started (flow 6); -1 outside a race */
static float s_dt_in, s_dt_used;
static uint32_t s_from;               /* this step's caller */
static int  s_vclock;                 /* the step clock (on with the lock; NFSU2_STEP_CLOCK=0: off) */
static pthread_t s_main;
static int s_main_set;

static void init(void)
{
    const char *v;
    if (s_init)
        return;
    s_init = 1;
    nfsu2_lock_reset(&s_pace);
    v = getenv("NFSU2_FPS60");
    s_lock = v && *v == '1' ? 60 : 30;
    if ((v = getenv("NFSU2_STEP_LOCK")) && *v) {
        s_lock = atoi(v) == 60 ? 60 : atoi(v) == 30 ? 30 : 0;
        s_forced = 1;
    }
    v = getenv("NFSU2_STEP_CLOCK");
    s_vclock = s_lock && !(v && *v == '0');
    v = getenv("RECOMP_VBLANK_HZ");
    s_mult = v && atoi(v) == 120 ? 2 : 1;
    fprintf(stderr, "[steplock] %s; step clock %s\n",
            s_lock == 30 ? "Xbox step lock: the title's flip interval in NTSC vblanks (race 1001/30000 s, 30 fps)"
            : s_lock == 60 ? "60 fps research mode: every step 1 NTSC vblank, flipped every vblank (changes the game)"
            : "off (NFSU2_STEP_LOCK=0): the title's wall-clock frame time",
            s_vclock ? "on" : "off");
    if ((v = getenv("NFSU2_STEP_LOG")) && *v) {
        s_log = fopen(v, "w");
        fprintf(stderr, s_log ? "[steplock] step log: %s\n" : "[steplock] cannot write %s\n", v);
    }
}

/* The 60 fps row, changed in the settings menu: taken only outside a race, so a race never changes its step size
 * half way. The timing state starts again, as at boot. A forced mode (NFSU2_STEP_LOCK) is left alone. */
static void adopt_mode(void)
{
    int want = nfsu2_fps60_want, lock;
    if (want < 0 || s_forced || !s_lock || s_race_step >= 0)
        return;
    lock = want ? 60 : 30;
    if (lock == s_lock)
        return;
    s_lock = lock;
    nfsu2_lock_reset(&s_pace);
    fprintf(stderr, "[steplock] settings: %s from now on\n",
            lock == 60 ? "60 fps (changes the game)" : "Xbox step lock, 30 fps in races");
}

int nfsu2_steplock_on(void)
{
    init();
    return s_lock;
}

void nfsu2_steplock_vblank(void)
{
    __atomic_add_fetch(&s_vblanks, 1, __ATOMIC_RELAXED);
}

static long long vblanks(void)
{
    return __atomic_load_n(&s_vblanks, __ATOMIC_RELAXED);
}

/* NTSC vblanks one step lasts: the title's flip interval, or 1 in the 60 fps mode. While a scripted camera sequence
 * plays (the race intro) the title raises its step floor to 1/30 s (sub_00044FC0), so a 1-vblank step would still be
 * 120 ticks and the sequence would run at twice its speed: the 60 fps mode keeps 2 vblanks there. */
static int step_vblanks(void)
{
    if (s_lock == 60)
        return GF(STEP_FLOOR) > 0.025f ? 2 : 1;
    return s_title_xvb;
}

/* ---- the race's fixed point ------------------------------------------------------------------------------------
 * The race world is set up once per race, in the load's stage 6 (sub_0018B840 -> sub_001FA720, which places the cars
 * and the traffic and draws their random numbers). Everything before it depends on the host: the boot seed and the
 * front end's draws, the sound code's draws during the load, the game clock's value (the front end's length), and the
 * number of load steps. From this point on the step clock serves the counter reads that feed the race, and with
 * NFSU2_SEED (a proof tool) the race starts from a known state (the random state is also set when the race's
 * opponents and grid are picked, sub_0014AED0, at the end of the front end):
 *   - the random state [0x38E094] = the seed, the game clock [0x428A20] and the 60 Hz counter [0x3A4C58] = fixed
 *     values, the step carry and the 60 Hz remainder = 0;
 *   - the first main-loop step after the setup waits NFSU2_LOAD_WAIT ms (default 3000) so that the rest of the load
 *     (stage 6 waits for streaming) finishes in the same number of steps on every run.
 * Without NFSU2_SEED the title keeps its own values (on an Xbox they depend on the session as well). */
#define FIXED_CLOCK  0x00100000u     /* 262 s in 1/4000 s */
#define FIXED_C60    0x00004000u
static int s_fixed;                   /* the race world is set up (until the flow leaves 5/6) */
static long s_fixed_step = -1;        /* main-loop steps since the setup */
static int s_proof = -1;              /* NFSU2_SEED set */
static uint32_t s_seed;

static int proof(void)
{
    if (s_proof < 0)
        s_proof = nfsu2_steplock_seed(&s_seed);
    return s_proof;
}

void nfsu2_steplock_race_pick(void)
{
    init();
    if (proof()) {
        fprintf(stderr, "[steplock] race start: random state %08X -> %08X (NFSU2_SEED)\n", G32(RANDOM_STATE), s_seed);
        G32(RANDOM_STATE) = s_seed;
        s_sound_state = s_seed ^ 0x5EED5EEDu;
    }
}

void nfsu2_steplock_race_setup(void)
{
    init();
    s_fixed = 1;
    s_fixed_step = 0;
    s_clock_vblanks_reset();
    if (proof()) {
        fprintf(stderr, "[steplock] race setup: random state %08X -> %08X, game clock %u -> %u, 60 Hz %u -> %u "
                "(NFSU2_SEED)\n", G32(RANDOM_STATE), s_seed, G32(GAME_CLOCK), FIXED_CLOCK, G32(CLOCK_60HZ), FIXED_C60);
        G32(RANDOM_STATE) = s_seed;
        s_sound_state = s_seed ^ 0x5EED5EEDu;
        G32(GAME_CLOCK) = FIXED_CLOCK;
        G32(CLOCK_60HZ) = FIXED_C60;
        G32(STEP_CARRY) = 0;
        G32(STEP_ACC_60HZ) = 0;
    } else {
        fprintf(stderr, "[steplock] race setup at game clock %u\n", G32(GAME_CLOCK));
    }
}

/* Presentation code draws from the game's random state too, a host-dependent number of times:
 *   - the sound code (0x66000-0x95FFF: the EA sound and music library and the game's sound objects): engine and effect
 *     variations, the music shuffle. Its draws follow the sound hardware and the music stream, which run on their own
 *     clocks (on an Xbox as well);
 *   - a car-render particle emitter, sub_00203150 (called by the renderer, sub_000ADF60 -> sub_0020A570): its spawn
 *     draws (0x20324E, 0x20325B) differed between runs from about race step 4040 (cause not found).
 * They shift the sequence the race's cars and traffic get. NFSU2_SOUND_RNG=1 (on with NFSU2_SEED) gives them a state of
 * their own; every other draw keeps [0x38E094]. Same generator, same distribution. */
static int s_sound_rng = -1;

int nfsu2_steplock_draw_begin(uint32_t ret)
{
    if (s_sound_rng < 0) {
        const char *v = getenv("NFSU2_SOUND_RNG");
        s_sound_rng = v ? atoi(v) != 0 : proof();
        if (s_sound_rng)
            fprintf(stderr, "[steplock] the sound code draws from a random state of its own (NFSU2_SOUND_RNG)\n");
    }
    if (!s_sound_rng || !((ret >= 0x00066000u && ret < 0x00096000u) || ret == 0x0020324Eu || ret == 0x0020325Bu))
        return 0;
    s_saved_state = G32(RANDOM_STATE);
    G32(RANDOM_STATE) = s_sound_state;
    return 1;
}

void nfsu2_steplock_draw_end(void)
{
    s_sound_state = G32(RANDOM_STATE);
    G32(RANDOM_STATE) = s_saved_state;
}

static void load_wait(void)
{
    static long ms = -1;
    if (ms < 0) {
        const char *v = getenv("NFSU2_LOAD_WAIT");
        ms = v ? atol(v) : 3000;
    }
    if (ms > 0) {
        fprintf(stderr, "[steplock] waiting %ld ms for the load to finish (NFSU2_SEED)\n", ms);
        usleep((useconds_t)(ms * 1000));
    }
}

/* Before the title's step: the frame time it is about to use. Returns what it should use instead. */
float nfsu2_steplock_dt(float measured, uint32_t from)
{
    uint32_t flow;
    init();
    adopt_mode();
    s_dt_in = measured;
    s_dt_used = measured;
    s_from = from;
    flow = G32(FLOW_STATE);
    if (flow != 5 && flow != 6) {
        s_fixed = 0;
        s_fixed_step = -1;
    }
    if (from != RET_MAIN_LOOP)
        return measured;
    if (s_fixed && s_fixed_step == 0 && proof())
        load_wait();
    if (!s_main_set) { s_main = pthread_self(); s_main_set = 1; }
    if (s_lock && !G32(STEP_PLAYBACK)) {
        /* The title carries the rounding remainder of every step into the next. Entering a race it holds whatever
         * the front end and the loads left, so the race's tick pattern would start in a different phase each time.
         * Start every race from zero, as a console that booted into it would. */
        if (s_race_step < 0 && flow == 6) {
            G32(STEP_CARRY) = 0;
            G32(STEP_ACC_60HZ) = 0;
        }
        nfsu2_lock_step(&s_pace, vblanks(), step_vblanks() * s_mult);
        s_dt_used = nfsu2_lock_dt(step_vblanks());
    }
    return s_dt_used;
}

/* NFSU2_FLIP_STATS=1: per 600 Presents, how many vblanks and wall ms lay between them (in a race and out). */
static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

static void flip_stats(void)
{
    enum { N = 600 };
    static int on = -1, n;
    static long long last_vb = -1;
    static double last_ms, ms[N];
    static unsigned hist[6];
    struct timespec ts;
    double now;
    long long vb = vblanks();
    if (on < 0) { const char *v = getenv("NFSU2_FLIP_STATS"); on = v && *v == '1'; }
    if (!on)
        return;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    now = ts.tv_sec * 1e3 + ts.tv_nsec * 1e-6;
    if (last_vb >= 0) {
        long long d = vb - last_vb;
        hist[d < 0 ? 0 : d > 5 ? 5 : d]++;
        ms[n++] = now - last_ms;
    }
    last_vb = vb;
    last_ms = now;
    if (n == N) {
        qsort(ms, N, sizeof ms[0], cmp_double);
        fprintf(stderr, "[flips] %s: vblanks between Presents 0:%u 1:%u 2:%u 3:%u 4:%u 5+:%u; wall ms p50 %.2f p95 %.2f "
                "max %.2f\n", G32(FLOW_STATE) == 6 ? "race" : "front end", hist[0], hist[1], hist[2], hist[3], hist[4],
                hist[5], ms[N / 2], ms[N * 95 / 100], ms[N - 1]);
        n = 0;
        memset(hist, 0, sizeof hist);
    }
}

/* A Present with the title's interval field (1/2/3 = 1/2/4 vblanks). Returns the field to flip with. */
unsigned nfsu2_steplock_flip(unsigned field)
{
    int title = nfsu2_interval_vblanks((int)field);
    unsigned long late = s_pace.late;
    long long dropped = s_pace.dropped;
    int v;

    if (title != s_title_xvb) {
        static int said;
        if (said++ < 40)
            fprintf(stderr, "[steplock] title's flip interval %d -> %d vblank(s) at step %llu (flow %u)\n",
                    s_title_xvb, title, s_steps, G32(FLOW_STATE));
    }
    s_title_xvb = title;
    flip_stats();
    v = nfsu2_lock_flip(&s_pace, vblanks(), step_vblanks() * s_mult);
    if (s_pace.dropped != dropped)
        fprintf(stderr, "[steplock] %lld vblank(s) behind at step %llu: given up (total %lld)\n",
                s_pace.dropped - dropped, s_steps, s_pace.dropped);
    else if (s_pace.late != late && (s_pace.late & (s_pace.late - 1)) == 0)
        fprintf(stderr, "[steplock] catching up: %u short flip(s) so far\n", s_pace.late);
    return (unsigned)nfsu2_interval_field(v);
}

/* ---- the step clock ------------------------------------------------------------------------------------------- */


/* The reads of the title's counter (sub_0004ADA0, by return address) that feed race state follow the steps from the
 * race setup on, on the step thread. Every other read keeps the real counter: profiling, dead reads, streaming, the
 * main loop's own frame time (the lock replaces it) and a time budget (sub_00035990) that would never run out on a
 * counter that moves one count per read. docs/research/step-lock-30.md, section 3.
 *   0x1BA1C7  sub_001BA170 (a collision support search): visit tag = rand(0xFFFF) + counter, low 16 bits. Gets a fixed
 *             base + the steps' vblanks + the read's index in the step.
 *   0x6D940   sub_0006D910 (a car's sound object): ms since its last update -> +0x17C, which drives timers that end in
 *             draws on the game's random state (sub_0006B0A0). Gets the object's stamp (+0x180, the read at 0x6D958)
 *             + the step clock's advance since the object's last update, so the difference is in step time. */
static uint32_t per_vblank(void)
{
    /* counts of sub_0004ADA0 per NTSC vblank: (1001/60 ms) / (ms per count x 2^shift) */
    double ms = (double)GF(COUNTER_MS) * (double)(1u << (G32(COUNTER_SHIFT) & 31));
    return ms > 0 ? (uint32_t)(1001.0 / 60.0 / ms + 0.5) : 0;
}

static uint32_t sound_since(uint32_t obj, uint32_t now)
{
    uint32_t h = (obj >> 4) % SOUND_SLOTS, i, d;
    for (i = 0; i < SOUND_SLOTS; i++, h = (h + 1) % SOUND_SLOTS)
        if (s_sound_obj[h] == obj || s_sound_obj[h] == 0)
            break;
    if (i == SOUND_SLOTS)
        return (uint32_t)step_vblanks() * per_vblank();
    if (s_sound_obj[h] == 0) {
        /* first update since the setup: one step */
        s_sound_obj[h] = obj;
        d = (uint32_t)step_vblanks() * per_vblank();
    } else {
        d = now - s_sound_last[h];
    }
    s_sound_last[h] = now;
    return d;
}

uint32_t nfsu2_steplock_clock(uint32_t real, uint32_t from, uint32_t obj)
{
    uint32_t now;
    if (!s_vclock || !s_fixed || !s_main_set || !pthread_equal(pthread_self(), s_main))
        return real;
    now = s_clock_vblanks * per_vblank();
    if (from == 0x001BA1C7u)
        return 0x10000000u + now + s_clock_reads++;
    if (from == 0x0006D940u && obj >= 0x10000u)
        return G32(obj + 0x180u) + sound_since(obj, now);
    return real;
}

/* ---- proof tools ---------------------------------------------------------------------------------------------- */

static void memdump(void)
{
    static char dir[512];
    static long at[32];
    static int n = -1;
    int i;
    if (n < 0) {
        const char *v = getenv("NFSU2_MEMDUMP"), *c;
        n = 0;
        if (v && (c = strchr(v, ':')) && (size_t)(c - v) < sizeof dir) {
            memcpy(dir, v, (size_t)(c - v));
            for (c++; *c && n < 32; ) {
                char *e;
                at[n++] = strtol(c, &e, 10);
                c = *e == ',' ? e + 1 : e + strlen(e);
            }
        }
    }
    for (i = 0; i < n; i++)
        if (at[i] == s_race_step) {
            char path[600];
            FILE *f;
            snprintf(path, sizeof path, "%s/ram_%06ld.bin", dir, s_race_step);
            if ((f = fopen(path, "wb"))) {
                fwrite((uint8_t *)xbox_GetMemoryOffset() + 0x10000, 1, 64u * 1024 * 1024 - 0x10000, f);
                fclose(f);
                fprintf(stderr, "[steplock] RAM at race step %ld -> %s\n", s_race_step, path);
            }
            /* the physical mirror, where contiguous allocations live (0x80000000 + physical) */
            snprintf(path, sizeof path, "%s/phys_%06ld.bin", dir, s_race_step);
            if ((f = fopen(path, "wb"))) {
                fwrite((uint8_t *)xbox_GetMemoryOffset() + 0x80000000u, 1, 64u * 1024 * 1024, f);
                fclose(f);
            }
        }
}

int nfsu2_steplock_seed(uint32_t *seed)
{
    const char *v = getenv("NFSU2_SEED");
    if (!v || !*v)
        return 0;
    *seed = (uint32_t)strtoul(v, NULL, 16);
    fprintf(stderr, "[steplock] random seed %08X (NFSU2_SEED)\n", *seed);
    return 1;
}

/* NFSU2_PROBE: kinds 1 random draw (global state), 3 random draw (own state; ret2 = the state's address), 2 counter
 * read (sub_0004ADA0), 4 ms since a stamp (sub_0004D8A0), 5 profiling ms (sub_0004F0F0), 6 GetTickCount, 7 seconds
 * since boot from the vblank count (sub_001842F0). */
#define PROBE_MAX 2048
#define DRAW_MAX 64
static uint32_t s_draw[DRAW_MAX];   /* this step's random draws (caller; top bit: another thread) */
static int s_ndraw;
void nfsu2_steplock_probe(int kind, uint32_t ret, uint32_t ret2)
{
    static const char *const names[] = { "?", "random draw", "counter read", "random draw (own state)",
                                         "ms since stamp", "profiling ms", "GetTickCount", "vblank time" };
    static struct { int kind, main; uint32_t ret, ret2; } seen[PROBE_MAX];
    static int n, on = -1;
    static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    int i, main;
    if (on < 0) { const char *v = getenv("NFSU2_PROBE"); on = v ? atoi(v) : 0; }
    /* 1: in a race and its load (flows 4-6); 2: everywhere */
    if (!on || !s_main_set || (on == 1 && s_race_step < 0 && G32(FLOW_STATE) != 4 && G32(FLOW_STATE) != 5))
        return;
    main = pthread_equal(pthread_self(), s_main);
    pthread_mutex_lock(&mu);
    if ((kind == 1 || kind == 3) && s_ndraw < DRAW_MAX)
        s_draw[s_ndraw++] = main ? ret2 : (ret2 | 0x80000000u);
    for (i = 0; i < n; i++)
        if (seen[i].kind == kind && seen[i].ret == ret && seen[i].ret2 == ret2 && seen[i].main == main)
            break;
    if (i == n && n < PROBE_MAX) {
        seen[n].kind = kind; seen[n].ret = ret; seen[n].ret2 = ret2; seen[n].main = main; n++;
        fprintf(stderr, "[probe] %s from %08x/%08x %s thread, first at race step %ld (flow %u)\n",
                kind >= 1 && kind <= 7 ? names[kind] : names[0], ret, ret2, main ? "step" : "OTHER", s_race_step,
                G32(FLOW_STATE));
    }
    pthread_mutex_unlock(&mu);
}

long nfsu2_steplock_race_step(void)
{
    return s_race_step;
}

unsigned long long nfsu2_steplock_steps(void)
{
    return s_steps;
}

/* The renderer's picture request (mtl_render.m); nothing without a renderer that writes pictures. */
__attribute__((weak)) void nv2a_mtl_shot(const char *stem) { (void)stem; }

static void shots(void)
{
    static char stem[480];
    static long at[64];
    static int n = -1;
    if (n < 0) {
        const char *v = getenv("NFSU2_SHOTS"), *c;
        n = 0;
        if (v && (c = strchr(v, ':')) && (size_t)(c - v) < sizeof stem) {
            memcpy(stem, v, (size_t)(c - v));
            for (c++; *c && n < 64; ) {
                char *e;
                at[n++] = strtol(c, &e, 10);
                c = *e == ',' ? e + 1 : e + strlen(e);
            }
        }
    }
    for (int i = 0; i < n; i++)
        if (at[i] == s_race_step) {
            char path[512];
            snprintf(path, sizeof path, "%s_r%05ld", stem, s_race_step);
            nv2a_mtl_shot(path);
        }
}

/* ---- freeze and tweak (tests only) ---------------------------------------------------------------------------- */

/* The executor's frame replay and the renderer's draw controls (nv2a_backend.h, mtl_renderer.h). */
extern void nv2a_pb_freeze_record(int on);
extern void nv2a_pb_freeze_hold(int on);
__attribute__((weak)) void nv2a_mtl_debug_ctl(const char *text) { (void)text; }

/* The control file, read again when it changes: its draw controls go to the renderer; poke, shot, step and run act
 * once per change. Returns 1 for step, 2 for run, else 0. */
static int ctl_poll(void)
{
    static const char *path;
    static struct timespec seen;
    static int init;
    struct stat st;
    char *text, *line;
    FILE *f;
    long n;
    int act = 0;

    if (!init) {
        init = 1;
        path = getenv("NFSU2_DEBUG_CTL");
    }
    if (!path || !*path || stat(path, &st) != 0
        || (st.st_mtimespec.tv_sec == seen.tv_sec && st.st_mtimespec.tv_nsec == seen.tv_nsec))
        return 0;
    seen = st.st_mtimespec;
    if (!(f = fopen(path, "rb")))
        return 0;
    text = malloc(65537);
    n = text ? (long)fread(text, 1, 65536, f) : 0;
    fclose(f);
    if (!text)
        return 0;
    text[n] = 0;
    nv2a_mtl_debug_ctl(text);
    for (line = text; line && *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : NULL) {
        unsigned addr;
        char arg[512];
        if (sscanf(line, "poke=%x:%511[0-9a-fA-F]", &addr, arg) == 2) {
            for (size_t k = 0; arg[k] && arg[k + 1]; k += 2) {
                unsigned b;
                sscanf(arg + k, "%2x", &b);
                *((volatile uint8_t *)xbox_GetMemoryOffset() + addr + k / 2) = (uint8_t)b;
            }
            fprintf(stderr, "[freeze] poke %08X: %s\n", addr, arg);
        } else if (sscanf(line, "shot=%511[^\n]", arg) == 1) {
            nv2a_mtl_shot(arg);
        } else if (!strncmp(line, "step=1", 6)) {
            act = 1;
        } else if (!strncmp(line, "run=1", 5)) {
            act = 2;
        }
    }
    free(text);
    fprintf(stderr, "[freeze] control file read (race step %ld)\n", s_race_step);
    return act;
}

/* NFSU2_FREEZE=<r>: hold the game before the step after race step r, so the picture is that of NFSU2_SHOTS's r,
 * and let the executor redraw it until the control file says step=1 (one more step, then hold) or run=1. */
static void freeze(void)
{
    static long at = -2;
    if (at == -2) {
        const char *v = getenv("NFSU2_FREEZE");
        at = v && *v ? strtol(v, NULL, 10) : -1;
        if (at >= 0)
            nv2a_pb_freeze_record(1);
    }
    if (at < 0 || s_race_step != at + 1) {
        ctl_poll();
        return;
    }
    fprintf(stderr, "[freeze] held after race step %ld\n", at);
    nv2a_pb_freeze_hold(1);
    for (;;) {
        int act = ctl_poll();
        if (act) {
            at = act == 1 ? s_race_step : -1;
            break;
        }
        usleep(20000);
    }
    nv2a_pb_freeze_hold(0);
    fprintf(stderr, "[freeze] %s\n", at >= 0 ? "one step" : "running");
}

static void stall(void)
{
    static long at = -2, ms;
    if (at == -2) {
        const char *v = getenv("NFSU2_STALL");
        at = -1;
        if (v && sscanf(v, "%ld:%ld", &at, &ms) != 2) at = -1;
    }
    if (at >= 0 && s_race_step == at) {
        fprintf(stderr, "[steplock] stall %ld ms after race step %ld\n", ms, at);
        usleep((useconds_t)(ms * 1000));
    }
}

static int guest_ptr(uint32_t v)
{
    return (v >= 0x10000u && v < 0x04000000u) || (v >= 0x80000000u && v < 0x84000000u);
}

/* Every car's rigid body (racers and traffic): a table of 16 body pointers at 0x456048, found by diffing RAM at two
 * race steps with the throttle held. Body +0x50 position, +0x60 a second point, +0x70 velocity (m/s), +0x80 angular
 * velocity, +0x90 orientation rows. Logged in table order (stable within a run). */
#define BODY_TABLE 0x00456048u
#define BODY_SLOTS 16
static int racers(uint32_t *out, int max)
{
    int n = 0, i;
    for (i = 0; i < BODY_SLOTS && n < max; i++) {
        uint32_t b = G32(BODY_TABLE + 4u * (uint32_t)i);
        if (guest_ptr(b))
            out[n++] = b + 0x50;
    }
    return n;
}

/* After the title's step. The line holds the state the previous loop iteration left (the world moves later in the
 * loop), tagged with this step's numbers. */
void nfsu2_steplock_after_step(void)
{
    struct timespec ts;
    uint32_t cars[16];
    int n, i;

    init();
    s_steps++;
    if (s_from == RET_MAIN_LOOP) {
        s_clock_reads = 0;
        s_clock_vblanks += (uint32_t)step_vblanks();
        if (s_fixed_step >= 0)
            s_fixed_step++;
        if (G32(FLOW_STATE) == 6)
            s_race_step++;
        else
            s_race_step = -1;
        if (s_race_step >= 0) {
            memdump();
            shots();
            stall();
            freeze();
            nfsu2_overlay_test_step(s_race_step);
        }
    }
    if (!s_log)
        return;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    fprintf(s_log, "%llu %c f%u r%ld in=%.6f used=%08x ticks=%u step=%08x clk=%u c60=%u floor=%08x rng=%08x",
            s_steps, s_from == RET_MAIN_LOOP ? 'm' : s_from == RET_LOAD_TICKER ? 'l' : '?', G32(FLOW_STATE),
            s_race_step, s_dt_in, *(uint32_t *)&s_dt_used, G32(STEP_TICKS), G32(STEP_SECONDS), G32(GAME_CLOCK),
            G32(CLOCK_60HZ), G32(STEP_FLOOR), G32(RANDOM_STATE));
    if ((s_race_step >= 0 || G32(FLOW_STATE) == 5) && (n = racers(cars, 16)) > 0) {
        fprintf(s_log, " cars=%d", n);
        for (i = 0; i < n; i++)
            fprintf(s_log, " c%d=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x", i,
                    G32(cars[i] + 0x00), G32(cars[i] + 0x04), G32(cars[i] + 0x08),     /* position */
                    G32(cars[i] + 0x20), G32(cars[i] + 0x24), G32(cars[i] + 0x28),     /* velocity */
                    G32(cars[i] + 0x30), G32(cars[i] + 0x34), G32(cars[i] + 0x38),     /* angular velocity */
                    G32(cars[i] + 0x40), G32(cars[i] + 0x44), G32(cars[i] + 0x48));    /* first orientation row */
    }
    if (s_ndraw) {
        fprintf(s_log, " dr=");
        for (i = 0; i < s_ndraw; i++)
            fprintf(s_log, "%s%x", i ? "," : "", s_draw[i]);
        s_ndraw = 0;
    }
    fprintf(s_log, " | vb=%lld tvb=%u wall=%.6f late=%u dropped=%lld load=%u fx=%ld fdt=%08x lod=%u\n",
            vblanks(), G32(TITLE_VBLANKS), ts.tv_sec + ts.tv_nsec * 1e-9, s_pace.late, s_pace.dropped,
            G32(0x00428E30u), s_fixed_step, G32(0x004289C8u), G32(0x003EA648u));
    if ((s_steps & 63) == 0)
        fflush(s_log);
}

/* ---- pad input by race step ----------------------------------------------------------------------------------- */

#define PAD_STEPS_MAX 64
typedef struct { long at, hold; uint8_t digital, analog; int16_t lx; } PadStep;
static PadStep s_pad[PAD_STEPS_MAX];
static int s_pad_n = -1;

/* "step:buttons:steps,...": buttons as RECOMP_PAD_SCRIPT's, plus "sl" / "sr" (left stick full left / right). */
static void pad_parse(void)
{
    static const struct { const char *name; uint8_t digital, analog; int16_t lx; } names[] = {
        { "up", 0x01, 0, 0 }, { "down", 0x02, 0, 0 }, { "left", 0x04, 0, 0 }, { "right", 0x08, 0, 0 },
        { "start", 0x10, 0, 0 }, { "back", 0x20, 0, 0 }, { "lthumb", 0x40, 0, 0 }, { "rthumb", 0x80, 0, 0 },
        { "a", 0, 0x01, 0 }, { "b", 0, 0x02, 0 }, { "x", 0, 0x04, 0 }, { "y", 0, 0x08, 0 },
        { "black", 0, 0x10, 0 }, { "white", 0, 0x20, 0 }, { "lt", 0, 0x40, 0 }, { "rt", 0, 0x80, 0 },
        { "sl", 0, 0, -32767 }, { "sr", 0, 0, 32767 },
    };
    const char *p = getenv("NFSU2_PAD_STEPS");
    s_pad_n = 0;
    while (p && *p && s_pad_n < PAD_STEPS_MAX) {
        PadStep *s = &s_pad[s_pad_n];
        char *end;
        size_t k, len;
        s->at = strtol(p, &end, 10);
        s->digital = s->analog = 0;
        s->lx = 0;
        if (*end != ':')
            break;
        for (p = end + 1; *p && *p != ':'; p += *p == '+') {
            len = strcspn(p, "+:");
            for (k = 0; k < sizeof names / sizeof names[0]; k++)
                if (strlen(names[k].name) == len && !strncmp(names[k].name, p, len)) {
                    s->digital |= names[k].digital;
                    s->analog |= names[k].analog;
                    if (names[k].lx)
                        s->lx = names[k].lx;
                }
            p += len;
        }
        if (*p != ':')
            break;
        s->hold = strtol(p + 1, &end, 10);
        s_pad_n++;
        p = *end == ',' ? end + 1 : end + strlen(end);
    }
    if (s_pad_n)
        fprintf(stderr, "[steplock] pad script by race step: %d entries\n", s_pad_n);
}

/* After the title's XInputGetState (sub_00337EEC), on the game's thread: in a race the script is the pad's only input,
 * buttons and sticks, keyed by the race step. XINPUT_STATE: +0 packet number, +4 buttons (word), +6 eight analog
 * buttons, +14 four sticks (short). */
/* ---- pad record and replay (NFSU2_PAD_RECORD / NFSU2_PAD_REPLAY) ------------------------------------------------- */

typedef struct { unsigned long long step; long race; uint8_t pad[18]; } PadRec;
static FILE *s_rec;
static int s_rec_on = -1;
static uint8_t s_rec_last[18];
static PadRec *s_play;
static size_t s_play_n, s_play_menu, s_play_race;
static uint8_t s_play_held[18];
static int s_play_on = -1;

static void pad_record(const uint8_t *x)
{
    int i;
    if (s_rec_on < 0) {
        const char *f = getenv("NFSU2_PAD_RECORD");
        s_rec = f && *f ? fopen(f, "w") : NULL;
        s_rec_on = s_rec != NULL;
        if (s_rec_on) {
            memset(s_rec_last, 0xFF, sizeof s_rec_last);
            fprintf(stderr, "[steplock] recording pad 1 to %s\n", f);
        }
    }
    if (!s_rec_on || !memcmp(x, s_rec_last, 18))
        return;
    memcpy(s_rec_last, x, 18);
    fprintf(s_rec, "%llu %ld ", s_steps, s_race_step);
    for (i = 0; i < 18; i++)
        fprintf(s_rec, "%02x", x[i]);
    fputc('\n', s_rec);
    fflush(s_rec);
}

static void pad_replay_load(void)
{
    const char *f = getenv("NFSU2_PAD_REPLAY");
    FILE *in = f && *f ? fopen(f, "r") : NULL;
    char line[256];
    size_t cap = 0, lineno = 0;
    int cut = 0;
    s_play_on = 0;
    if (!in)
        return;
    /* A replay is worth something only while it is the recording: a bad row (skipped, it would apply the next change
     * early), a line longer than a row, a read error or running out of memory turns the whole replay off and says so.
     * A last row with no line end (a recording cut off mid-write) is left out. */
    while (fgets(line, sizeof line, in)) {
        PadRec e;
        size_t len = strlen(line);
        int whole = len && line[len - 1] == '\n';
        lineno++;
        if (!whole && !feof(in)) {
            fprintf(stderr, "[steplock] pad replay %s: line %zu is too long; replay off\n", f, lineno);
            s_play_n = 0;
            break;
        }
        if (line[strspn(line, " \t\r\n")] == '\0')
            continue;                                   /* blank */
        if (!whole) {
            cut = 1;
            break;
        }
        if (!nfsu2_pad_row(line, &e.step, &e.race, e.pad)) {
            fprintf(stderr, "[steplock] pad replay %s: line %zu is not a pad row; replay off\n", f, lineno);
            s_play_n = 0;
            break;
        }
        if (s_play_n == cap) {                          /* doubling; the old table kept if the system says no */
            size_t want = cap ? 2 * cap : 1024;
            PadRec *grown = want <= SIZE_MAX / sizeof *s_play ? realloc(s_play, want * sizeof *s_play) : NULL;
            if (!grown) {
                fprintf(stderr, "[steplock] pad replay: out of memory after %zu changes; replay off\n", s_play_n);
                s_play_n = 0;
                break;
            }
            s_play = grown;
            cap = want;
        }
        s_play[s_play_n++] = e;
    }
    if (ferror(in)) {
        fprintf(stderr, "[steplock] pad replay %s: read error; replay off\n", f);
        s_play_n = 0;
    }
    fclose(in);
    if (!s_play_n) {
        free(s_play);
        s_play = NULL;
    }
    s_play_on = s_play_n > 0;
    fprintf(stderr, "[steplock] replaying %zu pad changes from %s%s\n", s_play_n, f,
            cut && s_play_n ? " (a cut-off last row left out)" : "");
}

/* The pad as it was at this point of the recording: in a race the last change at or before this race step, outside a
 * race the last change at or before this game step (menus). Returns 0 when the recording has nothing yet. */
static int pad_replay(uint8_t *x)
{
    size_t *at = s_race_step >= 0 ? &s_play_race : &s_play_menu;
    const PadRec *hit = NULL;
    if (s_play_on < 0)
        pad_replay_load();
    if (!s_play_on)
        return 0;
    while (*at < s_play_n) {
        const PadRec *e = &s_play[*at];
        int race = e->race >= 0;
        if (race != (s_race_step >= 0)) {            /* skip the other phase's lines */
            if (race && s_race_step < 0)
                break;                              /* the race part waits for the race */
            (*at)++;
            continue;
        }
        if (race ? e->race > s_race_step : e->step > s_steps)
            break;
        hit = e;
        (*at)++;
    }
    if (hit)
        memcpy(s_play_held, hit->pad, 18);          /* the held state, reused until the next change */
    else if (*at == 0)
        return 0;
    memcpy(x, s_play_held, 18);
    return 1;
}

void nfsu2_steplock_pad_state(uint32_t state)
{
    static uint32_t packet;
    long r = s_race_step;
    uint8_t *x;
    int i, b;
    if (s_pad_n < 0)
        pad_parse();
    if (!state)
        return;
    x = (uint8_t *)xbox_GetMemoryOffset() + state;
    pad_record(x + 4);
    if (pad_replay(x + 4)) {
        G32(state) = 0x40000000u + ++packet;
        return;
    }
    if (r < 0 || !s_pad_n)
        return;
    memset(x + 4, 0, 18);
    for (i = 0; i < s_pad_n; i++)
        if (r >= s_pad[i].at && r < s_pad[i].at + s_pad[i].hold) {
            x[4] |= s_pad[i].digital;
            for (b = 0; b < 8; b++)
                if (s_pad[i].analog & (1u << b))
                    x[6 + b] = 0xFF;
            if (s_pad[i].lx)
                memcpy(x + 14, &s_pad[i].lx, 2);
        }
    /* a new packet every read, so the title never skips one as unchanged */
    G32(state) = 0x40000000u + ++packet;
}
