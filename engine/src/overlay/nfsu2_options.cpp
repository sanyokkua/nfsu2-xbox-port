// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The porting kit authors and the NFS Underground 2 (Xbox) port authors
//
// nfsu2_options.cpp: NFS Underground 2's table for the settings overlay (overlay/overlay_options.h; spec:
// porting-kit docs/settings-overlay.md, sections 7 and 8). Rows are the port's own: the Metal renderer's picture
// options and picture effects (their values in src/nfsu2_options_game.c; Resolution Scale, Picture and Car Reflections
// are also rows of the game's own Options > Video, nfsu2_hooks.c), the host's sound volume and the keyboard.
//
// Not here: 120 fps and Vibration.
// Detail Distance: nfsu2_hooks.c (sub_001C6900 and the car table).
//
// Live: every row. 60 fps changes between races (src/nfsu2_steplock.c), so a race never changes its step half way.
//
// No Frame Rate row: the races always run at the Xbox's 30 fps, the step lock (src/nfsu2_steplock.c); 60 fps
// changes the game's physics, so it is the one Tweak.
#include <cstdlib>
#include <cstring>

#include "core/overlay_core.h"
#include "overlay.h"
#include "overlay_options.h"

#ifndef NFSU2_PORT_VERSION
#define NFSU2_PORT_VERSION "dev"
#endif
#ifndef NFSU2_PORT_COMMIT
#define NFSU2_PORT_COMMIT "local"
#endif

using namespace ov;

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

// The game's Options rows (nfsu2_options_game.c) and the renderer's switches.
extern "C" {
int nfsu2_option_get(int which);
void nfsu2_option_set(int which, int choice);
void nv2a_mtl_post_reload(void);
void xa2_set_master_volume(float v);
extern volatile int nv2a_mtl_fps_overlay, nv2a_mtl_fps_corner, nv2a_mtl_fps_size;
extern volatile float nfsu2_detail_distance;   // nfsu2_hooks.c
extern volatile int nfsu2_wide_view;           // nfsu2_hooks.c
extern volatile int nfsu2_fps60_want;          // nfsu2_steplock.c
extern volatile int nv2a_mtl_no_speed_blur;         // mtl_render.m: 1 drops the speed blur's composite
void nfsu2_picture_set(const char *screen);    // apple/mac_main.c
}

enum { OPT_REFLECTIONS, OPT_SCALE, OPT_FXAA, OPT_ANISO, OPT_SQUARE };

static const char *const k_off_on[] = {"Off", "On"};
static const char *const k_01[] = {"0", "1"};
static const char *const k_wide_view[] = {"Game's own", "Hor+"};

// ---- Graphics ----
static const char *const k_display[] = {"Window", "Full Screen"};
static void apply_display(int choice, int at_start) {
  if (!at_start) overlay_request(choice ? OVERLAY_REQ_FULLSCREEN_ON : OVERLAY_REQ_FULLSCREEN_OFF, "");   // the main thread does it
}

static const char *const k_scale[] = {"1x", "1.5x", "2x", "2.5x", "3x", "4x", "5x", "6x", "7x", "8x"};
static int get_scale(void) { return nfsu2_option_get(OPT_SCALE); }
static void set_scale(int choice) { nfsu2_option_set(OPT_SCALE, choice); }

static const char *const k_screen[] = {"4:3", "16:9", "Screen"};
static const char *const k_screen_v[] = {"4:3", "fit", "screen"};   // "fit" kept: the 16:9 of earlier versions
static void apply_picture(int choice, int at_start) {   // at start the host has set the shape already (set_picture_shape)
  if (!at_start) nfsu2_picture_set(k_screen_v[choice]);
}


