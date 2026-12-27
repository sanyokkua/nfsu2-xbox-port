/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * Decisions that need no runtime and no guest: the CRT memmove, the stream precheck, the save scan, the timer
 * watchdog's pass, the HUD edge rule, the step lock's pacing. The hooks and the host helpers call them;
 * tests/logic_test.c calls them with fake memory. */
#include "nfsu2.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

/* ---- streams -------------------------------------------------------------------------------------------------- */
/* Guest RAM is 64 MB, seen at 0 and again at 0x80000000. Nothing usable lies below the game image. */
#define NFSU2_IMAGE_BASE 0x00010000u
#define NFSU2_RAM_SIZE 0x04000000u
#define NFSU2_RAM_MIRROR 0x80000000u
/* The reader reads 8 bytes from a descriptor, so all of them must be inside RAM. */
#define NFSU2_DESC_BYTES 8u

/* 1 if desc can safely be used as a buffer descriptor pointer. Alignment is not known, so it is not tested. */
int nfsu2_stream_desc_usable(uint32_t desc)
{
    const uint32_t last = NFSU2_RAM_SIZE - NFSU2_DESC_BYTES;

    if (desc >= NFSU2_IMAGE_BASE && desc <= last) {
        return 1;
    }
    return desc >= NFSU2_RAM_MIRROR && desc <= NFSU2_RAM_MIRROR + last;
}

/* ---- save scan ------------------------------------------------------------------------------------------------ */
/* A save is <title_dir>/<folder>/<stem>.nfs. */

enum { STEM_MAX = 31 };

/* Length of the stem of a save's file name, 0 when it is not one. */
static size_t save_stem_len(const char *name)
{
    size_t len = strlen(name);

    if (len < 5 || len > STEM_MAX + 4 || strcasecmp(name + len - 4, ".nfs") != 0)
        return 0;
    return len - 4;
}

int nfsu2_scan_saves(const char *title_dir, char *stem, size_t cap)
{
    DIR *title = title_dir ? opendir(title_dir) : NULL;
    struct dirent *folder, *file;
    time_t newest = 0;
    int count = 0;

    if (cap)
        stem[0] = 0;
    if (!title)
        return 0;
    while ((folder = readdir(title)) != NULL) {
        char path[1024];                            /* PATH_MAX: opendir takes nothing longer */
        DIR *saves;

        if (folder->d_name[0] == '.' ||
            snprintf(path, sizeof path, "%s/%s", title_dir, folder->d_name) >= (int)sizeof path ||
            (saves = opendir(path)) == NULL)
            continue;
        while ((file = readdir(saves)) != NULL) {
            size_t len = save_stem_len(file->d_name);
            struct stat st;

            if (!len || fstatat(dirfd(saves), file->d_name, &st, 0) != 0)
                continue;
            count++;
            if (len < cap && (!stem[0] || st.st_mtime > newest)) {      /* an empty stem: none chosen yet */
                newest = st.st_mtime;
                memcpy(stem, file->d_name, len);
                stem[len] = 0;
            }
        }
        closedir(saves);
    }
    closedir(title);
    return count;
}

/* ---- timer watchdog ------------------------------------------------------------------------------------------- */
/* The title's timeSetEvent service keeps 63 entries of 0x44 bytes: KTIMER +0, callback +0x28, active +0x30,
 * id +0x32, due time +0x34 (100 ns units); the table's wake word is at +0x10C0. A firing the host lost stops the
 * autosave delay and the music. An entry overdue by more than 2 s, not armed and not signalled, and seen so on two
 * passes in a row with the same id, is fired by hand. */

enum { LATE_100NS = 20000000, LOG_LIMIT = 32 };

