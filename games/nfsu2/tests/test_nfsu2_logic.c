/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * logic.c on a temporary save tree and on fake guest memory. */
#include "../logic.c"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

static int s_failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failed = 1; } } while (0)

static void put(const char *root, const char *folder, const char *name, long mtime)
{
    char path[1024];
    struct timeval tv[2] = { { mtime, 0 }, { mtime, 0 } };
    FILE *f;
    snprintf(path, sizeof path, "%s/%s", root, folder);
    mkdir(path, 0700);
    snprintf(path, sizeof path, "%s/%s/%s", root, folder, name);
    f = fopen(path, "w");
    fputs("x", f);
    fclose(f);
    utimes(path, tv);
}

static void test_saves(void)
{
    char root[] = "/tmp/nfsu2-logic-XXXXXX", stem[32], long31[40], long32[40];
    memset(long31, 'a', 31); strcpy(long31 + 31, ".nfs");
    memset(long32, 'b', 32); strcpy(long32 + 32, ".nfs");
    CHECK(mkdtemp(root));

    CHECK(nfsu2_scan_saves(root, stem, sizeof stem) == 0 && stem[0] == 0);                 /* empty tree */
    CHECK(nfsu2_scan_saves("/nonexistent-nfsu2", stem, sizeof stem) == 0);
    put(root, "A", "OLD.nfs", 1000);
    put(root, "A", "mid.NFS", 2000);                       /* any case of the suffix */
    put(root, "A", "x.nf", 9000);                          /* not .nfs */
    put(root, "A", ".nfs", 9000);                          /* name shorter than 5 */
    put(root, "A", "notes.txt", 9000);
    put(root, ".hidden", "ghost.nfs", 9000);               /* dot folders are skipped */
    put(root, "B", long32, 9000);                          /* stem of 32 */
    CHECK(nfsu2_scan_saves(root, stem, sizeof stem) == 2);
    CHECK(!strcmp(stem, "mid"));
    put(root, "B", long31, 3000);                          /* stem of 31 counts and is the newest */
    CHECK(nfsu2_scan_saves(root, stem, sizeof stem) == 3);
    CHECK(strlen(stem) == 31 && stem[0] == 'a');
    put(root, "B", "tie.nfs", 3000);                       /* same time: one of the two */
    CHECK(nfsu2_scan_saves(root, stem, sizeof stem) == 4);
    CHECK(!strcmp(stem, "tie") || strlen(stem) == 31);
    CHECK(nfsu2_scan_saves(root, stem, 4) == 4);           /* a small buffer never overflows */
}

/* ---- watchdog on fake memory ---- */

static struct {
    unsigned char mem[0x4000];
    unsigned long long now;
    int state;          /* what timer_state reports */
    int signaled;
    int fired;
} g;

#define TABLE 0x1000u
static uint8_t r8(void *c, uint32_t va) { (void)c; return g.mem[va]; }
static uint16_t r16(void *c, uint32_t va) { uint16_t v; (void)c; memcpy(&v, g.mem + va, 2); return v; }
static uint32_t r32(void *c, uint32_t va) { uint32_t v; (void)c; memcpy(&v, g.mem + va, 4); return v; }
static void w32(void *c, uint32_t va, uint32_t v) { (void)c; memcpy(g.mem + va, &v, 4); }
static unsigned long long now(void *c) { (void)c; return g.now; }
static int tstate(void *c, uint32_t va, long long *ms, int *sig) { (void)c; (void)va; *ms = 0; *sig = g.signaled; return g.state; }
static void tfire(void *c, uint32_t va) { (void)c; (void)va; g.fired++; }

static void entry(int k, int active, unsigned id, unsigned long long due)
{
    uint32_t va = TABLE + k * NFSU2_TIMER_SIZE;
    g.mem[va + 0x30] = (uint8_t)active;
    memcpy(g.mem + va + 0x32, &(uint16_t){ (uint16_t)id }, 2);
    w32(NULL, va + 0x34, (uint32_t)due);
    w32(NULL, va + 0x38, (uint32_t)(due >> 32));
}

