/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * What the NFS Underground 2 game files (nfsu2_*.c) share with each other and with the host:
 *   nfsu2_main.c          boot of the guest
 *   nfsu2_hooks.c         overrides of lifted functions (the one file regen.sh scans)
 *   nfsu2_options_game.c  Options > Camera rows, nfsu2x_options.txt, the overlay's get/set
 *   nfsu2_host.c          host-thread helpers: save search, timer watchdog, R3
 *   nfsu2_steplock.c      the Xbox step lock and its proof tools (step log, pad by race step, seed, probes) */
#ifndef NFSU2_GAME_H
#define NFSU2_GAME_H

#include <stddef.h>
#include <stdint.h>

/* ---- boot (nfsu2_main.c) ---- */
int  nfsu2_game_main(void);              /* called by mac_main.c on the game thread */

/* ---- options (nfsu2_options_game.c) ---- */
void nfsu2_options_load(void);           /* once at boot */
int  nfsu2_option_get(int which);        /* the overlay: 0 reflections, 1 scale, 2 AA, 3 aniso, 4 square */
void nfsu2_option_set(int which, int choice);
const char *nfsu2_row_label(int row);
const char *nfsu2_row_text(int row);     /* text of the current choice */
void nfsu2_row_step(int row, int dir);   /* dir +1 / -1, wraps; applies, saves, logs */
int  nfsu2_reflections_on(void);
void nfsu2_refl_faces_every_frame(int on);   /* nfsu2_hooks.c: every reflection face each frame, or the disc's schedule */

/* ---- host helpers (nfsu2_host.c) ---- */
const char *nfsu2_game_dir(void);        /* NFSU2_GAME_DIR, else "game" */
int  nfsu2_newest_save(char *stem, size_t cap);   /* saves on disk; stem of the newest */
void nfsu2_host_init(void);              /* timer watchdog, R3 hook */
void overlay_host_pause(int paused);     /* the settings menu opens (1) or closes (0): the overlay's render thread */
void nfsu2_pause_pad_state(uint32_t state);   /* after XInputGetState: the menu's Start press, while driving */
void nfsu2_overlay_test_step(long race_step); /* NFSU2_PAUSE_TEST (overlay/nfsu2_pad.cpp): after each game step */
void nfsu2_dev_overlay(char what);       /* NFSU2_WATCH (dev): 's' overlay shot, 'f' F1 (overlay/nfsu2_pad.cpp) */
void nfsu2_dev_key(const char *name);    /* NFSU2_WATCH (dev): press and let go a key, as the overlay sees it */

/* ---- step lock (nfsu2_steplock.c) ---- */
int      nfsu2_steplock_on(void);           /* 30 (default), 60 (NFSU2_FPS60=1), 0 (NFSU2_STEP_LOCK=0) */
void     nfsu2_steplock_vblank(void);       /* from the vblank handler */
float    nfsu2_steplock_dt(float measured, uint32_t from); /* before the title's step (from = its return address):
                                                                the frame time to use */
void     nfsu2_steplock_after_step(void);   /* after it: counters, step log */
unsigned nfsu2_steplock_flip(unsigned field);   /* a Present's interval field -> the field to flip with */
void     nfsu2_steplock_pad_state(uint32_t state);   /* NFSU2_PAD_STEPS: after XInputGetState, its XINPUT_STATE */
uint32_t nfsu2_steplock_clock(uint32_t real, uint32_t from, uint32_t obj);   /* the step clock: a counter read's value */
int      nfsu2_steplock_seed(uint32_t *seed);
int      nfsu2_steplock_draw_begin(uint32_t ret); /* a draw from the sound code: 1 = on its own state */
void     nfsu2_steplock_draw_end(void);
void     nfsu2_steplock_race_pick(void);   /* sub_0014AED0: a race's opponents and grid are picked */
void     nfsu2_steplock_race_setup(void);  /* sub_001FA720: the race world is set up (the fixed point) */  /* NFSU2_SEED=<hex>: 1 and the seed when set */
long     nfsu2_steplock_race_step(void);   /* steps since the race started; -1 outside a race */
unsigned long long nfsu2_steplock_steps(void);   /* game steps so far */
void     nfsu2_steplock_probe(int kind, uint32_t ret, uint32_t ret2);  /* NFSU2_PROBE: random draws, clock reads */

/* ---- decisions without runtime or guest (nfsu2_logic.c) ---- */
/* The CRT memmove (sub_002A7EE0, sub_002A9450) on guest memory whose address 0 is at `mem`: count bytes from src to
 * dst, overlap allowed in both directions. Returns dst, as the CRT does. */
