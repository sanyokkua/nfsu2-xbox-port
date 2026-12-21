// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The NFS Underground (Xbox) port authors
//
// The port's overlay table follows the rules of the porting kit's docs/settings-overlay.md: every row has its three
// help parts, keyed rows have values, keys and default keys are used once, only "60 fps" sits in Tweaks, and the whole
// menu draws with it. The game's own functions are stubbed here.
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <unistd.h>

#include "../../overlay/core/overlay_core.h"
#include "../../overlay/tests/null_draw.h"
#include "../../overlay/tests/test.h"

using namespace ov;

static int g_opt[8], g_opt_sets[8], g_reload, g_volume_set;
extern "C" {
int nfsu2_option_get(int which) { return g_opt[which]; }
void nfsu2_option_set(int which, int choice) { g_opt[which] = choice; g_opt_sets[which]++; }
void nv2a_mtl_post_reload(void) { g_reload++; }
void xa2_set_master_volume(float) { g_volume_set++; }
volatile int nv2a_mtl_fps_overlay, nv2a_mtl_fps_corner, nv2a_mtl_fps_size;
volatile float nfsu2_detail_distance = -1.0f;
volatile int nfsu2_wide_view = -1;
volatile int nfsu2_fps60_want = -1;
volatile int nv2a_mtl_no_speed_blur = -1;
static std::string g_picture;
void nfsu2_picture_set(const char *screen) { g_picture = screen; }
int nfsu2_picture_get(void);
void nfsu2_picture_choose(int choice);
int nfsu2_scale_first_choice(void);
void nfsu2_scale_first_forget(void);
void nfsu2_settings_flush(void);
}

// The display the Resolution Scale row sees (the host's hook; 0 x 0 = unknown, as the core's weak default)
static int g_disp_w, g_disp_h;
int overlay_host_display_pixels(int *w, int *h) {
  if (!g_disp_w || !g_disp_h) return 0;
  *w = g_disp_w; *h = g_disp_h;
  return 1;
}

static bool filled(const char *s) { return s && *s; }
static const OverlayRow *find(const char *label) {
  int n = 0;
  const OverlayRow *rows = overlay_game_rows(&n);
  for (int i = 0; i < n; i++)
    if (!std::strcmp(rows[i].label, label)) return &rows[i];
  return nullptr;
}

// The kit's order rule: the original, lowest or off choice on the left, rising to the right.
#define CHECK_MSG_ORDER(r) do { const char *why = row_order_problem(&(r)); \
    if (why) std::fprintf(stderr, "order: %s: %s\n", (r).label, why); CHECK(why == nullptr); } while (0)