static void test_watchdog(void)
{
    static const Nfsu2WatchEnv env = { NULL, r8, r16, r32, w32, now, tstate, tfire };
    uint32_t seen[NFSU2_TIMER_ENTRIES] = { 0 };
    unsigned logged = 0;

    memset(&g, 0, sizeof g);
    g.now = 100000000ull;                                  /* 10 s */
    entry(0, 1, 7, 50000000ull);                           /* 5 s overdue */
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);   /* first sight: remember */
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 1);   /* second, same id: fire */
    CHECK(g.fired == 1 && r32(NULL, TABLE + 0x10C0) == 1 && logged == 1);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);   /* forgotten after firing */

    entry(0, 1, 7, 50000000ull);
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    entry(0, 1, 8, 50000000ull);                           /* another id: starts over */
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);

    memset(seen, 0, sizeof seen); g.fired = 0;
    entry(0, 1, 0xFFFF, 50000000ull);                      /* the largest id */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 1);

    memset(seen, 0, sizeof seen);
    entry(0, 1, 7, 85000000ull);                           /* 1.5 s overdue: not yet */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);
    entry(0, 1, 7, 200000000ull);                          /* not due yet */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);
    entry(0, 0, 7, 50000000ull);                           /* not active */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);
    entry(0, 1, 7, 50000000ull);
    g.state = 1;                                           /* armed on the host */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);
    g.state = -1;                                          /* no host event */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);
    g.state = 0; g.signaled = 1;                           /* signalled */
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 0);

    g.signaled = 0; g.fired = 0; logged = 40;              /* log cap: still fires, no more lines */
    memset(seen, 0, sizeof seen);
    nfsu2_watch_pass(&env, TABLE, seen, &logged);
    CHECK(nfsu2_watch_pass(&env, TABLE, seen, &logged) == 1 && logged == 41);
}

static void test_hud(void)
{
    /* 16:9: a sixth of the 640 width, to the 16:9 edge (as before) */
    CHECK(fabsf(nfsu2_hud_shift(279.0f, 16.0f / 9.0f) + 640.0f / 6.0f) < 1e-3f);
    CHECK(nfsu2_hud_shift(280.0f, 16.0f / 9.0f) == 0.0f);
    CHECK(nfsu2_hud_shift(300.0f, 16.0f / 9.0f) == 0.0f);
    CHECK(nfsu2_hud_shift(360.0f, 16.0f / 9.0f) == 0.0f);
    CHECK(fabsf(nfsu2_hud_shift(361.0f, 16.0f / 9.0f) - 640.0f / 6.0f) < 1e-3f);
    /* 16:10: 320 * (1.6 * 0.75 - 1) = 64 */
    CHECK(fabsf(nfsu2_hud_shift(100.0f, 1.6f) + 64.0f) < 1e-3f);
    CHECK(fabsf(nfsu2_hud_shift(500.0f, 1.6f) - 64.0f) < 1e-3f);
    /* 4:3: nothing moves */
    CHECK(nfsu2_hud_shift(0.0f, 4.0f / 3.0f) == 0.0f && nfsu2_hud_shift(640.0f, 4.0f / 3.0f) == 0.0f);
}

/* NFSU2's own widescreen HUD offset (sub_0013A3C0) at a picture shape, and the vertical-angle ratio of its
 * projection: the title's exact numbers at 16:9 and 4:3. */