int nfsu2_watch_pass(const Nfsu2WatchEnv *env, uint32_t table, uint32_t seen[NFSU2_TIMER_ENTRIES], unsigned *logged)
{
    unsigned long long now = env->now(env->ctx);
    int fired = 0;

    for (int k = 0; k < NFSU2_TIMER_ENTRIES; k++) {
        uint32_t va = table + (uint32_t)k * NFSU2_TIMER_SIZE;
        uint32_t id = env->rd16(env->ctx, va + 0x32);
        unsigned long long due = ((unsigned long long)env->rd32(env->ctx, va + 0x38) << 32) |
                                 env->rd32(env->ctx, va + 0x34);
        long long ms = 0;
        int signaled = 0;

        if (!env->rd8(env->ctx, va + 0x30) || due > now || now - due <= LATE_100NS ||
            env->timer_state(env->ctx, va, &ms, &signaled) != 0 || signaled) {
            seen[k] = 0;
            continue;
        }
        if (seen[k] != id + 1) {
            seen[k] = id + 1;
            continue;
        }
        seen[k] = 0;
        env->timer_fire(env->ctx, va);
        env->wr32(env->ctx, table + 0x10C0, 1);
        fired++;
        if ((*logged)++ < LOG_LIMIT)
            fprintf(stderr, "[timer] timeSetEvent timer %u (id %04X, callback %08X) lost its firing %llu ms ago; "
                            "fired it\n", (unsigned)k, id, env->rd32(env->ctx, va + 0x28), (now - due) / 10000);
    }
    return fired;
}

/* ---- race HUD ------------------------------------------------------------------------------------------------- */

/* An object whose horizontal centre is left of 280 or right of 360 (on the 640-wide 4:3 screen) moves outward to
 * the edge of a picture `aspect` wide (width / height): by 320 * (aspect * 3/4 - 1), a sixth of 640 at 16:9;
 * anything near the middle stays. */
float nfsu2_hud_shift(float centre, float aspect)
{
    float by = 320.0f * (aspect * 0.75f - 1.0f);
    if (by < 0.5f)                              /* 4:3 (3/4 * 4/3 is not exactly 1 in float) */
        return 0.0f;
    if (centre < 280.0f)
        return -by;
    if (centre > 360.0f)
        return by;
    return 0.0f;
}

/* NFSU2's widescreen rules at a picture shape (width / height). The HUD offset of sub_0013A3C0: 320 x (shape x 3/4
 * - 1), worked out in double so that 16:9 gives the title's own float 106.67 (0x42D55555); 0 at 4:3 and narrower. */
float nfsu2_wide_shift(double aspect)
{
    return aspect > 4.0 / 3.0 + 1e-6 ? (float)(320.0 * (aspect * 0.75 - 1.0)) : 0.0f;
}

/* The port's HUD offset: the title's, plus 40 (of the 480-high picture) more toward the edges at every wide shape. The
 * title keeps its TV safe area at the sides (about 64 of 480 from the edge at 16:9); a Mac screen has no overscan, so the
 * side objects come 40 closer to the edge and keep about 24 to 30. 4:3 is the title's own layout. */
float nfsu2_hud_edge_shift(double aspect)
{
    float title = nfsu2_wide_shift(aspect);
    return title > 0.0f ? title + 40.0f : 0.0f;
}

/* The projection's vertical-angle ratio (sub_000A33F0 stores 0.5625 in widescreen, times 0.5 split screen and 1.21
 * player views): rescaled from the title's 9/16 to 1 / shape. 16:9 is returned untouched. */
float nfsu2_wide_ratio(float ratio, double aspect)
{
    if (fabs(aspect - 16.0 / 9.0) < 1e-6)
        return ratio;
    return (float)(ratio * (1.0 / aspect) / 0.5625);
}

/* Hor+: the camera angle word (65536 a turn) whose half horizontal angle (word x mult x 0.5) has a tangent shape x 3/4
 * that of the original's, so the picture widens without a change of scale; 4:3 keeps the word. */
uint16_t nfsu2_hor_plus_word(uint16_t word, double mult, double aspect)
{
    const double turn = 6.283185307179586 / 65536.0;
    double half = word * mult * 0.5 * turn, wide, w;
    if (mult <= 0.0 || half <= 0.0 || half >= 1.5707963267948966)
        return word;
    wide = atan(tan(half) * aspect * 0.75);
    w = wide / turn / (mult * 0.5) + 0.5;
    return w >= 65535.0 ? 65535 : (uint16_t)w;
}

/* ---- step lock ------------------------------------------------------------------------------------------------ */

/* The title computes a step from the frame time it measures (sub_001410D0). The lock hands it a fixed frame time
 * instead, and paces the flips so that one step of N vblanks is shown for N vblanks on average: a flip that is due
 * (or late) goes out at the next vblank, which catches up a late frame with shorter ones and keeps every step the
 * same size. More than 4 steps behind (a load, a long stall) is given up instead: game time pauses there, as a
 * paused game would, rather than running fast for seconds afterwards. */
#define NFSU2_LOCK_MAX_STEPS_BEHIND 4