static void apply_wide_view(int choice, int) { nfsu2_wide_view = choice; }
static void apply_fps_counter(int choice, int) { nv2a_mtl_fps_overlay = choice; }
static const char *const k_fps_corner[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
static const char *const k_fps_corner_v[] = {"top_left", "top_right", "bottom_left", "bottom_right"};
static void apply_fps_corner(int choice, int) { nv2a_mtl_fps_corner = choice; }
static const char *const k_fps_size[] = {"Small", "Medium", "Large"};
static const char *const k_fps_size_v[] = {"small", "medium", "large"};
static void apply_fps_size(int choice, int) { nv2a_mtl_fps_size = choice; }

static int get_fxaa(void) { return nfsu2_option_get(OPT_FXAA); }
static void set_fxaa(int choice) { nfsu2_option_set(OPT_FXAA, choice); }
static const char *const k_aniso[] = {"Off", "2x", "4x", "8x", "16x"};
static int get_aniso(void) { return nfsu2_option_get(OPT_ANISO); }
static void set_aniso(int choice) { nfsu2_option_set(OPT_ANISO, choice); }
static int get_square(void) { return nfsu2_option_get(OPT_SQUARE); }
static void set_square(int choice) { nfsu2_option_set(OPT_SQUARE, choice); }
static const char *const k_refl[] = {"Off", "On", "Every frame"};
static int get_refl(void) { return nfsu2_option_get(OPT_REFLECTIONS); }
static void set_refl(int choice) { nfsu2_option_set(OPT_REFLECTIONS, choice); }

static const char *const k_detail[] = {"Original", "2x", "4x", "6x", "8x"};
static const char *const k_detail_v[] = {"1", "2", "4", "6", "8"};
static void apply_detail(int choice, int) { static const float k[] = {1.0f, 2.0f, 4.0f, 6.0f, 8.0f}; nfsu2_detail_distance = k[choice]; }

static void apply_fps60(int choice, int) { nfsu2_fps60_want = choice; }

static void apply_motion_blur(int choice, int) { nv2a_mtl_no_speed_blur = !choice; }

static const char *const k_gamma[] = {"Original", "Modern", "Warm"};
static const char *const k_gamma_v[] = {"original", "modern", "warm"};
static void apply_gamma(int, int at_start) {          // the core has already set NFSU2_GAMMA
  if (!at_start) nv2a_mtl_post_reload();
}

// Bloom + AO was removed after the 2026-12-17 play test: the screen-space AO shaded flat road in hard bands under
// bridges and street lights (docs/PORTING.md section 33). The renderer keeps NFSU2_AO for tests only.
static const char *const k_fx[] = {"Off", "Bloom"};
static const char *const k_fx_v[] = {"off", "bloom"};
static void apply_fx(int choice, int at_start) {
  // NFSU2_AO and NFSU2_BLOOM are what the renderer reads. At start a value set by hand wins; on a change always.
  setenv("NFSU2_AO", "0", !at_start);
  setenv("NFSU2_BLOOM", choice == 0 ? "0" : "0.35", !at_start);
  if (!at_start) nv2a_mtl_post_reload();
}

// ---- Sound ----
static const char *const k_pct[] = {"0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%"};
static const char *const k_pct_v[] = {"0", "10", "20", "30", "40", "50", "60", "70", "80", "90", "100"};
static void apply_volume(int choice, int) { xa2_set_master_volume((float)choice / 10.0f); }

// ---- Controls ----
static const char *const k_kbd[] = {"Off", "Without a controller", "Always"};
static const char *const k_kbd_v[] = {"0", "1", "2"};
static void apply_keyboard(int choice, int) {        // the choice's value, as the kit's keys mode (NFSU2_KEYBOARD: 0, 1, 2)
  static const int mode[] = {KEYS_OFF, KEYS_NO_PAD, KEYS_ALWAYS};
  overlay_set_keys_mode(mode[choice]);
}

// ---- the table ----
static const OverlayRow g_rows[] = {
  // Graphics
  {OV_GRAPHICS, "Display", "Display mode",
   "Shows the game in a window or on the whole screen.", "Full Screen covers the whole display, also around the notch.",
   "None. F11 also switches, for this run only.",
   k_display, COUNT(k_display), 1, 0, 0, "NFSU2_FULLSCREEN", k_01, apply_display, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Resolution Scale",
   "Draws the game with more dots than the Xbox did.", "A sharper picture in races and menus. Movies stay as they were.",
   "Bigger scales need a faster Mac and more memory (8x: about 1.2 GB for the whole game). If the Mac cannot keep up, the "
   "whole game runs slower; on an M1 Pro, 6x still holds the game's 30 fps and 8x does not (about 29.4). With the 60 fps "
   "tweak, 3x held 60 in play and 4x dropped to about 30 in thick tyre smoke. Also in the game: Options > Video.",
   k_scale, COUNT(k_scale), 5, 0, 0, 0, 0, 0, get_scale, set_scale, 0, 0, 0},
  {OV_GRAPHICS, 0, "Picture",
   "Chooses the shape of the picture. 4:3 is the Xbox's own; 16:9 and Screen show more at the sides.",
   "Screen takes this display's shape: no bars on a 16:10 Mac. Nothing is ever cut off.",
   "None. Wider than 16:9 stays 16:9. Also in the game: Options > Video.",
   k_screen, COUNT(k_screen), 1, 0, 0, "NFSU2_SCREEN", k_screen_v, apply_picture, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Wide view",
   "Chooses how 16:9 and Screen widen the picture. Game's own is the Xbox's widescreen: the 4:3 width with less above "
   "and below. Hor+ keeps the full 4:3 height and adds more at the sides.",
   "Hor+ shows more of the street and keeps the car at its 4:3 size. Game's own shows the car bigger, exactly as the Xbox did.",
   "Hor+ shows more traffic at the sides, and the game handles cars it can see a little differently, so a race can come "
   "out slightly different. The physics stay the same. Only at 16:9 and Screen; 4:3 is always the Xbox's own picture.",
   k_wide_view, COUNT(k_wide_view), 0, 0, 0, "NFSU2_WIDE_VIEW", k_01, apply_wide_view, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Show FPS",
   "Shows two numbers in a corner: the top one is the frames shown each second, the bottom one is the slowest frame of that second, in milliseconds.",
   "Small numbers with a thin dark outline, no box. At the Xbox's 30 pictures a second the slowest frame is about 33 ms; 60 pictures a second is about 17 ms.",
   "None. The top number is green at 29 and above (the game's own 30), yellow below 29, red below 24. Cmd+Option+F also switches it.",
   k_off_on, COUNT(k_off_on), 0, 0, 0, "NFSU2_FPS_COUNTER", k_01, apply_fps_counter, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "FPS Corner",
   "Chooses the corner of the screen where the two numbers are drawn.",
   "The numbers move to the top or bottom, left or right corner of the screen.",
   "None. It only matters while Show FPS is On.",
   k_fps_corner, COUNT(k_fps_corner), 0, 0, 0, "NFSU2_FPS_CORNER", k_fps_corner_v, apply_fps_corner, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "FPS Size",
   "Chooses how big the two numbers are.",
   "Small is the least in the way. Large is easy to read from a distance.",
   "None. It only matters while Show FPS is On.",
   k_fps_size, COUNT(k_fps_size), 1, 0, 0, "NFSU2_FPS_SIZE", k_fps_size_v, apply_fps_size, 0, 0, 0, 0, 0},

  {OV_GRAPHICS, "Quality", "Anti-Aliasing",
   "Smooths the jagged edges of the picture.", "Cleaner edges on cars, buildings and menus.",
   "A little slower on older Macs.",
   k_off_on, COUNT(k_off_on), 1, 0, 0, 0, 0, 0, get_fxaa, set_fxaa, 0, 0, 0},
  {OV_GRAPHICS, 0, "Anisotropic Filtering",
   "Keeps roads and walls sharp when you see them at a slant.", "Clearer road markings far ahead.",
   "16x costs a little speed on older Macs.",
   k_aniso, COUNT(k_aniso), 4, 0, 0, 0, 0, 0, get_aniso, set_aniso, 0, 0, 0},
  {OV_GRAPHICS, 0, "Square Pixels",
   "Draws the picture on a grid of square dots instead of stretching the Xbox's 4:3 grid across the wide screen.",
   "A slightly sharper picture, most of all on thin upright lines. The scene itself does not change.",
   "A little slower at big scales.",
   k_off_on, COUNT(k_off_on), 1, 0, 0, 0, 0, 0, get_square, set_square, 0, 0, 0},
  {OV_GRAPHICS, 0, "Car Reflections",
   "Lets car paint and glass reflect the city around them. The reflection is drawn on the six sides of a box around the "
   "car; On is the Xbox's own: it redraws some sides every frame and the others every other frame. Every frame redraws "
   "all six each frame. Also in the game: Options > Video.",
   "Shiny cars in races, the garage and the menus. Every frame: every side of the reflection is new each frame, so none "
   "lags a frame behind the others.",
   "A little slower when on; Every frame draws about a third more reflection sides. The race itself does not change.",
   k_refl, COUNT(k_refl), 1, 0, 0, 0, 0, 0, get_refl, set_refl, 0, 0, 0},
  {OV_GRAPHICS, 0, "Detail Distance",
   "Keeps the detailed models of buildings, trees, signs and cars on screen farther away. The game swaps to simpler models, "
   "or hides small things, when they look small on the Xbox's 640x480 screen.",
   "Fewer objects that change or pop in as you drive up to them. Original swaps at the Xbox's distances.",
   "A little more to draw: 6x and 8x keep far more detail and cost the most. The race itself does not change.",
   k_detail, COUNT(k_detail), 2, 0, 0, "NFSU2_DETAIL_DISTANCE", k_detail_v, apply_detail, 0, 0, 0, 0, 0},

  {OV_GRAPHICS, "Look", "Gamma",
   "Changes how bright the whole picture is.", "Original is the Xbox's look. Modern is brighter. Warm is yellower and darker.",
   "Movies and menus change too.",
   k_gamma, COUNT(k_gamma), 0, 0, 0, "NFSU2_GAMMA", k_gamma_v, apply_gamma, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Effects",
   "Adds a soft glow around bright lights: street lamps, neon and headlights.",
   "Races and the garage glow a little. The 2D menus and movies do not change.",
   "A little slower, mostly at big scales.",
   k_fx, COUNT(k_fx), 0, 0, 0, "NFSU2_EFFECTS", k_fx_v, apply_fx, 0, 0, 0, 0, 0},
  {OV_GRAPHICS, 0, "Motion Blur",
   "The game's own speed blur: when the car goes fast, a soft copy of the street is laid over the picture. On is the "
   "Xbox's look.",
   "On: the street smears a little at speed, more the faster you go; your car and the speedometer stay sharp. Off: the "
   "picture stays sharp at every speed.",
   "None. Only the picture changes, at once; the race itself does not change.",
   k_off_on, COUNT(k_off_on), 1, 0, 0, "NFSU2_MOTION_BLUR", k_01, apply_motion_blur, 0, 0, 0, 0, 0},

  // Sound
  {OV_SOUND, 0, "Master Volume",
   "Sets how loud the whole game is.", "Music, engines and effects all change together.",
   "None. The game's own sliders in Options > Audio still work on top.",
   k_pct, COUNT(k_pct), 10, 0, 0, "NFSU2_VOLUME", k_pct_v, apply_volume, 0, 0, 0, 0, 0},

  // Tweaks: change the original game
  {OV_TWEAKS, 0, "60 fps",
   "Runs races at 60 pictures a second instead of the Xbox's 30, with a shorter game step.",
   "Smoother motion in races. Menus run at 60 either way.",
   "Not the Xbox's own physics: the game takes twice as many shorter steps. Measured: the cars feel the same, but "
   "take about 3 to 6 percent longer to reach 60 and 100 km/h, so lap times and races can come out a little different. "
   "Changes at once in the menus; during a race, from the next race, so a race never changes half way.",
   k_off_on, COUNT(k_off_on), 0, 0, 1, "NFSU2_FPS60", k_01, apply_fps60, 0, 0, 0, 0, 0},

  // Controls (the diagram, the test and the key table come from the core)
  {OV_CONTROLS, 0, "Keyboard as Controller",
   "Lets the keyboard play the game like a controller.", "W and S drive, A and D or the arrows steer, and Enter, Esc and Space act as buttons.",
   "Always keeps it on next to a controller, as a second controller: player 2 can use the keyboard.",
   k_kbd, COUNT(k_kbd), 1, 0, 0, "NFSU2_KEYBOARD", k_kbd_v, apply_keyboard, 0, 0, 0, 0, 0},
};

// The folders the running game really uses: NFSU2_GAME_DIR (a test run, tools/play.sh, or what apple_player_setup() took from
// paths.ini) and XDG_DATA_HOME (the saves). Unset: the overlay's own paths.ini reading gives the same answer (logs always).
static void nfsu2_paths(OverlayPaths *out) {
  out->game = getenv("NFSU2_GAME_DIR");
  out->saves = getenv("XDG_DATA_HOME");
}
// stick_as_dpad 0: the Xbox console has sticks, the field does nothing here.
static const OverlayGameInfo g_info = {"NFS Underground 2", "Xbox", OV_PAD_XBOX, nfsu2_paths, 0};

// What each control does in the game and its default keys. Seen in NFSU2 (docs/settings-audit.md, Controls): A selects and
// B goes back in the menus (the pause menu's own hints), Start pauses, R accelerates, and the left stick steers (Options >
// Player > "Steer With: Left Thumbstick" is the default), so the D-pad's left and right do not steer by default. The other
// buttons' race functions are not yet checked against the game's own screens. The keys are the ones
// the keyboard-as-controller always had (arrows, A/D, W/S, Enter, Esc, Space, Left Shift, Q/E, Tab, P, I/J/K/L), tied to the
// pad's positions: they act as that pad button, whatever the label here says. "|" separates several keys; Return is on A and
// Start, as it always was ("press START", select, pause). An axis lists its negative keys second (left, down on a Y that is up).
static const OverlayControl g_controls[] = {
  {XB_R, "Throttle", "W", nullptr},
  {XB_L, "Brake, reverse", "S", nullptr},
  {XB_A, "E-brake; select in menus", "Return|Keypad Enter", nullptr},
  {XB_B, "Nitrous; back in menus", "Escape|Backspace", nullptr},
  {XB_X, "Shift up", "Space", nullptr},
  {XB_Y, "Shift down; help in menus", "Left Shift", nullptr},
  {XB_BLACK, "Look back", "E", nullptr},
  {XB_WHITE, "Change camera", "Q", nullptr},
  {XB_START, "Pause", "P|Return|Keypad Enter", nullptr},
  {XB_BACK, "Reset car", "Tab", nullptr},
  {XB_UP, "Menus", "Up", nullptr},
  {XB_DOWN, "Menus", "Down", nullptr},
  {XB_LEFT, "Menus", "Left", nullptr},
  {XB_RIGHT, "Menus", "Right", nullptr},
  {XB_LSTICK_X, "Steer; menus", "Right|D", "Left|A"},
  {XB_LSTICK_Y, "Menus", "Up", "Down"},
  {XB_RSTICK_X, "Not used", "L", "J"},
  {XB_RSTICK_Y, "Not used", "I", "K"},
};

static const char *const g_about[] = {
  "Built on xboxrecomp (sp00nz, MIT), xemu (LGPL-2.1) and nfsu1-sw. Thanks to nfsu2-sw, nfsu2-ios and"
  " NFSU2Deadware. Full credits: the README.",
  "Not affiliated with Electronic Arts or Microsoft. Build " NFSU2_PORT_COMMIT ", macOS arm64, Metal.",
  nullptr,
};

// The game's own Options > Video has a Picture row too (nfsu2_hooks.c). It reads and changes this table's row, so the
// two always agree and settings.ini keeps the choice. Called on the game thread; row_choose takes the core's lock to save.
static const OverlayRow *picture_row(void) {
  for (const OverlayRow &r : g_rows)
    if (r.key && !std::strcmp(r.key, "NFSU2_SCREEN")) return &r;
  return nullptr;
}

extern "C" {
int nfsu2_picture_get(void) {
  const OverlayRow *r = picture_row();
  return r ? ov::row_value(r) : 1;
}

void nfsu2_picture_choose(int choice) {
  if (const OverlayRow *r = picture_row()) ov::row_choose(r, choice);
}

// The host's quit: settings.ini written once more (the overlay also writes it at each change).
void nfsu2_settings_flush(void) { ov::settings_save(); }

const OverlayRow *overlay_game_rows(int *count) { *count = COUNT(g_rows); return g_rows; }
const OverlayGameInfo *overlay_game_info(void) { return &g_info; }
const OverlayControl *overlay_game_controls(int *count) { *count = COUNT(g_controls); return g_controls; }
const char *const *overlay_game_about(void) { return g_about; }
}
