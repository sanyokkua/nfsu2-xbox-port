# Settings audit (NFS Underground 2, Xbox, Mac port)

One line per row of the settings menu (`games/nfsu2/options.cpp`, plus the rows the kit's core adds). The
rule it is checked against: a setting may only make the game better, never worse; what cannot be proven is off by
default and marked experimental or hidden; the original stays; choices rise from left to right, the original, off or
lowest first. Status words: `proven`, `partly` (what is missing is named), `not proven` (with the reason).
Audited 2026-12-16 on branch `wip/audit` (from `migrate/kit-0.2.0` `112f3ec`; About still shows v0.1.5), Apple M1 Pro,
macOS 27, the built-in 3456 x 2234 panel (1728 x 1117 points), a window, on AC power.

The keys below are the names since the move to the porting kit's shared code (2026-12-24, `docs/PORTING.md`); the evidence was
taken with the names of its day. File names `nfsu2_*.c`, `engine/src/...` in the evidence are those of 0.2.3 and before: the
game's part is now in `games/nfsu2/`.

## 1. Method

- **Throwaway HOME** and an APFS clone of the disc for every run, one game at a time (a shared lock), the clone deleted
  afterwards. Other agents ran the game or builds between runs, never during one.
- **The proof race:** the step-lock route (`docs/research/step-lock-30.md`): Quick Race, Circuit, Resort Loop, Peugeot
  206, automatic, 4 racers and 12 traffic cars, the menus by `RECOMP_PAD_SCRIPT` (START 8 times, then A every 2.5 s),
  the race by `NFSU2_PAD_STEPS="200:rt:6000"` (throttle held from race step 200), `NFSU2_SEED=1234ABCD`, a 960x540
  window, 205 s. The race starts at about 46 s; the green light is at race step 330.
- **Drawing only:** `NFSU2_STEP_LOG`, every field before `|` of every main-loop step from race step 0 on: flow, race
  step, the step the title was given and its ticks, the game clock and the 60 Hz counter (relative to race step 0), the
  floor, the random state and all 16 cars (12 words each). Left out: `in=`, the frame time the title measured on the
  host, which the lock replaces (`used=`). 4,773-4,775 race steps per pair; every racer finished lap 1 inside it (the
  player at race step 2,710, the AI racers at 4,146, 4,370 and 4,385). Note: the absolute game clock at race step 0
  differed by 67 (1/4000 s units, one front-end step) between some runs although the proof setup sets it at the race
  setup; the race steps were identical anyway. That is a proof-tool detail, not a player-facing one.
- **Frames:** `NFSU2_SHOTS` writes the race picture (the render surface, before the picture effects) at fixed race steps
  (300, 700, 1000, 1500, 2000, 2500, 3000, 3500, 4000); `NFSU2_PAUSE_TEST=<step>:s` writes the presented frame (effects,
  gamma and anti-aliasing included) at the same steps. Because the race is identical, a frame pair differs only by the
  setting. Numbers: `diff` = mean absolute difference per channel (0-255), `>12` = share of pixels with a channel changed
  by more than 12, `bright` = change of mean brightness, `edge` = mean gradient (sharpness). **Noise:** two runs with
  the same settings (`audit-base-a`, `audit-base-b`): presented frame at race step 1000 diff 0.01 / 0.02 %, race
  surfaces 0.01-0.07 / up to 0.22 % (the car reflection faces).
- **Cost:** `tools/bench.sh` (section 4). GPU figures within one stage vary by about 2-3 ms between runs of the same
  stage, so only larger differences are read as cost.
- **Pads:** no physical pad. The keyboard was driven by key events through the overlay's key path (the dev tool
  `NFSU2_WATCH`), the pad by `RECOMP_PAD_CMD` and the overlay's injected pad.