int nfsu2_interval_vblanks(int field)
{
    return field == 2 ? 2 : field == 3 ? 4 : 1;
}

int nfsu2_interval_field(int vblanks)
{
    return vblanks >= 4 ? 3 : vblanks == 2 ? 2 : 1;
}

float nfsu2_lock_dt(int xbox_vblanks)
{
    return (float)(xbox_vblanks * 1001.0 / 60000.0);
}

void nfsu2_lock_reset(Nfsu2Lock *s)
{
    s->due = -1;
    s->dropped = 0;
    s->late = 0;
}

void nfsu2_lock_step(Nfsu2Lock *s, long long now, int vblanks)
{
    s->due = (s->due < 0 ? now : s->due) + vblanks;
}

int nfsu2_lock_flip(Nfsu2Lock *s, long long now, int title_vblanks)
{
    long long behind = now + 1 - s->due;       /* the earliest this flip can show is the next vblank */

    if (behind > (long long)NFSU2_LOCK_MAX_STEPS_BEHIND * title_vblanks) {
        s->dropped += behind;
        s->due = now + 1;
        return 1;
    }
    if (behind >= 0) {
        if (title_vblanks > 1)
            s->late++;
        return 1;
    }
    return title_vblanks;
}

/* ---- overlay pause -------------------------------------------------------------------------------------------- */

/* Decided once per opening, at the first read after it: only while driving (a running race, not already paused), so
 * a Start press can never un-pause the title's own pause, skip a results screen or act in a menu. Start is held for
 * at most NFSU2_PAUSE_PRESS_READS reads and let go as soon as the pause is on; then the pause must show within
 * NFSU2_PAUSE_CONFIRM_READS reads. Nothing is sent on close: the title's pause menu stays, as on the console. */
unsigned nfsu2_pause_read(Nfsu2Pause *s, unsigned gen, int open, int driving, int paused, int *event)
{
    *event = NFSU2_PEV_NONE;
    if (s->phase == 0) {
        if (!open || gen == s->gen_done)
            return 0;
        s->gen_done = gen;
        if (!driving || paused) {
            *event = NFSU2_PEV_SKIPPED;
            return 0;
        }
        s->phase = 1;
        s->reads = 0;
        *event = NFSU2_PEV_PRESSED;
    }
    if (s->phase == 1) {
        if (!paused && s->reads < NFSU2_PAUSE_PRESS_READS) {
            s->reads++;
            return 0x10;
        }
        s->phase = 2;
    }
    if (paused) {
        s->phase = 0;
        *event = NFSU2_PEV_CONFIRMED;
    } else if (++s->reads >= NFSU2_PAUSE_PRESS_READS + NFSU2_PAUSE_CONFIRM_READS) {
        s->phase = 0;
        *event = NFSU2_PEV_NOT_CONFIRMED;
    }
    return 0;
}

/* ---- detail distance ---- */

float nfsu2_detail_factor(const char *value)
{
    if (value && (!strcmp(value, "2") || !strcmp(value, "4") || !strcmp(value, "6") || !strcmp(value, "8")))
        return (float)atoi(value);
    return 1.0f;
}

int nfsu2_detail_size(int size, float factor)
{
    double s;
    if (size <= 0 || !(factor > 1.0f && factor <= 8.0f))
        return size;
    s = (double)size * factor;
    return s > 2e9 ? (size > 2000000000 ? size : 2000000000) : (int)s;
}

/* ---- hold A to skip a movie ---- */

int nfsu2_movie_skip_on(const char *value)
{
    return !value || strcmp(value, "0") != 0;
}

void nfsu2_movie_pad(Nfsu2MovieSkip *m, uint32_t handle, int a_level, double now)
{
    int k = 0, down = a_level >= NFSU2_MOVIE_A_DOWN;

    for (int i = 0; i < NFSU2_MOVIE_PADS; i++) {
        if (m->pad[i].handle == handle) {
            k = i;
            break;
        }
        if (m->pad[i].read < m->pad[k].read)    /* a new handle takes the place of the pad not read for longest */
            k = i;
    }
    if (m->pad[k].handle != handle || !m->pad[k].down || now - m->pad[k].read > NFSU2_MOVIE_READ_GAP_S)
        m->pad[k].since = now;
    m->pad[k].handle = handle;
    m->pad[k].down = down;
    m->pad[k].read = now;
}