int main() {
  char tmpl[] = "/tmp/nfsu2_table_test_XXXXXX";
  if (!mkdtemp(tmpl)) return 2;
  setenv("HOME", tmpl, 1);
  unsetenv("NFSU2_FPS60");
  unsetenv("NFSU2_FPS_CAP");
  {   // an old settings.ini that asked for 60 fps, before the step lock: it must not turn the tweak on
    std::string dir = std::string(tmpl) + "/Library/Application Support/NFS Underground/player";
    CHECK(system(("mkdir -p '" + dir + "'").c_str()) == 0);
    FILE *f = std::fopen((dir + "/settings.ini").c_str(), "w");
    CHECK(f != nullptr);
    if (f) { std::fputs("fps=60\nNFSU2_FPS_CAP=60\n", f); std::fclose(f); }
  }
  core_load();
  core_init(0);

  int n = 0;
  const OverlayRow *rows = overlay_game_rows(&n);
  std::set<std::string> keys, labels;
  std::set<int> sections;
  for (int i = 0; i < n; i++) {
    const OverlayRow &r = rows[i];
    sections.insert(r.section);
    CHECK(filled(r.label) && filled(r.what) && filled(r.see) && filled(r.risk));
    CHECK(labels.insert(r.label).second);
    // only the 60 fps row changes the original game, and it is off by default
    CHECK((r.tweak != 0) == (r.section == OV_TWEAKS));
    CHECK(!r.tweak || (!std::strcmp(r.label, "60 fps") && r.def == 0));
    CHECK(r.choices && r.n > 0 && r.def >= 0 && r.def < r.n);
    for (int c = 0; c < r.n; c++) CHECK(filled(r.choices[c]));
    CHECK_MSG_ORDER(r);
    if (r.key) {
      CHECK(std::strncmp(r.key, "NFSU2_", 6) == 0 && r.values);
      CHECK(keys.insert(r.key).second);
      for (int c = 0; c < r.n; c++) CHECK(filled(r.values[c]));
    } else {
      CHECK(r.get && r.set);
    }
  }
  CHECK(n == 18);
  CHECK(sections.count(OV_GRAPHICS) && sections.count(OV_SOUND) && sections.count(OV_CONTROLS) && !sections.count(OV_OTHER));   // Other: the core's own rows
  CHECK(sections.count(OV_TWEAKS));

  int nc = 0;
  const OverlayControl *controls = overlay_game_controls(&nc);
  std::set<int> used;
  CHECK(nc == 18);
  for (int i = 0; i < nc; i++) {
    CHECK(controls[i].console_control >= 0 && controls[i].console_control < XB_COUNT);
    CHECK(filled(controls[i].function) && filled(controls[i].default_key));
    CHECK(used.insert(controls[i].console_control).second);
    // one key can sit on several controls (Return is A and Start); within a control no key twice
    const InputMap &m = core().map;
    for (const auto *l : {&m.key[controls[i].console_control], &m.key_neg[controls[i].console_control]})
      CHECK(std::set<std::string>(l->begin(), l->end()).size() == l->size());
    CHECK((controls[i].default_key_neg != nullptr) == control_is_axis(CONSOLE_XBOX, controls[i].console_control));
  }
  CHECK(input_map_keys_text(core().map.key[XB_A]) == "Return|Keypad Enter");
  CHECK(input_map_keys_text(core().map.key[XB_START]) == "P|Return|Keypad Enter");
  CHECK(std::string(overlay_game_info()->title) == "NFS Underground 2" && overlay_game_info()->pad == OV_PAD_XBOX);

  // rows do what they say
  const OverlayRow *fx = find("Effects");
  CHECK(fx != nullptr);
  CHECK(fx->def == 0 && std::string(fx->values[fx->def]) == "off");   // the default is the original look
  CHECK(fx->n == 2);                                        // Off, Bloom: Bloom + AO was removed (PORTING 33)
  row_choose(fx, 1);
  CHECK(std::string(getenv("NFSU2_AO")) == "0" && std::string(getenv("NFSU2_EFFECTS")) == "bloom" && g_reload == 1);
  row_choose(fx, 0);
  CHECK(std::string(getenv("NFSU2_AO")) == "0" && std::string(getenv("NFSU2_BLOOM")) == "0" && std::string(getenv("NFSU2_EFFECTS")) == "off");
  row_choose(fx, 1);
  CHECK(std::string(getenv("NFSU2_AO")) == "0" && std::string(getenv("NFSU2_BLOOM")) == "0.35");
  CHECK(find("Frame Rate") == nullptr);                     // the races always run at the Xbox's 30
  const OverlayRow *fps60 = find("60 fps");
  CHECK(fps60 != nullptr && !fps60->restart && std::string(fps60->key) == "NFSU2_FPS60");
  row_choose(fps60, 1);
  CHECK(nfsu2_fps60_want == 1);                             // live: the step lock takes it outside a race
  row_choose(fps60, 0);
  CHECK(nfsu2_fps60_want == 0);
  CHECK(std::string(getenv("NFSU2_FPS60")) == "0");        // the old fps=60 left it off
  CHECK(getenv("NFSU2_FPS_CAP") == nullptr);                // and the old key is not passed on
  row_choose(find("Gamma"), 1);
  CHECK(std::string(getenv("NFSU2_GAMMA")) == "modern" && g_reload == 4);
  {   // detail distance: Original first, live (the hook reads the value each call), 4x by default
    const OverlayRow *dd = find("Detail Distance");
    CHECK(dd && !dd->restart && !dd->tweak && dd->n == 5 && std::string(dd->choices[0]) == "Original");
    CHECK(std::string(dd->choices[4]) == "8x" && std::string(dd->values[4]) == "8" && dd->def == 2);
    CHECK(std::string(dd->key) == "NFSU2_DETAIL_DISTANCE" && std::string(dd->values[2]) == "4");
    row_choose(dd, 0);
    CHECK(nfsu2_detail_distance == 1.0f && std::string(getenv("NFSU2_DETAIL_DISTANCE")) == "1");
    row_choose(dd, 4);
    CHECK(nfsu2_detail_distance == 8.0f);
    row_choose(dd, 2);
    CHECK(nfsu2_detail_distance == 4.0f);
  }
  {   // wide view: the game's own first and the default (Hor+ changes which cars the game sees), live
    const OverlayRow *wv = find("Wide view");
    CHECK(wv && !wv->restart && !wv->tweak && wv->n == 2 && std::string(wv->choices[0]) == "Game's own");
    CHECK(std::string(wv->choices[1]) == "Hor+" && wv->def == 0 && std::string(wv->key) == "NFSU2_WIDE_VIEW");
    row_choose(wv, 0);
    CHECK(nfsu2_wide_view == 0 && std::string(getenv("NFSU2_WIDE_VIEW")) == "0");
    row_choose(wv, 1);
    CHECK(nfsu2_wide_view == 1);
  }
  {   // motion blur: the game's own blur (On) by default, Off drops its composite in the renderer, live
    const OverlayRow *mb = find("Motion Blur");
    CHECK(mb && !mb->restart && !mb->tweak && mb->n == 2 && std::string(mb->choices[0]) == "Off");
    CHECK(std::string(mb->choices[1]) == "On" && mb->def == 1 && std::string(mb->key) == "NFSU2_MOTION_BLUR");
    row_choose(mb, 0);
    CHECK(nv2a_mtl_no_speed_blur == 1 && std::string(getenv("NFSU2_MOTION_BLUR")) == "0");
    row_choose(mb, 1);
    CHECK(nv2a_mtl_no_speed_blur == 0 && std::string(getenv("NFSU2_MOTION_BLUR")) == "1");
  }
  {   // car reflections: Off, the game's own (On, the default), every face every frame; the game's rows keep the value
    const OverlayRow *cr = find("Car Reflections");
    CHECK(cr && !cr->restart && !cr->tweak && cr->n == 3 && cr->def == 1);
    CHECK(std::string(cr->choices[0]) == "Off" && std::string(cr->choices[1]) == "On" &&
          std::string(cr->choices[2]) == "Every frame");
    row_choose(cr, 2);
    CHECK(g_opt[0] == 2);                                   // OPT_REFLECTIONS
    row_choose(cr, 1);
    CHECK(g_opt[0] == 1);
  }
  row_choose(find("Show FPS"), 1);
  CHECK(nv2a_mtl_fps_overlay == 1);
  {   // the counter's corner and size: rising order, the old look (top left) first, Medium by default and Large = the old size
    const OverlayRow *corner = find("FPS Corner"), *size = find("FPS Size");
    CHECK(corner && size && corner->def == 0 && std::string(size->choices[size->def]) == "Medium");
    CHECK(size->n == 3 && std::string(size->choices[0]) == "Small" && std::string(size->choices[2]) == "Large");
    CHECK(corner->n == 4 && std::string(corner->choices[0]) == "Top left");
    for (int i = 0; i < corner->n; i++) { row_choose(corner, i); CHECK(nv2a_mtl_fps_corner == i); }
    for (int i = 0; i < size->n; i++) { row_choose(size, i); CHECK(nv2a_mtl_fps_size == i); }
    CHECK(std::string(getenv("NFSU2_FPS_CORNER")) == "bottom_right" && std::string(getenv("NFSU2_FPS_SIZE")) == "large");
    row_choose(corner, 0); row_choose(size, 1);
    // the help explains both numbers
    const OverlayRow *fps = find("Show FPS");
    CHECK(std::string(fps->what).find("frames") != std::string::npos && std::string(fps->what).find("milliseconds") != std::string::npos);
  }
  row_choose(find("Master Volume"), 3);
  CHECK(std::string(getenv("NFSU2_VOLUME")) == "30" && g_volume_set >= 1);
  row_choose(find("Resolution Scale"), 2);
  CHECK(g_opt[1] == 2);                                    // OPT_SCALE
  CHECK(!find("Picture")->restart);                         // live: the host reshapes the picture at once
  row_choose(find("Picture"), 2);
  CHECK(std::string(getenv("NFSU2_SCREEN")) == "screen" && g_picture == "screen");
  row_choose(find("Picture"), 0);
  CHECK(std::string(getenv("NFSU2_SCREEN")) == "4:3" && g_picture == "4:3");
  // the game's own Picture row (Options > Video) reads and sets this row: the menu shows its choice, the host reshapes
  CHECK(nfsu2_picture_get() == 0);
  nfsu2_picture_choose(1);
  CHECK(row_value(find("Picture")) == 1 && nfsu2_picture_get() == 1);
  CHECK(std::string(getenv("NFSU2_SCREEN")) == "fit" && g_picture == "fit");
  nfsu2_picture_choose(0);
  const OverlayRow *kb = find("Keyboard as Controller");
  CHECK(std::string(kb->values[kb->def]) == "1");          // the default stays "Without a controller"
  row_choose(kb, 2);
  CHECK(std::string(getenv("NFSU2_KEYBOARD")) == "2" && core().map.keys_mode == KEYS_ALWAYS);
  row_choose(kb, 0);
  CHECK(std::string(getenv("NFSU2_KEYBOARD")) == "0" && core().map.keys_mode == KEYS_OFF);
  row_choose(kb, 1);
  CHECK(std::string(getenv("NFSU2_KEYBOARD")) == "1" && core().map.keys_mode == KEYS_NO_PAD);

  // The defaults, one by one (docs/settings-audit.md): the Xbox's own value where the game had the setting, otherwise the
  // port's choice. The game-owned rows must also name the game's own defaults (nfsu2_options_test).
  static const char *const defaults[][2] = {
    {"Display mode", "Full Screen"}, {"Resolution Scale", "4x"}, {"Picture", "16:9"}, {"Show FPS", "Off"}, {"FPS Corner", "Top left"}, {"FPS Size", "Medium"},
    {"Anti-Aliasing", "On"}, {"Anisotropic Filtering", "16x"}, {"Square Pixels", "On"}, {"Car Reflections", "On"},
    {"Detail Distance", "4x"}, {"Motion Blur", "On"},
    {"Gamma", "Original"}, {"Effects", "Off"}, {"Master Volume", "100%"}, {"60 fps", "Off"},
    {"Keyboard as Controller", "Without a controller"}};
  for (const auto &d : defaults) {
    const OverlayRow *r = find(d[0]);
    CHECK(r != nullptr && std::string(r->choices[r->def]) == d[1]);
  }

  {   // Resolution Scale: the first run takes this display's best step (16:9, the Picture default), never above the
      // measured cap (GAME_SCALE_SMOOTH_MAX); an unknown display keeps 4x. Each choice names its size and tier.
    auto first = [](int w, int h) {
      g_disp_w = w; g_disp_h = h;
      nfsu2_scale_first_forget();
      const OverlayRow *r = find("Resolution Scale");
      int def = r ? r->def : -1;
      g_disp_w = 1280; g_disp_h = 800;                   // a later display read changes neither the row nor the game
      CHECK(r && find("Resolution Scale")->def == def && nfsu2_scale_first_choice() == def);
      return def;
    };
    const int cap = GAME_SCALE_SMOOTH_MAX ? (GAME_SCALE_SMOOTH_MAX <= 2 ? 2 * GAME_SCALE_SMOOTH_MAX - 2
                                                                      : GAME_SCALE_SMOOTH_MAX + 1) : 99;   // its index
    auto capped = [cap](int i) { return i < cap ? i : cap; };
    CHECK(first(0, 0) == capped(5));          // unknown: 4x
    CHECK(first(3456, 2234) == capped(6));    // 16" MacBook Pro: 1944 lines at 16:9, 4x has 1920: 5x
    CHECK(first(2560, 1440) == capped(4));    // 1440 lines: 3x
    CHECK(first(1920, 1080) == capped(3));    // 1080 lines: 2.5x (1200)
    CHECK(first(2560, 1664) == capped(4));    // MacBook Air 13": 1440 lines at 16:9: 3x
    const OverlayRow *sc = find("Resolution Scale");
    CHECK(sc && sc->visible && sc->get && !sc->key);
    if (sc && sc->visible) {
      g_opt[4] = 1;                           // Square Pixels on: the width follows 16:9
      g_opt[1] = 5;                           // 4x chosen
      g_disp_w = 2560; g_disp_h = 1440;
      const int picture_was = nfsu2_picture_get();
      nfsu2_picture_choose(0);                // 4:3: 640 wide with or without Square Pixels
      CHECK(sc->visible() == 1);
      CHECK(std::string(sc->choices[5]) == "4x  2560\xC3\x97" "1920  2K");
      nfsu2_picture_choose(1);                // 16:9
      CHECK(sc->visible() == 1);
      CHECK(std::string(sc->choices[0]) == "1x  853\xC3\x97" "480  SD");
      CHECK(std::string(sc->choices[1]) == "1.5x  1280\xC3\x97" "720  HD");
      CHECK(std::string(sc->choices[5]) == "4x  3413\xC3\x97" "1920  2K");
      CHECK(std::string(sc->choices[9]) == "8x  6827\xC3\x97" "3840  4K");
      std::string see = sc->see;
      CHECK(see.find("4x = 3413\xC3\x97" "1920 (2K QHD 1440p).") == 0);
      if (cap >= 4) CHECK(see.find("Best for this display (2560\xC3\x97" "1440 pixels): 3x, the smallest step that fills its 1440 lines. Steps above it only smooth edges") != std::string::npos);
      g_opt[1] = 4;                           // 3x: the best one
      sc->visible();
      CHECK(std::string(sc->see).find("This is the best step for this display") != std::string::npos);
      g_opt[4] = 0;                           // Square Pixels off: the surface stays 640 wide
      sc->visible();
      CHECK(std::string(sc->choices[5]) == "4x  2560\xC3\x97" "1920  2K");
      g_disp_w = g_disp_h = 0;
      sc->visible();
      CHECK(std::string(sc->see).find("The display size is unknown") != std::string::npos);
      if (GAME_SCALE_SMOOTH_MAX > 0 && GAME_SCALE_SMOOTH_MAX < 5) {   // a display that wants more than the cap
        g_disp_w = 3456; g_disp_h = 2234; g_opt[1] = cap;
        sc->visible();
        CHECK(std::string(sc->see).find("This is the best step for a steady frame rate") != std::string::npos);
        g_opt[1] = 9;
        sc->visible();
        CHECK(std::string(sc->see).find("can drop frames there") != std::string::npos);
      }
      g_disp_w = g_disp_h = 0; g_opt[1] = 0; g_opt[4] = 0;
      nfsu2_picture_choose(picture_was);
      first(0, 0);
    }
  }

  {   // Two starts with nothing changed store nothing (hp1-xbox-port f97a7ed): settings.ini keeps only rows the player
      // changed, so a quit (nfsu2_settings_flush) writes no row, and the load never sets Resolution Scale (the game
      // layer would then store scale= in nfsu2x_options.txt): the first-run step follows the display at every start.
    const std::string ini = settings_path();
    int nrows = 0;
    const OverlayRow *all = overlay_game_rows(&nrows);
    std::remove(ini.c_str());                      // a fresh install: no settings.ini yet
    for (int start = 0; start < 2; start++) {
      for (int i = 0; i < nrows; i++)
        if (all[i].key) unsetenv(all[i].key);      // a fresh process: no variable set by hand
      g_disp_w = start ? 1280 : 3456; g_disp_h = start ? 720 : 2234;
      nfsu2_scale_first_forget();
      const int sets = g_opt_sets[1];
      core_load();
      nfsu2_settings_flush();
      CHECK(g_opt_sets[1] == sets);                // Resolution Scale untouched by the load and the save
      std::string text;
      if (FILE *f = std::fopen(ini.c_str(), "r")) {
        char b[4096];
        size_t got = std::fread(b, 1, sizeof b, f);
        text.assign(b, got);
        std::fclose(f);
      }
      CHECK(text.find('=') == std::string::npos);  // no row stored (at most the title line)
      if (text.find('=') != std::string::npos) std::fprintf(stderr, "settings.ini after start %d:\n%s", start, text.c_str());
      CHECK(text.find("SCALE") == std::string::npos && text.find("scale") == std::string::npos);
    }
    CHECK(find("Resolution Scale")->def == nfsu2_scale_first_choice());   // the 720p display's step
    g_disp_w = g_disp_h = 0;
    nfsu2_scale_first_forget();
  }

  // every section draws with every row focused
  RecordingDraw d;
  menu_open();
  CHECK((int)visible_sections().size() == 5);
  for (int s : visible_sections()) {
    core().sec = s;
    for (int i = 0; i < (int)items(s).size(); i++) {
      core().item = i; core().zone = ZONE_ROWS;   // the menu opens on the sections; the help is the rows'
      d.clear();
      draw_menu(d, 1280, 720);
      CHECK(d.shapes > 10 && d.clips == 0 && d.has_text("What it does"));
    }
  }
  // every help text shows to its last word (the strip grows to fit; it used to drop lines past the fourth)
  for (float w : {960.0f, 1280.0f, 3456.0f}) {
    float h = w == 960.0f ? 720.0f : w == 3456.0f ? 2234.0f : 720.0f;
    for (int s : visible_sections()) {
      core().sec = s;
      for (int i = 0; i < (int)items(s).size(); i++) {
        const OverlayRow *r = items(s)[i].row;
        if (!r || items(s)[i].pad) continue;
        core().item = i; core().zone = ZONE_ROWS;
        d.clear(); draw_menu(d, w, h);
        for (const char *t : {r->what, r->see, r->risk}) {
          std::string text = t ? t : "", last = text.substr(text.find_last_of(' ') + 1);
          if (!d.has_text_containing(last.c_str()))
            std::fprintf(stderr, "help cut: %s at %gx%g: \"%s\"\n", r->label, w, h, last.c_str());
          CHECK(d.has_text_containing(last.c_str()));
        }
      }
    }
  }
  // the focused row (and every line of the 18-line key table) is inside the rows area, which ends above the help panel,
  // at several window shapes: the owner could not see the last rows of Graphics and Controls
  for (float w : {960.0f, 1280.0f, 2560.0f, 3456.0f}) {
    float h = w == 960.0f ? 720.0f : w == 3456.0f ? 2234.0f : w * 9 / 16;
    for (int s : visible_sections()) {
      core().sec = s;
      for (int i = 0; i < (int)items(s).size(); i++)
        for (int m = 0; m < (items(s)[i].pad ? core().ncontrols : 1); m++) {
          core().item = i; core().mapi = m; core().zone = ZONE_ROWS; core().follow = true;
          d.clear();
          draw_menu(d, w, h);
          CHECK(core().view_bottom <= core().help_top + 0.01f);
          CHECK(core().focus_valid && core().focus_top >= core().view_top - 0.5f && core().focus_bottom <= core().view_bottom + 0.5f);
        }
    }
  }
  return TEST_RESULT();
}
