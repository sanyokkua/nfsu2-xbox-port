/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * nfsu2_options_game.c: file parse and write, row steps, the overlay's get/set, RECOMP_GL_SCALE, the six volume
 * levels. The renderer's
 * switches are plain variables here. Runs in a fresh temporary folder (the file is relative to the working dir). */
#define NFSU2_METAL 1
volatile int nv2a_vk_scale_pct, nv2a_vk_cube_maps, nv2a_vk_fxaa, nv2a_vk_aniso, nv2a_vk_square;
#include "../src/nfsu2_options_game.c"

#include <unistd.h>

static int s_first = 5;                  /* the settings menu's first-run step (nfsu2_options.cpp): 4x until a test sets it */
int nfsu2_scale_first_choice(void) { return s_first; }

static int s_every_frame = -1;           /* what the options last asked of the title's face schedule (nfsu2_hooks.c) */
void nfsu2_refl_faces_every_frame(int on) { s_every_frame = on; }

static int s_failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_failed = 1; } } while (0)

static void put_file(const char *text) { FILE *f = fopen("nfsu2x_options.txt", "w"); fputs(text, f); fclose(f); }
static void get_file(char *out, size_t n)
{
    FILE *f = fopen("nfsu2x_options.txt", "r");
    size_t got = f ? fread(out, 1, n - 1, f) : 0;
    out[got] = 0;
    if (f) fclose(f);
}

