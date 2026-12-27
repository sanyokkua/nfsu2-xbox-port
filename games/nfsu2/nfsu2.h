/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * What the NFS Underground 2 game files share with each other and with the host:
 *   game.c          identity and boot
 *   hooks.c         overrides of lifted functions (the one file regen.sh scans)
 *   options_game.c  the values behind the game's own Options rows and the menu's renderer rows, the volumes,
 *                         nfsu2x_options.txt
 *   host.c          host-thread helpers: save search, timer watchdog, R3
 *   steplock.c      the Xbox step lock and its proof tools (step log, pad by race step, seed, probes) */
#ifndef NFSU2_GAME_H
#define NFSU2_GAME_H

#include <stddef.h>
#include <stdint.h>

/* ---- options (options_game.c) ---- */
void nfsu2_options_load(void);           /* once at boot */
int  nfsu2_option_get(int which);        /* the overlay and the game's rows: 0 reflections, 1 scale, 2 AA, 3 aniso,
                                            4 square */
void nfsu2_option_set(int which, int choice);
int  nfsu2_option_count(int which);      /* its number of choices */
const char *nfsu2_row_text(int row);     /* text of the current choice */
void nfsu2_row_step(int row, int dir);   /* dir +1 / -1, wraps; applies, saves, logs */
int  nfsu2_reflections_on(void);
void nfsu2_refl_faces_every_frame(int on);   /* hooks.c: every reflection face each frame, or the disc's schedule */
/* The game's six volume levels, in the order of its block (speech, menu music, game music, effects, engine, tires):
 * the saved ones (returns the bits of those known), and a save of all six. */
unsigned nfsu2_volumes_saved(float out[6]);
void     nfsu2_volumes_save(const float v[6]);
/* The settings menu's Picture row (options.cpp), for the game's own Picture row: 0 4:3, 1 16:9,
 * 2 Screen; a change goes through the menu, so both show the same and settings.ini keeps it. */
int  nfsu2_picture_get(void);
void nfsu2_picture_choose(int choice);

/* ---- host helpers (host.c) ---- */
int  nfsu2_newest_save(char *stem, size_t cap);   /* saves on disk; stem of the newest */
void nfsu2_host_init(void);              /* timer watchdog, R3 hook */
void overlay_host_pause(int paused);     /* the settings menu opens (1) or closes (0): the overlay's render thread */
void nfsu2_pause_pad_state(uint32_t state);   /* after XInputGetState: the menu's Start press, while driving */
void nfsu2_overlay_test_step(long race_step); /* NFSU2_PAUSE_TEST (pause_test.cpp): after each game step */
void nfsu2_dev_overlay(char what);       /* NFSU2_WATCH (dev): 's' overlay shot, 'f' F1 (pause_test.cpp) */
void nfsu2_dev_key(const char *name);    /* NFSU2_WATCH (dev): press and let go a key, as the overlay sees it */

/* ---- step lock (steplock.c) ---- */
/* game_steplock_on (30, 60 with NFSU2_FPS60=1, 0 with NFSU2_STEP_LOCK=0), _vblank and _flip: common/game_api.h,
 * xdk/xdk_hooks.h */
float    nfsu2_steplock_dt(float measured, uint32_t from); /* before the title's step (from = its return address):
                                                                the frame time to use */
void     nfsu2_steplock_after_step(void);   /* after it: counters, step log */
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

/* ---- decisions without runtime or guest (logic.c) ---- */
/* 1 when a stream's buffer descriptor (+0xC) points into guest RAM, so the reader (sub_00072F90) may use it. */
int   nfsu2_stream_desc_usable(uint32_t desc);
int   nfsu2_scan_saves(const char *title_dir, char *stem, size_t cap);
float nfsu2_hud_shift(float centre, float aspect);
float nfsu2_wide_shift(double aspect);              /* NFSU2's widescreen HUD offset at a shape (106.67 at 16:9) */
float nfsu2_hud_edge_shift(double aspect);          /* the port's: that plus 40 toward the edges when wide, 0 at 4:3 */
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

/* Hold A to skip a movie. The hooks report each pad read, each movie path and each decoded frame; times are seconds of
 * one clock that only goes forward. Start with a zeroed struct. A hold is measured from the later of the press and the
 * movie's first frame on the screen to the pad's last read, so a pad that is no longer read stops counting. */
enum { NFSU2_MOVIE_PADS = 4, NFSU2_MOVIE_A_DOWN = 0x40 };   /* the title counts A as down from this level */
#define NFSU2_MOVIE_HOLD_S 1.5
#define NFSU2_MOVIE_READ_GAP_S 0.25                         /* a longer time between two reads of a pad breaks its hold */
typedef struct {
    struct { uint32_t handle; int down; double since, read; } pad[NFSU2_MOVIE_PADS];
    uint32_t decoder;       /* of the newest frame */
    double start;           /* the movie's first frame on the screen */
    int open, ended;        /* a movie is on the screen; it was already told to end */
    int path_new, path_ok;  /* a path came and no frame since; the newest path belongs to this movie */
} Nfsu2MovieSkip;
void nfsu2_movie_pad(Nfsu2MovieSkip *m, uint32_t handle, int a_level, double now);
void nfsu2_movie_path(Nfsu2MovieSkip *m);       /* the title has made the next movie's path */
void nfsu2_movie_off(Nfsu2MovieSkip *m);        /* no movie is on the screen */
int  nfsu2_movie_frame(Nfsu2MovieSkip *m, uint32_t decoder, int on_screen, double now);  /* 1: end this movie now */
int  nfsu2_movie_skip_on(const char *value);    /* NFSU2_SKIP's value: only "0" is off */

/* The game's own menu rows: the choice after a message (left 0x9120409E steps down, right 0xB5971BF1 up, both wrap;
 * any other message keeps it). n choices; an out-of-range choice counts from the first. */
int nfsu2_menu_step(uint32_t message, int choice, int n);

/* The language table as the title keeps it after loading (count pairs of words: label hash, string address): the
 * entries whose hash is in hash[0..n) get the matching addr. Returns how many entries changed. */
int nfsu2_text_repoint(uint32_t *pairs, uint32_t count, const uint32_t *hash, const uint32_t *addr, int n);

/* The six volume levels (0..1). restore: each saved level (bit i of `have`) is clamped and written into block[i];
 * a NaN is skipped. Returns the bits whose value changed. differ: the bits where block differs from saved or saved
 * is unknown. */
unsigned nfsu2_volumes_restore(float block[6], const float saved[6], unsigned have);
unsigned nfsu2_volumes_differ(const float block[6], const float saved[6], unsigned have);
/* One NFSU2_PAD_REPLAY row as the recorder writes it, "step race hex36" (the 18 bytes of XINPUT_GAMEPAD): 1 and the
 * fields, or 0 for anything else (a field missing, junk after a number or the row, a negative step, a number out of
 * range, a pad that is not 36 hex digits). */
int nfsu2_pad_row(const char *line, unsigned long long *step, long *race, uint8_t pad[18]);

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

#define NFSU2_ROWS 5                         /* the values nfsu2_option_get/set know */

#endif
