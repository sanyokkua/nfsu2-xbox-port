# How the port was made

A log of the steps, the decisions and what went wrong, for the next port. The sibling NFS Underground port
([nfsu-xbox-port](https://github.com/sanyokkua/nfsu-xbox-port), its `docs/PORTING.md`) shares the engine since 0.2.0;
this file says what is NFSU2's own.

**How to read it.** The next three sections are the 0.2.0 summary: the migration, the licence blockers and the pinned
sources. Sections 1 to 16 and "Pitfalls" are the 0.1.x record (2026-11-19 to 2026-11-28): the nfsu2-ios host and renderer,
NFSU2Deadware's patches, the bash installer and the old overlay they describe were replaced in 0.2.0; each is marked
**History** where it no longer applies. Sections 17 on are the 0.2.0 work. Guest addresses are those of the NTSC-U
`default.xbe`. The research behind the 0.2.0 sections, with every address and how it was found, is in
[research/](research/).

## The porting kit's shared code (2026-12-24)

`engine/`, `overlay/`, `installer/`, `mac/`, `tools/`, `tests/` and `games/common/` are now a byte-identical copy of the
porting kit's `shared/` (`kit.lock` names the kit commit, `tools/kit_check.py` checks it; 71 files the kit does not have were
removed: unused parts of the vendored toolkit and the bench tools). The game's own code is in `games/nfsu2/`. It was moved there
first with the old engine, which changed nothing: the generated C was equal, and so were the seeded race's step logs (4,662
race steps at 30 fps). Paths like `engine/src/nfsu2_hooks.c` in the sections below are now `games/nfsu2/hooks.c`.

**Names.** The engine's variables `NFSU2_X` are `RECOMP_X`; the game's own keep `NFSU2_`: `NFSU2_DETAIL_DISTANCE`, `NFSU2_FPS60`,
`NFSU2_WIDE_VIEW`, `NFSU2_MOTION_BLUR` (settings rows) and the proof tools in [AGENTS.md](../AGENTS.md). Dropped: `NFSU2_FPS_CAP`
(worked only with the step lock off), `NFSU2_SQUARE` (a second switch over the Square Pixels row), `NFSU2_FREEZE` and
`NFSU2_DEBUG_CTL` (developer tools on renderer hooks the shared engine does not have; section 31). `games/nfsu2/installer/`
renames the keys of an existing `settings.ini` (0.1.x and 0.2.x), keeps the old file as `settings-before-0.2.4.ini`, moves the
0.1.5 lines of `nfsu2x_options.txt` as the 0.2.x installer did, and can run twice.

Changes for this game:
- **Lifter:** 19,835 functions as before; the text of 1,847 differs from 0.2.3's lift (mostly flag handling). `tools/switchaudit.py`
  reports two short switches (`sub_000C5D40`, `sub_001EFF90`); no arm is lost: the arm it misses is a function of its own that
  the dispatch table holds, as in 0.2.3.
- **Enter** is A only (it was A and Start).
- **Picture:** the shape now travels with its frame. `sub_002EB7F0` is D3D's public Swap (all six callers in the title go
  through it); its hook reports the frame's end and then calls the lifted code. Checked by eye with
  Picture changed in a menu (16:9 to 4:3) and in a race (4:3 to Screen), with the step lock on and off.

Seeded Quick Race (`NFSU2_SEED=1234ABCD`, `NFSU2_PAD_STEPS`), step logs of 0.2.3 and this tree, same Mac: identical over 4,662
race steps at 30 fps (two runs of 0.2.3 compared the same way are too) and over 6,132 with the 60 fps tweak (both at 1x).

Pictures (title, menus, race; 16:9 and 4:3) were compared by eye with 0.2.3's: no difference. The picture tool takes a frame one
race step later than 0.2.3's. At race step 700 this tree differs from 0.2.3 in as many pixels as two runs of 0.2.3 differ from
each other (about 37,000 of 1.6 million, the reflections on the cars). At step 300 one more thing differs, a blinking amber
traffic light: its phase moves by up to 12 steps between two runs of 0.2.3 as well.

A `settings.ini` written by 0.2.3's own menu (nine rows changed: Window, 4:3, Hor+, Show FPS with its corner and size, Detail
Distance 6x, Gamma, Effects) came through the upgrade with each value, and the new build read it and left it unchanged.

**Final kit (6abe594).** It brings the fixed order of the guest's boot heaps, more tests and the tools' fixes. The seeded race at
60 fps is identical to 0.2.3 over 4,612 race steps, at 30 fps over 2,936 (a busy Mac: shorter runs than above). One more 60 fps
run left the recording at race step 201 (car 4). Cause: the load's stage 6 waits for the streamer's "done" call (`sub_001CB6B0`),
and in that run it came one main-loop step later (66 steps from the race setup to the start, not 65), the start jitter README
names. Proof: in test builds of 0.2.3 and of this tree that hold this one call back a step, both races are identical to that run
(5,334 and 5,379 steps) and to each other. The start count of the 60 Hz clock alone changes nothing.

**Installer check of 0.2.4** (2026-12-24, headless from the DMG, throwaway homes; a fresh install each for the Stop, new-player and
update cases):