static void test_wide(void)
{
    float f;
    uint32_t bits;
    f = nfsu2_wide_shift(16.0 / 9.0);
    memcpy(&bits, &f, 4);
    CHECK(bits == 0x42D55555u);                         /* the title's +106.67 */
    CHECK(nfsu2_wide_shift(4.0 / 3.0) == 0.0f && nfsu2_wide_shift(1.2) == 0.0f);
    CHECK(fabsf(nfsu2_wide_shift(1.6) - 64.0f) < 1e-4f);
    CHECK(fabsf(nfsu2_wide_shift(3456.0 / 2234.0) - 51.2802f) < 1e-3f);
    /* the port's HUD offset: the title's plus 40 more toward the edges at every wide shape; 4:3 untouched */
    CHECK(nfsu2_hud_edge_shift(4.0 / 3.0) == 0.0f && nfsu2_hud_edge_shift(1.2) == 0.0f);
    CHECK(fabsf(nfsu2_hud_edge_shift(16.0 / 9.0) - (320.0f / 3.0f + 40.0f)) < 1e-3f);
    CHECK(fabsf(nfsu2_hud_edge_shift(1.6) - 104.0f) < 1e-4f);
    CHECK(fabsf(nfsu2_hud_edge_shift(3456.0 / 2234.0) - 91.2802f) < 1e-3f);
    /* the ratio: the title's 0.5625 (x 1.21 for player views) kept at 16:9, 1 / shape in between */
    CHECK(nfsu2_wide_ratio(0.5625f, 16.0 / 9.0) == 0.5625f);
    CHECK(nfsu2_wide_ratio(0.5625f * 1.21f, 16.0 / 9.0) == 0.5625f * 1.21f);
    CHECK(fabsf(nfsu2_wide_ratio(0.5625f, 1.6) - 0.625f) < 1e-6f);
    CHECK(fabsf(nfsu2_wide_ratio(0.5625f, 4.0 / 3.0) - 0.75f) < 1e-6f);
    /* Hor+: the half angle's tangent grows by shape x 3/4; 4:3 keeps the word */
    {
        const double turn = 6.283185307179586 / 65536.0;
        uint16_t w = 13016, w169 = nfsu2_hor_plus_word(w, 1.1, 16.0 / 9.0);
        double t0 = tan(w * 1.1 * 0.5 * turn), t1 = tan(w169 * 1.1 * 0.5 * turn);
        CHECK(nfsu2_hor_plus_word(w, 1.1, 4.0 / 3.0) == w && nfsu2_hor_plus_word(w, 1.0, 4.0 / 3.0) == w);
        CHECK(fabs(t1 / t0 - 4.0 / 3.0) < 1e-3);
        CHECK(w169 > w && nfsu2_hor_plus_word(w, 1.0, 1.6) > w && nfsu2_hor_plus_word(w, 1.0, 1.6) < w169);
        CHECK(nfsu2_hor_plus_word(30000, 1.0, 4.0) < 32768);    /* never past a half turn */
    }
}

static void test_detail(void)
{
    /* the size the game sees: unchanged at x1, multiplied above, 0 and negatives (not in view) kept */
    CHECK(nfsu2_detail_size(17, 1.0f) == 17 && nfsu2_detail_size(17, 4.0f) == 68 && nfsu2_detail_size(1, 2.0f) == 2);
    CHECK(nfsu2_detail_size(0, 4.0f) == 0 && nfsu2_detail_size(-5, 4.0f) == -5);
    CHECK(nfsu2_detail_size(2000000000, 4.0f) == 2000000000);       /* no overflow */
    /* out of range factors act as the original */
    CHECK(nfsu2_detail_size(17, 0.0f) == 17 && nfsu2_detail_size(17, 100.0f) == 17);
    CHECK(nfsu2_detail_factor("2") == 2.0f && nfsu2_detail_factor("4") == 4.0f && nfsu2_detail_factor("1") == 1.0f);
    CHECK(nfsu2_detail_factor("6") == 6.0f && nfsu2_detail_factor("8") == 8.0f && nfsu2_detail_size(17, 8.0f) == 136);
    CHECK(nfsu2_detail_factor(0) == 1.0f && nfsu2_detail_factor("x") == 1.0f && nfsu2_detail_factor("64") == 1.0f);
    CHECK(nfsu2_detail_factor("3") == 1.0f && nfsu2_detail_factor("16") == 1.0f);
}