int main(void)
{
    char dir[] = "/tmp/nfsu2-opt-XXXXXX", text[512];
    if (!mkdtemp(dir) || chdir(dir)) return 2;

    /* no file, no variable: the game's own defaults, the ones the overlay table's `def` must name (nfsu2_table_test) */
    unsetenv("RECOMP_GL_SCALE");
    nfsu2_options_load();
    CHECK(!strcmp(nfsu2_row_text(0), "On") && !strcmp(nfsu2_row_text(1), "4x") && !strcmp(nfsu2_row_text(2), "On"));
    CHECK(!strcmp(nfsu2_row_text(3), "16x") && !strcmp(nfsu2_row_text(4), "On"));
    nv2a_vk_scale_pct = 0;                  /* as at process start, for the RECOMP_GL_SCALE case below */

    /* no scale saved: the settings menu's first-run step (the display's best, capped); a bad answer changes nothing */
    s_first = 4;
    nfsu2_options_load();
    CHECK(!strcmp(nfsu2_row_text(1), "3x") && nv2a_vk_scale_pct == 300);
    s_first = 42;
    nfsu2_options_load();
    CHECK(!strcmp(nfsu2_row_text(1), "3x"));
    s_first = 5;
    nfsu2_options_load();
    CHECK(!strcmp(nfsu2_row_text(1), "4x"));
    nv2a_vk_scale_pct = 0;

    /* no file, RECOMP_GL_SCALE=2.4: the row shows 2.5x, the renderer keeps following the variable */
    setenv("RECOMP_GL_SCALE", "2.4", 1);
    nfsu2_options_load();
    CHECK(nfsu2_option_get(1) == 3 && nv2a_vk_scale_pct == 0);
    CHECK(nv2a_vk_cube_maps == 1 && nv2a_vk_fxaa == 1 && nv2a_vk_aniso == 16 && nv2a_vk_square == 1);
    unsetenv("RECOMP_GL_SCALE");

    /* a change before the scale is chosen saves no scale line */
    nfsu2_option_set(0, 0);
    get_file(text, sizeof text);
    CHECK(!strcmp(text, "reflections=0\nfxaa=1\naniso=16\nsquare=1\n"));
    CHECK(nv2a_vk_cube_maps == 0 && !nfsu2_reflections_on() && s_every_frame == 0);

    /* reflections: the third choice draws them (as On) and redraws every face each frame; Off and On restore the
     * title's schedule; the file keeps the choice */
    nfsu2_row_step(0, -1);
    CHECK(nfsu2_option_get(0) == 2 && !strcmp(nfsu2_row_text(0), "Every frame"));
    CHECK(nv2a_vk_cube_maps == 1 && nfsu2_reflections_on() && s_every_frame == 1);
    get_file(text, sizeof text);
    CHECK(!strncmp(text, "reflections=2\n", 14));
    nfsu2_row_step(0, +1);
    CHECK(nfsu2_option_get(0) == 0 && s_every_frame == 0);
    put_file("reflections=2\n");
    nfsu2_options_load();
    CHECK(nfsu2_option_get(0) == 2 && s_every_frame == 1);
    put_file("reflections=0\n");
    nfsu2_options_load();
    CHECK(nfsu2_option_get(0) == 0 && s_every_frame == 0);

    /* choosing the scale applies it and saves it */
    nfsu2_option_set(1, 2);
    CHECK(nv2a_vk_scale_pct == 200);
    get_file(text, sizeof text);
    CHECK(!strcmp(text, "reflections=0\nscale=200\nfxaa=1\naniso=16\nsquare=1\n"));

    /* bad arguments change nothing */
    nfsu2_option_set(9, 1); nfsu2_option_set(-1, 1); nfsu2_option_set(1, 10); nfsu2_option_set(1, -1);
    CHECK(nfsu2_option_get(1) == 2 && nfsu2_option_get(9) == 0);

    /* steps wrap in both directions */
    nfsu2_option_set(1, 0);
    nfsu2_row_step(1, -1);
    CHECK(nfsu2_option_get(1) == 9 && nv2a_vk_scale_pct == 800);
    nfsu2_row_step(1, +1);
    CHECK(nfsu2_option_get(1) == 0 && nv2a_vk_scale_pct == 100);
    nfsu2_row_step(2, +1);
    CHECK(nfsu2_option_get(2) == 0 && nv2a_vk_fxaa == 0);
    CHECK(!strcmp(nfsu2_row_text(3), "16x"));
    {   /* the scale steps: 1x .. 8x, rising; the old saved values (150, 250, 400) keep their steps */
        static const int pct[] = {100, 150, 200, 250, 300, 400, 500, 600, 700, 800};
        for (int i = 0; i < 10; i++) {
            nfsu2_option_set(1, i);
            CHECK(nv2a_vk_scale_pct == pct[i]);
        }
        CHECK(!strcmp(nfsu2_row_text(1), "8x"));
        nfsu2_option_set(1, 0);
    }

    /* parse: unknown keys and invalid values are ignored; the first character decides a flag */
    put_file("reflections=1\nscale=150\nfxaa=0\naniso=8\nsquare=0\nbogus=1\naniso=7\nscale=123\nreflections\n");
    nfsu2_options_load();
    CHECK(nfsu2_option_get(0) == 1 && nfsu2_option_get(1) == 1 && nfsu2_option_get(2) == 0);
    CHECK(nfsu2_option_get(3) == 3 && nfsu2_option_get(4) == 0);
    CHECK(nv2a_vk_scale_pct == 150 && nv2a_vk_aniso == 8 && nv2a_vk_square == 0 && nv2a_vk_cube_maps == 1);
    s_first = 7;                            /* a saved scale wins over the first-run step */
    nfsu2_options_load();
    CHECK(nfsu2_option_get(1) == 1 && nv2a_vk_scale_pct == 150);
    s_first = 5;
    put_file("fxaa=2\nsquare=0abc\n");                     /* "2" is on, "0abc" is off */
    nfsu2_options_load();
    CHECK(nfsu2_option_get(2) == 1 && nfsu2_option_get(4) == 0);

    /* volumes: none saved yet; once saved they are written with the rows (two decimals) and read back */
    {
        float v[6], in[6] = { 0.5f, 0.25f, 1.0f, 0.0f, 0.75f, 0.3f };
        put_file("reflections=1\n");
        nfsu2_options_load();
        CHECK(nfsu2_volumes_saved(v) == 0);
        nfsu2_volumes_save(in);
        CHECK(nfsu2_volumes_saved(v) == 0x3Fu && v[1] == 0.25f && v[5] == 0.3f);
        get_file(text, sizeof text);
        CHECK(strstr(text, "reflections=1\n") != NULL);
        CHECK(strstr(text, "volume_speech=0.50\nvolume_menu=0.25\nvolume_game=1.00\nvolume_effects=0.00\nvolume_engine=0.75\n"
                          "volume_tires=0.30\n") != NULL);
        /* a row change keeps the volumes in the file */
        nfsu2_option_set(0, 0);
        get_file(text, sizeof text);
        CHECK(strstr(text, "volume_tires=0.30\n") != NULL && strstr(text, "reflections=0\n") != NULL);
        /* read back: some known, one bad, one out of range (kept as written: the game side clamps) */
        put_file("volume_menu=0.8\nvolume_tires=abc\nvolume_engine=1.5\n");
        nfsu2_options_load();
        CHECK(nfsu2_volumes_saved(v) == 0x12u && fabsf(v[1] - 0.8f) < 1e-6f && v[4] == 1.5f);
        /* any order; a key that is only a prefix of ours is not ours */
        put_file("volume_tires=0.10\nvolume_game=0.40\nvolume_speech=1.00\nvolume_effects=0.90\nvolume_menu=0.50\n"
                 "volume_engine=0.20\nvolume=0.70\n");
        nfsu2_options_load();
        CHECK(nfsu2_volumes_saved(v) == 0x3Fu && fabsf(v[0] - 1.0f) < 1e-6f && fabsf(v[5] - 0.1f) < 1e-6f);
    }

    /* an unwritable folder reports and does not crash */
    chdir("/");
    chdir(dir);
    puts(s_failed ? "nfsu2_options_test: FAILED" : "nfsu2_options_test: ok");
    return s_failed;
}