| Case | Result |
|---|---|
| Install; a profile made in the installed game | works; the next start says the profile has been loaded |
| Stop after the copy, and at the start of Compile | stopped (exit 4); only the empty folders and the install log stay |
| Wrong disc (NFS Underground) | refused: "This is an Xbox game, but not one this installer supports" |
| Rebuild and Remove while the game runs | refused ("Quit NFS Underground 2 first"), the game goes on, the record unchanged |
| Rebuild | saves and settings byte-identical, the profile loads |
| Update from 0.2.3 | the profile and `nfsu2x_options.txt` byte-identical; nine settings and a changed key kept under today's names; the profile loads |
| A copied install: Rebuild, Remove, Remove with saves | refused; all 205 files of the original (saves' disk images not hashed) and of the copy unchanged |
| Remove, saves kept | app, game files and record gone; saves, settings and a file the player put there stay |
| Remove with saves | nothing of the game is left |

## Migration to kit principles (0.2.0)

**Cause.** The porting kit settled three principles after the first ports (porting kit, `docs/principles.md` and
`docs/migration.md`): the **kit's installer** instead of a port-made bash installer, the **kit's settings overlay**
instead of a port-made menu, and **own code**: no code from other ports. This repo had all three problems: `engine/` was
nfsu2-ios's tree (nfsu2-sw plus an Apple host and Metal renderer, neither with a license file) with NFSU2Deadware's 24
patches; the game's hand-written overrides were nfsu2-sw's `recomp_manual.c`; the installer was a bash script and the menu
a Dear ImGui widget written for this port; and the game's step followed the Mac's frame time, so the physics changed with
the frame rate (60 fps was the default, 120 an option).

**Fix.** The sibling NFS Underground port had already done the same migration (0.2.0, 2026-12-15): its engine, renderer,
Mac host, guest kernel, USB pad and executor were written again as its own code, and it took the kit's installer and
overlay. So for NFSU2 (branch `migrate/kit-0.2.0`):

1. **Transplant** (`ee454cb`, 2026-12-15): the tree of `nfsu-xbox-port` `e5b7d5d` (runtime, lifter, Metal renderer, Mac
   host, kit overlay and installer, tools, tests) replaced everything that came from nfsu2-sw, nfsu2-ios and NFSU2Deadware,
   renamed nfsu1 -> nfsu2. The game layer kept only NFSU1's pure logic and options file; the hooks, host helpers and step
   lock started as stubs. The old patch records (`docs/upstream-patches/`) and the PAL seed list left the tree.
2. **Clean-room game layer.** Facts about the game were collected first, as fact sheets of the title's own addresses and
   behaviour (the research in [research/](research/), and sheets kept outside the repository). A writer who had not read
   the old code wrote `engine/src/nfsu2_*` from those sheets and NFSU1's own design. Every addition is in a section below.
3. **Gate.** Each package passed a name gate: a blocklist of identifiers and strings of the old code, kept outside the
   repository, grep'd over the new files (two local names it flagged were renamed, `ea8f724`, `4afafe7`).
4. **Structure review** (2026-12-16, at `112f3ec`): an independent reviewer read the old code (`master` `c620322`) and the
   new, and measured 6-gram containment with the generic runtime's 6-grams left out (rare-6-gram containment).

| Part | What | Section |
|---|---|---|
| Lifter | NFSU1's lifter, two new seeds, one reviewed misdecode | [18](#18-lifter-and-stubs-2026-12-15) |
| Game clock | the Xbox's step lock, the 60 fps tweak, 120 dropped | [19](#19-game-clock-xbox-step-lock-2026-12-15) |
| Determinism | proof tools; extras proof-only | [20](#20-determinism-2026-12-15-to-2026-12-16) |
| Pause | the menu pauses a driven race (not the start countdown: open) | [21](#21-pause-the-settings-menu-pauses-a-race-2026-12-15) |
| Picture | 4:3, 16:9, Screen; Wide view (Hor+) | [22](#22-picture-shape-and-wide-view-2026-12-15) |
| Detail Distance | scenery size test and car LOD tables | [23](#23-detail-distance-2026-12-15) |
| Settings menu | the kit's overlay, every row live | [24](#24-every-setting-live-2026-12-16), [settings-audit.md](settings-audit.md) |
| Drawing | Motion Blur, Car Reflections Every frame | [17](#17-motion-blur-and-car-reflections-on-the-new-renderer-2026-12-16) |
| Movies, volumes, Options rows | hold-A skip, volumes kept, Options > Video rows | [25](#25-movies-and-the-hold-a-skip-2026-12-16), [26](#26-volumes-kept-between-runs-2026-12-16), [27](#27-the-games-options--video-rows-2026-12-16) |
| Installer | the kit's installer end to end, the 0.1.5 update | [28](#28-installer-end-to-end-2026-12-16), [../installer/README.md](../installer/README.md) |
| Performance | the bench ladder | [Performance](#performance) |

**Evidence.** Per section. The common method: a throwaway `HOME` and an APFS clone of the game per run, one game at a time
on the Mac; the proof route of [research/step-lock-30.md](research/step-lock-30.md) section 6 (Quick Race, Circuit,
Resort Loop, Peugeot 206, `NFSU2_SEED=1234ABCD`, the same `NFSU2_PAD_STEPS`), step logs compared field by field for all
16 cars, the clocks and the random state; pictures at fixed race steps (`NFSU2_SHOTS`); unit tests in `engine/tests` for
every pure decision.

Structure review result:
- No fresh file is a translation of the old code. Rare-6-gram containment per fresh file against the whole old corpus:
  0.12 to 0.39, against 0.15 to 0.46 for independent code measured the same way (NFSU1's fresh files, generic runtime
  files). One file is higher, `nfsu2_main.c` (0.69): it is NFSU1's own `main` renamed (1.000 against NFSU1). The installer
  files: 0.00 to 0.29.
- Functions above the noise line are NFSU1's own code with names changed, xboxrecomp's MIT new-game template (the
  `recomp_*` callbacks), or follow the title's own call sequence as the fact sheet gives it.
- **Medium:** the Options > Video rows told the port's rows apart by private copies of a row's method table, the old
  author's design carried over by the fact sheet. Rewritten by a fresh writer: the rows keep the title's own table and are
  told apart by their address (`0e26f87`, section 27).
- **Low:** fake return addresses in guest calls (now the padding address, `718e679`: no called function reads its return
  address), three log strings and two comment phrases that had come word for word through the sheet (reworded, `768551f`,
  `e81ca31`).

**Not proven:** that the gates (names and 6-grams) catch every kind of copying; a play test by a person on 0.2.0; Career
beyond the first free roam.

## GPL and licence blockers

What stops this project from being cleanly under one licence, as of 2026-12-16. Nothing here is a legal opinion.

| Item | Where | Licence | State |
|---|---|---|---|
| nfsu1-sw by antoxa2584x: the lifter fixes (`engine/xboxrecomp/tools/disasm`, e.g. the D3D-immediate and jcc-target rules), and the runtime fixes that remain in `engine/xboxrecomp` | `engine/xboxrecomp` (through NFSU1, from nfsu1-sw `d597e08f`) | **none upstream** (no license file) | **blocker.** Used with credit under this project's GPL-3.0-or-later; the author has not granted that. Fix: ask the author, or write the parts again. The hooks, the guest kernel and timing code are already ours (NFSU1's and this port's) |
| nfsu2-ios by myUdav4iik: generic engine changes in `engine/xboxrecomp`, as far as they remain in NFSU1's tree | `engine/xboxrecomp` | **none upstream** | **blocker**, size unmeasured (see NFSU1's `docs/PORTING.md`, same table). Its Apple host and Metal renderer are gone from this repo |
| nfsu2-sw by antoxa2584x: `recomp_manual.c`, the seeds' notes, the movie decoder and Options rows of 0.1.x | none left | none upstream | removed in 0.2.0; the 289 seed addresses of 0.1.x stay as facts about the disc (where the functions start), with this project's notes |
| xemu's MCPX audio (the APU) and its type shim in xboxrecomp | `engine/xboxrecomp/src/apu` | **LGPL-2.1-or-later** | not a blocker for GPL-3.0-or-later, but it must stay relinkable: the installer ships it as object files and links it on the player's Mac (`LICENSES/LGPL-2.1-xemu.txt`) |
| cherepavel's nfsu1-android (ideas behind runtime fixes in NFSU1's `engine/xboxrecomp`: the flip-retire read, the KeSetTimer race, the interrupt-hold guard, PulseEvent) | ideas only | GPL-3.0-or-later | no code taken; written from behaviour descriptions. Keep it that way |
| NFSU2Deadware by LeoDeadware | none left | MIT | removed (patches, kit builder ideas rewritten); `LICENSES/MIT-NFSU2Deadware.txt` removed; thanked in the README |
| SpeedBreaker by project(u) | none left | GPL-3.0-or-later | the 0.1.x menu followed its design; the kit's overlay replaced it. No credit row needed |
| sp00nz's xboxrecomp | `engine/xboxrecomp` | MIT | fine; keep the headers |
| reUndr-ps5 (disc check idea), Dear ImGui, Roboto, Capstone, SDL, sdl2-compat | see `THIRD_PARTY_NOTICES.md` | MIT, MIT, Apache-2.0, BSD-3-Clause, Zlib | fine |

To make the whole tree MIT (as the kit's principle wants), the two "none upstream" blockers must be cleared first; xemu's
LGPL part stays separate either way.

## Sources (pinned)

| What | Where | Pin |
|---|---|---|
| 0.2.0 engine, overlay, installer and tools | [sanyokkua/nfsu-xbox-port](https://github.com/sanyokkua/nfsu-xbox-port) | `e5b7d5d` (0.2.0) |
| Through it: the lifter and runtime fixes that remain | [antoxa2584x/nfsu1-sw](https://github.com/antoxa2584x/nfsu1-sw) | `d597e08f` (v0.4.0; a fork of nfsu2-sw) |
| Through it: generic engine changes, as far as they remain | [myUdav4iik/nfsu2-ios](https://github.com/myUdav4iik/nfsu2-ios), branch `ios` | `85d2cbf` |
| 0.1.x base (**history**: removed in 0.2.0) | nfsu2-ios `85d2cbf` (= nfsu2-sw v0.5.13 + Apple host + `nv2a_metal`) | |
| 0.1.x engine patches (**history**: removed in 0.2.0) | [LeoDeadware/NFSU2Deadware](https://github.com/LeoDeadware/NFSU2Deadware) `patches/` | its 26 patches for `85d2cbf` |
| Disc | Xbox USA, `default.xbe` SHA-1 `428b5a70b9400f19cc5be7679db6c72a6f80a1c9`, 4,038,656 bytes, title `0x4541005A` | section digests in `mac/xbe_check.py` |

## 1. A clean patch set (history)

**History:** none of these patches is in the tree since 0.2.0 (see "Migration").

"Clean" = only the disc's assets; engine improvements are welcome. Of NFSU2Deadware's 26 patches:

- **Dropped:** 0005's `apple_textures.m` part (the HD pack loader), 0024 (Ukrainian strings), 0025 (Ukrainian fonts).
- **Kept from 0005:** its `nv2a_metal.m` / `nv2a_backend.h` hunks (mips for replaced textures, `Nv2aTexInfo.flat`): 0016 and
  0017 build on those lines, and they do nothing without an HD provider.
- **0010:** its `apple_textures.m` hunks (HD preload) excluded.
- **0004 kept:** it redraws the disc's own PS/LT/RT button glyphs (matched by hash) with CoreGraphics; no files.

`git am --3way --exclude=src/apple/apple_textures.m` for 0005 and 0010 applied all 24 without conflicts; the result was
exported with `git format-patch` as `patches/0001-0024`. Ours: 0025 (Settings window), 0026 (player folder).

## 2. Lift, build, boot (0.1.x)

Since 0.2.0 the lift is NFSU1's lifter (section 18) and the frame dump and smoke gate are NFSU1's tools; the rest below is the 0.1.x record.

- Disc: `extract-xiso -x <iso> -d game` ignored `-d` (it made a folder named after the ISO): rename it to `game/extracted`.
- Lift: `upstream/tools/regen.sh` with a venv's capstone 5.0.7 (`capstone<6`): 2 min 23 s, 83 C files, 129 MB.
- Build: CMake + Ninja, `-DNFSU2_METAL=ON -DNFSU2_VULKAN=OFF -DXBOXRECOMP_D3D8_NULL=ON`, about a minute with 8 jobs.
- First boot on the M1 Pro: intro, menus and the profile dialog right away; the user then played several races at 60 fps,
  smooth and stable.
- **Frame dumps:** `RECOMP_FB_DUMP` reads guest memory and is black under Metal (the picture never goes back there); use
  `RECOMP_GL_DUMP=<prefix>,<every n frames>` (Metal's own read-back, BMP).
- **Gate:** `tools/smoke.sh` runs the game for 75 s in a throwaway HOME on an APFS clone of the disc
  (`RECOMP_PAD_PRESS=0x10,2500,200` = START every 2.5 s), and checks the smoke timer's clean exit and a non-black last frame.

## 3. Settings and the player folder (patches 0025, 0026) (history)

**History:** the Settings window is replaced by the kit's overlay (section 24); the player folder idea stays, in NFSU1's `apple_player.c`.

- NFSU2Deadware set its options in a launcher window before the game (JXA) and passed them as environment variables. Here they
  are a **Settings window inside the game** (Cmd+,), the same window and `settings.ini` as the NFS Underground 1 port, so all the
  ports configure the same way. Resolution Scale is live (it is the game's Options row, `nfsu2_options_set_scale`); the
  post-effects are read once at start (`post_settings`), so those rows say "next start".
- The app needs no launcher: `apple_player.c` sets `NFSU2_GAME_DIR`, `XDG_DATA_HOME`, `XDG_CACHE_HOME`, the working directory and
  the log when `NFSU2_GAME_DIR` isn't set. The game writes its saves (`UDATA/`) in the game folder.

## 4. The installer (the HP2 model) (history)

**History:** replaced by the kit's installer (section 28). The DMG check and the "build on the player's Mac" model stay.

The DMG holds no game code: the installer imports the disc, lifts `default.xbe` and compiles it on the player's Mac.

- **Kit** (`tools/kit.py`, from NFSU2Deadware's): the lifter (Python) + capstone, upstream's runtime and our host as
  compiled objects and static libraries, the link line and the lifted chunks' compile flags, both read from the release build's
  Ninja commands (so the player's build matches ours).
- **Player's build** (`mac/build_game.sh`): `/usr/bin/python3` (CLT 3.9) lift, gives the same C as the 3.15 venv; clang on the
  performance cores (23 s on the M1 Pro); link; then the icon from the disc's title image.
- **SDL** for macOS 15: SDL3 3.4.16 and sdl2-compat 2.32.74 from source (`tools/build_deps.sh`). sdl2-compat loads
  `@loader_path/libSDL3.dylib`, so the app has `Frameworks/libSDL2-2.0.0.dylib` + `Frameworks/libSDL3.dylib`. The game builds
  for macOS 15 without availability warnings.
- **`tests/dmg_no_game_code.sh`**: disc file names, the disc's SHA-1s, 64 windows of the XBE's executable sections, more than 150
  lifted function names in one file, the builder's home path.
- **Measured:** a headless install from the DMG into a clean HOME (`NFSU2_NO_UI=1 NFSU2_IMPORT_ISO=… NFSU2_INSTALL_DIR=…`):
  copy 2.6 GB + lift + compile + link + icon = **3 min 42 s** on the M1 Pro; the installed app booted to the menus from its
  player folder. DMG 4.6 MB. Proven negative: a DMG with 1.2 MB of `default.xbe` (19 windows)
  and a lifted chunk renamed `notes.txt` (398 names) fails.

## 5. A self-contained repository (0.1.x)

Still true: the port builds from this repository alone. Since 0.2.0 `engine/` is NFSU1's tree, not nfsu2-ios's, and `docs/upstream-patches/` is gone.

The port must build from this repository alone (the user's rule for all the ports): `git archive` of the patched tree went into
`engine/` (535 files, 10 MB; its `CLAUDE.md` moved to `engine/docs/NFSU2_IOS_AGENT_NOTES.md` so it doesn't instruct agents
working here), `patches/` to `docs/upstream-patches/` with a README, `tools/fetch.sh` removed. `engine/gen/` (the lift) is
ignored. `publish_check.sh` allows one file it would flag: xboxrecomp's 4 KB synthetic `conformance/test.xbe` (its `mkxbe.py`).

## 6. The settings menu (overlay) (history)

**History:** replaced by the kit's overlay (`overlay/`, section 24).

Modelled on SpeedBreaker's (`runtime/ui/settings_menu.cpp`, Dear ImGui over Vulkan): written anew for this engine in
`engine/src/overlay/` so every port can take it.

- **Drawing:** Dear ImGui 1.92.9 (the core as in SpeedBreaker, the Metal backend from the same tag) draws into the drawable in
  `nv2a_metal.m`'s `present()`, after the game's picture and the fps counter, through a hook (`nv2a_mtl_overlay_hook`) so
  the renderer doesn't depend on the menu. Roboto Medium is compiled in (CMake writes it as a byte array).
- **Threads:** the game presents on its render thread; SDL events come on the main thread. `overlay_event` (main) turns keys,
  pad buttons, the stick and the mouse into menu actions on a locked queue; `overlay_present_metal` (render) runs them and
  lays the menu out. Full screen, Quit and opening Finder are requested back to the main thread (`overlay_main_tick`, run each
  turn of the event loop, which now waits at most 16-50 ms instead of forever).
- **Input:** `xbox_input_blocked` (xinput_device.c) gives the game a connected, neutral pad while the menu is open and after,
  until every key and button is up (so B closing the menu doesn't reach the game). Key releases still go to the keyboard pad.
- **Options:** one table per game (`nfsu2_options.c`): settings.ini rows (`key`, `values`, `apply`) or the game's own
  Options rows (`get`/`set` into `recomp_manual.c`'s `nfsu2_option_get/set`). Made live for the menu: draw distance
  (`nfsu2_set_draw_distance`), gamma and effects (`nv2a_mtl_post_reload`: the post settings are read again at the next
  frame; `post_frame` calls `post_settings` every flip, which at first only the shader build did, so Gamma and Effects
  needed a restart until the user noticed), motion blur (`nv2a_mtl_blur_off`), volume (`xa2_set_master_volume`), fps counter. Frame Rate and Keyboard as
  Controller stay "restart".
- **Tests:** `NFSU2_OVERLAY_SCRIPT="25:open,26:down,27:accept,28:right,29:shot,30:close"` runs menu steps (since 0.2.1 the menu opens on the sections: `accept` goes into one, `next` jumps to Close Menu); `NFSU2_OVERLAY_SHOT`
  makes the drawable readable and writes `shot<n>.bmp`. `tools/smoke.sh` opens and closes the menu. Checked from shots: every
  page, a live change saved to `settings.ini`, the "restart" mark, the Quit prompt.

## 7. Lifter: x87 80-bit operands (2026-11-23)

**Sections 7 to 15** are fixes to the 0.1.x engine. NFSU1's engine, used since 0.2.0, took the same fixes in its own 0.1.x (its `docs/PORTING.md` 3b to 3e) and then rewrote the renderer, kernel and executor; the seeds of section 9 stay (section 18). The file and function names below are those of the 0.1.x tree.

From the Harry Potter Chamber of Secrets port: `fld xword ptr [m80]` was lifted as a 4-byte float (`fp_push(MEMF(..)); /* fld */`)
and `fstp m80` as a no-op. The C runtime's asin/acos load π/2 that way for |x| = 1 and got ≈ 0 (in CoS the player's heading came
out 90° off). The lifter now emits `recomp_ld_f80` / `recomp_st_f80` (`recomp_types.h`, before `recomp_cvt_si`), with a unit
test. NFSU2: 16 loads changed to `/* fld tbyte */`, no m80 stores. Relift, build, `tools/smoke.sh` and a scripted race
(`RECOMP_PAD_PRESS=0x10,2500,200` plus `a` every 2.5 s from 21 s in `RECOMP_PAD_SCRIPT`) pass.

## 8. Engine fixes from the Chamber of Secrets port (2026-11-23, released in 0.1.2)

From `hpcos-xbox-port` (its notes: XBOX360_PORTING_NOTES.md section 14), commits 459e9a8, 6804dcd, d6e8046, afa393e,
dab3b89, bc9538e:

- **Texture border colour in the shader** (CoS `ca756e0`): border addressing (mode 4) samples clamp-to-edge and the fragment
  shader returns the stage's `SET_TEXTURE_BORDER_COLOR` outside [0, 1] (`nv2a_samp`, `Nv2aMslFs.bc/bm`). A `[metal] border
  addressing` line names each stage and colour a title uses. Checked: a scripted race (START every 2.5 s, then A every 2.5 s
  from 21 s, 100 s): no stage with border addressing (the old sampler gave transparent black); race frames before and after
  are the same picture at a different moment of the race.
- **LB = White, RB = Black** and the **press latch** (CoS `dcc5179`, `12f88fc`): the bumpers were swapped in
  `xinput_device.c` in every port of this engine; the keyboard keeps Q = White, E = Black (`apple_keyboard.c`). Presses are
  latched from SDL's controller events between two reads (`RECOMP_PAD_LATCH=0` off) and held for `RECOMP_PAD_MIN_READS`
  reads (default 2). `RECOMP_PAD_SCRIPT` does not go through SDL events, so scripted runs do not exercise the latch; needs a
  pad in a play test.
- **Runtime** (CoS `dcc5179`, `f38f328`, `cf6d9c2`): the handle table under a spinlock; a read on a handle closed within 2 s
  returns `STATUS_END_OF_FILE`; `NtSetEvent` waits (2 ms at most) until the waiter it releases has queued for the guest lock
  (`RECOMP_WAKE_HANDOFF=0` off, `RECOMP_EVT_TRACE=1`).
- **No feedback copy** for a render target bound on a stage no combiner reads (CoS `9178756`, `nv2a_psh_reads_tex`).
- **Not ported:** NFSU2 uses no W-buffer depth; it enables the fog unit only as linear fog with params 1, 1, where the fog
  factor is the coordinate the vertex program writes, as drawn already. The CoS fog unit is not ported. The InsertCallback
  latch hold is not needed: this tree has no clear-value latch (only CoS's XDK 5028 calls back through it). Viewport
  constants 58/59 from `SET_VIEWPORT_*`: this XDK writes the constants itself. The worker wait, loader callbacks, file-cache
  hold, DirectSound address tag, 2D tile seams, cutscene skip and left-stick range are CoS's own code or tuning.
- Verified: `cmake --build build/release`; `tools/smoke.sh` OK; the Metal shader test (463 shader pairs, 63 recorded by the
  run, 0 failures); frame throughput as before. The runtime's own unit tests (`engine/xboxrecomp/tests/kernel_*`) need
  `pkg-config`, not installed on this Mac: not run.

## 9. More from the Chamber of Secrets port: lifetimes, stub check, pad hotplug (2026-11-24, released in 0.1.2)

From `hpcos-xbox-port` `58773a1`, `33a2b93` (runtime), `6ce58e0` (stub check), `e64d110` (pads). Both runtime patches applied
cleanly on top of this repo's own handle lock (`d6e8046`, itself from CoS): the next-fit allocation sits inside that lock.

- **Runtime:** `recomp_icall_skip_esp` (a skipped wild call followed by `add esp, N` pops only the return address); timer
  fire signals inside `g_timer_lock` before the DPC, `kernel_set_timer` resets inside it and logs when its 256 slots run out;
  `BRIDGE_HANDLE_MAX` 65536, next-fit; `kdisp_is_guest` drops a shadow whose memory now holds a guest event; Ke objects get
  their shadow after their header; `win32_compat`: open handles counted apart from references (`obj_get`), `CloseHandle`
  drops one handle once, `DuplicateHandle` adds one, `WaitForSingleObject` and `NtReadFile`/`NtWriteFile` hold the object
  (`w32_handle_get_fd`/`w32_handle_put`), `pread`/`pwrite` at an offset; registry 262144 slots with a log when full; heap
  sizes larger than the heap refused (one near 4 GB rounded to 0). Not taken: CoS's game region `0x104` (its NTSC choice),
  its spawner guard, entity diagnostics and `HPCOS_*` switches.
- **Stub check:** `engine/gen/recomp_stubs_unresolved.c` gives every jump or call target the disassembler did not detect an
  empty body. `tools/stubcheck.py` (after a full lift) classes each: an instruction start in a detected function (BOUNDARY) or
  undetected code is real and must be seeded (`tools/addseed.py`); mid-instruction, data, int3 padding and reviewed table
  bytes are harmless. Adapted for this XBE: x86 sections `.text D3D XGRPH XNET XONLINE DSOUND XPP` read from the headers, and
  the `ret N` stubs counted too (CoS's regex saw only the `not detected` ones). `tools/relift.sh` = regen, stubcheck, build.
  - NFSU2 had 133 real of 157. Seeding splits functions and exposes new cross-boundary jumps: rounds of 130, 111, 24, 5, 2
    seeds (272 in all, `seed_functions.json` 17 -> 289, each noted "Stub check round N"), then 0 real of 27 stubs. Most were
    loop heads or branch targets inside functions the sweep had cut at a `tail_jump_alias` (e.g. a dozen aliases at
    0x00100002..0x001000DF all jumping back to 0x000FFF60); 23 were epilogues (`pop`/`leave`/`ret`), the CoS freeze shape.
  - Not seeded: 0x001154DA, 0x00115502 (int3, jumped to from a jump table walked as code) and 0x00257295: a `jb` decoded from
    the jump table at 0x00257270. The disassembler rejects that seed (inside an instruction of the misdecoded table), and the
    real code there is lifted whole in `sub_00257291`; stubcheck lists it as `table`.
  - The list with each stub's instructions: the side-session notes `nfsu2-stubcheck-seeds.md` (outside the repo).
- **Pads:** `xbox_input_rescan()` opens and closes pads on the main thread (at start and on `SDL_JOYDEVICEADDED/REMOVED`); the
  game thread reads them under `g_pad_lock` with no `SDL_GameControllerUpdate`; rumble takes the lock. NFSU2's own
  `apple_prompts.m` (button glyphs) enumerated pads from the game thread on its first 32x32 texture and from an event watch:
  now `nfsu2_prompts_pads_changed()`, called next to the rescan. `NFSU2_PAD_HOTPLUG_TEST=<ms>` attaches and detaches a
  virtual pad that often.
- Verified: `tools/relift.sh` (stubcheck 0 real, build OK, no new warnings); `tools/smoke.sh` OK (75 s, last mean 45); a
  scripted race (START every 2.5 s, A every 2.5 s from 21 s, 100 s): clean exit, last frame in a race (lap 1/3); the same for
  120 s with `NFSU2_PAD_HOTPLUG_TEST=37`: 3586 rescans, clean exit, no abort, last frame mean 51. All in throwaway HOMEs.

## 10. Backports from the Prisoner of Azkaban port (2026-11-24, released in 0.1.3)

1. **Disassembler `_prune_data_call_targets`** (hppoa 7b59edc, 2 new tests; the 35 disasm tests pass). A function known only
   as a call target and called only from outside every function is itself a body decoded out of data; its calls are no
   longer a "real caller". Relift (`tools/relift.sh`, 196 s): `functions.json` has the same 20,634 starts before and after,
   so nothing was dropped or added on this disc. 20,645 functions translated, 27 stubs, 0 real code, build OK.
2. **`XC_FACTORY_AV_REGION` (0x103)** (hppoa c053b83): answered 0x00400100 (NTSC-M, `XGetVideoStandard` = 1). This port has
   no region switch in the kernel: `NFSU2_REGION_PAL` is a compile definition set after `xboxrecomp` is added, so the
   vendored kernel never sees it. The value is right for the NTSC-U disc; a PAL build would need PAL-I (0x00800300) passed in.
3. **`tools/stubcheck.py` range** (hppoa 79c7af5): nothing to change. This script already takes every section named
   `.text`, `D3D`, `XGRPH`, `XNET`, `XONLINE`, `DSOUND`, `XPP` and builds the range from the raw size, so zero fill past a
   section's raw data is already data. Rerun on the fresh lift: 27 stubs, 0 real code, no seed added.
4. **Smoke** (`tools/smoke.sh 75`, own HOME): OK, 6 frames, last frame mean 45.

## 11. More PoA backports (2026-11-24, released in 0.1.3)

1. **MSL 3.0** (hppoa b85ffa1). `s_copts.languageVersion` = 3.0, `RECOMP_MTL_LANG` overrides, the hitch line counts pipelines. Two
   `tools/smoke.sh 75` runs on fresh HOMEs, same binary: log says `shader language 3.0` (4.0 with `RECOMP_MTL_LANG=0`),
   no `shader failed`, no `pipeline creation failed`. First-seen programs: 3 compiled in **57 ms vs 194 ms** (the one hitch
   with compiles: 234 ms at 4.0). Hitch count and total are the same (10 each; the others are texture loads and the menu).
   Frame dumps 1200..4200 are pixel-identical; dump 600 differs (menu animation timing). Menu run only, no route run.
2. **`tools/immscan.py` + `seedcheck.py`** (with `sigmatch.py`, copied from hppoa). 2,669 immediates into code, 3 hits, all
   false: the target is int3 padding, and the real function after it (0x4C260, 0x10C2D0, 0x119150) is already a start.
   0x4C25D and 0x10C2C9 are bytes of `fstp [ecx+68h]` / `... 68 c9 c2 10 00` read as `push imm32` (the immediate is the
   following `pop ebp; ret 4` / `leave; ret 10h`); 0x119144 is `mov eax, 0x119144; pop ebp; ret`, a constant, not a pointer
   (the 2 callers push it as a value). No seeds, so no relift; stubcheck unchanged (27 stubs, 0 real).
3. **Learned stick range** (hppoa 8cfb709): not applicable. This port has no `stick_deadzone.h` and no fixed 0.65
   `RECOMP_STICK_RANGE` (the CoS change was never backported here), so steering is unchanged.

## 12. Pushbuffer executor from PoA (hppoa 006d8a3, 2026-11-25, released in 0.1.3)

The three executor changes only (`batch_is_ffp` no longer excludes inline batches; `SET_VERTEX_DATA4F(3)` diffuse; `prim_min_vertices`
for point/line batches). The PoA debug aids (capture action, `[dl]` uv) were left out.

**Proof it is safe here.** Scripted route (`RECOMP_PAD_PRESS` START every 2.5 s, `a` every 2.5 s from 21 s, 150 s, own HOME:
boot, intro, menus, race grid with HUD) on the new binary, with and without `RECOMP_INLINE_FF=0`, plus temporary counters:
- `batch_is_ffp()` was **never called** (0 calls in 150 s): every NFSU2 draw is a vertex program, so the changed rule has nothing to
  act on. No 1- or 2-vertex batch was drawn and no `SET_VERTEX_DATA4F(3)` write happened. (Counters not committed.)
- Frames at the same dump numbers: menu and HUD frames 300, 900, 1800, 2100 differ by 0.0-0.3 % of pixels between the two
  runs. From the race on, runs differ by up to 20-45 % **between two identical new-binary runs as well**: the race is not
  deterministic in time (camera pose and lap-time digits differ), so those frames cannot be compared pixel by pixel.
- Same-state check: a build that used the new rule on odd flips and the old rule on even flips (temporary) over one run;
  stationary race frames 6321 (odd) and 6622 (even) differ only in the lap-time digits, the flashing red arrows and a far car (animation);
  HUD, map, speedometer and the 2D layers are identical. No stale-matrix 2D movement anywhere.
- Smoke OK (75 s, 7 frames, last mean 45).

Not covered: the pause menu (the START presses of the route did not reach it) and online/other modes. The change cannot
reach any path the route did not either, since NFSU2 draws no fixed-function batch at all.

## 13. Shared-renderer fixes from PoA (hppoa b010ad5, 918dac2; 2026-11-25, released in 0.1.3)

1. **P8 hash** (`bytes_hash_all` in `tex_get`): applied. `RECOMP_TEX_CHANGES=1` over the 150 s route (boot, menus, race grid)
   logged 348 texture changes in formats 12, 06 and 19 only: no P8 (0x0B) texture is used, so no visible change.
2. **Polygon offset slope x render scale** (`apply_dynamic`, `RECOMP_MTL_ZSLOPE=0` off): applied. The route (400 % scale)
   never logged "polygon offset in use", so no draw takes it and on/off are identical here; it only matters if a draw sets one.
3. **Texgen modes 0x8512/0x8511/0x2402**: not applicable. This port's Metal back end has no fixed-function texgen at all (no
   `u_tg`, no "not generated" warning; every draw is a vertex program), so there is nothing to extend. Not taken.
   The PoA-only `skin_second_layer` was left out as asked.
Smoke OK after the build (75 s). The route logs had no "texgen ... not generated" lines before or after.

## Pitfalls (each cost a run)

From the 0.1.x work; the shell, pipe and stub-count lessons still hold.

- **zsh doesn't split `$VAR` into words:** `AM="git am -q"; $AM p` is "command not found". Use a function.
- **regen.sh `cd`s into the toolkit:** relative paths given to it break; `build_game.sh` makes every argument absolute.
- **`env -i PATH=/usr/bin:/bin` has no `/usr/sbin`:** `sysctl` (the job count) was missing, `xargs -P ""` compiled nothing.
- **A file made with the Write tool isn't executable:** the installer app could not start (`Permission denied`). `make_dmg.sh` now
  sets 755 itself.
- **Empty files share a SHA-1:** the disc has a 0-byte `streamed.dat`, so every empty `__init__.py` "was a disc file". The test
  ignores disc files under 64 bytes, and `recomp_manual.c` (upstream's hand-written overrides) by name.
- **The lifted C is split 250 functions a file:** a "more than 2000 names" check missed a renamed chunk; 150 catches it
  (`recomp_manual.c` has 77).
- **sdl2-compat loads `libSDL3.dylib`:** `build/deps` had only `libSDL3.0.dylib`, so the dev build aborted at start with an
  empty log; `build_deps.sh` adds the symlink (the app's `Frameworks/` has the right name).
- **A pipe hides a failed check:** `publish_check.sh | tail` let a commit through; run checks unpiped before committing.
- **`nv2a_metal` is built with `-Wno-unguarded-availability`:** "no availability warnings for macOS 15" needed a compile of it
  with them on (none).
- **`apple_main.c` declares `s_win` after `set_full`:** functions for the Settings window that use it go after that declaration.

## 14. Round 5 backport (PoA xemu audit, 5ef50c3..66ff266) (released in 0.1.3)

Five renderer fixes, each behind an env var (see CHANGELOG). `nv2a_clip` no longer clamps z per vertex (`VsU.u_clampv`);
`vZw` carries unclamped z/zmax and w to the fragment shader for the clip-range cull (`FsU.u_zcull`; skipped when
CONTROL0 bit 16 is set, since this port has no W-buffer). Verified: build, `tools/smoke.sh 75` OK, 150 s scripted route
with all five off vs on: both render correctly; byte compares are useless (the route diverges run to run, even new vs new).
Temporary counters showed that stencil op 0 and `lit_color` (fixed-function lighting) never run on that route and
SET_CLIP_MIN/MAX is always 0..zmax, so these are no-ops for NFSU2 as played; the shader plumbing is exercised by every draw.

## 15. GoF renderer fixes (hpgof 8acec1d, c5131c0; 2026-11-26, released in 0.1.4)

- **Linear textures hashed in full** (`tex_get`). The movie frames are CPU-written linear 640x480 A8R8G8B8 textures
  (double-buffered, `811B7xxx`); render targets reach `tex_get` only through `surf_find`. A temporary probe (not committed)
  hashed each linear texture both ways over the boot movies (EA logo, THX, PSA, FMVOpening, 60 s): 1700 frame changes, 9
  the sampled hash (one dword in 4.8 KB) missed, 8 of them in a row on the EA logo's fade-in (flips 190-204, ~0.25 s
  stall). The full hash cost 0.21 ms per 1.2 MB frame (589 hashes, 124 ms), only while a movie plays.
- **`present()` lays the frame out in the drawable's own size** after `nextDrawable` (GoF's first full-screen frames
  filled the top-left part). A probe that compared `drawableSize` with the drawable's texture never saw a mismatch here
  (3 full-screen boots, a windowed boot); taken as the same code, safe by construction.
- Not taken: the `gof-backports` lifter/disassembler/kernel/tool commits. No SSE op they add is reached (the only UNIMPL
  hits at run time are `cli`/`sti`/`in`/`out`/`wbinvd`), the XBE imports neither `NtSetTimerEx` nor `NtCreateTimer`, and
  the disassembler changes would change the lifted code with no symptom to fix.
- Verified: `tools/smoke.sh` OK, the boot movies and the front end (profile dialog) render; the DMG checks and a clean
  install as in the release checklist.

## 16. Overlay audit (2026-11-28) (history)

**History:** the 0.1.x menu; the 0.2.0 rows are proven in [settings-audit.md](settings-audit.md).

Every row the menu shows (16), on the dev build (M1 Pro, 4x scale, a 2560x1440 window), in a throwaway HOME. The game
was driven by `RECOMP_PAD_SCRIPT` to a standing Quick Race (START x8, then A every 2.5 s from 21 s: profile No, Quick
Race, Circuit, Resort Loop, options, Peugeot 206, Automatic); START at 62 s pauses it, which freezes the 3D scene (only the
pause icon pulses, masked out). Rows were changed live by `NFSU2_OVERLAY_SCRIPT`; `RECOMP_GL_DUMP` every 30 frames gave
the game's frames (no menu), matched to each state by file time. PSNR is against the paused baseline (two baseline
dumps: identical, PSNR inf). Other agents ran games on the same Mac, so fps numbers are noisy.

| Row | How verified | Evidence | Verdict |
|---|---|---|---|
| Display | settings.ini `fullscreen=0`, then live Full Screen, Window | `[apple] window over the whole panel 1728x1117 pt`; menu shot 2560x1440 -> 3456x2234; `Display Window` back | works |
| Resolution Scale | live 4x -> 2.5x -> 2x -> 4x | `[options] resolution scale 250%`; dumps 3413 -> 1707 px wide at 2x, back to 3413 | works |
| Frame Rate | settings.ini `fps=30`, `fps=120`, default 60 (restarts) | 30: `race/open-world cap: 30`, menus 59.6-59.8 fps, race 30.0 fps. 60: race 60.0 fps (GPU p50 13-14 ms at 4x). 120: `vblank 120.0 Hz`, `camera sequence over: uncapped`; under today's load 37 fps against 44 at 60 (A/B at 2x), so 120 not reached here; the owner's README shot shows 119 fps | works; help corrected (below) |
| Anti-Aliasing | live On -> Off -> On | the FXAA pass the presenter uses (`fxaa_on`) dumps `_fxaa` frames only while On; plain vs FXAA 45.1 dB | works |
| Anisotropic Filtering | live 16x -> Off -> 16x | paused race: 51.1 dB, the change on the road and walls at an angle; back to 16x: inf | works |
| Square Pixels | live On -> Off -> On | game frame 3413x1920 -> 2560x1920 -> 3413x1920 | works |
| Car Reflections | live On -> Off -> On | 43.2 dB, the change only on the player's car; back On: 85 dB | works |
| Draw Distance | live Normal -> Far -> Normal (paused after 9 s of driving) | Far: a distant planter swaps to its finer model (69.3 dB, 2000 px); `[draw] scenery draw distance x2.00` at launch with `NFSU2_DRAW_DISTANCE=2`. Back to Normal in the paused frame kept the finer model | works (subtle; distant scenery only) |
| Gamma | live Original -> Modern -> Warm -> Original (menu shots, outside the panel) | luma 23.1 -> 27.0 -> 18.9 -> 23.0 | works |
| Effects | live Bloom -> Bloom + AO -> Off -> Bloom | 31.9 dB (luma 44.1 -> 42.2) and 41.8 dB (43.7); back to Bloom 85 dB | works |
| Motion Blur | live and `NFSU2_BLUR_OFF=0`, 50 s of Quick Race on the throttle | a temporary counter (not committed) on the composite the row skips (the 320x240 ring at `02EBA380`/`02F05400` into a full-size surface) never fired, with the row On or Off: the scripted race never passes 64 mph and scripts can't steer | kept, unproven (needs a person at speed) |
| Master Volume | live 50 % -> 100 % with `RECOMP_AUDIO_DUMP` (after the volume and limiter) | RMS per second 620-930 -> 1140-1900 | works |
| Vibration | live 100 % -> 50 % with `RECOMP_RUMBLE_TRACE=1` while driving into walls | 642 reports up to `FF00`, then 99 up to `7F80` | works to SDL (no pad's motors here) |
| Keyboard as Controller | settings.ini `keyboard=0` vs default | `[keyboard] on: arrows/WASD drive ...` only with the default; key events into the game need a person | works to SDL |
| Performance Overlay | live On | counter top left in the menu shot (60 / 26) | works |
| Logs | live in the installed app (clean install, throwaway HOME) | Finder opened `<player folder>/logs/` (`install.log`, the game log) | works |

Found:
- Frame Rate's help promised "120 fps on a 120 Hz display" with no condition. At the default 4x the GPU alone takes
  13-14 ms a frame (over 8.3 ms), so 120 can't be reached there: the help now says it needs a Resolution Scale of 2x or
  less.
- Nothing hidden: every row reaches the game. Motion Blur stays unproven by script.

Widescreen check (from the HP Xbox audit, where `RECOMP_WIDESCREEN=1` stretched 4:3 games): a race frame with the
default `RECOMP_WIDESCREEN=1` against `=0`, both shown 16:9. With 1 the game draws real 16:9 (round gauges and minimap,
the car in proportion, more scene at the sides; with Square Pixels the frame is 3413x1920); with 0 it draws 4:3
(2560x1920) and the picture is stretched (oval gauges, a wide car). The default stays 1.

Release 0.1.5 checks (2026-11-28): `tools/make_dmg.sh` (DMG 5.2 MB, `dmg_no_game_code: PASS`, 182 disc files, 64 code
windows); headless clean install from the mounted DMG with the ISO into a throwaway HOME: 225 s with the final DMG (366 s for the first build) (other ports building
and running on the same Mac), app 29 MB; the installed app: 60 s smoke (clean exit), menu Logs opened its folder;
`tools/publish_check.sh`: PASS.

## 17. Motion blur and car reflections on the new renderer (2026-12-16)

Runs: the step-lock proof route (`docs/research/step-lock-30.md` section 6: Quick Race, Circuit, Resort Loop, Peugeot 206,
`NFSU2_SEED=1234ABCD`, the same `NFSU2_PAD_STEPS`), window 960x540, Picture 16:9, a throwaway HOME and an APFS game clone
per run, 200 s (race steps 0 to about 4,540: every racer has finished lap 1 by race step 4,346). Pictures at fixed race
steps with the new proof tool `NFSU2_SHOTS=<stem>:<step>,...` (written by the renderer at the next flip, with the
`RECOMP_GL_DUMP_SURF` targets). One game at a time on the Mac; another agent's builds ran at times (noted below).

**The title's speed blur** [log, `RECOMP_MTL_BLUR_LOG=1`]: the composite is one draw per frame from the 320x240 target
at `82F50480` into the race picture (`83408000` / `83664000`, 640x480) with source factor CONSTANT_ALPHA and destination
ONE_MINUS_CONSTANT_ALPHA, the title's blend colour as the weight. It starts near 58 mph (race step 607, weight 1/255), the
weight grows with speed (1-8/255 at 58-70 mph, 3-31/255 between race steps 3,700 and 4,000 at 75-90 mph), and it is
drawn before the HUD; the 320x240 picture is the street zoom-blurred, without the player's car. Single frames with
weight 165/255 come during the race's opening sequence (5 frames in race steps 0-160) and once in the front end. The title's other uses of
its 320x240 targets do not match the rule: `83160880` is sampled by thousands of opaque 3D draws a frame, and `82F9B500`
is added (CONSTANT_ALPHA / ONE) into a 640x480 offscreen target `82C17280` every frame at any speed. `82EBA380` and
`82F05400` (the addresses the 0.1.5 skip matched, section 16) are allocated but never sampled into a 640-wide target in
these runs, which fits the audit's counter never firing [inferred: 0.1.5 was not traced].

- The blur draws on this renderer: frames at race steps 680-4000 (67-90 mph) with the composite against the same steps
  without it differ by a mean of 0.2-1.5 levels (0.03-2.9 % of pixels by more than 8), on the street only; race step 300
  (no composite): identical. At these speeds the weight is at most 31/255, so the blur is faint.
- Settings > Motion Blur (new, live): **On** (default, the game's own) / **Off**. Off drops exactly the composite
  (`nv2a_mtl_no_speed_blur`); the 320x240 picture is still drawn.

**Car reflections** [code]: each rendered frame the title takes row `[0x3EA5E8] mod [0x39CE18]` (4 rows of 6 flags at
`0x39CE20`) and redraws the cube faces whose flag is set: faces 1-3 every frame, 0, 4 and 5 every other frame. The
renderer copies a face when its own target changed, so a skipped face keeps last frame's picture, as on the Xbox; in the
race-step-4000 picture the reflection shows no black or broken face. Settings > Car Reflections gains **Every frame**: every flag set (the disc's rows
come back with Off and On). Cube faces copied per frame [log, `RECOMP_DRAW_STATS`]: 5.06 -> 6.88 (1x), 5.06 -> 6.85 (4x);
render passes 25.0 -> 27.3. Pictures at race steps 300-4000: 0.09-0.26 % of pixels differ, all on the car's paint and glass.

**Drawing only** [log, every field before `|`, all 16 cars]:

| Pair | Scale | Compared | Result |
|---|---|---|---|
| Motion Blur On / Off | 1x | race steps 0-4,504 (and 0-4,539 in a second pair) | identical |
| Motion Blur On / Off | 4x | race steps 0-4,549 | identical |
| Car Reflections On / Every frame | 1x | race steps 0-4,539 | identical |
| Car Reflections On / Every frame | 4x | race steps 0-4,549 | identical |
| 1x / 4x, defaults | | race steps 0-4,539 | identical |

**GPU time** (`[gpu]` command-buffer average, 10 s windows from the third after the race setup, 13 windows a run; M1 Pro;
one run each, so differences under about 0.3 ms are within the window spread):

| Choice | 1x | 4x |
|---|---|---|
| Defaults (Blur On, Reflections On) | 3.79 ms | 14.25 ms |
| Motion Blur Off | 3.77 ms | 14.01 ms |
| Car Reflections Every frame | 3.95 ms | 14.35 ms |

Not proven: the title's exact speed-to-weight rule (only the observed weights above); how the blur
looks on an Xbox (no capture); the 0.1.5 build at speed (its scripted run never passed 55 mph without the step-keyed
pad); the reflection's smoother motion with Every frame is seen only as fresher faces in stills, not judged in motion.

## 18. Lifter and stubs (2026-12-15)

**Cause.** The transplant brought NFSU1's lifter (xboxrecomp's, with nfsu1-sw's and NFSU1's fixes: the x87 80-bit
operands, the data-call-target prune, the stub check). It cuts and seeds functions a little differently from the 0.1.x
lifter, so the 0.1.x seed list (289 starts) had to be checked again on this disc.

**Fix.** `tools/stubcheck.py` after a full lift found two stubs that are real code; both are seeded in
`engine/config/seed_functions.json` ("Stub check round 6"): `0x00150106` (a real instruction start the lifter gave an
empty body) and `0x00257291` (a setter after a byte table; the lifter had decoded the table into it). The jump into the
middle of that table, `0x00257295`, stays a stub: it is a misdecode, and stubcheck lists it as a reviewed table entry.
The PAL seed list went (only the NTSC-U disc is supported).

Hand-written replacements and wrappers for places a straight translation does not work (`engine/src/nfsu2_hooks.c`,
written from facts about the title):
- the C runtime's `memmove`, linked twice (`sub_002A7EE0`, `sub_002A9450`): both jump through a table by a register value
  for overlaps and tails, a jump the translation cannot follow; replaced with one native `memmove`;
- the D3D fence wait (`sub_002E8F20`): hands the semaphore to the pushbuffer executor;
- the vblank and PGRAPH handlers (`sub_002F1D80`, `sub_002F22F0`): run at a raised IRQL, as on the Xbox where they never
  interleave (the retired-flip count at `+0x1BC` is read only after raising); the PGRAPH handler also gives the step lock
  each flip's interval;
- the stream reader (`sub_00072F90`): answers "no data" until the stream thread has written the request's buffer
  descriptor (a pure decision, `nfsu2_stream_not_ready`, with unit tests);
- the DirectSound command post (`sub_0032EB65`): the word the DSP would clear is handed to the runtime;
- the AC'97 channel reset (`sub_0033518D`): the reset completes at once (the original spins on a copy of a register).

**Evidence.** Lift and build: 19,941 functions translated (the installer's own run, 2026-12-16); stubcheck 0 real code;
`ctest` passed at the transplant (23/23). `tools/smoke.sh` runs 75 s to a clean exit; with the
hooks the game boots to its menus and races (all later sections).

## 19. Game clock: Xbox step lock (2026-12-15)

**Cause.** The main loop `sub_0018A8C0` measures each iteration with the CPU counter and passes it to the step
`sub_001890C0(dt)` (ticks of 1/3600 s, a carry against a 1/4000 s game clock, a floor of 1/60 s, 1/30 s during camera
sequences, a cap of 50 ms). So the physics step followed the Mac: different from run to run and with every hitch, and at
60 fps half as long. On the Xbox a race flips every 2 NTSC vblanks, so its steps get `1001/30000` s: 120 or 121 ticks
(mean 120.4666). Details: [research/step-lock-30.md](research/step-lock-30.md) sections 1 and 2.

**Fix** (`engine/src/nfsu2_steplock.c`, pure rules in `nfsu2_logic.c` `nfsu2_lock_*`, hooks in `nfsu2_hooks.c`):
- Default (the original game): every main-loop step gets the title's own flip interval in NTSC vblanks (`2 x 1001/60000`
  s in a race, `1001/60000` in the front end); the title's own code computes ticks, carry and clocks. Flips are paced to
  the vblanks the steps owe: a picture due or late flips at the next vblank, otherwise at the title's interval; more than
  4 steps behind is given up and logged (a pause, never a burst). Entering a race the carry `[0x4289BC]` and the 60 Hz
  remainder `[0x4289B8]` are zeroed, so every race starts in the same phase.
- Step clock (on with the lock; `NFSU2_STEP_CLOCK=0` off): in a race, on the step thread, the counter read that feeds race
  state (the collision support search's visit tag, return `0x1BA1C7`) and the car sound objects' "ms since the last
  update" (`0x6D940`) read a counter driven by the steps; every other reader keeps the real counter (the list:
  research/step-lock-30.md section 3).
- Tweak **60 fps** (`NFSU2_FPS60=1`, off, "changes game"): one NTSC vblank per step, which the title rounds to exactly
  60 ticks; during the race intro (floor 1/30) two vblanks per step, or the intro would play at double speed. Changed
  during a race it starts with the next race.
- **120 fps is not offered**: with the title's floor of 1/60 s, 120 steps a second are 120 steps of 60 ticks, the game at
  twice its speed. Lowering the floor means writing the title's state at every camera sequence and leaves the 60 Hz counter
  at twice its rate (research/step-lock-60.md section 3).
- Settings: no Frame Rate row; `fps` / `NFSU2_FPS_CAP` lines are dropped on update, so an old 60 does not turn the tweak on.

**Evidence** (M1 Pro; the proof route; logs compared field by field: flow, race step, ticks, step, game clock, 60 Hz
counter, floor, random state, all 16 cars' 12 words):
- In every race step of every run the title's ticks equal the replay of the Xbox sequence (first checked over 23,459
  race steps in five runs).
- Rates from race step 300: 30.000 steps a second, flips 0 late and 0 dropped; the simulation runs at 1.0039 x wall time
  on the Mac's 60.00 Hz vblank (the Xbox, 59.94 Hz: 1.0029 x).
- 60 against 30 (same seed, same input mapped to sim time): wall speed 0.39 % slower; every car identical through the
  intro and on the grid up to race step 200; the one AI car that hit nobody in either run reaches 60 km/h 5.9 % later
  and 100 km/h 2.6 % later (8.341 s against 8.131 s): the cars take about 3 to 6 % longer to reach those speeds and drives its first lap 0.46 % faster (144.76 s against 145.43 s). The race then diverges
  completely after the first contact (about 14.5 s in), which measures chaos, not a physics bias
  (research/step-lock-60.md section 2a).
- Determinism: section 20.

**Not proven.** That a real Xbox never misses a vblank in a race (inferred); the PAL branch; the direct `rdtsc` sites in
libraries (not probed); a straight-line test of 60 against 30 free of traffic (top speed, braking); Career races.

## 20. Determinism (2026-12-15 to 2026-12-16)

**Cause.** With the step lock the ticks were the Xbox's, but two runs with the same input still differed: the opponents
and grid are drawn from a random state seeded once at boot from the CPU counter; the race load waited a host-dependent
number of steps; and the sound code (and one car-render particle emitter) draws from the game's one random state on its
own host-timed clocks. Details: research/step-lock-30.md sections 4 and 6.

**Fix.** The proof tool `NFSU2_SEED=<hex>` turns on, for proof runs only:
- the seed, set when the opponents are picked (`sub_0014AED0`) and at the race setup (`sub_001FA720`, load stage 6);
- a fixed race start: at the setup the game clock `[0x428A20]` = `0x100000`, the 60 Hz counter `[0x3A4C58]` = `0x4000`,
  the carry and remainder 0, and the first step after it waits `NFSU2_LOAD_WAIT` ms (3000) on the host, so the race starts
  at the same step after the setup in every run;
- a presentation random state (`NFSU2_SOUND_RNG`): draws from the sound code (`0x66000`-`0x95FFF`) and the particle
  emitter (`0x20324E`, `0x20325B`) use a state of their own.

**Owner's decision (2026-12-16): these extras stay proof-only.** Players run the title's own code: their race seed comes
from the boot counter, so every race differs anyway; the proofs show that the port's settings and the Mac's speed leave a
race unchanged.

**Evidence** (proof route, 300 s runs, compared from the setup):

| Pair | Compared | Result |
|---|---|---|
| two runs, 30 lock, 1x | race steps 0-7,553 (7,622 steps from the setup) | **identical**, every field, all 16 cars |
| 1x against a run with `NFSU2_STALL=2000:250` | race steps 0-7,552 | **identical** |
| 1x against 4x (`scale=400`) | race steps 0-7,552 | **identical** |
| two runs, 60 fps mode | race steps 0-15,080 | **identical** |
| Motion Blur On / Off, Car Reflections On / Every frame, 1x and 4x | a lap (section 17) | **identical** |

Every racer finished at least one lap inside the compared range. The stall's step took 285 ms on the host; the guest's
vblank count did not move during it, so the lock saw no debt.

**Not proven.** The cause of the particle emitter's host-dependent draw count (its inputs read as deterministic; handled,
not explained); other tracks, modes, weather; whether the absolute game clock changes a race without the fixed start; a
stall that the vblank source does see.

## 21. Pause: the settings menu pauses a race (2026-12-15)

**Cause.** The kit's overlay should not let a race run on behind it. NFSU2 has no race timer that reads 0 before the
green light (a search of guest memory found only the world clock), so NFSU1's "race clock" rule needed NFSU2's facts.

**Fix** (`nfsu2_host.c`, `nfsu2_pause_pad_state`; NFSU1's pure decision `nfsu2_pause_read` unchanged): after each
successful `XInputGetState` (`sub_00337EEC`, its only caller the title's pad poll), once per game step (`[0x4289C0]`):
race clock = the world step count `[0x3A4C74]` when the flow `[0x428E34]` is 6 (racing) and the race intro word
`[0x38DBB0]` is 0, else 0. "Driving" = the clock moved since the last step. On "press" Start is OR-ed into the pad state
and the packet number changed, so the title opens its own pause menu, which freezes the world clock. NFSU1's timer
watchdog is not ported: no code in this XBE references its timer word, and the pause worked in every run without it.

**Evidence** (run world-r3, the overlay opened by a request file):
- opened during the intro: `not driving (flow 6, race clock 0, not started)`, no Start;
- opened while driving: `Start sent`, then `the game is paused (race clock stopped at 929)`; the title's Pause menu
  ("Resume Race") is on screen after the overlay closed;
- opened again in the title's pause: `stopped: paused or finished`, no second Start;
- sent and taken twice more in the same run.

Settings audit ([settings-audit.md](settings-audit.md) section 5): opened while driving at race step 8400, the race
clock stopped at 7394 and the player car and the random state did not change for about 80 s, through two more
openings.

**Fixed in section 29.3** (play test round 1). Was: **the start countdown is not paused:** opened at race step 250 (the green light at 330) the decision says
`not driving (flow 6, race clock 0, not started)` (which of the two inputs keeps it at 0 there was not traced), so no Start is sent and the
countdown runs on; kept open past the green light, the race starts without the player. Sending Start there needs proof
that the title accepts a pause in the countdown.

**Not proven.** The results screen, split screen, Career races; that NFSU2 never loses a timer firing.

## 22. Picture shape and Wide view (2026-12-15)

**Cause.** 0.1.x cut the 16:9 picture to 16:10 (and cut the movies), so the HUD and menus lost their edges. The title has
its own widescreen mode, read once at device creation: the projection's vertical ratio 0.5625 instead of 0.75, the 2D
drawn 853 wide and squeezed into 640, and the HUD's side objects moved 106.67 out. Measured: **the title's own 16:9 is
Vert-** (the 4:3 horizontal angle, less height). Addresses: [research/world-facts.md](research/world-facts.md), R7.

**Fix** (`nfsu2_hooks.c`, read every frame from `xbox_video_aspect()`, the Picture row):
- 4:3: the title's own 4:3; 16:9: the title's own 16:9, nothing changed; Screen (the display's shape, up to 16:9): the
  title's rules with this shape's numbers (projection ratio, 2D width `[0x3996AC]`, loading-screen scale `[0x35CA44]`, HUD
  offset 320 x (shape x 3/4 - 1));
- live: HUD packages already built are moved again by the difference through the title's own `sub_0013A3C0`;
- **Wide view** (`NFSU2_WIDE_VIEW`): Game's own (Vert-) or **Hor+** (the default, the owner's choice): the view camera's
  angle word is scaled by shape x 3/4 for the projection, so the vertical angle is the 4:3 one at every shape; the car
  LOD focal length widens with it;
- the 16:10 crop and the movie crop are gone.

**Evidence** (projection words, player view, camera settled on the Resort Loop grid):

| Run | Picture | m00 | m11 |
|---|---|---|---|
| device made 4:3, the true original | 4:3 | `3F9C3E41` (1.220650) | `BFC95D4C` (-1.573160) |
| widescreen device, Picture 4:3 | 4:3 | `3F9C3E41` | `BFC95D4C` |
| Picture 16:9 (the title's own) | 1.778 | `3F9C3E41` | `C00D8400` (-2.211182) |
| Picture Screen (1728x1117 display) | 1.547 | `3F9C3E41` | `BFF114C2` (-1.883446) |
| Hor+ at 16:9 | 1.778 | 0.915469 (ideal 0.915488) | `BFC95D4C` |

4:3 equals the true original bit for bit. Frames at the same paused place: the title's pause panel keeps its proportions
at every shape, nothing is cut at the sides. Driving: minimap, speedometer and lap panel inside the picture at every shape;
the shape changed mid-race and the HUD followed (`HUD package HUD_SingleRace.fng on screen: moved by -106.67 more`). A
first Hor+ scaled the angle instead of its tangent (16 % too wide); fixed (`nfsu2_hor_plus_word`, unit-tested).

**Not proven.** Screen at 1.6 (16:10) and wider than 16:9; front end, loading screens and movies at Screen by frame; split
screen; under Hor+ the culling at the edges while driving, and cut scenes. One place (Resort Loop start).

## 23. Detail Distance (2026-12-15)

**Cause.** The game swaps scenery and cars to simpler models, or hides small things, by their size in 640-wide pixels;
at a Mac's resolution the swaps show close to the camera.

**Fix** (`nfsu2_hooks.c`, NFSU1's design): `nfsu2_detail_distance` (1, 2, 4, 6, 8) read every frame. Scenery: the
wrapper of `sub_001C6900` (an object's size; its only caller is the drawer) multiplies the size by the factor, so each
model and cut-off holds that many times as far. Cars: the nine LOD table floats at `0x35EBA4`, `0x35EBB4`, `0x35EBC4` are
divided by the factor (checked against the original values first; Original writes them back bit-exact).

**Evidence** (Resort Loop grid, the title's pause up, x1 -> x8 -> x1 on the row): `[lod]` lines per 60 frames: at x8
about 39,000 more scenery sizes pass the highest cut-off; back at x1 the scaled sizes equal the title's own. Settings
audit (2026-12-16, [settings-audit.md](settings-audit.md) section 3):
- **Drawing only:** the step logs at Original, 4x and 8x are identical over 4,775 race steps (all 16 cars, the random
  state, the clocks), every racer past lap 1.
- **Swaps move out:** at race step 4000 a taxi about 40 m ahead is the coarse model at Original (no plate, no lettering)
  and the detailed one at 4x and 8x; the fountain's lights behind the fence are fuller at 4x and 8x. At race step 700
  nothing visible changed.
- **Cost:** GPU p50 11.6 / 10.9 / 9.0 ms (Original / 4x / 8x, three runs each), the same 458 MB of Metal memory: no
  difference above the 2-3 ms spread of identical runs.
- **Default: 4x stays.**

**Not proven.** The scenery size's scale (A at `[object+0x80]`) was not traced to its writer; 2x and 6x were not run.

## 24. Every setting live (2026-12-16)

**Cause.** In 0.1.x Frame Rate and Keyboard as Controller needed a restart, and the menu was the port's own.

**Fix.** The kit's overlay (`overlay/`) with this port's table (`engine/src/overlay/nfsu2_options.cpp`): every row
applies at once. Picture and Wide view follow every frame (section 22); Detail Distance every frame (section 23); Gamma
and Effects reload the post settings; Motion Blur and Car Reflections switch in the renderer (section 17); Resolution
Scale, Anti-Aliasing, Anisotropic Filtering, Square Pixels and Car Reflections are the game's Options rows
(`nfsu2_options_game.c`); Keyboard as Controller sets the kit's key mode; 60 fps changes at once in the menus and from the
next race during one. Defaults go back to the Xbox's own where 0.1.x had changed them: car LOD and its switching
distances, the reflection's face schedule, Effects Off, Master Volume 100 %.

**Evidence.** Per row: [settings-audit.md](settings-audit.md) (2026-12-16). Every row's step log is identical with the
row changed (4,773-4,775 race steps of the seeded proof race), and its effect is shown by frame pairs at fixed race
steps; in run `audit-live` each Graphics row was changed one step and back in a paused race and logged. Found and fixed:
the D-pad was labelled "Steer" (NFSU2 steers with the left stick by default), NFSU1's speed line on Resolution Scale, the
60 fps acceleration figure, the keyboard help, the Show FPS colour rule, and `tools/bench.sh` (it could not mark an NFSU2
race). Open: the menu opened during the start countdown does not pause the game (section 21). Partly proven: Display
mode, Show FPS, Master Volume and Reset all (shared code proven in NFSU1, not re-run here); Keyboard as Controller Off
and Always; the race functions of most pad buttons (no NFSU2 controller screen found to check them against); the game's
Options > Video rows and the installed save layout were not reached in the audit (section 27 and 28 have them).

## 25. Movies and the hold-A skip (2026-12-16)

**Facts** ([research/hooks-rest.md](research/hooks-rest.md)). The intro movies are VP6 files the title decodes itself
(`sub_002618F0`): on an M1 Pro 2.8 to 9.9 ms a frame mean, 29.1 to 30.4 frames a second under load, colours right. No
FFmpeg or native colour path is needed (0.1.x had nfsu2-sw's decoder overrides).

**Fix.** Hold **A** for 1.5 s to skip: while a movie plays (`[0x3FBBF4]` set and `[0x3FBBFC]` = 1) the hook sends the
title's own "cannot play" message to the front end, as the title does when a file fails. Once per movie. The A level comes
from the title's own pad reads, so pads, keyboard and scripts all count. `NFSU2_SKIP=0` turns it off.

**Evidence.** Skipped: the EA logo, THX and FMVOpening [log]. The public notice (PSA) and the Career's first story movie
end on a plain A press by the title's own rule, before the hold.

**Not done.** No progress bar for the hold: the renderer has no hook for one.

## 26. Volumes kept between runs (2026-12-16)

**Cause.** The game's six volume levels live only in a profile; without one loaded every start reset them.

**Fix.** The levels (block `0x406CE8`: speech, menu music, game music, effects, engine, tires) are saved in
`nfsu2x_options.txt` as `volume_*=<0..1>` whenever a slider changes, and handed back once at start, at the first frame
where the audio manager exists, through the title's own `sub_00076A70` as a slider does. A profile load passes the same
point (return `0x00141262`). The installer renames the 0.1.5 lines (`menu_music` ...) to these keys.

**Evidence.** A slider change saves [log]; after a restart the menu music shows 80 % as saved [shot].

**Not proven.** The hand-over at a saved profile's load was not seen run (no saved profile was loaded in these runs).

## 27. The game's Options > Video rows (2026-12-16)

**Cause.** The title's Options > Video has only Screen Size and a colour calibration panel; 0.1.x had nfsu2-sw's extra
rows.

**Fix.** After `sub_000CE8D0` builds the screen, three rows are added the way the title builds its Gameplay rows:
Resolution Scale (1x to 8x), Picture (4:3, 16:9, Screen) and Car Reflections (Off, On, Every frame). Their text comes
from the title's own lookup (`sub_001105C0`) answering the port's own hashes; Off and On are the title's strings. The rows
keep the Speedometer Units row's own method table (`0x34EFD0`); its message and refresh methods (`sub_000B5140`,
`sub_000B51A0`) are wrapped and tell the port's rows **by their address**, kept from the build until the row's destructor
(`sub_0012B7E0`). (A first version told them apart by private copies of the table, a design that had come through the
fact sheet; the structure review flagged it and a fresh writer rewrote it, `0e26f87`.) Each row changes the same value as
the settings menu. The calibration panel is hidden.

**Evidence.** The rows step live in the game and the settings menu agrees; a change in the settings menu shows in the
game's row at the next frame [shot]; leaving and opening the screen three times showed no fault; Speedometer Units still
steps (before and after the rewrite).

**Not offered.** Vibration (no rumble scale in this runtime), Anti-Aliasing, Anisotropic, Square Pixels (settings menu
only).

## 28. Installer end to end (2026-12-16)

**Cause.** The kit's installer replaces the 0.1.x bash installer; it had to be filled for this game and checked from a
real DMG, including the update from 0.1.5.

**Fix** (`installer/installer.json`, `installer/probe.py`, `installer/install_steps.sh`, `mac/`): the probe reads the
image in place (`mac/xdvdfs.py`) and checks `default.xbe` by its section digests (`mac/xbe_check.py`: title `0x4541005A`,
14 sections); the script copies the files, translates, compiles, builds the app and swaps it in last. The 0.1.x install is
found by `game/default.xbe` (`legacy_install`, keeping `UDATA` and `TDATA`). The update copies `game/UDATA` and `TDATA`
to `saves/xboxrecomp/` (copy, never move, never over an existing file), renames six `settings.ini` keys, drops the frame
rate, draw distance and blur lines and the `vibration` options line, and renames the six volume lines. Space asked:
3,500 MB.

**Evidence** (M1 Pro, throwaway HOMEs, from the mounted 0.2.0 DMG):
- Tests: Swift 113 tests in 18 suites pass; Python 116 tests pass; the DMG check passes (5.6 MB DMG, installer app 17 MB,
  no game code).
- Headless install: 221 to 223 s (translate about 195 s, compile about 25 s); game data 2.5 GB, app 28 MB, peak about
  2.9 GB on disk.
- Stop (headless, between steps), Rebuild, Remove (keeping and deleting saves): pass; what was written is removed and the
  saves stay unless asked.
- Update from 0.1.5 (installed with the 0.1.5 DMG, then Rebuild): the saves copied, the settings and options mapped.
- Four bugs found and fixed: the update screen's changelog list pushed the buttons off the window (`8f99ac0`); wrapped
  items were cut and **bold** showed its asterisks (same); Remove with "delete my saves" left an empty folder
  (`cdf454e`); the DMG check ended without a message when the DMG was already mounted (`9eef380`).

**Not proven.** Stop in the middle of the compile step and a click-through install in the window were not driven by a
script; loading a real 0.1.5 profile in the game after the update (the files are proven, not the in-game load).

## 29. Play test round 1 (2026-12-16)

The owner's first play test: a 28-minute recording (Quick Race at 4:3 then 16:9, a Career circuit, sprint, drag and
drift races, the Car Specialties and Graphics shops) and 16 annotated shots. Proof runs (evidence shots kept with the
session's scratch files, not in the repo): Quick Race on the first circuit, `NFSU2_SEED=1234ABCD`, `NFSU2_PAD_STEPS`, `NFSU2_STEP_LOG`, `NFSU2_SHOTS` (race steps), one run at a time.

### 29.1 HUD left in the middle after a Picture change (shot 1)

**Cause** (proven). The title builds the HUD packages through `sub_0013A3C0` (move the side objects out) only when its
widescreen byte `[0x406CD4]` is set, and the port set the byte from the shape in use. A race started at 4:3 therefore
built its HUD without that call, the port never learned the package, and the live re-shift (section 22) had nothing to
move: Picture 16:9 or Screen mid-race left minimap, speedometer and position table inside the 4:3 area. A race started
wide (shots 7-14) was fine. Run hud-before (race built at 4:3, Picture -> 16:9 by the overlay at 85 s): no
`HUD package` line, HUD centred at race steps 1700 and 2000.

**Fix** (`nfsu2_hooks.c`). The byte is always 1, so every HUD package goes through the `sub_0013A3C0` wrapper; at 4:3
the wrapper records the package and returns without calling the title's code (the 4:3 layout, the Xbox's); wide, it
calls it. The live re-shift then moves a package built at 4:3 when the shape changes. Run hud-after1: `built at 4:3
(the title's layout)`, then `HUD_SingleRace.fng on screen: moved by ...` and the HUD at the edges.

### 29.2 HUD nearer the edges (owner request)

**Fix** (`nfsu2_logic.c` `nfsu2_hud_edge_shift`, unit-tested). Wide, the side objects move 40 (of the 480-high picture)
farther out than the title's own offset 320 x (shape x 3/4 - 1): 146.67 at 16:9, 104.00 at 16:10, 91.28 at the M1 Pro's
Screen (1.547); 4:3 stays 0 (the Xbox layout). Objects at the centre (countdown, messages, menus) never move. Applied at
build and live with Picture / Wide view.

**Evidence** (same race place, before = title offset, after = port's): shots `hud-{43,169,scr,1610}-{a-title,b-port}.png`.
At 16:9 the minimap's left edge sits at about 3.5 % of the width and the speedometer's right edge 4.3 % from the
right; nothing is cut at 16:9, 16:10 or Screen. 4:3: the two binaries' pictures differ in 0.15 % of pixels (the same
layout). Step logs before/after identical at every shape (about 2,370 race steps each), and hud-before vs hud-after1
identical over 2,534 steps.

**Choice to make** (not a row yet): the 40 could be a "HUD position: Game's own / Edges" choice; proposed to the owner.

### 29.3 Start countdown not paused by the settings menu (settings audit)

**Cause** (proven). The pause decision treated the race as "not started" while the scripted-camera words
`[0x38DBB0]` were set. Those words stay set from the race intro through the countdown to about 3 s after the green
light (race step 0 to about 419 on the test grid; the green light is at about 330), so a menu opened in that window sent
no Start (run cd-menu: `not driving (flow 6, race clock 0, not started)`, race identical to the run without the menu).

**Game facts** (tested with the pad only):
- Start in the countdown (race step 270) opens the title's Pause menu ("Resume Race"); the random state and all cars
  stop at step 273 and stay (run cd-start, up to step 1000).
- Paused at 270 and resumed with A at 450, the race goes on exactly as the race without a pause, shifted by 180 steps
  (run cd-resume: 1,337 states in a row identical to cd-base).
- Start in the intro's fly-by (steps 40 and 150) is ignored: the race is identical to cd-base (cd-s40, cd-s150).

**Fix** (`nfsu2_host.c`). Start is sent whenever the world clock runs in a race, and while the scripted-camera words are
set a press the title did not take is sent again (every 33 steps) for as long as the menu stays open. Run fix-intro:
menu at step 40, five presses ignored during the fly-by, the sixth taken (`the game is paused (race clock stopped at
276)`); run fix-cd: menu at 270, paused at once. Shot: `pause-countdown-before-r400-after-r450.png`
(before: the race started behind the menu; after: the title's Pause menu).

**Open.** After a pause made through the settings menu (opened by the test tool), the race resumed differs from an
uninterrupted one from the first steps after the resume; this is the same for the driving pause that was already there
(run fix-drive), and the pad-only pause is exact, so it comes from the pad input around the menu, not from the pause.
Not traced further. Not tested: Career races, drag and drift starts, a menu opened during the loading screen.
*Update (section 30.2): the menu pause is exact; the difference came from the race start, not the menu.*

### 29.4 Lines across the road ahead of the car (shots 2-14)

**Seen.** A straight edge across road and pavement at about the car roof's height, darker on the near side, in our
seeded runs too (race step 3600). In consecutive shots (steps 3570 to 3610) it moves with
the street-light pools of the world, not with the screen.

**Ruled out by test** (same race step, the edge stays; images otherwise equal): Z-cull off, pixel Z clamp off, mip
chains off, bloom + AO + motion blur off, 16x filtering off with FXAA off, Detail Distance Original (all these runs).
Blanking the 320x240 road-reflection target changes 0.19 % of the picture (the reflection is not what draws the
road's light). **Cause not found**; not compared with 0.1.5 at the same place (0.1.5 cannot replay the seeded race).
Next step: a draw-by-draw capture of the frame at step 3600. *Done in section 30.1.*

### 29.5 Spinners show no tyres (shots 15-16)

**Seen** (recording 25:36 to 25:46 and 26:10 to 26:26): Car Specialties > Spinners on the 240SX: an empty item row, the
name `HATCHBACK02 TI` (the start of the game's internal part name `HATCHBACK02 TIRE`, found in the disc's car data),
Visual Rating 0.00, and the car without tyres; leaving the category brings the wheels back. **Fixed** in section 32:
Spinners should have been locked; a lifter bug unlocked it.

### 29.6 Detail Distance "no difference"

The owner changed it during the session (6x, 8x, then Original). Runs det1 (Original) and det8 (8x), 14 shots each from
step 300 to 4200: step logs identical over 4,447 steps; the pictures differ in at most 0.14 % of pixels; the visible
change is on cars (traffic and opponents keep their detailed model farther away: step 900, a box truck and an opponent,
`detail-r900-pair.png`). No scenery change was visible in these 14 shots. So the setting works, but on
this circuit what it changes is small; the README's known issue stands.

### 29.7 The race at another window size (found while proving 29.2)

Runs at Picture Screen in the default (display-sized) window started the race one game step later on the game clock
(`+134` at race step 0), and a traffic car then differs from step 201. The same shape in a 1280x800 window, and 16:9,
16:10, 1.5 and 1.7, are identical to 4:3. So it is not the picture shape; the race start's phase depends on something of
the large window (load timing). Not fixed; left for the step-lock work (section 19). *Update (section 30.3): it is not
the window: a 1280x720 window did the same.*

### 29.8 Other things seen in the recording

| Time | What | Note |
|---|---|---|
| 0:40 | installer: "This is a Xbox disc, but not NFS Underground 2" | the owner dropped another disc first; correct |
| 6:40 to 7:20 | the race at Picture 4:3 | fine |
| 8:20 to 9:10 | HUD in the middle at 16:9 | 29.1, fixed |
| throughout | FPS counter 30/33 or 60/17; 53, 56, 57 for a moment at screen changes and 47-58 while loading | no stutter in a race seen |
| 25:36 to 26:26 | Spinners without tyres | 29.5, fixed (section 32) |
| 28:20 | macOS screenshot tool over the game | the owner's, not the game |

No flicker, missing geometry, wrong colours or cut menus were seen at one frame every 10 s, nor in the dense passes
(the 4:3 and 16:9 races, the circuit race of shots 7-14, the shops).

## 30. Play test round 2: road light bands, menu pause, race start (2026-12-16)

Test route: the owner's recorded lap (Quick Race, 240SX, 1 lap, 9,327 race steps at 60 fps, seed 1234ABCD) replayed with
`NFSU2_PAD_REPLAY` and the owner's settings (full screen, Picture Screen, Hor+, Detail 8x, ambient occlusion, motion blur
off, keyboard). A replay counts only when its step log matches the owner's (field 1, race steps only).

### 30.1 Hard-edged light and shadow bands on the road

**Seen** (owner recording, race timer 21.45 to 24.96, two overpasses): the road ahead turns from lit to dark within a few
frames, and under the bridges it shows several straight-edged dark and lit bands instead of one shadow per bridge.
Reproduced in the replay at race steps 1420 to 1620 (timer = 21.55 s at step 1474; every 6 steps, all matching the
owner's race).

**Found** (draw-by-draw capture of steps 1474 and 1504, a 400x4 pixel road patch, temporary switches since removed):
- The road is one draw per road piece, vertex program at slot 36, blending off, so the piece's pixels are written once.
  The combiner: stage 0 `t2 * v1 + v0` (t2 the 128x64 headlight picture projected from the car, v1 a per-vertex point
  light), stage 1 MUX on `saturate(q) >= 0.5` (q the headlight projector's depth): lit `t0 * that`, else `t0 * v0`;
  stage 2 `(r0.a * t1 + r0) * 2` (t1 the 320x240 reflection target).
- Shown one input at a time: v0 (the vertex colour, attribute 1, D3DCOLOR, stored in the title's vertex buffer) carries
  the lit/dark change; t2 and q only draw the headlight cone (its hard edge is the MUX by design); t1 holds dim
  reflections only. Forcing the MUX either way leaves the bands.
- The same road piece (same vertex address, hash of its 24 vertices' bytes, same state) is drawn with identical data in
  both frames. The vertex colours themselves hold the light: bright values (`9B8B70`) where street-light pools are baked
  and dark ones (`3D3831`) under the bridges, per vertex of large road triangles. So the hard straight edges follow the
  road mesh's triangle edges, and the lit/dark change is the car passing from baked-lit to baked-dark road.
- Not instancing: with `RECOMP_VK_INSTANCE=0` the four steps look the same (race matched the owner's). The road pieces
  are never merged anyway: each has its own vertex address, which the merge requires to be equal.
- Not the settings: Detail Distance Original, and Hor+ off with effects off, show the same bands. The owner's 0.1.5
  recording (14.37.04, 02:20) also alternates lit and dark road.

**Gap found on the way (not fixed):** the title's road program writes its fog value to `oFog.w`; the renderer reads
`oFog.x` (0 here), so the final combiner's fog alpha is always 0. xemu remaps oFog writes to x ("the most significant
masked component"), uses linear fog `p0 + d * p1 - 1` (here params 1, 1: the value itself) and 1.0 with fog off.
Reading `.w` for this program changed the road only slightly at these steps (`road-fog-x-vs-w.png`), so it is not the
band; making fog right needs a check of every scene (0.1.5 had the same gap).

**Not fixed; not proven:** whether the Xbox shows these edges the same (no console capture), and why 0.1.5's frames look
softer to the owner at another place. Evidence (scratch, not in the repo): `road-r1420-1600-every6.png`,
`road-inputs-v0-v1-t2-q-r1474-1504-1529-1590.png`, `road-mux-base-never-always.png`,
`road-reflection-target-r1474-1590.png`, `road-owner-dd1-wv0.png`, `road-instancing-on-off.png`.

**Second look against 0.1.5 (2026-12-17; the freeze tool of section 31, the owner's lap, race steps 1590 and 1596).**
The 0.1.5 build was given a scratch pad replay of the same lap (never committed). It is not step-locked: its car runs
0.8 to 7 m off ours and traffic differs, so frames were matched by the camera's eye position, not by step.
- Per-draw inputs agree. The road draws read the vertex colour from a per-vertex array (29 to 33 colours per draw,
  continuous across piece joins; the "one flat colour" of the earlier v0 view was a capture error). The vertex program,
  the combiner words, the headlight projector constants (c116 to c119 row lengths equal to 4 digits, c122 equal) and the
  headlight texture's registers are the same. Views of v0, v1, t2 and q (t3.b) look alike in both builds.
- The hard diagonal edges next to the car are the side edges of the projected headlight (t2) where it falls on the
  road close to the car, inside lit (`00020421`) pieces. Anisotropic filtering off and Effects bloom-only or off leave
  them.
- An independent read of both renderers (texture decode and mips, sampler, LOD, interpolation, uv / w, targets, final
  combiner) found no difference that sharpens this edge; both ignore the filter's LOD bias field (`0x1E01`, about -2).
- What differs in the comparisons: 0.1.5 at its defaults draws the title's own 16:9 view in the window (projection
  x / y scale 1.221 / 2.211), the owner's settings here (Screen, Hor+) draw the 4:3 vertical angle (1.052 / 1.573), a
  view about 1.4 times taller that shows the road beside and in front of the car where the headlight's edges are
  sharpest. Ours with the title's own 16:9 view has 0.1.5's exact projection; the edge is still drawn there.

**Not fixed; not proven:** no renderer cause was found, so nothing was changed in the drawing. A frame of both builds at
the same car position (0.1.5 cannot replay exactly) or a console capture would settle whether the edge is the title's.

**Third look: the bound textures, and the owner's settings (2026-12-17; the owner's second recorded lap
`pad_bridge`, his `settings.ini` values, race steps 1580 to 1600 under the second overpass).**
- **The textures and samplers bound to the lit road draws are the same in both builds** (a temporary probe in each
  renderer, removed). Stage 2: the headlight picture at `0x024DA080`, A8R8G8B8 swizzled, 128x64, 4 levels; the guest
  bytes of all 4 levels dumped from both are byte-identical; both upload level 0 and generate levels 1 to 3; filter
  `0x02063E01` (min 6 = trilinear, mag 2 = linear), address `0x0303` (clamp, not border), 16x anisotropic, no LOD clamp;
  0.1.5's "title no-mip" key (`0x40000`) does not apply (min filter 6, not 1 or 2) and its replacement hook has only the
  button-prompt provider, so the cone and the road are the game's own in both. Stage 1: the 320x240 reflection target,
  linear, no mips, no anisotropy in both. Stage 3 is a pass-through (no texture).
- **The cone picture is soft in its data**: from its bright top (red 239) it falls off over 10 to 40 texels; only the
  lower diagonal sides step from 0 to 12 within a texel.
- **The headlight term draws no visible hard edge here.** The mux line (`T3.b` = 0.5; the raw `T3.b` rises 1.0 per
  about a metre of road) falls where the cone picture is black, and the cone is magnified near the car. A test switch
  that read stage 2 through a 3x3 blur 1.5 texels wide changed the frame at step 1596 by PSNR 62 dB, only on the cone's
  sides beside the car. The straight-edged bright patch beside the car is in **v0**, the road's baked vertex colour
  (Gouraud over large road triangles), as found above; v1 is nearly even there.
- **What does differ between the owner's two set-ups is his settings**: 0.1.5 `effects=bloom`, `blur=on`; 0.2.0
  Effects Bloom + AO, Motion Blur **Off**. At the same race step (the replays match the owner's race; drawing-only
  settings), Motion Blur On lays the game's own soft copy of the street over the road at speed and smooths exactly these
  patches (PSNR 36.2 against his 0.2.0 settings; the car and HUD stay sharp); AO darkens the road along the walls and
  under the overpass edges (37.97 with AO off); his 0.1.5 settings give 33.3. So "smooth shade in 0.1.5, hard lines in
  0.2.0" matches Motion Blur Off (and AO) in his 0.2.0 settings, not a renderer difference.
- Step logs: the replay of this lap matches the owner's race except race steps 6343 to 6345, where one traffic car (c8)
  differs in the last bits and then is the same again; Original runs and the test switch gave the same logs, so this is
  not from drawing.

Not changed: no renderer cause, so no fix. The blur test switch ("Headlight Edges: Original / Soft") was built and
measured but is not on this branch, since it does not change what was reported. Not proven: the Xbox's own picture;
that the owner's frames were taken with exactly these settings.

### 30.2 The menu pause is exact

Two pairs, each a pad pause (Start for 3 steps, A to resume) against a menu pause (F1 by the test tool, then the same A):
- 30 fps, pause at race step 1000, resume 1200: both paused at game step 3367 (race step 1003); step logs identical over
  all 2,224 race steps.
- 60 fps, pause at 600, resume 900: both frozen from 604 to 903; identical over 3,852 race steps.
The run without a pause differed from both from step 201 (traffic car c6), but its race started 134 game-clock units
later (`clk` at race step 0): that is the race-start effect of 30.3, not the menu. The "Open" note of 29.3 had the same
cause. No change made.

### 30.3 The race start moves with load timing

The game clock at race step 0 differs between runs of the same build and settings by about 67 or 134 units
(1052461 / 1052528 / 1052595 in four replays of the owner's lap; 1057784 / 1057918 in the pause runs). With the same
start the races match step for step; with another start a traffic car differs from about step 27 to 201. It happens in a
1280x720 window too. Of the replays with renderer-only debug switches, those that started at the owner's clock matched the
owner's race and the ones that started 67 units later left it at step 27; so it is load timing, not the window or what is
drawn. For a player it
only means two races with identical input can differ in traffic; physics and controls are untouched.

## 31. Freeze and tweak: a render debug tool (2026-12-16)

For render bugs that need many looks at one moment of a race. Off unless its variables are set; nothing changes for
players (the step log of the owner's replay is identical without the switches, ctest passes).

- `NFSU2_FREEZE=<r>` with `NFSU2_PAD_REPLAY`: the game thread stops before the step after race step r, so the picture
  is the one `NFSU2_SHOTS` writes for r. The executor keeps the methods of the last frame the GPU received (up to its
  `FLIP_STALL`) and, while the game is held, runs them again every 1/60 s on its own thread, leaving out what the title
  would see (semaphore releases, software-method traps, the pattern-object fence, flip counters). Vertex and texture data
  are read from guest memory as usual; the game does not run, so they stay as they were.
- `NFSU2_DEBUG_CTL=<file>`: read again whenever its time stamp changes (also while the game runs). One `key=value` a line:
  - draws (numbered from 0 in each frame): `hide=`, `only=`, `pick=` with lists and ranges (`3,7,10-20`),
    `match=shp:00020421` (by the stage program word);
  - `view=final|v0|v1|t0|t1|t2|t3|fog|a|white`: that input (rgb) instead of the combiner's result, for the picked or
    matched draws (all draws when neither is given). The renderer carries the choice in bits 24-27 of the stage program
    word, which the NV2A register does not have, so the pixel program is built for it like any other state;
  - `blend=`, `ztest=`, `zwrite=`, `fog=` (0 or 1), `vconst=<idx>:x,y,z,w`: overrides for the same draws;
  - `dump=<file>`: the next frame's draw list (index, primitive, index and vertex counts, stage word, program slot,
    transform path, colour and depth targets, blend, depth, fog, the four textures, attribute pointers and formats),
    with `consts=<idx list>` those vertex constants added to each line;
  - once per change: `poke=<guest addr>:<hex bytes>`, `shot=<stem>` (the next picture as `<stem>.bmp`), `step=1` (one
    more step, then hold again), `run=1` (go on).

A new control text is taken at the next flip, so a frame never mixes two settings. Limits: a poke to vertex data may not
show while the renderer keeps that data cached; no keys (F9/F10) yet, the control file does it.

## 32. Spinners open when they should be locked: a lifter flag join (2026-12-17)

**Seen** (owner's play test 2, 2026-12-16): with a Career save after the first races (Mazda MX-5, bank 25), Car
Specialties lets the player into **Spinners**: an empty part row, the title `HATCHBACK02 TI` and the car without tyres
(section 29.5). 0.1.5 with the same save shows Spinners with a lock. Reproduced in a throwaway HOME with a copy of that
save, shop record 0 opened by a temporary watch request (not committed).

**Cause** (proven). The lock of a part category comes from `sub_00146150` (slot, cdecl): it counts the slot's parts for
the player's car type that are unlocked. For slot `0x1D` (spinners) it keeps only parts whose attribute `0xCE7D8DB5`
equals the car type's byte `+0xDC` and whose attribute `0xEBB03E66` is the hash of `SPINNER` (`0xC8D1A75E`); for slot 9
only parts with `(byte +5 & 0x1F) == 5`. Both tests end in one shared `jne` at `0x001461F9`: one edge comes from
`cmp cl, 5` (8 bits), the other from `cmp edi, eax` (32 bits). The lifter's flag join (`_merge_flag_states` in
`engine/xboxrecomp/tools/recomp/translator.py`) refused to merge compares of different widths, so that `jne` lifted to
the `_flags` fallback, which nothing assigns: never taken, every part passed. Measured with temporary wrappers (TEST1
save, same shop): the attribute values and the hash are the same in 0.1.5 and 0.2.0; 0.2.0 counted 325 spinner parts (70
unlocked) where 0.1.5 counted 45 (none unlocked), and 57 against 10 for slot 9. So Spinners showed as open, and its
part list had no real spinner for the car (the `HATCHBACK02 TIRE` part name in the title is a traffic car's tyre). 0.1.5's
lifter handled this join, so 0.1.5 was right.

**Fix** (`translator.py`, `lifter.py`). A join of `cmp` (or `test`) edges of different widths keeps the state as a
width-free marker (`__cmp_any_width`, `__test_any_width`). Each edge already snapshots its operands zero-extended
(`_fa`, `_fb`) and sign-extended (`_fas`, `_fbs`) from its own width, so every condition read from the snapshot is exact
on both edges, except the sign flag (the top bit of the result at the compare's width): `js`/`jns` stay on the fallback.
Unit tests in `test_flag_join.py` (merge, `setne`, `setl`, `setb`, and `sets` left alone). A full relift changes the lifted C
of exactly 10 functions, one conditional jump each: `sub_0003B2D0`, `sub_00092120`, `sub_00093450`, `sub_00094170`,
`sub_000D7970`, `sub_00105DB0`, `sub_00146150`, `sub_001CB460`, `sub_0025823B`, `sub_0033A276`. 0.1.5's lift resolved all
10 the same way.

**Evidence** (TEST1 save copy, Stadium store, shop record 0; shots kept with the session's scratch files):
- Before (pre-fix lift, same source): Spinners and Split Hoods open; Return on Spinners shows `HATCHBACK02 TI`, Visual
  Rating 0.00 and the car without tyres (`a2-before-cats.png`).
- After: Window Tint, Hydraulics, Trunk Audio, Spinners, Split Hoods and Doors locked, Return on Spinners does nothing
  (`a3-after-cats.png`, `a3-after-spin.png`, `a1-fix-cats.png`): the same set as 0.1.5 with the same save
  (`b12-d.png`).
- Lift: stubcheck 27 stubs, 0 real code. Python tests of the lifter: the runnable ones pass, as before the change.

**Races change** (proven, cause found). The seeded proof race (Quick Race, first circuit, `NFSU2_SEED=1234ABCD`, the
audit pad script, 170 s) is still exact run to run with the fix (two runs: 3,738 race steps identical), but it no longer
matches the pre-fix build: the race starts 534 game-clock units (4 steps) earlier, the cars are identical through the
countdown (race step 332) and differ from step 333, the green light. Bisected by taking chunks of the lift back from the
pre-fix lift: `sub_001CB460` alone makes the whole difference (with it reverted, 3,718 of 3,718 steps identical to the
pre-fix build; with the other 9 reverted, still different). It walks a list of streamed sections (`+0x298` count,
`+0x29C` list) and, in two of its modes (`+0x168` 1 and 3), skips sections by their number (number / 100 + `0x40`: the
letters `X` and `Y`, and the numbers 2400, 2500, 2600). Its skip test is the same kind of join (`cmp cx, 0xA28` 16 bits,
`cmp al, 0x58` 8 bits), so before the fix it never skipped and loaded every section of the list. The fixed branch is the
x86 code's own; whether the Xbox then starts this race at the same clock is not proven. Pad recordings made with earlier
0.2.0 builds do not replay the same race any more.

**The other joins (fixed 2026-12-17).** 0.1.5's lifter also resolved 31 more joins that this lifter lifted to the
never-taken fallback: edges with different setters (`sub` and `cmp`, `test` and `cmp`, `inc` and `add`, carries from
different arithmetic).

*Fix* (`translator.py`, `lifter.py`). When the paths into a block set the flags in ways no one expression answers, the
block gets a "materialized" state: each path writes the flags it set into `_ezf`, `_ecf`, `_esf`, `_eof`, `_epf` at its
end, just before its closing branch, and the join's consumers read those. Each path's values come from its own setter
(the saved operands or result, `_cf`); OF is exact for `add` and `sub` at 8, 16 and 32 bits, 0 after `test`, `and`,
`or`, `xor`, SF != (less) after `cmp`, and top bit XOR CF after a one-bit `shl`; SSE compares give their unordered
table. Only the flags some consumer reads are written. The cheaper join markers of the fix above stay; a function whose
consumer asks a marker something it cannot answer (`js` after compares of two widths, for example) uses the
materialized state instead. A consumer that still has no answer (a path with unknown flags, after `mul` or entered
from data) stays on `_flags` and the lift prints `WARNING flag join: <function> <address> ...`, with a count at the end
(`tools/relift.sh` shows it). Tests: `test_flag_join.py` (each setter pair, `js`/`jns`, carries, OF), and
`test_flag_join_runtime.py`, which compiles the lifted joins against the runtime header and checks 27 setter-pair and
condition cases over 324 register sets each against a model of the x86 flags.

*What changes.* A full relift changes exactly the 31 functions above and no other; in each, only the join: the
added variables, one flag write per path into the join and the consumer itself (`if (_flags /* jne */)` becomes
`if (!_ezf)`); checked against the x86 code with Capstone:
- `sub_00052820` (`test eax, eax` / `sub ecx, 2`, `jne`): a front-end option step, value (i +- 1) mod 4 that skips
  values by a mode at `+0x1C50`; before, modes 0 and 2 took every value.
- `sub_0017D350` (`sub edx, 0x10` / `sub edx, 8`, `jns`): the `HUFF` decompressor (header `HUFF`, version 1, used in
  `ZZDATA*.BIN`); before, its bit refill there ran every time.
- `sub_00284720` (`test ecx, 0xFFF00000` / `cmp edx, edi`, `jne`): a state matcher that sets bit `0x4000000` of
  `[ebx+8]` when two records agree; before, it always set it. Not identified further.
- `sub_002D6F30`, `sub_002D72F0` (`sub eax, 4` / `add eax, 4`, `dec eax`, `jle`): SIMD minimum and maximum of a float
  array (status codes -8 and -6 in their wrappers, next to the RealCore audio files); before, they read one value past
  the end when the count ran out.
- `sub_002FFBE1` (XNET), `sub_0031C3AE`, `sub_0031C845` (XONLINE): network code, not used offline.
- `sub_0022748E` and 22 functions at `0x0047067C` to `0x00470CC8` (`XON_RD`, a data section): data decoded as code;
  they keep 231 warned consumers (unknown paths, `jo` after `add`).

*Evidence* (seeded proof race, Quick Race first circuit, `NFSU2_SEED=1234ABCD`, the audit pad script, 170 s; the
owner's bridge lap `pad_bridge`, his settings, 330 s; throwaway HOMEs): the race before the fix and after it is identical
over 3,736 race steps, and the fixed build twice in a row is identical; the bridge replay is identical over 15,624 race
steps, and its frames at race steps 1474, 1504, 1580, 1590, 1596 and 1600 are byte-identical before and after (a first
version of the fix whose lift differs from the final one only in the `XON_RD` functions). So none of the changed
branches changes this race or the road under the bridges. Stub check 27 stubs, 0 real code; `tools/smoke.sh` OK; ctest
23/23; the lifter's Python tests fail the same 11 as before the change.

*Not proven:* that the `HUFF` refill branch and the option step run anywhere in these runs (no probe was made), the
effect on Career or other tracks, and the NFS Underground port, which shares this lifter (not relifted there). Kept as
they were (found by the review, not join-specific): a `call` keeps the caller's flag state, `neg` negates as `int32_t`,
a narrow `add` or `sub` computes `_cf` from the widened source, a shift by a zero count is taken to set flags, and a
register-indirect `jmp` can reach targets the block graph does not list (such a path would not write the join's flags).

## 33. Bloom + AO removed: hard bands on the road (2026-12-17)

**Report.** Play test round 3 (owner's recording, 05:30 to the end): with Effects **Bloom + AO** the road under bridges
and street lights showed hard light-and-dark bands and lines; switching to **Bloom** at the same spot removed them. This is
the "lines on the road" of rounds 1 and 2 (section 30.1); Motion Blur did not change it (round 2, run 1).

**Cause.** The ambient occlusion is a screen-space pass of this project's renderer (`nv2a_post.m`, taken from NFS
Underground), not part of the game. It converts stored depth to distance with a guessed near and far (0.5, 10,000), predicts
the surface around each pixel from one-pixel steps, and counts samples that fall behind that prediction. On long, flat,
grazing road that prediction is not exact, so clean road is counted as hidden, in patches that follow the road's triangles.

**Tried.** Predicting the surface in stored depth (z/w, exact on a flat surface) instead of distance. The AO view (`NFSU2_POST_DEBUG=1`,
scripted race, steps 1,000 and 2,000, old against new build) still showed a grey band across the far road, so the fix was not
clean, and it was dropped.

**Fix.** The owner chose: fix it or remove it, keep Bloom. Effects is now **Off / Bloom**; `apply_fx` always sets
`NFSU2_AO=0`. The renderer keeps the pass for tests (`NFSU2_AO=1` by hand; `tools/bench.sh fx_ao`). The installer's
`migrate_settings` turns a saved `NFSU2_EFFECTS=ssao` into `bloom` (test `test_bloom_and_ao_becomes_bloom`).

**Evidence.** ctest 23/23 (`nfsu2_table`: Effects has two choices, Bloom sets `NFSU2_AO=0`), installer step tests 32/32.
Drawing only, as before: AO never changed a race (section 30, settings audit). Not checked again by the owner yet (round 4).
NFS Underground uses the same pass; whether it shows the same bands there is not checked.

## 34. Play test round 3 (2026-12-17)

The owner played about 15 minutes (recording 2026-12-17 10:15): free roam, garage and shops, a drift race and Career races,
full screen, Picture Screen, Hor+, Bloom, Detail 8x, the 60 fps tweak, switching Resolution Scale from 10:35 on.
**No glitches** were found (checked on frames every 6 to 20 seconds); the road bands are gone with AO removed (section 33).
Frame rate on the M1 Pro: **3x a steady 60**; 4x 60 except in thick tyre smoke, where it fell to about 30 for a moment
(counter 39 to 45 with the slowest frame 26 to 31 ms); 5x and 7x fell below 60 more often. The Resolution Scale help, the
README and the settings audit carry these figures, marked as play-test figures, not bench ones.

## 35. Backport from the FlatOut port (2026-12-19, 0.2.1)

Shared fixes from [flatout-xbox-port](https://github.com/sanyokkua/flatout-xbox-port) (0.1.0, which imported NFSU 0.2.0's engine at `b689626`), one commit
each on `backport/flatout-fixes`, every commit message naming its FlatOut hash. NFSU2 keeps its `NFSU2_*` names (the
FlatOut env-name refactor `58b63aa` is not taken) and its own flag-join code from 0.2.0 (section 32): FlatOut's `b2aa91e`
is a port of it; its `fcmov` part was taken. Its marker for joins of different widths (`__cmp_any_width`) answers every
condition; a new test (`test_test_join_of_different_widths_answers_zero_and_signed_conditions`) passes before and after.

**Lifter** (`2e391a0` cpuid, `807f09c` fcmovcc, `fd0268b` x87 unordered compares, `e4c5114` lahf after fcomi, `79c949e`
comiss NaN, `fbf52d5` lock xadd flags, `f801b16` jump table slot 0, `d6d8288` push ecx prologue, `46c9dfb` lone int3,
`378d402` mov edi,edi before a switch table, `4a4b84a` ZF join, `29a746b`/`b890930` fprem, fprem1, fxtract, fscale,
`ad9566d` KPCR Irql/DpcRoutineActive per thread, `1a68e60` two never-taken joins). Each FlatOut test failed on master's
lifter and passes now (37 new lifter tests; 620 lifter and tool tests pass, the 11 failures of a stale compiled harness are the same
before and after, and in FlatOut).
- Relift: 19,839 functions (19,941), 229 flag-join warnings (231), stub check 5 stubs, 0 real code. Against master's
  dispatch table 104 starts are gone and 2 added (the Xbox Live seeds below); of the starts gone, about 100 were `ret; mov edi, edi` padding before a switch table, whose table bytes had been decoded as a function;
  the rest sat inside functions. A search of the XBE for each gone address found four data hits: a jump table's base
  (`0x511C0`), a pushed data address (`0x33F7A8`), a byte table (`0x251A45`) and the CRT's sinh descriptor, which names
  `0x2D85C4` (after a lone unaligned `int3`). That one is a seed now (found by the Codex review).
- Two indirect-call targets on the Xbox Live paths failed to resolve on master as well (`0x271472`, `0x30684A`, both right
  after a `ret`): seeds.

**Kernel and runtime** (`98e0bde`/`2572e2b` thread objects, `58d5f22` setjmp buffers of returned frames, `3d243a0`
MEM_COMMIT on 16 KB pages, `0b19dc7` PhyGetLinkState no link, `1c2025f` heap physical tag, `7ac0910` file buffers in
extended memory, `e745c02` IRQL holders named on a GPU stall).

**Dashboard launches** (`dbf9017`, `663da0b`): FlatOut refuses a request for a dashboard page (an Xbox Live account,
network set-up) and returns to the title. Tried in NFSU2 (route: Xbox Live, Yes, Create New Account, OK): the game asks
for page 7 twice (`dashupdate.xbe`, then `xonlinedash.xbe`), is refused, shows its Sign in list again and then makes wild
indirect calls (`0xFFFFFF00`, `0x5F535452`, `0x4D494E41`); one run of the same route crashed in the game thread about 50 s
later. Before it asks, the game stops its worker threads and frees its buffers (`PsTerminateSystemThread`, heap and
contiguous frees in the log), as for a reboot. So NFSU2 sets `RECOMP_DASHBOARD_LAUNCH=exit` (new, shared kernel; the
default stays the refusal): the app exits there, as on master and as the Xbox leaves the game for the dashboard.
The other Xbox Live screens open and close without a crash: offline (this branch: the Sign in list, Cancel on the
dashboard prompt, then a Quick Race) and, on master with its network link, Loading Gamertags and back to the menu. The refused page is now also marked as holding no launch data (type
`0xFFFFFFFF`, NFSU2's XGetLaunchInfo at `0x21B6E3` takes that as none; a zeroed page read as a title launch).

**Renderer** (`d97e907`/`99fb573` PVIDEO overlay, `aa610ad` viewport constants 58/59, `96a62fa` colour clear in the
surface's format, `f6e23ea` a render target the title overwrites, `472e368` the scan-out gamma ramp, `828490f`
`RECOMP_SHOT_PRESENTED`, `dc4c9fb`/`a7cc869` the draw probe). The gamma ramp needs the game's DAC palette loader: a hook
on `sub_002F0D10` (D3D, writes PRMDIO `0x6813C8/C9`) hands the 768-byte ramp to `video_gamma_set`. NFSU2 loads an
identity ramp (logged `r 0/128/255 g 0/128/255 b 0/128/255` in every run), so nothing changes: Gamma Original stays the
Xbox picture. Race pictures at race steps 300 to 4000 (`NFSU2_SHOTS`), master against this branch: identical at all nine steps (the final build, a run alone on the Mac; two master runs differ by a mean of 0.001 at one
step). These are the render surface before the picture effects; gamma, FXAA and the post effects were not compared. Two
runs made while another game or a build ran beside them differed in a few car-reflection pixels and one light glow
(at most 0.37 % of pixels by more than 12), with or without the render-target fix: drawing that follows host load, not a
change from the backport (the step logs of those runs were identical too).

**Sound** (`fbb6078` loop end, `cab8905` clock gap, `3bccfce` output limiter linear to 80 %, `f110262`/`4f9f42a`
volume ramp per 32-sample frame and Hermite resampler with the guest's CBO timing unchanged, `9b02b21` DSP-stage limiter
and downmix, `4b269ed` APU trace count). `RECOMP_APU_BIN_STATS=1` first (menus, the proof race, Career and Xbox Live
menus): the mix is in bins 0/1 (front), 2 (centre, v0F5's first channel) and 4/5 (rear); the LFE (bin 3, v0F5's second
channel) is silent but for -68 to -86 dBFS for one 5-second window at boot (now dropped, far below the mix); bins 6 to 10 carry nothing. So FlatOut's downmix (LFE
off, the dry I3DL2 send off, the 3D bins at 0.565) loses no sound here and was taken; the centre stays at -3 dB on both
sides. `RECOMP_AUDIO_DUMP`, 150 s of the proof race from 30 s, master against this branch:

| | RMS L / R (dBFS) | peak L / R (dBFS) | samples > 0.8 | L/R correlation |
|---|---|---|---|---|
| master | -24.4 / -24.0 | -9.4 / -8.5 | 0 | 0.683 |
| 0.2.1 | -24.2 / -23.7 | -6.8 / -5.3 | 0 | 0.687 |

Level in 10 s windows within 0.4 dB after the first window (the load before the race). The higher peaks are the old
tanh limiter gone: it pressed every level, now only what passes 80 %. Not yet heard in a play test.

**Overlay** (`53b2c39`, `7d46111` and the kit template sync `2e09583`): three zones, LB/RB, Back one zone up, the pointer
hidden over the game. The Codex review found that Back (or LB/RB) with a direction held let the direction repeat into
the rows again; a zone change now latches it (test in `overlay_core_test.cpp`, failed before; also in FlatOut). The
NFSU2 table test now opens in the rows zone.

**Tools** (`370cdae`, `f1dfb44` immscan; `f6eb5b9` installer footer; publish_check from the kit template).

**Same races.** Step logs against master's, every race step (from race step 0) and every field after the step number
up to `|` but `in=` (the host frame time; the main-loop count and flow flag before the race step are left out, as the
race can start a few loop passes earlier or later):
- the proof race (30 fps, 4:3, `NFSU2_SEED`, throttle from race step 200): 4,627 race steps identical, with every fix
  (`bl3`, `bl4`); master twice identical with itself;
- the owner's recorded drive (`NFSU2_PAD_REPLAY`, 60 fps tweak, Screen, Hor+): 16,786 race steps identical (`rl1`, `rl3`,
  `rl4`).
No lifter fix changed a race. The recorded drive's own `steps.log` from 2026-12-17 is not reproduced by master either (it
was recorded on an earlier build, before section 32's join fix): master's replay is the reference.

**Not taken:** FlatOut's game code (`games/*`), the step lock, wide view and LOD commits written for FlatOut, the
multi-game installer schema, and FlatOut's per-game stub check classes (NFSU2's stub check already reports 0 real-code
stubs). Known open points from the Codex review, in shared code, not changed here: a seek written while the APU thread
clears its seek flag can be lost; the Hermite window holds two source samples, so a one-shot's last two samples are not
played; the gamma ramp's generation counter is read without the lock (a one-frame delay at worst).

## 36. Backport from the HP1 port (2026-12-21, 0.2.3)

Shared engine fixes from [hp1-xbox-port](https://github.com/sanyokkua/hp1-xbox-port) `main` (its PORTING sections 3q to
3t), one commit each on `fix/engine-from-hp1`, every message naming the HP1 hash. NFSU2's tree differs from HP1's in
places, so most hunks were ported by hand. HP1's game code and its docs were not taken.

**Not taken (no such code here):** the render-target view-cache fix `8cc011f` (NFSU2's renderer has no alpha-1 view
cache) and the PGRAPH clear latch with its DPC-busy count (`eea72c2`, `70c74f8`, `12c5fef`, the DPC part of `2b6ec69`):
NFSU2 has no `RECOMP_PB_CLEAR_LATCH` path and no `xbox_Nv2aDpcBusy`. The display-poll pool of `af9ef4d` (NFSU2 has no
`apple_display_native_pixels`). HP1's per-call flag hand-over (`g_call_*`): NFSU2's lifter has none, so its register
block (`recomp_cpu.h`) holds 32 names, not 39.

**Lifter** (`19dab98`, `08be93c`, `7c53c8f`, `0f203f3`, tests `afb031a`): `movsx` from `bp`/`sp`, one-operand
`mul`/`imul` at byte and word width, shift counts masked to 5 bits, `idiv`'s dividend without a signed shift, `div`/`idiv`
read the divisor before the dividend is written and divide at 8/16 bits, a zero divisor or an overflowing quotient is
reported (`recomp_div_fault`, in `nfsu2_hooks.c`: first, 10th, 100th... hit per site; `RECOMP_UNIMPL_TRAP=1` stops there)
and goes on with quotient 0 or the low bits, `mul`/`imul` set CF/OF where a branch reads them, zero-count shifts keep the
flags. The 11 lifter tests broken since registers moved into locals run again (shared C stand-ins). Lifter and tool tests:
554 passed and 11 failed on master; 594 pass and 182 subtests on the branch. In the relift: 674 divide sites (458
`idiv`, 216 `div`), none with the divisor in EAX/EDX and none at 8/16 bits; 198 `mul`/`imul` sites whose CF/OF a branch
reads; one `movsx` from `bp` (`sub_00282E70`); two byte `imul` (DSOUND). No divide fault was reported in any run.

**Guest registers in one thread-local block** (`1abacd5`, `8902b9c`, `7cabae0`): `recomp_cpu.h` holds the registers in
one `RecompCpu` per thread; a lifted function takes its address once. The translator `#undef`s the names a function
keeps in locals and defines them back before its closing brace (`_unmacro_localized`) and copies `recomp_cpu.h` into the
lift; `tools/build_release.sh` lifts again when the lift's copies of the two headers are not the engine's. The extern
register declarations of `nfsu2_main.c` and `nfsu2_hooks.c` are gone. Initial values as before (`fs_base` the main TIB,
x87 control word `0x037F`, condition code `0x4000`). Relift: 19,839 functions, 5 stubs, 0 real code (as master); the
binary is 19.8 MB (25.0 MB), and its TLV look-ups (`blr` in the disassembly) fell from 135,947 to 26,001.

**Kernel and runtime:** KeTickCount moves forward only (`eed37d0`; init `b251e7e`, `2b6ec69`; a never-written slot takes the
first sample also near the clock wrap, `dcc6dfd`); the GPU semaphore word is published atomically, written by `memcpy`
and only inside mapped guest memory (`7319d56`, `413c153`, `6a00511`); `GlobalMemoryStatusEx` drops its Mach port
reference (`a355bd7`, test `a5622a7`); `%lu` casts (`68b7938`); APU flags atomic and the idle frame thread re-checks every
10 ms (`c7109e1`, `6c6afb0`); the vertex-shader culling fast form takes only constant indices inside the 192 constants
(`9459405`); the overlay closes a second SDL open of the same pad (`af9ef4d`).

**Stalls** (`47cda22` to `381c3dc`; HP1 lost 150-180 ms frames on these paths): a DPC queued by the USB controller's ISR
runs when the ISR returns (`xbox_DpcQueueKick`, `d1489df`), not at the next vblank; the OHCI model runs a pass at once
when the driver fills a list or acknowledges a done list and owes the periodic list per tick (`76286eb`, `517f08c`:
`ohci.c` is byte-identical to HP1's now); `NtSetEvent`'s hand-off waits for the event's satisfied-wait count, read under
the event's lock (`57c0ef8`, `3f8ed2a`); the guest lock turns thread cancellation off only around its wait (`5305264`);
the kernel dispatcher reads the clock every 256th call (`29e0f48`). `RECOMP_HITCH_PROF=<file>` samples every thread's
stack while a flip is late, `tools/hitch_report.py` symbolises it (`47cda22`, `adc0d20`, `1937534`, with a test).

**Renderer** (`4bf6d4c`, for HP1's lake): PROJECT3D stages divide by q, bump-environment stages (BUMPENVMAP and
_LUMINANCE) offset the next stage's coordinates, signed texture channels (filter bits 28-31) upload as RGBA16Float. A
temporary counting build (not committed) over boot, menus and the proof race: 6.6 million textured stage samples, none
in PROJECT3D, none in a bump mode, none with a signed channel. NFSU2 does not use these paths, so its pictures cannot
change by them. The new PROJECT3D test fails without the divide (the HP1 test did not; changed after the review).

**Pad replay** (`f83047e`, the NFSU2 form of HP1's steplock loader fix): `nfsu2_pad_row` checks each row (step, race step,
36 hex digits, nothing else; unit test); a bad row, a line over 255 characters, a read error or no memory turns the
replay off with a message; a cut-off last row is left out. The owner's recorded pad files all parse.

**Same races.** The proof race (30 fps, 4:3, `NFSU2_SEED=1234ABCD`, throttle from race step 200), every race step and
every field up to `|` but `in=`: master five times and the branch six times (`b5`, `b6` the final build with every fix below), each against
master's first run: identical up to race step 4,631 (the end of the 200 s run; `b1` ended at 4,587, `b2` at 4,621:
the run's time limit, not a difference). All 16 cars, the clocks and the random state agree at every step.

**Same pictures.** Race shots every 300 steps (300 to 4,500, the FPS counter off), steps 300 to 3,900: master runs differ
from each other by a mean of at most 0.049 (`m2`, `m3`, `m4` identical, `m1` apart); `b2` and `b3` (the branch with the
register block) are identical to `m1`; `b4` and `b5` (after the review fixes) are identical to each other and differ
from every master run by at most 0.10 (0.19 % of pixels by more than 12): a traffic-light glow behind the HUD shows in
them and not in the master runs. Two more runs, master and the final branch build one after the other: `m5` identical to `m1`, `b6` (the same
binary as `b5`) identical to `m2` at every step to 3,900. So the glow follows the run, not the code: every group of
identical shots holds master and branch runs. Steps 4,200 and 4,500 differ by about 1 % between any two runs, master or
branch. `b1`, made beside a build and a review, differs at step 300 by crowd poses only.

**Frame times:** not measured yet. The Mac was not quiet for over an hour of waiting (other games running), and
`tools/bench.sh` refuses to time a busy Mac. To do: `tools/bench.sh <binary> raw30 <label>` master and branch alternated, two
runs each, without `RECOMP_HITCH_PROF` (at 30 fps it samples every 33 ms frame against its 25 ms threshold and makes its
own hitches).

**From the NFSU backport's review** (nfsu `eac49bf`, `682f8d4`, `104811d`, `9a59fff`; HP1 `332205b`, `bf8186a`, `8afd526`):
the hand-off's waiter and wake counts hold a reference on the event (a close could free it while the setter polls); a
signed cube texture records its signed channels for a bump stage too; the installer's `gen/.done` holds the digest of
the lift's register headers, so a **Rebuild** from 0.2.2 (whose lift has the old register model) lifts again. The
semaphore span cap is the same fix as this branch's own (below).

**Codex review** (gpt-6.2-sol, high), fixed: a pad row without a race step read as race step 0 (`strtol` read no
number as 0; test); the GPU semaphore bounds check took the tiled window's full length, but its view is mapped at most
the contiguous window's length; the PROJECT3D test passed with the old shader; a lift stopped between the headers and
the C was not lifted again (`engine/gen/.lift-done`). Open, in shared code (HP1 has the same), not changed here:
- a variable-count shift whose count is zero keeps the old flags, but a later reader takes them as the shift's: right
  when the setter before it leaves a result (and, or, add, sub), wrong after `cmp`/`test`. Checked in NFSU2's lift: every
  such read follows an `or` or `add` (five, all in `sub_0017D350`), so NFSU2 is exact; master was wrong for all of them;
- a zero-time poll that takes a manual-reset event's signal also moves its wake count and can end `NtSetEvent`'s
  hand-off early; the hand-off is a 2 ms courtesy, the waiter still wakes by the event;
- KeTickCount at the 49.7-day wrap: a writer that sampled `0xFFFFFFFF` and stalled can overwrite `0`, which the
  publisher reads as unwritten;
- the flag-liveness walk is recursive: a function with over 1,000 flag-keeping branches in a row would stop the lift
  with `RecursionError` (none in NFSU2; the lift ran to its end);
- packed bump formats (V8U8, L6V5U5) still decode to the fallback colour, signed cube maps and render-target aliases
  skip the sign handling (unused by NFSU2, above).

Not verified: the owner's recorded drive (`NFSU2_PAD_REPLAY`, 60 fps) was not replayed on this branch; Career, Xbox Live
screens and rumble were not played; no play test yet.

## Performance

Measured on 2026-12-16 ([settings-audit.md](settings-audit.md) section 4) on a MacBook Pro M1 Pro, macOS 27, the
built-in display, a window, on AC power. Method: `tools/bench.sh` (rewritten for NFSU2: a race-setup marker, the seeded
proof race, stages by the settings' own keys, GPU, flip and memory columns), three runs per stage, every stage once a
round (alternated), each run gated on at least 75 % CPU idle over 3 s; 110 s runs, race part only (after the race setup
and the seed's 3 s load wait), first race on an empty shader cache. "Raw" = the Xbox's picture (4:3, 1x, no effects, no
AA, anisotropic or square pixels, Original detail and gamma, the title's own wide view); the effects and detail stages are
at the defaults (4x, 16:9, AA, 16x, square pixels, Hor+). Median of three runs:

| Stage | fps | frame p50 / p99 ms | GPU p50 / p99 ms | Metal MB | late flips / vblanks given up | footprint MB |
|---|---|---|---|---|---|---|
| raw 30 (4:3, 1x) | 30.00 | 33.33 / 33.77 | 2.4 / 3.4 | 336 | 0 / 0 | 347 |
| 60 fps tweak (1x) | 60.00 after the intro (57.1 whole race) | 16.67 / 17.0-17.8 | 2.6 / 3.6 | 336 | 0 / 0 | 350 |
| 16:9 (1x) | 30.00 | 33.33 / 33.89 | 2.4 / 3.65 | 322 | 0 / 0 | - |
| Screen 1.547 (1x) | 30.00 | 33.33 / 34.06 | 2.5 / 3.25 | 327 | 0 / 0 | - |
| scale 2x | 30.00 | 33.34 / 34.12 | 4.2 / 6.65 | 364 | 0 / 0 | 380 |
| scale 3x | 30.00 | 33.33 / 34.08 | 7.5 / 11.55 | 415 | 0 / 0 | 435 |
| scale 4x | 30.00 | 33.33 / 34.08 | 10.8 / 15.9 | 481 | 0 / 0 | 520-540 |
| scale 6x | 29.99 | 33.34 / 34.36 | 13.4 / 15.8 | 696 | 23 / 0 | 780-820 |
| scale 8x | 29.43 | 33.34 / 63.2 | 21.7 / 27.75 | 969 | 43 / 68 | 1,198 |
| effects Off (defaults, 4x) | 30.00 | 33.33 / 34.10 | 10.9 / 14.35 | 458 | 0 / 0 | 488 |
| effects Bloom | 30.00 | 33.34 / 34.17 | 11.8 / 15.5 | 494 | 0 / 0 | - |
| effects Bloom + AO | 30.00 | 33.34 / 34.15 | 10.75 / 12.7 | 494 | 0 / 0 | 526 |
| detail Original (defaults) | 30.00 | 33.34 / 34.02 | 11.6 / 14.5 | 458 | 0 / 0 | - |
| detail 8x (defaults) | 30.01 | 33.33 / 34.09 | 9.0 / 10.5 | 458 | 0 / 0 | 487 |

What it shows: up to 4x the game holds its 30 (or 60) exactly, with no late flip. 6x still holds 30 (23 late flips caught
up per run); at 8x the GPU's 21.7 ms median with a p99 of 27.75 ms plus the rest of the frame misses vblanks, and the step
lock gives them up: the game runs about 2 % slower (29.43 steps a second). The intro of a 60 fps race runs at 30 by design
(the title's floor of 1/30 during camera sequences, section 19). Memory: the whole game's footprint (graphics included)
is about 350 MB at 1x, 0.5 GB at the default 4x, 0.8 GB at 6x and 1.2 GB at 8x; the resident set alone is 256-278 MB at
every scale. GPU figures vary by 2-3 ms between runs of one stage, so Effects and Detail Distance cost nothing measurable.

Not measured: Macs other than the M1 Pro, full screen, external displays, a warm shader cache, 60 fps above 1x, 5x and
7x.

GPU time of the drawing choices (section 17; `[gpu]` command-buffer average, 13 windows of 10 s a run, one run each):

| Choice | 1x | 4x |
|---|---|---|
| Defaults (Blur On, Reflections On) | 3.79 ms | 14.25 ms |
| Motion Blur Off | 3.77 ms | 14.01 ms |
| Car Reflections Every frame | 3.95 ms | 14.35 ms |

Install: 221 to 223 s headless from the DMG (section 28).

## 37. The overlay and installer of the HP1 port (2026-12-21, 0.2.3)

Every Xbox port gets the same settings menu and installer; the reference is hp1-xbox-port `main` 39ef497 (its PORTING
section 3v). Taken here, on `ux/overlay-installer-sync`:

**The kit overlay, byte for byte** (`overlay/`): the `overlay_host_cursor` hook, `overlay_host_display_pixels` with its
weak default, `core/resolution_scale.*` and its test, `overlay_set_stick_range`, `sdl2_key_test` in ctest (the pointer's
calls in order), `overlay/README.md`. NFSU2's own overlay files were otherwise equal to HP1's already.

**The mouse pointer stayed visible over the game.** Same cause as in HP1: SDL2 hides it with cursor rects, which AppKit
applies only on a mouse event, so a still pointer stayed where it was after the start, a switch to full screen or a
Cmd+Tab back. The host now answers `overlay_host_cursor(0)` with `[NSCursor setHiddenUntilMouseMoves:YES]`
(`apple_cursor_show`, `apple_window.m`); the SDL adapter calls it when the pointer's state changes and, while hidden,
after the window gains focus, changes size or is shown. Proof: `sdl2_key_test` (ctest) checks the calls in order (hidden
at the first tick, shown with the menu, hidden on close, hidden again after focus or a size change, never twice for
nothing). In the running game, full screen, a still mouse, the app in front the whole run, the menu opened at 7 s and
closed at 11 s, captures with the pointer: none at 5 s, the pointer over the menu at 9 s, none at 13 s. Not shown: the
bug itself. The same run with master's build also showed no pointer at 5 and 13 s on this Mac (the pointer may have been
hidden already, by typing in another app, before the game started; a still pointer that SDL's cursor rects never reach
needs a mouse that moved over nothing else, which a shared test Mac does not give), so the before/after rests on HP1's
recording and on the test. A window with a still mouse was not captured.

**Resolution Scale named only the step** ("4x"). Each choice now names its size and tier ("5x  4267×2400  4K"), and
"What you will see" the chosen step's tier and the best step for this display, as in HP1. NFSU2's base: the game
draws its races and menus at 480 lines (its race picture is 640×480, section 17; the boot log's back buffer is 1280×480,
the Xbox's horizontal 2x anti-aliasing); Square Pixels widen the surface to the Picture's shape (`nv2a_post.m`), so 1x is
853×480 at 16:9 and 640×480 at 4:3. Measured: a 5x frame dump at 16:9 with Square Pixels is 4267×2400 (853.4 × 5 by
480 × 5). The kit's `scale_help` takes whole
steps only and NFSU2 keeps its ten steps (1x, 1.5x, 2x, 2.5x, 3x, 4x to 8x; the saved `scale=` values stay), so the row
builds its labels and help in `nfsu2_options.cpp` from the kit's `resolution_tier`, `resolution_tier_short` and the
same wording.

**First start = the display's step, capped.** The step was a fixed 4x on every Mac. Now, when `nfsu2x_options.txt` has
no `scale=` (a fresh install, and a 0.2.2 player who never chose one: 0.2.2 already wrote the line only for a chosen
step), the game starts at the smallest step whose height reaches the display's native lines in a 16:9 picture (the
Picture default; the settings are not read yet), at most `GAME_SCALE_SMOOTH_MAX` = 6 (`engine/CMakeLists.txt`).
The step is worked out once per run (`nfsu2_scale_first_choice`): the menu's default, the game's option load on the
game thread and Reset all use the same one. A display that is not known keeps 4x. 16" MacBook Pro (3456×2234, 1944 lines
at 16:9): 5x before the cap and with it (the log of a fresh run: `display native pixels 3456x2234`, `resolution scale 500%`).
The cap is from the seeded proof race at the menu's defaults at each step, 30 fps (the default rate), under the game lock
(`docs/settings-audit.md` section 11): 4x, 5x and 6x keep p99 at or under 34 ms with no second under 28 fps; 7x does
not (28.3 and 22.3 fps; both 7x runs had other work on the shared Mac, the earlier quiet raw 8x run with about the
same pixel count also missed 30 fps).

**Window title** "NFS Underground 2" (it was "NV2A (Metal)", the renderer's name). `RECOMP_NOTCH=0` now works as
`NFSU2_NOTCH=0` (the name in the other Xbox ports).

**Installer:** HP1's Swift app (schema 2: `games[]`, `PORT_GAME`, the multi-game screens; `ProcessRunner`, rollback and
the rest were already equal). `installer.json` is schema 2 with one game `nfsu2`: the same title, prefix, app bundle id
(`io.github.sanyokkua.nfsu2`), targets and 0.1.x marker as 0.2.2's schema 1 file, so the installer finds a 0.2.2 install
(its `install.json` stays schema 1, which the app reads) and replaces its app. The probe prints `game_id` `nfsu2`; the
disc step refuses a disc that now holds another game than `PORT_GAME`. Not taken: HP1's `games/<id>/game.json` layout,
its `mac/` scripts and `migrate_settings.py` (NFSU2 keeps its own single-game scripts and its 0.1.x settings map in
`install_steps.sh`, tested in `tests/test_install_steps.py`). Proof, headless from the DMGs, each in a throwaway HOME on the M1 Pro:
the 0.2.2 DMG (built from the `v0.2.2` tag) installed the game; the 0.2.2 app ran, the settings menu changed the scale to
3x and wrote `settings.ini` (windowed) and `nfsu2x_options.txt`; a marker file went into `saves/xboxrecomp/UDATA`. The
0.2.3 DMG's **Rebuild** (no disc) found that install ("already installed"), took 252 s, and left every file in `player/`
and `saves/` byte-identical (shasum before and after); `install.json` and `paths.ini` say 0.2.3, the app keeps its bundle
id and path, and the new game started windowed at the saved 3x. The same again with the final 0.2.3 DMG (player changes in
0.2.2: Resolution Scale 2x and Full Screen from the menu, a save file): 11 files in `player/` and `saves/` identical,
the new game started full screen at 2x. A clean install from the 0.2.3 DMG took 258 s; its first
run started at the display's step (no `scale=` written until a choice), and Reset all after choosing 7x went back to
it.

**Same races.** The seeded proof race (`tools/bench.sh` stage `def4`: the menu's defaults at 4x, 16:9, 30 fps,
`NFSU2_SEED=1234ABCD`) with master's build and with this branch at 4x and at 5x: every field up to `|` but `in=`
identical over 1,937 race steps (the end of the 110 s run). The scale and the first-run default change the picture only.

**Codex review** (gpt-6.2-sol, high): fixed: the first-run step was worked out twice (the menu's default when the settings
load, the game's at its option load), so on two displays they could differ; now once per run. The capped help said "would
need 8x to fill" when even 8x is short. Not changed, with the reason: the cursor hide is not limited to a pointer inside
the window (HP1 does the same; `setHiddenUntilMouseMoves` ends at the next mouse move anyway); the options file can be
written by the menu and the game's volume save at once (older than this change, in every NFSU port); a failed write of
`install.json` after the app swap leaves the new app with the old record (the kit's order, the same in every port).
A second review of the whole branch found no bug in the 0.2.2 update and left, not changed: with two displays the
first-run step is read from the screen AppKit names before the window exists, and Picture "Screen" labels use the
display under the window while the renderer uses display 0 (both only with two displays of different shape); Reset all
writes the step it returns to, so it is kept from then on (HP1 writes every row on any save, so this port still pins
less); the installer's one-game probe accepts an answer without `game_id` that the disc step would refuse (the bundled
probe always sends it), and the multi-game list's Rebuild (not used by a one-game config) would ask for the disc. These
are in the kit's shared code or need two displays to test; left for the kit.

## 38. Last backport from the HP1 port: engine review and shared fixes (2026-12-21, 0.2.3)

From hp1-xbox-port `main` 4ac193a: its PORTING section 3w (nine engine review findings, HP1 `39ef497..13068b2`) and 3x
(shared overlay and installer fixes, `13068b2..f35becf`), on `backport/hp1-3w-3x`. Commits moved with `git am` where they
applied (each message names the HP1 hash); NFSU2's lifter, `install_steps.sh`, `mac_perf.m`, `nv2a_pb_exec.c` includes
and tests differ from HP1's, so those were ported by hand. HP1's game code and docs were not taken.

**Engine (3w), item by item.**

| HP1 | What | Here |
|---|---|---|
| `d4e139e`, `4d11a83` | a shift or rotate by CL that masks to 0 keeps the previous setter's ZF/SF/CF for the readers after it | **taken** by hand (`18cd506`): `_shift_zero_sites` (NFSU2 has no call flag hand-over, so only readers inside the function count), `_shift_zero_keep`, the work-list flag walk, `test_shift_zero_flags.py`. The behaviour test failed on master (a `setcc` after `cmp; shl eax, cl` with CL = 0). In NFSU2's lift: **0 sites** (the summary line does not print), and the relift is byte-identical to master's (`diff -rq` of `engine/gen`). After the Codex review (`7a158aa`, not in HP1 yet): a keep that a join's width marker cannot answer (SF after `cmp edx, ebx` / `cmp dl, bl`) now asks for the flag like a reader, so the join materializes; test `test_keep_at_a_join_of_two_widths` read `00010`, wants `11010` |
| `4715e5b`, `645c804` | KeTickCount: 64-bit samples, a written flag, forward only, a lock that yields | **taken** (`757eb69`); `ke_tick.h` is HP1's; tests (wrap, stale, 2^31 gap, first 0, two writers × 200,000) |
| `dcc6dfd` | a never-written KeTickCount takes the first sample near the wrap | **already there** (section 36); the 64-bit form replaces it |
| `cfa8702` | the GPU semaphore span check started RAM at the calling thread's TIB | **taken** by hand (`757eb69`): `GUEST_RAM_FIRST`, `guest_layout_windows`, test |
| `49c5d3e` | the NtSetEvent hand-off ended on a poll or a late wait | **taken** (`0ae3add`, applied as is); `test_wakes` |
| `3f42751` | a pad replay row with text after a CR | **already there**: `nfsu2_pad_row` skips only blanks, CR and LF after the 36 digits, then wants the end; tests for `\rjunk` and a CRLF row added (`47aee54`). The translator part of `3f42751` went with the lifter |
| `511f17b`, `fa199c3` | hitch profiler limits per flip period, one flip at a time, the slower of the step lock and a host limit, flips read after the sleep | **taken** (`2c55eac`; `dff93b9` by hand: NFSU2's limit is `NFSU2_FPS_LIMIT`). After the Codex review (`76d4a2d`): one `frame_target_ms()` for the start and each frame report: both copies of the switch waited for a step-lock mode 61 that `nfsu2_steplock_on` never returns (30, 60, 0) and the report dropped the host limit. Profiling and the frame report only |
| `b1502e6`, `3dad5d5` | texel decoders in `nv2a_texel.h`: 0x3A/0x3B/0x3C take their linear twins, G8B8 (V8U8), R6G5B5 (L6V5U5, top bits repeated) | **taken** (`94625fa`); the moved switch was byte-identical to HP1's before the change; `test_nv2a_texel` |
| `a9b5d0b` (+ `3dad5d5`) | say when signed channels are read unsigned (render target, DXT, over 2048×1024) | **taken** by hand (`f13c2b2`); no `signed channels` line in any run of this branch (below) |
| 3w items 5 (ordering), 8 | bump-environment order; a guest #DE is logged, not delivered | **not applicable / kept so**: NFSU2 uses no bump stage (section 36), and no `[DIV]` line in any run |

**Shared overlay and installer (3x).** `overlay/` and the installer's Swift sources, tests and fixture are byte-identical to
HP1 `main` again (`git am` of `f90e3be`, `f97a7ed`, `e788785`, `5e114a7`, `a5017ec`, `74210e3`, `6f8612e`, `af9a10c`
without HP1's game files).

- **settings.ini stores only changes** (item 1). NFSU2's agent had already made the first run write no `scale=`: Resolution
  Scale is a game-owned row (no key) kept in `nfsu2x_options.txt`, written only once the player chose a step (b4c33f2). What
  the shared fix adds here: a quit no longer writes every keyed row at its default (Picture, Show FPS, Gamma and the
  rest), so a later default reaches the player; a row set back to its default is removed; a variable set by hand is not
  stored. HP1's "defaults asked again after the load" touches keyed rows only, so NFSU2's once-per-run first scale step
  (section 37) is unchanged. `nfsu2_table_test` (`0711eef`): two starts with nothing changed leave no row in
  `settings.ini` and never set the scale; it failed with master's overlay (every keyed row written at quit).
- **Labels with the shape and square-pixel width** (item 5): **already there**. NFSU2 builds its own labels
  (`step_w`: `round(480 × shape × step)` with Square Pixels, as `nv2a_post_surface_dims` rounds; 640 × step without), also
  for Screen's own shape, which the kit's integer-shape `render_width` cannot take; `nfsu2_table_test` checks 4:3 and 16:9
  with Square Pixels on and off. The kit functions came along with the overlay; NFSU2 does not call them.
- **Pointer hidden only over the game's content** (item 6): `apple_window.m`'s `apple_cursor_over_game()`, HP1's.
- **Finish is whole, Stop refused in it** (item 2): the Swift parts as HP1's; `install_steps.sh` by hand (`709132a`):
  `step_finish` ignores TERM/INT from its first line to the end of the script. Before, `swap_app` turned Stop back on, so
  a late Stop could end the script after the swap, before the saves and settings moved.
- **game_running guard** (item 3): `game_running` (a process whose path is inside the app being replaced), refusing at
  the disc step and before the swap ("Quit NFS Underground 2 first (it is running), then press Try again."), and
  `wait_for_game` at the end of the app step (`PORT_GAME_WAIT`, 600 s). Tests `GameRunning`, `FinishIsWhole`: 9, each
  failed on master's script.
- **Migration retry** (item 4): NFSU2's shell `migrate_settings` has no marker (the old keys are the marker, a failed write
  leaves the file as it was); a test pins that the next run does it and a third changes nothing (`c77cba6`).

**The APU clock under load (CoS's split): not in NFSU2.** In the CoS port a proof replay split on a busy Mac because the
APU ran on the host's wall clock and the game drew random numbers when its sounds ended (hpcos `b484f27`, `3a1c2c6`
put the APU on the game's presents in proof runs). NFSU2 met the same class of input in 2026-12 and solved it another
way: in seeded runs the sound code's draws use a random state of their own (`NFSU2_SOUND_RNG`, section 20). Test: the
seeded proof race (as section 36: 4:3, 30 fps, `NFSU2_SEED=1234ABCD`, throttle from race step 200, 200 s), every field
up to `|` but `in=`, against master's run `m30`:

| Run | Build | Host | Race steps | Result |
|---|---|---|---|---|
| `b30` | branch | quiet | 4,642 | identical |
| `b30load` | branch | one `yes > /dev/null` per core (10) from 40 to 140 s; frames up to 146 ms | 4,631 | identical |
| `m30load` | master | the same load | 4,643 | identical |
| `b30load2` | branch | two per core (20) from 30 to 170 s; 24 frames over 50 ms, up to 95 ms | 4,643 | identical |
| `b30stall` | branch | `NFSU2_STALL=2000:3000` (a 3 s host stall in the race) | 4,550 | identical |
| `b60` vs `m60` | `NFSU2_FPS60=1` | quiet | 7,770 | identical |

So no APU lock is needed here, and none was ported. The race shots (every 300 steps) differ only as two master runs
differ (section 36): `b30` is identical to `m30load` at every step from 300 to 3,900; at 4,200 and 4,500 any two runs
differ by about 1 %. One loaded shot (`b30load`, step 2,100) was taken one frame later (race time 59.39 against 59.36;
the step log is identical there). No `signed channels` and no `[DIV]` line in any of these logs.

**Other proof.** ctest 27/27; lifter and tool tests 600 passed (182 subtests; master 594); Python tests 136; installer
Swift tests 143; `overlay/tests/compile_check.sh` (now also `resolution_scale_test`); the relift with the final lifter
byte-identical to master's lift (85 files, no shift-zero site); stub check clean; `tools/smoke.sh` 75 s OK (the intro
movie, then the menu with the profile question at 4267×2400, the display's first-run step; none black). The DMG (`tools/make_dmg.sh`, 5.8 MB) passes `tests/dmg_no_game_code.sh`; a fresh headless install from it into a
throwaway HOME took 235 s (`install.json` 0.2.3); two starts of the installed game with nothing changed (40 s each, both
to the smoke limit) left `settings.ini` with only its title line and wrote no `nfsu2x_options.txt` (no `scale=`); the
game logged the display's first-run step (`display native pixels 3456x2234`, `resolution scale 500%`).

**Codex review** (gpt-6.2-sol, high) of the branch: fixed: the zero-count keep at a join of two compare widths, the frame
target (both above). Not changed, with the reason: a rotate (any count) before a ZF/SF reader lifts that reader to the
`_flags` fallback (older than this branch, in HP1 too; no `_flags` read follows a ROL32/ROR32 in NFSU2's lift); in the
shared installer, a SIGKILL armed by a Stop just before Finish is called off only when the app reads the `STEP finish`
line (5 s), an `install.json` written before `paths.ini` stays when `paths.ini` fails, and the game can be started
between the Finish check and the swap or by a path that does not name the app (HP1's recorded limits); in the shared
overlay, `settings_save` sets the row table pointer again under its own lock while the menu reads it (NFSU2 hands back
the same table every time, so the values do not change). These are in the kit's shared code; left for the kit. A second pass on the two fixes: fixed, the frame report's target is a local
(the report thread wrote the value the hitch thread read) and the join test has a case where the two widths disagree.
Left, as limits of the translator's existing retry (no site in NFSU2's lift): a join that reaches the shift only after
the eighth settle round is not retried, and a keep asks for ZF, SF and CF whatever the reader needs, so a join may
materialize (still correct) with a warning that names a flag nothing reads.

### 38a. Frame times: released 0.2.2 against the final 0.2.3 build (2026-12-21)

The A/B that sections 36 and 38 left open, run on a quiet Mac (M1 Pro, load 3-10, idle 79-96 %), under the game lock,
`tools/bench.sh` stage `raw30`, runs alternated:

| Run | fps | p50 ms | p99 ms | max ms | stutters | late | GPU p50 / p99 ms | RSS MB |
|---|---|---|---|---|---|---|---|---|
| 0.2.2 run 1 | 30.00 | 33.33 | 33.89 | 35.61 | 0 | 0 | 2.7 / 4.3 | 259 |
| 0.2.3 run 1 | 30.00 | 33.33 | 33.49 | 33.56 | 0 | 0 | 2.55 / 4.3 | 260 |
| 0.2.2 run 2 | 30.01 | 33.33 | 33.53 | 33.82 | 0 | 0 | 2.8 / 3.8 | 259 |
| 0.2.3 run 2 | 30.00 | 33.33 | 33.49 | 33.55 | 0 | 0 | 3.6 / 4.6 | 256 |

Both hold the Xbox's 30 fps with no stutter, late or dropped frame; the final build's worst frame is 2 ms lower in run 1
and equal in run 2. The engine and overlay changes cost nothing measurable here.