static void test_step_lock(void)
{
    Nfsu2Lock s;
    int i, v;
    long long now;

    CHECK(nfsu2_interval_vblanks(1) == 1 && nfsu2_interval_vblanks(2) == 2 && nfsu2_interval_vblanks(3) == 4);
    CHECK(nfsu2_interval_vblanks(0) == 1 && nfsu2_interval_vblanks(7) == 1);
    CHECK(nfsu2_interval_field(1) == 1 && nfsu2_interval_field(2) == 2 && nfsu2_interval_field(4) == 3);
    CHECK(nfsu2_lock_dt(2) == (float)(2 * 1001.0 / 60000.0));      /* two NTSC vblanks: the Xbox's 30 fps frame */
    CHECK(nfsu2_lock_dt(1) == (float)(1001.0 / 60000.0));

    /* On time: the game thread is quick, so each present arrives just after the previous flip and asks for the
     * title's interval; the picture is due 2 vblanks after the last. */
    nfsu2_lock_reset(&s);
    now = 100;
    for (i = 0; i < 10; i++) {
        nfsu2_lock_step(&s, now, 2);
        v = nfsu2_lock_flip(&s, now, 2);
        CHECK(v == 2);
        now = s.due;                                   /* the flip lands at due; the next frame starts there */
    }
    CHECK(s.late == 0 && s.dropped == 0 && s.due == 100 + 2 * 10);

    /* One frame 3 vblanks late: flips after it go out after 1 vblank until the steps owed are back on time. */
    nfsu2_lock_reset(&s);
    nfsu2_lock_step(&s, 0, 2);
    CHECK(nfsu2_lock_flip(&s, 0, 2) == 2);             /* due 2 */
    nfsu2_lock_step(&s, 2, 2);                         /* due 4, but the frame takes until vblank 6 */
    CHECK(nfsu2_lock_flip(&s, 6, 2) == 1);             /* flips at 7: 3 behind */
    nfsu2_lock_step(&s, 7, 2);                         /* due 6 */
    CHECK(nfsu2_lock_flip(&s, 7, 2) == 1);             /* flips at 8: 2 behind */
    nfsu2_lock_step(&s, 8, 2);                         /* due 8 */
    CHECK(nfsu2_lock_flip(&s, 8, 2) == 1);             /* flips at 9: 1 behind */
    nfsu2_lock_step(&s, 9, 2);                         /* due 10 */
    CHECK(nfsu2_lock_flip(&s, 9, 2) == 1);             /* flips at 10: on time */
    nfsu2_lock_step(&s, 10, 2);                        /* due 12 */
    CHECK(nfsu2_lock_flip(&s, 10, 2) == 2);            /* back to the title's interval */
    CHECK(s.dropped == 0 && s.late == 4);

    /* A long stall (a load): more than 4 steps behind is given up, not caught up. */
    nfsu2_lock_reset(&s);
    nfsu2_lock_step(&s, 0, 2);
    CHECK(nfsu2_lock_flip(&s, 300, 2) == 1);
    CHECK(s.dropped == 299 && s.due == 301);
    nfsu2_lock_step(&s, 301, 2);
    CHECK(nfsu2_lock_flip(&s, 301, 2) == 2);

    /* The front end asks for 1 vblank: never shorter than that, same rules. */
    nfsu2_lock_reset(&s);
    nfsu2_lock_step(&s, 50, 1);
    CHECK(nfsu2_lock_flip(&s, 50, 1) == 1 && s.due == 51);
}

static void test_pause(void)
{
    Nfsu2Pause s = { 0, 0, 0 };
    int ev, i;
    unsigned b;

    /* nothing open: nothing pressed */
    CHECK(nfsu2_pause_read(&s, 0, 0, 1, 0, &ev) == 0 && ev == NFSU2_PEV_NONE);
    /* opened while driving: Start at once, until the title pauses, then confirmed */
    CHECK(nfsu2_pause_read(&s, 1, 1, 1, 0, &ev) == 0x10 && ev == NFSU2_PEV_PRESSED);
    CHECK(nfsu2_pause_read(&s, 1, 1, 1, 0, &ev) == 0x10 && ev == NFSU2_PEV_NONE);
    CHECK(nfsu2_pause_read(&s, 1, 1, 0, 1, &ev) == 0 && ev == NFSU2_PEV_CONFIRMED);
    /* still open, already decided: nothing more */
    for (i = 0; i < 50; i++)
        CHECK(nfsu2_pause_read(&s, 1, 1, 0, 1, &ev) == 0 && ev == NFSU2_PEV_NONE);
    /* closed and opened again while the title's own pause is on: no press (never un-pause) */
    CHECK(nfsu2_pause_read(&s, 1, 0, 0, 1, &ev) == 0);
    CHECK(nfsu2_pause_read(&s, 2, 1, 0, 1, &ev) == 0 && ev == NFSU2_PEV_SKIPPED);
    /* opened outside a running race (front end, countdown, results): no press */
    CHECK(nfsu2_pause_read(&s, 3, 1, 0, 0, &ev) == 0 && ev == NFSU2_PEV_SKIPPED);
    /* Start held at most 3 reads; no pause within 30 more: not confirmed, no retry */
    CHECK(nfsu2_pause_read(&s, 4, 1, 1, 0, &ev) == 0x10 && ev == NFSU2_PEV_PRESSED);
    CHECK(nfsu2_pause_read(&s, 4, 1, 1, 0, &ev) == 0x10);
    CHECK(nfsu2_pause_read(&s, 4, 1, 1, 0, &ev) == 0x10);
    for (i = 0, b = 0; i < 29; i++) {
        b |= nfsu2_pause_read(&s, 4, 1, 1, 0, &ev);
        CHECK(ev == NFSU2_PEV_NONE);
    }
    CHECK(b == 0);
    CHECK(nfsu2_pause_read(&s, 4, 1, 1, 0, &ev) == 0 && ev == NFSU2_PEV_NOT_CONFIRMED);
    CHECK(nfsu2_pause_read(&s, 4, 1, 1, 0, &ev) == 0 && ev == NFSU2_PEV_NONE);
    /* closed before the game thread read: the open is never acted on */
    CHECK(nfsu2_pause_read(&s, 5, 0, 1, 0, &ev) == 0 && ev == NFSU2_PEV_NONE);
}

