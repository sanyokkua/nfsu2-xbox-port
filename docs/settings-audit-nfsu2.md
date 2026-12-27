# Settings audit: Need for Speed: Underground 2

The proof for each row of the settings menu (`games/nfsu2/options.cpp`, `games/common/engine_rows.inc` and the rows of the menu's core).

The rule: a setting may only make the game better, never worse. What cannot be proven is off by default, or marked experimental. The original stays as a choice.
Choices rise from left to right, the original, off or lowest first. The names, choices and defaults are also in
`games/nfsu2/menu.json`.

Status: **proven**, **partly** (the gap is named), **not proven**. Measured on a MacBook Pro M1 Pro, built-in 3456x2234 display, AC power.

## 1. Method

- **Runs:** a throwaway `HOME` and a copy of the game files for each run, one game at a time.
- **The proof race** ([step-lock-30.md](research/step-lock-30.md), section 6): Quick Race, Circuit, Resort Loop, Peugeot 206, automatic, 4 racers and
  12 traffic cars, `NFSU2_SEED=1234ABCD`, `NFSU2_PAD_STEPS="200:rt:6000"`. The green light is at race step 330.
- **"Identical":** every field before `|` of every line of `NFSU2_STEP_LOG` is equal over about 4,775 race steps, a lap for every racer. Left out: `in=`, the frame time of the host.
- **Pictures:** `NFSU2_SHOTS` writes the race picture before the picture effects, `NFSU2_PAUSE_TEST=<step>:shot` the finished one. `diff` is the mean difference per
  channel (0 to 255), `edge` the mean gradient (sharpness). Two runs with equal settings differ by 0.01.
- **Live:** the menu paused a race and changed each row one step and back, with a picture after each change. The noise there is 0.3 to 0.5, because the pause menu moves.
- **Cost:** section 4. GPU times vary by 2 to 3 ms between runs of one setting, so only larger differences count.

## 2. The rows

### Graphics

Defaults are in bold.

| Row (key) | Choices | How it works | Proof | Default against the original | Status |
|---|---|---|---|---|---|
| Display mode (`RECOMP_FULLSCREEN`) | Window, **Full Screen** | the host's window | shared code; runs in a window and in full screen | the Xbox filled the TV | partly: the switch itself was not recorded in this game |
| Resolution Scale (`scale=` in `nfsu2x_options.txt`) | 1x, 1.5x, 2x, 2.5x, 3x, 4x, 5x, 6x, 7x, 8x; **the display's best step, at most 6x**, 4x when the display is unknown | `options_game.c`, `nv2a_vk_scale_pct` | 1x, 4x and 5x identical; 1x to 6x hold 30 fps, 8x does not (sections 4 and 6); live 4x, 3x, 4x | sharper | proven; with Frame Rate 60 above 1x only by the frame counter in play |
| Aspect Ratio (`RECOMP_SCREEN`) | 4:3, **16:9**, Screen | `picture_frame` in `hooks.c` | 4:3, 16:9 and Screen (1.547) identical; the race display is whole in all three; live in a race; no cost | the game's own 4:3 and its own 16:9 | proven; Screen only at 1.547 |
| Wide view (`NFSU2_WIDE_VIEW`) | **Game's own**, Hor+ | the camera's angle word, `hooks.c` | live; Hor+ shows more at the sides. **Not drawing only:** replays of one drive at two shapes under Hor+ part after 2,500 to 4,500 race steps. Under Game's own every shape gives the same race. The help says so | the original | proven |
| Show FPS (`RECOMP_FPS_COUNTER`) | **Off**, On | the renderer's counter | live | the original | proven |
| FPS Corner (`RECOMP_FPS_CORNER`) | **Top left**, Top right, Bottom left, Bottom right | the same | table test, shared code | - | partly: corners not pictured one by one |
| FPS Size (`RECOMP_FPS_SIZE`) | Small, **Medium**, Large | the same | table test, shared code | - | partly: sizes not pictured one by one |
| Anti-Aliasing (`fxaa=`) | Off, **On** | `nv2a_vk_fxaa` | identical; edge 4.02 Off (jagged), 3.93 On | smoother, no cost seen | proven |
| Anisotropic Filtering (`aniso=`) | Off, 2x, 4x, 8x, **16x** | `nv2a_vk_aniso` | identical; Off blurs the road far ahead (edge 3.86 against 3.93) | sharper, no cost seen | proven for Off and 16x |
| Square Pixels (`square=`) | Off, **On** | `nv2a_vk_square` | identical; Off is softer across (edge 3.86 against 3.93) | slightly sharper | proven |
| Car Reflections (`reflections=`) | Off, **On**, Every frame | the game's table of cube faces | identical; pictures and cost in [PORTING-nfsu2.md](PORTING-nfsu2.md), section 17 | the original | proven |
| Detail Distance (`NFSU2_DETAIL_DISTANCE`) | Original, 2x, **4x**, 6x, 8x | the scenery size and the cars' distance tables | section 3 | detailed models farther away | proven; 2x and 6x only live |
| Gamma (`RECOMP_GAMMA`) | **Original**, Modern, Warm | the last picture pass | identical; Modern is brighter by 8 of 255. The game loads an identity gamma table, so Original is its plain picture | the original | proven; Warm by the shared code |
| Bloom (`RECOMP_EFFECTS`) | **Off**, On | the picture effects; sets `RECOMP_BLOOM` 0.35 and `RECOMP_AO` 0 | identical; diff 0.63 On; cost under the spread; live | the original | proven; "the 2D menus and movies do not change" not checked |
| Sharpening (`RECOMP_SHARPENING`) | **Off (Original)**, 25 to 100 % | the last picture pass, `picture_colour.h` | the kit's picture test (`tests/post/run.sh`): the default changes no pixel, other values equal the formula to 1 of 255 | the original | proven for the formula; not judged in play |
| Saturation (`RECOMP_SATURATION`) | 0 to 200 %, **100 %** | the same | the same test | the original | proven for the formula; not judged in play |
| Warmth (`RECOMP_WARMTH`) | -100 to +100, **+0** | the same | the same test | the original | proven for the formula; not judged in play |
| HDR (`RECOMP_HDR`) | **Off**, On | a brighter drawable, only on an HDR screen; needs a restart | the formula in the same test | the original | experimental: not judged by eye on an HDR screen |
| Motion Blur (`NFSU2_MOTION_BLUR`) | Off, **On** | leaves out one draw of the game | identical; pictures at speed in PORTING, section 17 | the original | proven |

### Sound

| Row (key) | Choices | How it works | Proof | Default against the original | Status |
|---|---|---|---|---|---|
| Master Volume (`RECOMP_VOLUME`) | 0 to **100 %** | a gain before the output limiter | shared code; the level at 100 % was measured, other steps not | the game's level | partly |
| Mute (`RECOMP_MUTE`) | **Off**, On | gain 0 at the output | table test: the row mutes and keeps the volume | the original | partly: not listened to in play |

### Controls

| Row (key) | Choices | Proof | Status |
|---|---|---|---|
| Keyboard as Controller (`RECOMP_KEYBOARD`) | Off, **Without a controller**, Always | without a controller, Return took the game from the movies into a race | partly: Off and Always not run |
| Controls list and picture | - | the game's own screens show: A selects, B goes back, Start pauses, and Options > Player > Steer With is the left stick, so the D-pad does not steer. The right trigger accelerates (proof race) | partly: the race use of A, B, X, Y, RB, LB, Back and the left trigger was not checked against a help screen of the game |
| Key changes | press a new key | A set to K: shown in the list, kept in `settings.ini` (`key.a`), and K reached the game as A | proven |
| Test controller and keys | action | a virtual controller's A lights up and is named; holding B ends the test | proven |
| Keyboard keys | reset | unit test (`input_map_test`) | proven |

### Tweaks

| Row (key) | Choices | Proof | Status |
|---|---|---|---|
| Frame Rate (`NFSU2_FPS60`) | **30 (Original)**, 60 | [step-lock-60.md](research/step-lock-60.md): two runs at 60 are identical, and what differs from 30 is measured. At 1x 60.00 fps after the intro, no frame over 33.3 ms. The race intro runs at 30 by design. A change during a race starts with the next one | proven, tagged "changes game" |

### Other

| Row | Proof | Status |
|---|---|---|
| Game files, Saves, Logs | Game files opened the right folder in Finder, behind the game; the others use the same code | proven for Game files |
| About | shows the version and the licences | partly: read in the code |
| All settings | in an installed game: after choosing 7x, Resolution Scale went back to the display's step; the other rows by the shared code | partly |
| Exit Game | asks first with Cancel chosen; then a clean exit with `settings.ini` written | proven |

## 3. Detail Distance default

4x is the default, for three reasons:

- the step logs at Original, 4x and 8x are identical over 4,775 race steps;
- models swap farther away: at race step 4,000 a taxi 40 m ahead is the coarse model at Original (no plate, no lettering) and the detailed one at 4x and 8x. The two looked the
  same there;
- GPU time was 11.6, 10.9 and 9.0 ms (Original, 4x, 8x) with equal memory: no cost above the spread.

## 4. Speed and memory

The table is in [PORTING-nfsu2.md](PORTING-nfsu2.md), Performance. Short: up to 4x no late frame; 6x holds 30 fps; 8x runs about 2 % slow. Memory for the whole
game: about 350 MB at 1x, 0.5 GB at 4x, 0.8 GB at 6x, 1.2 GB at 8x. Aspect Ratio costs nothing measurable.

## 5. Pause and saves

- **Pause:** opened while driving and in the countdown the menu pauses the race; opened in the fly-by of the intro it pauses a moment later. The pause is
  exact ([PORTING-nfsu2.md](PORTING-nfsu2.md), section 21). Not tested: the end of a race.
- **Settings:** `player/settings.ini` keeps only rows that differ from their default. `player/nfsu2x_options.txt` keeps the game's rows and the volume levels. Two starts with
  nothing changed write no row (table test).
- **Saves:** a profile made in the installed game loads at the next start and after an update.

## 6. Resolution Scale

- **Base size:** 640x480 at 4:3, 853x480 at 16:9 with Square Pixels (a 5x frame is 4267x2400). Each choice names its size and class (`5x  4267×2400  4K`), and the
  help names the best step for the display.
- **First start:** without a chosen step the game takes the smallest one that reaches the display's lines, at most 6x. A 3456x2234 display gives 5x. A chosen step is kept; `scale=` is written then, and after Reset to default.

### Resolution Scale cap

The proof race at the menu's defaults in a 1280x720 window, 30 fps, about 65 s. Pass: p99 at most 34 ms and no second under 28 fps.

| Step (size at 16:9) | Run | fps | p99, ms | Slowest second, fps | Seconds under 28 | GPU p50 / p99, ms | Pass |
|---|---|---|---|---|---|---|---|
| 4x (3413x1920) | 1 | 30.02 | 33.70 | 29 | 0 | 13.6 / 19.2 | yes (one 69 ms frame) |
| 5x (4267x2400) | 1 | 30.02 | 33.48 | 29 | 0 | 13.6 / 16.9 | yes |
| 6x (5120x2880) | 1 | 30.02 | 33.48 | 30 | 0 | 17.1 / 20.2 | yes |
| 6x | 2 | 30.02 | 33.67 | 29 | 0 | 18.0 / 20.8 | yes (one 94 ms frame) |
| 7x (5973x3360) | 1 | 28.25 | 64.64 | 15 | 15 | 36.5 / 76 | no |
| 7x | 2 | 22.27 | 165.4 | 7 | 26 | - | no |

**Cap: 6x** (`GAME_SCALE_SMOOTH_MAX` in `games/nfsu2/game.cmake`). Both runs at 7x had other work on the Mac. The quiet run at 8x without Square Pixels (5120x3840, about as
many pixels as 7x at 16:9) points the same way: 29.43 fps, p99 63 ms.

## 7. Not proven

- The pause at a race end, and split screen.
- The race use of most controller buttons against a help screen of the game.
- "Movies stay as they were" (Resolution Scale) and "Movies and menus change too" (Gamma), as the help says.
- Two displays of different shape.
- Costs on other Macs than the M1 Pro, and 7x on a quiet Mac.
