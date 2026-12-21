/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * The values behind the renderer rows (Car Reflections, Resolution Scale, Anti-Aliasing, Anisotropic Filtering,
 * Square Pixels) and the game's six volume levels, and their file, nfsu2x_options.txt in the working directory (the
 * player folder). No guest memory here: the settings menu (overlay/nfsu2_options.cpp) reads and writes the rows through
 * nfsu2_option_get/set, the game's own Options > Video rows do the same (nfsu2_hooks.c), and the hooks hand the volume
 * levels in and out (nfsu2_volumes_saved/save). Every change is applied at once and written whole. */
#include "nfsu2_game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(NFSU2_METAL)
#define HAVE_VIDEO_ROWS 1
/* Renderer switches (mtl_render.m). A scale of 0 leaves the size to RECOMP_GL_SCALE. */
extern volatile int nv2a_vk_scale_pct, nv2a_vk_cube_maps, nv2a_vk_fxaa, nv2a_vk_aniso, nv2a_vk_square;
#else
#define HAVE_VIDEO_ROWS 0
#endif

enum { ROW_REFLECT, ROW_SCALE, ROW_AA, ROW_ANISO, ROW_SQUARE, ROW_TOTAL };
#define OPTIONS_FILE "nfsu2x_options.txt"

typedef struct {
    int n;
    const char *text[10];
    const int value[10];     /* what the choice means: percent, anisotropy level, or the flag itself */
} Row;

static const Row s_rows[ROW_TOTAL] = {
    { 3, { "Off", "On", "Every frame" }, { 0, 1, 2 } },
    { 10, { "1x", "1.5x", "2x", "2.5x", "3x", "4x", "5x", "6x", "7x", "8x" },
      { 100, 150, 200, 250, 300, 400, 500, 600, 700, 800 } },
    { 2, { "Off", "On" }, { 0, 1 } },
    { 5, { "Off", "2x", "4x", "8x", "16x" }, { 1, 2, 4, 8, 16 } },
    { 2, { "Off", "On" }, { 0, 1 } },
};

#ifdef NFSU2_METAL
#define DEFAULT_SCALE_CHOICE 5   /* 4x until the load asks the settings menu's table for this display's step */
int nfsu2_scale_first_choice(void);   /* overlay/nfsu2_options.cpp: the display's best step, at most the measured cap */
#else
#define DEFAULT_SCALE_CHOICE 1
#endif

static int s_choice[ROW_TOTAL] = { 1, DEFAULT_SCALE_CHOICE, 1, 4, 1 };
static int s_scale_saved;       /* the scale was chosen by the player (file or row), so the file keeps it */

/* The volume levels, in the order of the game's block (its +4 .. +0x18). The installer renames the 0.1.5 file's
 * volume lines to these keys (installer/install_steps.sh). */
static const char *const k_volume_key[6] = { "volume_speech", "volume_menu", "volume_game", "volume_effects",
                                             "volume_engine", "volume_tires" };
static float s_volume[6];
static unsigned s_volume_known;  /* bit i: s_volume[i] came from the file or a save */

const char *nfsu2_row_text(int row) { return s_rows[row].text[s_choice[row]]; }
int nfsu2_reflections_on(void) { return s_choice[ROW_REFLECT] != 0; }

static int value_of(int row) { return s_rows[row].value[s_choice[row]]; }


static void apply_reflections(void)
{
#if HAVE_VIDEO_ROWS
    nv2a_vk_cube_maps = value_of(ROW_REFLECT) != 0;
#endif
    nfsu2_refl_faces_every_frame(value_of(ROW_REFLECT) == 2);
}

static const char *reflections_text(void)
{
    static const char *const say[] = { "off", "on", "on, every face every frame" };
    return say[s_choice[ROW_REFLECT]];
}

static void apply_scale(void)
{
#if HAVE_VIDEO_ROWS
    nv2a_vk_scale_pct = value_of(ROW_SCALE);
#endif
}

static void apply_sampling(void)
{
#if HAVE_VIDEO_ROWS
    nv2a_vk_fxaa = value_of(ROW_AA);
    nv2a_vk_aniso = value_of(ROW_ANISO);
    nv2a_vk_square = value_of(ROW_SQUARE);
#endif
}

static void log_state(void)
{
#if HAVE_VIDEO_ROWS
    fprintf(stderr, "[options] car reflections %s, resolution scale %d%%%s, anti-aliasing %s, "
                    "anisotropic %dx, square pixels %s\n",
            reflections_text(), value_of(ROW_SCALE),
            nv2a_vk_scale_pct == 0 ? " (RECOMP_GL_SCALE)" : "",
            s_choice[ROW_AA] ? "on" : "off", value_of(ROW_ANISO), s_choice[ROW_SQUARE] ? "on" : "off");
#else
    fprintf(stderr, "[options] car reflections %s\n", reflections_text());
#endif
}