/* A stream's buffer descriptor: usable when its 8 bytes lie in RAM, in the low view or the one from 0x80000000. */
static void test_stream(void)
{
    static const uint32_t good[] = { 0x00010000, 0x00123451, 0x03FFFFF8, 0x80000000, 0x80123450, 0x83FFFFF8 };
    static const uint32_t bad[] = { 0, 1, 0xFFFF, 0x03FFFFF9, 0x04000000, 0x7FFFFFFF, 0x83FFFFF9, 0x84000000, 0xAAAAAAAA,
                                    0xFFFFFFFF };
    for (size_t i = 0; i < sizeof good / sizeof good[0]; i++)
        CHECK(nfsu2_stream_desc_usable(good[i]) == 1);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(nfsu2_stream_desc_usable(bad[i]) == 0);
}

/* ---- hold A to skip a movie ---- */

enum { PAD_A = 0x1000, PAD_B = 0x2000, DEC_1 = 0x50000, DEC_2 = 0x60000 };

/* Pad and frame every 10 ms for the ticks [from, to): how many skips, and the tick of the last one. */
static int movie_run(Nfsu2MovieSkip *m, uint32_t pad, int level, uint32_t decoder, int shown, int from, int to, int *at)
{
    int skips = 0;
    for (int t = from; t < to; t++) {
        if (pad)
            nfsu2_movie_pad(m, pad, level, t / 100.0);
        if (nfsu2_movie_frame(m, decoder, shown, t / 100.0)) {
            skips++;
            *at = t;
        }
    }
    return skips;
}