- **Live:** run `audit-live`: the settings menu opened while driving (race clock 1092) paused the race; then the
  overlay's own script changed each row one step and back with the menu closed between and a presented frame after each
  change (`shots/audit-live/o0`-`o24`; the paused race with the title's pause menu behind). Noise there: about 0.3-0.5
  diff, because the pause menu animates.
- Evidence: logs in `runs/audit-*`, shots in `shots/audit-*` (the evidence folder, not in the repo).

## 2. The rows

Default `=` original means the default is what the Xbox game did. **Order** is "left to right rising" for every row
(`row_order_problem` in `nfsu2_table_test`, which passes, and read by hand).

### Graphics

| Row (key) | Choices, default, order | Code | Proof | Default vs original; cost and risk | Status |
|---|---|---|---|---|---|
| Display mode (`RECOMP_FULLSCREEN`) | Window, **Full Screen**; rising | `apply_display` -> `overlay_request` -> host full screen on the main thread | the same host code as NFSU1 0.2.0 (proven there, with a fix); here every run used `RECOMP_FULLSCREEN=0` and drew into a 960x540 window (drawable 1920x1080). Not switched live in this audit | = original (the Xbox filled the TV) | partly: not switched in this game |
| Resolution Scale (`nfsu2x_options.txt` `scale=`, game-owned, also Options > Video) | 1x, 1.5x, 2x, 2.5x, 3x, 4x, 5x, 6x, 7x, 8x; rising; each choice names its size and tier; **first start: the display's best step, at most 6x** (section 11; 4x when the display is unknown) | `nfsu2_options_game.c: apply_scale` -> `nv2a_vk_scale_pct` | bench (section 4): GPU p50 2.4 ms (1x), 4.2 (2x), 7.5 (3x), 10.8 (4x), 13.4 (6x), 21.7 (8x); Metal memory 336, 364, 415, 481, 696, 969 MB; whole-game footprint 347 MB (1x), 520-540 (4x), 780-820 (6x), 1,198 (8x). 1x to 6x hold 30.0 fps; 8x 29.4 fps (p99 63 ms, 43 late flips and 68 vblanks given up per run: the game runs about 2 % slower). Drawing only: proven in `step-lock-30.md` (1x / 4x identical) and PORTING 17; this audit's runs all at 4x. **Live** (`audit-live` o1, o2): 4x -> 3x -> 4x, log `resolution scale 300%` then `400%`, edge 3.447 -> 3.389 -> 3.490 | not the original (1x): sharper. Help's speed line replaced with these numbers ("6x still holds the game's 30 fps and 8x does not (about 29.4)"; "8x: about 1.2 GB for the whole game"); it said NFSU1's "6x holds 30 and 4x holds 60" | proven (5x and 7x at the defaults in section 11; 60 fps above 1x only in the owner's play test 2026-12-17: 3x a steady 60, 4x about 30 in thick tyre smoke, 5x and 7x below 60 more often; "Movies stay as they were" not checked) |
| Picture (`RECOMP_SCREEN`, also Options > Video) | 4:3, **16:9**, Screen; rising (narrow to the display's own) | host `nfsu2_picture_set` -> `xbox_video_aspect`; `nfsu2_hooks.c: picture_frame` (projection, 2D, HUD) | 4:3 log `picture 4:3: 1.333`, `[picture] 1.333: the title's 4:3`; Screen `1.547: the title's widescreen rules at this shape`, HUD packages moved for that shape. Presented frames at race step 1000: 4:3 pillarboxed, Screen wider than 16:9 with thin bars, the race display (laps, standings, minimap, speedometer) whole in all three and moving with Picture (`shots/audit-pic43`, `audit-picscr`). Against 16:9: diff 11.90 (4:3), 7.87 (Screen). **Drawing only: identical** 4:3 / 16:9 / Screen (4,774-4,775 race steps, all cars) | = original at 4:3 ... the title's own 16:9 at 16:9. Bench: GPU 2.4 / 2.4 / 2.5 ms at 1x, no cost | proven. **Live** (`audit-live` o3, o4): 16:9 -> 4:3 -> 16:9 in a paused race, log `picture 4:3: 1.333`, the race HUD moved with it, diff 16.46 between the two |
| Wide view (`NFSU2_WIDE_VIEW`) | **Game's own**, Hor+; original first and the default | `apply_wide_view` -> `nfsu2_wide_view`; `nfsu2_hooks.c` scales the view's angle word for `sub_000A33F0` | log `wide view: the title's own (Vert-)` vs `Hor+ (the 4:3 vertical angle at every shape)`; presented frame diff 23.95 / 45 % at 16:9 (Hor+ shows more at the sides, the car smaller). Identical over 4,774 race steps on the test route, but **not drawing only**: the owner's recorded drive (2026-12-16, 9,327 race steps at 60 fps) replayed under Hor+ parts from itself between Picture Screen (1.547) and 16:9 at race step 4,535; under Game's own both shapes give the same race (they part from the Hor+ runs at step 2,509). A traffic car's position differs in its last bits first | Game's own is the default (the original). Hor+ stays a choice; its help says races can come out slightly different (owner's decision 2026-12-16: not a physics change) | proven; **live** (o5, o6): Game's own -> Hor+, diff 23.15 / 43 % |
| Show FPS (`RECOMP_FPS_COUNTER`) | **Off**, On; rising | `apply_fps_counter` -> `nv2a_mtl_fps_overlay` | the shared renderer's counter, proven in NFSU1; `[fps-counter]` lines in every run with `RECOMP_FPS_LOG` (60 in the front end, 30 in races). Help corrected: green from 29 (the code's rule), not "30 and above" | = original | proven live (o7, o8: On -> Off, diff 0.29, the counter in the corner) |
| FPS Corner, FPS Size | **Top left** ...; Small, **Medium**, Large | `nv2a_mtl_fps_corner`, `nv2a_mtl_fps_size` | shared renderer code, proven in NFSU1; table test | = original | proven live (o7, o8: On -> Off, diff 0.29, the counter in the corner) |
| Anti-Aliasing (`fxaa=`) | Off, **On**; rising | `apply_sampling` -> `nv2a_vk_fxaa` | log `anti-aliasing off`; presented frame at race step 1000: Off diff 0.14 / 0.36 %, edge 4.021 against 3.928 (more jagged). **Drawing only: identical** (4,773 race steps) | not the original: better. No cost seen | proven; live (o9, o10) logged `anti-aliasing off` / `on`; the frame difference is at the paused-race noise |
| Anisotropic Filtering (`aniso=`) | Off, 2x, 4x, 8x, **16x**; rising | `nv2a_vk_aniso` | log `anisotropic 1x`; Off: diff 0.13, edge 3.860 against 3.928 (blurrier road far ahead). **Drawing only: identical** (4,775) | not the original: sharper. No cost seen | proven for Off/16x; live 16x -> 8x -> 16x logged (o11, o12), frame change at noise |
| Square Pixels (`square=`) | Off, **On**; rising | `nv2a_vk_square` | log `square pixels off`; Off: diff 0.29 / 0.53 %, edge 3.860 against 3.928 (softer across). **Drawing only: identical** (4,775) | not the original: slightly sharper | proven; live (o13, o14) logged, frame change at noise |
| Car Reflections (`reflections=`, also Options > Video) | Off, **On**, Every frame; rising | `nv2a_vk_cube_maps`, `nfsu2_refl_faces_every_frame` | PORTING 17: Every frame and On identical in the step log, pictures and GPU cost there | = original (On) | proven (PORTING 17); live Off -> On logged (o15, o16) |
| Detail Distance (`NFSU2_DETAIL_DISTANCE`) | Original, 2x, **4x**, 6x, 8x; rising | `apply_detail` -> `nfsu2_detail_distance`; `nfsu2_hooks.c: detail_frame` (scenery size `sub_001C6900`, car tables) | **Drawing only: identical** at Original, 4x and 8x (4,775 race steps, all 16 cars, random state). Frames at race step 4000: at Original a taxi about 40 m ahead is the coarse model (no plate, no lettering); at 4x and 8x it is the detailed one; the fountain's light cones behind the fence are fainter at Original (`shots/audit-detail`: `r4000-taxi-det1/4/8.png`, `r4000-fountain-*.png`). At race step 700 nothing visible changed. Bench at the defaults (4x, 16:9): GPU p50 11.6 (Original), 10.9 (4x), 9.0 ms (8x), Metal memory 458 MB in all three: no cost above the run-to-run spread | not the original: better, fewer coarse models at mid distance. **Default 4x stays** (section 3) | proven; live 4x -> 2x -> Original -> 2x -> 4x logged `[detail] distance x2`, `x1 (original)` (o16-o18; the paused view has no far model to swap) |
| Gamma (`RECOMP_GAMMA`) | **Original**, Modern, Warm; Original first | `apply_gamma` -> `nv2a_mtl_post_reload` | log `[post] gamma modern`; Modern: bright +8.15, diff 8.21. **Drawing only: identical** (4,775). Warm not run here (NFSU1: yellower and darker, the same post code) | = original | proven for Modern; live (o19, o20): `[post] gamma modern` then `original`, bright +8.32 and back. Warm by the shared code |
| Effects (`RECOMP_EFFECTS`) | **Off**, Bloom; rising (Bloom + AO removed 2026-12-17, PORTING section 33) | `apply_fx` sets `RECOMP_AO`, `RECOMP_BLOOM` | log `bloom 0.35`, `ambient occlusion on`, `scene effects ran in 600 of the last 600 frames` in the race; Bloom: bright +0.62, diff 0.63 / 2.3 %; Bloom + AO: bright -0.23, diff 1.21 / 3.1 %. **Drawing only: identical** for both (4,775 and 4,773). Bench at 4x: GPU p50 10.9 (Off), 11.8 (Bloom), 10.8 ms (Bloom + AO), memory 458 / 494 / 494 MB | = original (Off) | proven (cost under the spread; live Off -> Bloom -> Off: `bloom 0.35` / `0.00`, o21, o22; "the 2D menus and movies do not change" not checked) |
| Motion Blur (`NFSU2_MOTION_BLUR`) | Off, **On**; rising | `nv2a_mtl_no_speed_blur` | PORTING 17 (identical step logs, frames at speed) | = original | proven (PORTING 17); live Off -> On logged (o23, o24) |

### Sound

| Row | Choices, default, order | Code | Proof | Default vs original | Status |
|---|---|---|---|---|---|
| Master Volume (`RECOMP_VOLUME`) | 0% ... **100%**; rising | `apply_volume` -> `xa2_set_master_volume` | shared audio code, proven in NFSU1 (`RECOMP_AUDIO_DUMP`); not measured in this game | = the game's own level | partly |

### Controls

| Row | Choices, default, order | Code | Proof | Default vs original | Status |
|---|---|---|---|---|---|
| Keyboard as Controller (`RECOMP_KEYBOARD`) | Off, **Without a controller**, Always; rising | `apply_keyboard` -> `overlay_set_keys_mode` | run `audit-ui1`, no pad, default mode: 12 Return presses took the game from the movies through the menus into a race (`[pad] port 0 ... a=255`, flow 3 -> 6). Help said "Arrows or WASD drive": W and S are the triggers, A/D and the arrows steer (left stick); corrected | = original (adds) | partly: Off and Always not run |
| Controls list, pad diagram (`g_controls`, core) | - | `overlay_game_controls`, core Controls page | shot of the page (`audit-ui1/o18`). The game's own screens seen: the pause menu's hints "B Back, A Select"; Options > Player has "Steer With: Left Thumbstick" (default) and no button table. So the D-pad's left/right labels "Steer; menus" were wrong by default: now "Menus". A selects, B goes back, Start pauses (seen), R accelerates (the proof race) | - | **partly fixed**: the race functions of A, B, X, Y, Black, White, Back and L (e-brake, nitrous, shifts, look back, camera, reset) are still NFSU1's wording: no NFSU2 controller screen was found in the pause options (Audio, Gameplay, Player); the main menu's Options were not reached in time |
| Key remapping (core) | - | `input_map`, `settings.ini key.*` | `audit-ui1`: Controls, the A row, Accept, then K: the table shows "K, Keypad Enter", `settings.ini` holds `key.a=K|Keypad Enter` after the quit, and K reached the game as A (`[pad] ... a=255`) | - | proven |
| Test controller and keys (core) | - | `do_test`; hold B 1 s ends it | `audit-live`: with the injected pad, A pressed: the page says "The game receives: A -> E-brake; select in menus" and the diagram lights A (o25); B held 1.5 s: the test ended and the page is back to normal (o27) | - | proven |
| Keyboard keys: Reset to default (core) | action | `do_keys` | kit `input_map_test` | - | proven (unit test) |

### Tweaks

| Row | Choices, default, order | Code | Proof | Default vs original | Status |
|---|---|---|---|---|---|
| 60 fps (`NFSU2_FPS60`) | **Off**, On; tag "changes game"; from the next race | `nfsu2_steplock.c` (`nfsu2_fps60_want`, 1-vblank steps, the intro at 2) | `docs/research/step-lock-60.md` (determinism, the physics difference). Bench at 1x: 60.00 fps after the intro (race step 600 on), p50 16.67 ms, p99 17.0-17.8, no frame over 33.3 ms; the intro (race steps 0-179) runs at 30 by design, so a whole-race figure reads 57.1. Help corrected: the cars take "about 3 to 6 percent longer to reach 60 and 100 km/h" (measured 5.9 % and 2.6 %), not "2 to 3 percent" | Off = original | proven as a tweak (at higher scales only in the owner's play test 2026-12-17: 3x a steady 60, 4x drops in thick smoke) |

### Other (the kit core's rows)

| Row | Code | Proof | Status |
|---|---|---|---|
| Game files, Saves, Logs: Open | `open_folder` -> `overlay_request(OPEN_FOLDER)` | `audit-ui1`: Game files, Open: the footer says "Opened in Finder. It is behind the game window." (`o25`), the help shows the real folder (the run's game clone) | proven for Game files (Saves, Logs: the same code) |
| About | `build_builtin` | the overlay header in `audit-ui1` shows v0.1.5 (the branch's VERSION, not yet bumped); the About page itself not shot | partly |
| All settings: Reset to default | `do_reset` | not run in this game | not proven here |
| Exit Game | core modal -> host quit | `audit-ui1`: Exit Game, the question with Cancel first (`o26`), then Exit Game: `[apple] quit (Exit Game)`, `waited 0 ms for the game's file writes`, exit code 0, `settings.ini` written at the quit (02:33:10) with the remapped key, no new crash report | proven |

## 3. Detail Distance default

**Decision: 4x stays the default.** All three conditions hold:
- step logs: Original, 4x and 8x identical over 4,775 race steps (all 16 cars, the random state, the clocks), every
  racer past lap 1;
- models swap farther out: at race step 4000 a taxi ahead is the coarse model at Original and the detailed one at 4x
  and 8x; the fountain lights behind the fence are fuller at 4x and 8x. 4x and 8x looked the same there;
- cost: GPU p50 11.6 / 10.9 / 9.0 ms (Original / 4x / 8x, three runs each, defaults otherwise), the same 458 MB: no
  difference above the spread of identical runs (2-3 ms).

## 4. The bench ladder

`tools/bench.sh` (this branch: a race-setup marker, the seeded proof race, stages by the settings' own keys, GPU, flip
and memory columns), 2026-12-16 08:29-10:49, three runs per stage, every stage once a round (alternated), each run gated
on at least 75 % CPU idle over 3 s by `top` (77-96 %, median 91 %). Other agents' games ran between runs, never during
one. 110 s runs, race part only (after the race setup and the seed's 3 s load wait), first race on an empty shader cache.
Base ("raw") = the Xbox's picture: 4:3, 1x, no effects, no AA / anisotropic / square pixels, Original detail and gamma,
the title's own wide view, reflections and motion blur on, 1280x960 window. The fx and detail stages are at the defaults
(4x, 16:9, AA, 16x, square pixels, Hor+), 1280x720. Median of the three runs:

| Stage | fps | frame p50 / p99 ms | GPU p50 / p99 ms | Metal MB | late flips / vblanks given up | footprint MB |
|---|---|---|---|---|---|---|
| raw 30 (4:3, 1x) | 30.00 | 33.33 / 33.77 | 2.4 / 3.4 | 336 | 0 / 0 | 347 |
| 60 fps tweak (1x) | 60.00 after the intro (57.1 whole race) | 16.67 / 17.0-17.8 | 2.6 / 3.6 | 336 | 0 / 0 | 350 |
| 4:3 | = raw 30 | | | | | |
| 16:9 | 30.00 | 33.33 / 33.89 | 2.4 / 3.65 | 322 | 0 / 0 | - |
| Screen (1.547) | 30.00 | 33.33 / 34.06 | 2.5 / 3.25 | 327 | 0 / 0 | - |
| scale 1x | = raw 30 | | | | | |
| scale 2x | 30.00 | 33.34 / 34.12 | 4.2 / 6.65 | 364 | 0 / 0 | 380 |
| scale 3x | 30.00 | 33.33 / 34.08 | 7.5 / 11.55 | 415 | 0 / 0 | 435 |
| scale 4x | 30.00 | 33.33 / 34.08 | 10.8 / 15.9 | 481 | 0 / 0 | 520-540 |
| scale 6x | 29.99 | 33.34 / 34.36 | 13.4 / 15.8 | 696 | 23 / 0 (one run: 26 / 11) | 780-820 |
| scale 8x | 29.43 | 33.34 / 63.2 | 21.7 / 27.75 | 969 | 43 / 68 | 1,198 |
| effects Off (defaults, 4x) | 30.00 | 33.33 / 34.10 | 10.9 / 14.35 | 458 | 0 / 0 | 488 |
| effects Bloom | 30.00 | 33.34 / 34.17 | 11.8 / 15.5 | 494 | 0 / 0 | - |
| effects Bloom + AO (removed; `RECOMP_AO=1` by hand) | 30.00 | 33.34 / 34.15 | 10.75 / 12.7 | 494 | 0 / 0 | 526 |
| detail Original (defaults) | 30.00 | 33.34 / 34.02 | 11.6 / 14.5 | 458 | 0 / 0 | - |
| detail 8x (defaults) | 30.01 | 33.33 / 34.09 | 9.0 / 10.5 | 458 | 0 / 0 | 487 |

- "Late flips": flips the step lock showed a vblank early to catch up after a slow frame (step log `late=`), from
  race step 300 on; "given up": vblanks the lock dropped (a pause, never a burst). Both 0 up to 4x.
- **Memory** for the README requirements: the whole game's peak memory footprint (`/usr/bin/time -l`, includes the GPU
  allocations on Apple Silicon) is about **350 MB at 1x** and **about 0.5 GB at 4x** (the default, 488 MB at 16:9);
  6x about 0.8 GB, 8x about 1.2 GB. The peak resident set size is about 256-278 MB at every scale (GPU memory is not
  counted there).
- Raw rows: `runs/audit-bench/results.tsv`; re-parsed with the final parser into `reparsed.tsv` (the first round of
  raw30 and raw60 lacks the late-flip and memory columns: they ran before those files were kept).

## 5. Pause

- **While driving** (`audit-pause`, `NFSU2_PAUSE_TEST` with the step log): the menu opened at race step 8400:
  `[pause] menu opened while driving (race clock 7391 ...): Start sent`, `the game is paused (race clock stopped at
  7394 ...)`. From race step 8420 to 10900 (about 80 s) the player car's 12 words and the random state did not change;
  the race clock stayed at 7394 at the reopenings at steps 9300 and 10300 (`no Start: not driving (... stopped: paused or
  finished)`). The same in `audit-live` (the race clock held at 1095 through 25 menu openings) and
  `audit-ui1` (keyboard, F1). **Proven.**
- **Intro** (race step 100): `no Start: not driving (flow 6, race clock 0, not started)`: the menu opens, the game is not
  paused, and nothing moves in the intro anyway.
- **Countdown** (race step 250, the green light at 330): the same `not started` line, so **the menu does not pause the
  countdown**: the random state kept changing between steps 260 and 320. In this run the menu was closed again at 300,
  before the green light. If a player keeps it open past the green light, the race starts without them. Not changed:
  sending Start there needs proof that the title accepts a pause in the countdown. Open finding.
- **Race end:** not reached (the player was still in the race at step 8400 of this route). Not proven.

## 6. In-game Options > Video, saves

- The game's own Options > Video rows (Resolution Scale, Picture, Car Reflections) were **not reached in this audit**
  (the main menu's Options were not navigated in time). `docs/research/hooks-rest.md` saw both directions work on
  2026-12-16. Not proven here.
- **Saves:** in test runs (`RECOMP_GAME_DIR` set) `settings.ini` lands in the throwaway HOME's
  `Library/Application Support/NFS Underground 2/player/`, `nfsu2x_options.txt` in the working directory. The game's own
  saves (`saves/xboxrecomp/UDATA`) with the installed layout and `paths.ini` were not run (the session did not get the
  lock): **not proven here**. `nfsu2_newest_save` is still a stub ("save folder not wired yet").

## 7. Order and help text

- Order: every row rises from the original/off/lowest; Picture, Gamma and Wide view keep the original first.
- Help corrected on `wip/audit`: Resolution Scale (speed and memory line from section 4), Show FPS (colour rule), 60 fps
  (the measured acceleration difference), Keyboard as Controller (which keys drive), the controls list (D-pad).
- Left as written, not checked: "Movies stay as they were" (Resolution Scale), "Movies and menus change too" (Gamma),
  "The 2D menus and movies do not change" (Effects), "F11 also switches" (Display).

## 8. Bugs found

1. Controls list: the D-pad was labelled "Steer" (copied from NFSU1); NFSU2 steers with the left stick by default
   (Options > Player > Steer With). Fixed.
2. Help: NFSU1's speed line on Resolution Scale, the 60 fps acceleration figure, the keyboard help; fixed.
3. `tools/bench.sh` could not mark an NFSU2 race (it looked for a `TRACKS` file; NFSU2 keeps its tracks in archives), so
   every figure would have been NA; it also kept `settings.ini` between stages (a 60 fps stage could leak into the next).
   Rewritten for NFSU2.
4. The settings menu opened during the countdown does not pause the game (section 5). Open.
5. Seen, not changed: with synthetic 15 ms key taps the title's in-race pause menu missed D-pad and A presses that the
   front end took (the latch holds a tap for 2 reads). Real key presses last longer; not checked with a real keyboard.

## 9. Not proven, and why

- The pause at a race end; the in-game Options > Video rows; the game's saves with the installed layout: not run.
- Live frame effect of AA, anisotropic, square pixels and Detail Distance in the paused race: logged, but under the
  paused-race noise (their effect is proven by the start-time frame pairs).
- The race functions of most pad buttons against an NFSU2 controller screen (none found in the pause options).
- Display mode, Show FPS and its corner/size, Master Volume, Reset all: shared code proven in NFSU1, not re-run here.
- Costs on Macs other than the M1 Pro; 60 fps above 1x; 5x and 7x.

## 10. Re-check after the FlatOut backport (0.2.1, 2026-12-19)

What the backport (`docs/PORTING.md` section 35) can change, row by row; the rows not named here use no changed code path.

- **The race under every row:** the proof race at 4:3 / 30 fps and the owner's recorded drive at Screen / Hor+ / 60 fps
  give step logs identical to master's, so the rows proven "identical" above stay proven.
- **Gamma Original:** the new scan-out gamma ramp applies the title's DAC palette; NFSU2 loads an identity ramp, so
  Original is still the Xbox picture (the Modern and Warm paths are unchanged).
- **Master Volume:** the output limiter is linear to 80 % of full scale (was a soft curve over all levels). At 100 % the
  proof race's level is within 0.4 dB of master, peaks -6.8 / -5.3 dBFS, nothing above 0.8. Lower volumes are a plain
  gain before it, as before.
- **The menu itself:** three zones, LB/RB, Back one zone up, the pointer hidden over the game; the kit core's rows
  (Display mode, Show FPS, Reset all, Exit Game) are reached the same way. Overlay tests 1,349 + 955 + 498 + 6 checks
  pass; the NFSU2 table test passes.
- **Renderer rows (Resolution Scale, Picture, anisotropic, square pixels, Motion Blur, Car Reflections):** the race
  picture (the render surface, before AA, gamma and the effects) at fixed race steps, master against 0.2.1, 1x 4:3: identical at all nine steps (the final build, a run alone on the Mac; master against itself also identical). Two
runs made while another game or a build ran beside them differed in a few car-reflection pixels and one light glow
(at most 0.37 % of pixels by more than 12), with or without the render-target fix: drawing that follows host load, not a
change from the backport (the step logs of those runs were identical too).
  The renderer fixes change nothing in this game's race picture. AA, Effects and Gamma Modern/Warm run after it in
  post code the backport does not touch (the scan-out ramp aside, identity here); they were not compared again.

## 11. Overlay and installer of the HP1 port (0.2.3, 2026-12-21)

What `docs/PORTING.md` section 37 changes, row by row.

- **Mouse pointer** (the menu itself, no row): hidden over the game at once, shown while the menu is open
  (`sdl2_key_test`; in the running game, full screen, a still mouse, the app in front: none at 5 s, the pointer over the
  menu at 9 s, none after it closed at 13 s). The bug did not show with master's build on this Mac either, so there is
  no before/after here (PORTING 37).
- **Resolution Scale, labels and help:** each choice reads "<step>  <W>×<H>  <tier>" from the base 640×480 (Square
  Pixels: the Picture's width, 853 at 16:9), e.g. "5x  4267×2400  4K", "1.5x  1280×720  HD"; the help names the chosen
  step's tier and the best step for the display the window is on. Seen in the running game (full screen, 3456×2234:
  "5x = 4267×2400 (4K UHD 2160p). This is the best step for this display (3456×2234 pixels): the smallest step that fills
  its 1944 lines."; after a step right "6x  5120×2880  4K" with "Steps above it only smooth edges, at a cost"). The
  values (`scale=100` ... `800`) are unchanged. `nfsu2_table_test`: labels at 4:3 and 16:9, Square Pixels on and off,
  the help at the best step, above it, with no display, and (with a cap below 5) above the cap.
- **Resolution Scale, first start:** with no `scale=` in `nfsu2x_options.txt` the game starts at the display's best step,
  at most 6x (`GAME_SCALE_SMOOTH_MAX`, the table below). A fresh install on the 16" M1 Pro (3456×2234) logs
  `display native pixels 3456x2234` and `resolution scale 500%` and writes no `scale=`; a 0.2.2 install with `scale=300`
  kept 3x after the update. `nfsu2_options_test`: a saved step wins over the first-run step.
- **Reset all settings** sets the row to the same first-run step (`nfsu2_table_test`: the row's default and the game's
  first-run step agree after a later display read).
- **Same races:** the seeded proof race at the menu's defaults (`def4`, 30 fps) with master's build and this branch at
  4x and 5x: every field up to `|` but `in=` identical over 1,937 race steps.

- **Only changes are stored (2026-12-21, PORTING 38, HP1's PORTING 3x).** `settings.ini` holds a row only when the
  player chose it and it differs from the row's default when saved; an untouched row follows its default at each start,
  a row set back to its default is removed, a variable set by hand is not stored. Resolution Scale is not in
  `settings.ini` (a game-owned row): `nfsu2x_options.txt` writes `scale=` only once the player chose a step, as before.
  `nfsu2_table_test`: two starts with nothing changed leave no row in `settings.ini` and never set the scale (failed with
  master's overlay, which wrote every keyed row at quit). Rows, choices and defaults are unchanged; the scale labels
  already took the Picture shape and Square Pixels.

### Resolution Scale cap

The seeded proof race (`NFSU2_SEED=1234ABCD`, `NFSU2_PAD_STEPS=200:rt:6000`, about 65 s) at the menu's defaults
(16:9, Square Pixels, Anti-Aliasing, 16x anisotropic, Detail Distance 4x; `tools/bench.sh def4` ... `def7`) in a
1280×720 window, **30 fps** (the default rate: pass = p99 at most 34 ms and no second under 28 fps), branch
`ux/overlay-installer-sync` on the 16" M1 Pro, 2026-12-21, each run under the game lock and started only with no other
game running and the CPU at least 75 % idle. Seconds and p99 from the kept frame log (`BENCH_KEEP_LOG`).

| Step (size at 16:9) | Run | Load | fps | p99 ms | Slowest second | Seconds under 28 | GPU p50 / p99 ms | Pass |
|---|---|---|---|---|---|---|---|---|
| 4x (3413×1920) | 1 | 2.9 | 30.02 | 33.70 | 29 | 0 | 13.6 / 19.2 | yes (one 69 ms frame) |
| 5x (4267×2400) | 1 | 2.5 | 30.02 | 33.48 | 29 | 0 | 13.6 / 16.9 | yes |
| 6x (5120×2880) | 1 | 2.8 | 30.02 | 33.48 | 30 | 0 | 17.1 / 20.2 | yes |
| 6x | 2 | 5.6 | 30.02 | 33.67 | 29 | 0 | 18.0 / 20.8 | yes (one 94 ms frame) |
| 7x (5973×3360) | 1 | 5.2 | 28.25 | 64.64 | 15 | 15 | 36.5 / 76 | no |
| 7x | 2 | 3.7 | 22.27 | 165.4 | 7 | 26 | | no (CPU only 71 % idle during the run) |

**Cap: 6x** (`GAME_SCALE_SMOOTH_MAX 6`). Not clean: both 7x runs had other work on the Mac (another session's game
started during run 1; a build during run 2); a quiet 7x run was not obtained on the shared test Mac. The earlier quiet
bench (section 4) points the same way: raw 8x (5120×3840, 19.7 MP, about the 20.1 MP of 7x at 16:9 with Square Pixels)
ran 29.43 fps with p99 63 ms. The proof race at 4x and 5x is identical to master's (above), so the first-run step does
not change the race.