static void save_file(void)
{
    FILE *f = fopen(OPTIONS_FILE ".tmp", "w");   /* written whole, then renamed: a crash never leaves half a file */
    if (!f) {
        fprintf(stderr, "[options] cannot write " OPTIONS_FILE "\n");
        return;
    }
    fprintf(f, "reflections=%d\n", s_choice[ROW_REFLECT]);
    if (s_scale_saved)
        fprintf(f, "scale=%d\n", value_of(ROW_SCALE));
    fprintf(f, "fxaa=%d\naniso=%d\nsquare=%d\n", s_choice[ROW_AA], value_of(ROW_ANISO), s_choice[ROW_SQUARE]);
    for (int i = 0; i < 6; i++)
        if (s_volume_known & (1u << i))
            fprintf(f, "%s=%.2f\n", k_volume_key[i], s_volume[i]);
    if (fclose(f) != 0 || rename(OPTIONS_FILE ".tmp", OPTIONS_FILE) != 0) {
        fprintf(stderr, "[options] cannot write " OPTIONS_FILE "\n");
        remove(OPTIONS_FILE ".tmp");
    }
}

static int choice_for_value(int row, int value)
{
    for (int i = 0; i < s_rows[row].n; i++)
        if (s_rows[row].value[i] == value)
            return i;
    return -1;
}

/* "key=<number>": 1 and the number when the line is one of the six volume keys with a number after it. */
static int read_volume(const char *line, int *which, float *value)
{
    for (int i = 0; i < 6; i++) {
        size_t n = strlen(k_volume_key[i]);
        char *end;
        double v;
        if (strncmp(line, k_volume_key[i], n) || line[n] != '=')
            continue;
        v = strtod(line + n + 1, &end);
        if (end == line + n + 1)
            return 0;
        *which = i;
        *value = (float)v;
        return 1;
    }
    return 0;
}

static void read_file(void)
{
    char line[128];
    FILE *f = fopen(OPTIONS_FILE, "r");
    s_volume_known = 0;
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        int c;
        float v;
        if (!strncmp(line, "reflections=", 12))      s_choice[ROW_REFLECT] = line[12] == '0' ? 0 : line[12] == '2' ? 2 : 1;
        else if (!strncmp(line, "fxaa=", 5))         s_choice[ROW_AA] = line[5] != '0';
        else if (!strncmp(line, "square=", 7))       s_choice[ROW_SQUARE] = line[7] != '0';
        else if (!strncmp(line, "aniso=", 6)) {
            if ((c = choice_for_value(ROW_ANISO, atoi(line + 6))) >= 0)
                s_choice[ROW_ANISO] = c;
        } else if (!strncmp(line, "scale=", 6)) {
            if ((c = choice_for_value(ROW_SCALE, atoi(line + 6))) >= 0) {
                s_choice[ROW_SCALE] = c;
                s_scale_saved = 1;
            }
        } else if (read_volume(line, &c, &v)) {
            s_volume[c] = v;
            s_volume_known |= 1u << c;
        }
    }
    fclose(f);
}

/* The row shows the step nearest to RECOMP_GL_SCALE (a factor such as 2.4) until the player picks one. */
static void show_env_scale(const char *env)
{
    double want = strtod(env, NULL) * 100.0, best = 1e9;
    for (int i = 0; i < s_rows[ROW_SCALE].n; i++) {
        double d = fabs(s_rows[ROW_SCALE].value[i] - want);
        if (d < best) {
            best = d;
            s_choice[ROW_SCALE] = i;
        }
    }
}

void nfsu2_options_load(void)
{
    const char *env;
    read_file();
#if HAVE_VIDEO_ROWS
    if (!s_scale_saved) {   /* nothing saved: the step the settings menu's Reset all also goes back to */
        int c = nfsu2_scale_first_choice();
        if (c >= 0 && c < s_rows[ROW_SCALE].n)
            s_choice[ROW_SCALE] = c;
    }
#endif
    apply_reflections();
#if HAVE_VIDEO_ROWS
    env = getenv("RECOMP_GL_SCALE");
    if (!s_scale_saved && env && *env)
        show_env_scale(env);
    else
        apply_scale();
#else
    (void)env;
#endif
    apply_sampling();
    log_state();
}

/* One change, from the game's row or from the overlay. */
static void change(int row, int choice)
{
    s_choice[row] = choice;
    if (row == ROW_REFLECT)
        apply_reflections();
    else if (row == ROW_SCALE) {
        s_scale_saved = 1;
        apply_scale();
    } else
        apply_sampling();
    save_file();
    log_state();
}

void nfsu2_row_step(int row, int dir)
{
    int n = s_rows[row].n;
    change(row, (s_choice[row] + (dir > 0 ? 1 : n - 1)) % n);
}

int nfsu2_option_get(int which)
{
    if (which < 0 || which >= NFSU2_ROWS)
        return 0;
    return s_choice[which];
}

int nfsu2_option_count(int which)
{
    return which >= 0 && which < NFSU2_ROWS ? s_rows[which].n : 0;
}

void nfsu2_option_set(int which, int choice)
{
    if (which < 0 || which >= NFSU2_ROWS || choice < 0 || choice >= s_rows[which].n)
        return;
    change(which, choice);
}

unsigned nfsu2_volumes_saved(float out[6])
{
    memcpy(out, s_volume, sizeof s_volume);
    return s_volume_known;
}

void nfsu2_volumes_save(const float v[6])
{
    memcpy(s_volume, v, sizeof s_volume);
    s_volume_known = 0x3Fu;
    save_file();
}