static void test_movie_skip(void)
{
    Nfsu2MovieSkip m;
    int at = 0;
#define NEW_MOVIE() (memset(&m, 0, sizeof m), nfsu2_movie_path(&m), at = 0)

    /* 1.5 s ends the movie, once, however long A stays down or is pressed again */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 0, DEC_1, 1, 100, 200, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 200, 900, &at) == 1 && at == 350);
    CHECK(movie_run(&m, PAD_A, 0, DEC_1, 1, 900, 910, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 910, 1200, &at) == 0);

    /* a shorter press does nothing; one read with A up starts the time again */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 100, 250, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 0, DEC_1, 1, 250, 251, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 251, 600, &at) == 1 && at == 401);

    /* down from 0x40 */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 0x3F, DEC_1, 1, 100, 500, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 0x40, DEC_1, 1, 500, 700, &at) == 1 && at == 650);

    /* any pad: the other one's reads with A up do not break the hold, and two short holds do not add up */
    NEW_MOVIE();
    for (int t = 100; t <= 250; t++) {
        nfsu2_movie_pad(&m, PAD_A, 0, t / 100.0);
        nfsu2_movie_pad(&m, PAD_B, 200, t / 100.0);
        CHECK(nfsu2_movie_frame(&m, DEC_1, 1, t / 100.0) == (t == 250));
    }
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 100, 200, &at) == 0);
    CHECK(movie_run(&m, PAD_B, 255, DEC_1, 1, 200, 300, &at) == 0);

    /* a pad no longer read stops counting; the same pad back after the gap starts from zero */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 100, 240, &at) == 0);
    CHECK(movie_run(&m, 0, 0, DEC_1, 1, 240, 1000, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 1000, 1200, &at) == 1 && at == 1150);

    /* more handles than places (pads plugged in again): the newest still counts */
    NEW_MOVIE();
    for (uint32_t h = 1; h <= 6; h++)
        nfsu2_movie_pad(&m, h, 255, 1.0 + h / 100.0);
    CHECK(movie_run(&m, 7, 255, DEC_1, 1, 200, 400, &at) == 1 && at == 350);

    /* the next movie, A still down: its own full 1.5 s from its first frame. Told apart by a path ... */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 100, 300, &at) == 1 && at == 250 && m.path_ok);
    nfsu2_movie_path(&m);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 300, 600, &at) == 1 && at == 450 && m.path_ok);
    /* ... by a new decoder alone (its path is then not known) ... */
    CHECK(movie_run(&m, PAD_A, 255, DEC_2, 1, 600, 900, &at) == 1 && at == 750 && !m.path_ok);
    /* ... or by the screen having been without a movie */
    nfsu2_movie_off(&m);
    CHECK(movie_run(&m, PAD_A, 255, DEC_2, 1, 900, 1200, &at) == 1 && at == 1050);

    /* a hold begun in one movie does not carry its time into the next */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 100, 240, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_2, 1, 240, 500, &at) == 1 && at == 390);

    /* no movie on the screen: that time does not count, seen by a frame or by the pad read alone */
    NEW_MOVIE();
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 0, 100, 500, &at) == 0);
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 500, 600, &at) == 0 && m.path_ok);
    for (int t = 600; t < 800; t++) {
        nfsu2_movie_off(&m);
        nfsu2_movie_pad(&m, PAD_A, 255, t / 100.0);
    }
    CHECK(movie_run(&m, PAD_A, 255, DEC_1, 1, 800, 1000, &at) == 1 && at == 950);

    /* exact times do not fail by rounding; a millisecond less is too short */
    for (int end = 0; end < 2; end++) {
        NEW_MOVIE();
        for (int i = 0; i < 15; i++) {
            nfsu2_movie_pad(&m, PAD_A, 255, 3.1 + i / 10.0);
            CHECK(nfsu2_movie_frame(&m, DEC_1, 1, 3.1 + i / 10.0) == 0);
        }
        nfsu2_movie_pad(&m, PAD_A, 255, end ? 4.6 : 4.599);
        CHECK(nfsu2_movie_frame(&m, DEC_1, 1, 4.6) == end);
    }

    /* NFSU2_SKIP */
    CHECK(!nfsu2_movie_skip_on("0"));
    CHECK(nfsu2_movie_skip_on(NULL) && nfsu2_movie_skip_on("") && nfsu2_movie_skip_on("1"));
    CHECK(nfsu2_movie_skip_on("00") && nfsu2_movie_skip_on("off"));
#undef NEW_MOVIE
}

/* A row of the game's own menus: left and right step through the choices and wrap; other messages change nothing. */
static void test_menu_step(void)
{
    CHECK(nfsu2_menu_step(0xB5971BF1u, 0, 3) == 1);
    CHECK(nfsu2_menu_step(0xB5971BF1u, 2, 3) == 0);
    CHECK(nfsu2_menu_step(0x9120409Eu, 0, 3) == 2);
    CHECK(nfsu2_menu_step(0x9120409Eu, 2, 3) == 1);
    CHECK(nfsu2_menu_step(0x12345678u, 1, 3) == 1);
    CHECK(nfsu2_menu_step(0xB5971BF1u, 7, 3) == 1);                 /* out of range: counts from the first */
    CHECK(nfsu2_menu_step(0xB5971BF1u, 0, 0) == 0);
}