void nfsu2_movie_off(Nfsu2MovieSkip *m)
{
    m->open = 0;
}

void nfsu2_movie_path(Nfsu2MovieSkip *m)
{
    m->open = 0;
    m->path_new = 1;
}

int nfsu2_movie_frame(Nfsu2MovieSkip *m, uint32_t decoder, int on_screen, double now)
{
    if (decoder != m->decoder) {                /* another movie, with or without a new path */
        m->decoder = decoder;
        m->open = 0;
        m->path_ok = 0;
    }
    if (m->path_new) {
        m->path_new = 0;
        m->path_ok = 1;
    }
    if (!on_screen) {
        m->open = 0;
        return 0;
    }
    if (!m->open) {
        m->open = 1;
        m->ended = 0;
        m->start = now;
    }
    for (int i = 0; i < NFSU2_MOVIE_PADS && !m->ended; i++) {
        double from = m->pad[i].since > m->start ? m->pad[i].since : m->start;
        /* a microsecond of slack: 4.6 - 3.1 is a little less than 1.5 */
        if (m->pad[i].down && m->pad[i].read - from >= NFSU2_MOVIE_HOLD_S - 1e-6) {
            m->ended = 1;
            return 1;
        }
    }
    return 0;
}

/* ---- the game's menu rows, its text table, its volumes -------------------------------------------------------- */

int nfsu2_menu_step(uint32_t message, int choice, int n)
{
    if (n <= 0)
        return 0;
    if (choice < 0 || choice >= n)
        choice = 0;
    if (message == 0xB5971BF1u)
        return (choice + 1) % n;
    if (message == 0x9120409Eu)
        return (choice + n - 1) % n;
    return choice;
}

int nfsu2_text_repoint(uint32_t *pairs, uint32_t count, const uint32_t *hash, const uint32_t *addr, int n)
{
    int changed = 0;
    for (uint32_t i = 0; i < count; i++)
        for (int k = 0; k < n; k++)
            if (pairs[2 * i] == hash[k]) {
                changed += pairs[2 * i + 1] != addr[k];
                pairs[2 * i + 1] = addr[k];
                break;
            }
    return changed;
}

unsigned nfsu2_volumes_restore(float block[6], const float saved[6], unsigned have)
{
    unsigned changed = 0;
    for (int i = 0; i < 6; i++) {
        float v = saved[i];
        if (!(have & (1u << i)) || v != v)
            continue;
        v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
        if (block[i] != v) {
            block[i] = v;
            changed |= 1u << i;
        }
    }
    return changed;
}

unsigned nfsu2_volumes_differ(const float block[6], const float saved[6], unsigned have)
{
    unsigned bits = 0;
    for (int i = 0; i < 6; i++)
        if (!(have & (1u << i)) || block[i] != saved[i])
            bits |= 1u << i;
    return bits;
}

/* ---- pad replay rows ----------------------------------------------------------------------------------------- */

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

int nfsu2_pad_row(const char *line, unsigned long long *step, long *race, uint8_t pad[18])
{
    const char *p = line, *hex;
    char *end;
    unsigned long long st;
    long r;
    int i;

    while (*p == ' ' || *p == '\t')
        p++;
    if (*p < '0' || *p > '9')                   /* strtoull would take "-8" as a huge step */
        return 0;
    errno = 0;
    st = strtoull(p, &end, 10);                 /* strtoull / strtol say ERANGE; sscanf's %llu / %ld would not */
    if (errno || (*end != ' ' && *end != '\t'))
        return 0;
    for (p = end; *p == ' ' || *p == '\t'; p++)
        ;
    if (*p != '-' && (*p < '0' || *p > '9'))     /* strtol would read "no number" as 0 */
        return 0;
    errno = 0;
    r = strtol(p, &end, 10);
    if (errno || end == p || (*end != ' ' && *end != '\t'))
        return 0;
    for (hex = end; *hex == ' ' || *hex == '\t'; hex++)
        ;
    for (i = 0; i < 36; i++)
        if (hex_digit(hex[i]) < 0)
            return 0;
    for (p = hex + 36; *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'; p++)
        ;
    if (*p)
        return 0;
    for (i = 0; i < 18; i++)
        pad[i] = (uint8_t)(hex_digit(hex[2 * i]) << 4 | hex_digit(hex[2 * i + 1]));
    *step = st;
    *race = r;
    return 1;
}