uint32_t nfsu2_guest_memmove(uint8_t *mem, uint32_t dst, uint32_t src, uint32_t count);
/* The stream read precheck (sub_00072F90): 1 when a stream (first word of its header = 'STRM') has bytes pending
 * but its buffer descriptor is not a pointer yet (under 0x10000, or the allocator's fill 0xAAAAAAAA). */
int   nfsu2_stream_not_ready(uint32_t magic, uint32_t pending, uint32_t descriptor);
int   nfsu2_scan_saves(const char *title_dir, char *stem, size_t cap);
float nfsu2_hud_shift(float centre, float aspect);
float nfsu2_wide_shift(double aspect);              /* NFSU2's widescreen HUD offset at a shape (106.67 at 16:9) */
float nfsu2_wide_ratio(float ratio, double aspect); /* its projection's vertical ratio, 9/16 -> 1 / shape */
uint16_t nfsu2_hor_plus_word(uint16_t word, double mult, double aspect); /* Hor+ camera angle word */
/* Detail distance: the factor (1 = the original, 2, 4, 6, 8; anything else reads as 1) and the scaled on-screen size the
 * game's model choice sees. */
float nfsu2_detail_factor(const char *value);
int nfsu2_detail_size(int size, float factor);

/* Step lock: every game step is the Xbox's frame time, and pictures are paced so that game time
 * keeps up with the display's vblanks. Counts are host vblanks. */
typedef struct {
    long long due;          /* vblank at which the newest step's picture is due; -1 before the first step */
    long long dropped;      /* vblanks given up: frames too late to catch up (loads, long stalls) */
    unsigned  late;         /* flips sent after 1 vblank instead of the title's interval, to catch up */
} Nfsu2Lock;
int   nfsu2_interval_vblanks(int field);    /* D3D flip interval field 1/2/3 -> 1/2/4 vblanks; anything else 1 */
int   nfsu2_interval_field(int vblanks);    /* 1/2/4 -> 1/2/3 */
float nfsu2_lock_dt(int xbox_vblanks);      /* the step's frame time: xbox_vblanks NTSC vblanks (1001/60000 s each) */
void  nfsu2_lock_reset(Nfsu2Lock *s);
void  nfsu2_lock_step(Nfsu2Lock *s, long long now, int vblanks);    /* a step of `vblanks` begins at vblank `now` */
int   nfsu2_lock_flip(Nfsu2Lock *s, long long now, int title_vblanks); /* vblanks to wait for this step's flip */

/* Overlay pause: when the settings menu opens while the player drives, the title gets one Start press, so it shows its
 * own pause menu. One call per title pad read (once per game step). gen: how many times the menu has opened; open: it
 * is open now; driving: a race whose clock runs; paused: the title's pause is on. Returns the buttons to add to the
 * read (0x10 Start, or 0); *event says what happened, for the log. */
enum { NFSU2_PAUSE_PRESS_READS = 3, NFSU2_PAUSE_CONFIRM_READS = 30 };
enum { NFSU2_PEV_NONE, NFSU2_PEV_PRESSED, NFSU2_PEV_SKIPPED, NFSU2_PEV_CONFIRMED, NFSU2_PEV_NOT_CONFIRMED };
typedef struct {
    unsigned gen_done;      /* the last open already decided */
    int phase;              /* 0 idle, 1 pressing Start, 2 waiting for the title's pause */
    int reads;              /* reads in this phase */
} Nfsu2Pause;
unsigned nfsu2_pause_read(Nfsu2Pause *s, unsigned gen, int open, int driving, int paused, int *event);

enum { NFSU2_TIMER_ENTRIES = 63, NFSU2_TIMER_SIZE = 0x44 };
typedef struct {
    void *ctx;
    uint8_t  (*rd8)(void *ctx, uint32_t va);
    uint16_t (*rd16)(void *ctx, uint32_t va);
    uint32_t (*rd32)(void *ctx, uint32_t va);
    void (*wr32)(void *ctx, uint32_t va, uint32_t value);
    unsigned long long (*now)(void *ctx);                                     /* interrupt time, 100 ns */
    int  (*timer_state)(void *ctx, uint32_t va, long long *due_ms, int *signaled);   /* 1 armed, 0 not, -1 no event */
    void (*timer_fire)(void *ctx, uint32_t va);
} Nfsu2WatchEnv;
/* One pass; seen[] is the watchdog's memory (id + 1 of an entry that looked lost). Returns how many it fired. */
int nfsu2_watch_pass(const Nfsu2WatchEnv *env, uint32_t table, uint32_t seen[NFSU2_TIMER_ENTRIES], unsigned *logged);

/* Rows added to Options > Camera: reflections only without a video renderer. */
#if defined(NFSU2_METAL)
#define NFSU2_ROWS 5
#else
#define NFSU2_ROWS 1
#endif

#endif