/* The language table after the title's load: (hash, string address) pairs; ours get new addresses. */
static void test_text_repoint(void)
{
    uint32_t pairs[] = { 0x10, 0x1000, 0x20, 0x2000, 0x30, 0x3000, 0x40, 0x4000 };
    const uint32_t hash[] = { 0x40, 0x10, 0x99 }, addr[] = { 0xA4, 0xA1, 0xA9 };
    CHECK(nfsu2_text_repoint(pairs, 4, hash, addr, 3) == 2);        /* 0x99 is not in the table */
    CHECK(pairs[1] == 0xA1 && pairs[3] == 0x2000 && pairs[5] == 0x3000 && pairs[7] == 0xA4);
    CHECK(pairs[0] == 0x10 && pairs[6] == 0x40);                    /* hashes stay */
    CHECK(nfsu2_text_repoint(pairs, 0, hash, addr, 3) == 0);
}

/* The six volume levels: saved ones (bit i of `have`) go into the game's block, clamped to 0..1. */
static void test_volumes(void)
{
    float block[6] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    const float saved[6] = { 0.2f, 1.5f, -1.0f, NAN, 0.5f, 0.9f };
    CHECK(nfsu2_volumes_restore(block, saved, 0x3Fu) == 0x27u);     /* 0.5 is no change, NaN is not restored */
    CHECK(block[0] == 0.2f && block[1] == 1.0f && block[2] == 0.0f && block[3] == 0.5f && block[5] == 0.9f);
    block[5] = 0.5f;
    CHECK(nfsu2_volumes_restore(block, saved, 0x01u) == 0);         /* only the known one; already in */
    CHECK(block[5] == 0.5f);
    CHECK(nfsu2_volumes_differ(block, saved, 0x3Fu) == 0x2Eu);      /* 1.5 vs 1.0 counts as different */
    CHECK(nfsu2_volumes_differ(block, saved, 0x00u) == 0x3Fu);      /* nothing saved: all to save */
}

/* One NFSU2_PAD_REPLAY row, "step race hex36": anything else is refused, so the loader can turn the replay off rather
 * than skip a row and apply the next change early. */
static void test_pad_row(void)
{
    unsigned long long st = 0;
    long race = 0;
    uint8_t pad[18];
    CHECK(nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(st == 8 && race == -1 && pad[0] == 0 && pad[10] == 0x79 && pad[11] == 0xF9 && pad[17] == 0x02);
    CHECK(nfsu2_pad_row("  123456 4535 FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF \r\n", &st, &race, pad));
    CHECK(st == 123456 && race == 4535 && pad[0] == 0xFF && pad[17] == 0xFF);
    CHECK(nfsu2_pad_row("9 2 000000000000000000000000000000000001", &st, &race, pad) && pad[17] == 1);
    CHECK(!nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc820g\n", &st, &race, pad));   /* not hex */
    CHECK(!nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc82\n", &st, &race, pad));     /* 34 digits */
    CHECK(!nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc820200\n", &st, &race, pad)); /* 38 */
    CHECK(!nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc8202 x\n", &st, &race, pad)); /* junk after */
    CHECK(!nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc8202\rjunk\n", &st, &race, pad)); /* after a CR */
    CHECK(nfsu2_pad_row("8 -1 0000000000000000000079f982027cfc8202\r\n", &st, &race, pad));    /* a CRLF row */
    CHECK(!nfsu2_pad_row("-8 -1 0000000000000000000079f982027cfc8202\n", &st, &race, pad));  /* negative step */
    CHECK(!nfsu2_pad_row("8x -1 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("8 -1x 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("99999999999999999999999 1 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("8 99999999999999999999999 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("8 -1\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("8 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n", &st, &race, pad));   /* no race step */
    CHECK(!nfsu2_pad_row("8 - 0000000000000000000079f982027cfc8202\n", &st, &race, pad));
    CHECK(!nfsu2_pad_row("", &st, &race, pad));
}

int main(void)
{
    test_stream();
    test_saves();
    test_watchdog();
    test_hud();
    test_detail();
    test_wide();
    test_step_lock();
    test_pause();
    test_movie_skip();
    test_menu_step();
    test_text_repoint();
    test_volumes();
    test_pad_row();
    puts(s_failed ? "nfsu2_logic_test: FAILED" : "nfsu2_logic_test: ok");
    return s_failed;
}
