# Changelog

## 0.2.5 (2026-12-27)

This update adds settings for the picture and the sound. It also fixes a rare stop before the opening movie. The game plays as in 0.2.4.

### Game

- Fixed: rarely, the game stopped for ever before the opening movie.

### Settings

- New: **Sharpening**, **Saturation**, **Warmth** and **Mute**. The picture and the sound stay as they were until you change them.
- New: **HDR**, for screens that can show it. It is experimental and off.
- Changed: some settings have new names. **Picture** is now **Aspect Ratio**, **Effects** is **Bloom**, **60 fps** is **Frame Rate**. What you chose stays.

### Installer

- Fixed: if the new app cannot be copied completely, for example because the disk is full, the old app comes back.

### Technical

- Changed: parts of the engine are written again, and the port uses the newest shared code of the porting kit.
- Changed: the project is now under the MIT license, except xemu's sound chip files (LGPL-2.1-or-later).

### Good to know

- The first start after the update prepares the graphics again and can take a little longer.

## 0.2.4 (2026-12-24)

### Fixes

- Enter is only the A button now; it also pressed Start and could open the pause menu. Start is P. Keys you changed stay.
- Changing Picture no longer shows a stretched frame.
- A settings change that could not be saved is tried again when you quit.

### Improvements

- Less work for the graphics chip where smoke, fire or menus cover the screen, most of all at a high Resolution Scale.
- Installer: Rebuild and Remove in a copied install no longer touch the files of the original.

### Technical changes

- The engine, settings menu, installer and tools now come from one shared code base (porting-kit), the same in all Xbox ports.
- The game's code is translated by the newer translator, which follows the Xbox processor more exactly.
- The game's memory is laid out the same way at every start.
- Environment variables have new names. The installer renames the keys in an existing `settings.ini` and keeps the old file.

The first start after the update prepares the graphics again and can take a little longer.

Already installed? Open the new installer and choose **Rebuild**: it does not ask for the disc again. Your saves and settings stay.

## 0.2.3 (2026-12-21)

Shared engine fixes from the Harry Potter 1 Xbox port ([hp1-xbox-port](https://github.com/sanyokkua/hp1-xbox-port)):
the lifter, the guest kernel, the USB pad path, the renderer and the build. Races come out exactly as in 0.2.2 (step logs
identical, see [PORTING section 36](docs/PORTING-nfsu2.md#36-backport-from-the-hp1-port-2026-12-21-023)). Update with the
installer's **Rebuild**; saves and settings stay.

### For players

- **Smaller, quicker game code**: the guest registers live in one per-thread block, so each lifted function looks it
  up once instead of at every register access. The game binary is 19.8 MB instead of 25.0 MB. Same game.
- **Fewer short stalls** from the pad and kernel paths: the pad's completion runs as soon as the controller's interrupt
  returns (not at the next vblank), the USB controller serves new work at once, and an event set hands over to the waiting
  thread by its wake count. HP1 lost 150 ms at times on these paths.
- Races and pictures are unchanged: the seeded race is identical to 0.2.2 step by step.
- **The mouse pointer is hidden over the game at once**: at the start, after a switch to full screen, after Cmd+Tab back
  and when the settings menu closes, even with the mouse still. It shows only while the settings menu is open. (In the HP1
  port a still pointer stayed in the middle of the screen until the mouse moved; this port had the same code.)
- **Resolution Scale names each step's picture**: "5x  4267×2400  4K" (the size at the current Picture and Square
  Pixels, and its tier: SD, HD, Full HD, 2K, 4K), and the help says which step is best for your display ("This is the
  best step for this display (3456×2234 pixels): the smallest step that fills its 1944 lines").
- **The first start picks the Resolution Scale for your display**: the best step for its native pixels, at most
  6x (the highest step that held the game's 30 fps in the proof race on an M1 Pro). Before, every Mac started at 4x.
  A scale you chose yourself is kept (also from 0.2.2), and Reset all settings goes back to the display's step.
- The window is called "NFS Underground 2" (it was "NV2A (Metal)").
- **Installer**: the porting kit's latest installer app (the one of the Harry Potter 1 port), the same in every Xbox
  port. Rebuild from 0.2.2 keeps the app, the folders, the saves and the settings.
- **Settings keep only what you changed**: `settings.ini` stores a row only when you chose it and it differs from its
  default, so an untouched row follows the port's default at every start. (Resolution Scale was already kept only
  once you chose a step.)
- **The pointer stays visible over the menu bar and title bar** in a window; it is hidden only over the game's picture.
- **Installer**: refuses to rebuild while the game runs ("Quit NFS Underground 2 first"), waits for it at the end of the
  build, and Finish can no longer be stopped half way (the Stop button is off in the last step).

### Technical

- Lifter: `div`/`idiv` read the divisor first, divide at 8 and 16 bits and report a divide error instead of trapping;
  `mul`/`imul` set CF/OF where a branch reads them; `movsx` from `bp`/`sp`; shift counts masked to 5 bits; zero-count
  shifts keep the flags. No race changed (the lift has 674 divide sites; none reported a fault in the proof race).
- Kernel: KeTickCount only moves forward (two writers), the GPU semaphore word is written only inside mapped guest memory,
  the guest lock turns thread cancellation off only around its wait, the kernel dispatcher reads the clock every 256th
  call, `GlobalMemoryStatusEx` no longer leaks a Mach port, APU flags are atomic.
- Renderer: PROJECT3D texture stages divide by q, bump-environment stages and signed texture channels (for HP1's lake).
  NFSU2 uses none of them (counted in boot, menus and the proof race), so its pictures cannot change.
- Pad replay (`NFSU2_PAD_REPLAY`): every row is checked; a bad row, an over-long line or a read error turns the replay off
  with a message.
- `RECOMP_HITCH_PROF=<file>` and `tools/hitch_report.py`: every thread's stack while a flip is late.
- Installer: `gen/.done` holds the digest of the lift's register headers, so **Rebuild** from 0.2.2 lifts the game
  again (0.2.2's lift does not link against the new register block).
- `tools/build_release.sh` lifts again when the lift's register headers differ from the engine's or the last lift did not
  finish.
- Settings menu: the kit overlay of hp1-xbox-port 39ef497 (`overlay/` byte-identical): `overlay_host_cursor` (the host
  hides the pointer with `[NSCursor setHiddenUntilMouseMoves:]`, again after the window gains focus, changes size or is
  shown), `overlay_host_display_pixels` (the display mode macOS flags native, read before the settings and once a
  second), `core/resolution_scale.*`, `overlay_set_stick_range`, `sdl2_key_test` in ctest.
- Resolution Scale row (`nfsu2_options.cpp`): base 640×480, widened to the Picture's shape with Square Pixels (853×480
  at 16:9: a 5x frame dump is 4267×2400); the ten steps (1.5x and 2.5x too) keep their values. First-run step:
  `nfsu2_scale_first_choice()`, worked out once per run and used by the menu's default, the game's option load (when
  `nfsu2x_options.txt` has no `scale=`) and Reset all; the cap is `GAME_SCALE_SMOOTH_MAX` in `engine/CMakeLists.txt`
  (settings audit, "Resolution Scale cap"). `RECOMP_NOTCH=0` works as `NFSU2_NOTCH=0`.
- Installer: `installer.json` schema 2 with one game `nfsu2` (the 0.2.2 app's bundle id, title and folders); the probe
  prints `game_id`; the disc step refuses a disc that now holds another game than `PORT_GAME`. Swift tests 136, Python
  tests 126.
- `tools/bench.sh` stages `def1` .. `def8`: the menu's defaults at each scale step.
- From the HP1 port's engine review (PORTING section 38): the lifter keeps the flags before a shift or rotate by CL
  whose count is 0 (no such site in NFSU2's lift: the relift is byte-identical); KeTickCount counts in 64 bits and only
  forward, also across its 49.7-day wrap; the GPU semaphore's span check starts RAM at a fixed page, not at the calling
  thread's TIB; an event set's hand-off ends only on a waiter it found blocked; the hitch profiler's limits follow the
  flip period; texture decoders for the Xbox's bump formats (0x3A Q8W8V8U8, 0x3B, 0x3C, G8B8, R6G5B5) in `nv2a_texel.h`;
  the renderer says when a texture's signed channels are read unsigned. Races identical to master.
- Shared settings and installer fixes from the HP1 port (PORTING 3x there): `settings.ini` stores only changed rows;
  scale labels take the picture's shape and Square Pixels (NFSU2's own labels already did); the pointer hide over the
  game's content only; Finish is whole; `install_steps.sh` `game_running` guard (`PORT_GAME_WAIT`, 600 s).
- Frame report and hitch profiler: one frame target, also with a lower `NFSU2_FPS_LIMIT` (both copies of the switch
  waited for a step-lock mode 61 that is never returned; the 60 fps period came out the same by the default).

## 0.2.2 (2026-12-20)

Installed 0.2.x? Open the new installer and choose **Rebuild**: it does not ask for the disc again, and your saves and
settings stay.

### For players

- **Smoother in busy scenes**: the part that prepares each draw for the Mac's GPU does less work per vertex. Same picture,
  same game. (Measured in NFS Underground: the per-draw culling test went from 0.97 to 0.75 microseconds.)
- Races and pictures are unchanged: the seeded race is identical to 0.2.1 step by step. Play-tested on
  2026-12-20: no issues.

## 0.2.1 (2026-12-19)

Shared fixes from the FlatOut Xbox port ([flatout-xbox-port](https://github.com/sanyokkua/flatout-xbox-port) 0.1.0): the lifter, the guest kernel, the
renderer, the sound and the settings menu. Races come out exactly as in 0.2.0 (step logs identical, see Technical). Update
with the installer's **Rebuild**; saves and settings stay.

### For players

- **Settings menu:** three parts: the sections on the left, a section's settings, and the Exit Game / Close Menu buttons.
  **A** (Enter) goes into a section, **B** (Esc) goes back to the sections and from there closes the menu, **RB** (E,
  Tab) jumps to Close Menu, **LB** (Q) to the sections. A frame shows where you are. The mouse pointer is hidden over the
  game and shows while the menu is open.
- **Sound:** voice volume changes ramp over each 32-sample block instead of jumping, the resampler is Hermite
  instead of linear (less hiss on pitched-down sounds), a looping sound plays its last sample on each lap, and the output
  limiter leaves everything below 80 % of full scale untouched (it was a soft curve over all levels). Levels in a race
  are the same within 0.3 dB; nothing clips. Heard in the play test (2026-12-19): no fault.
- **Play-tested** with a pad on 2026-12-19 (the new settings menu, races, sound): no glitches.
- **Xbox Live:** the console reports no network link. Choosing Xbox Live, Yes, then Create New Account and OK still closes
  the game, as the Xbox leaves it for the dashboard there; the other Xbox Live menus open and close as before.

### Technical

- Lifter fixes (each with a test that fails before and passes after, from FlatOut): `cpuid` answers as the Xbox's
  Pentium III; `fcmovcc`; x87 unordered compares set ZF/PF/CF; `lahf` after `fcomi`; `comiss` conditions on NaN; ZF/SF
  after `lock xadd`; a jump table's unused slot 0; `push ecx` + register save is a prologue; a lone `int3` is padding only
  when it aligns the next function; `mov edi, edi` before a switch table is not a function start; a ZF join reads the
  result saved at the setter; two joins that compiled as never taken; `fprem`/`fprem1` status, `fxtract`, `fscale` for
  any exponent; KPCR Irql and DpcRoutineActive per thread. NFSU2's own joins of different widths and setters (0.2.0) stay.
- Relift: 19,839 functions (19,941 in 0.2.0; 104 gone, 2 added): about 100 starts were the padding before switch tables, decoded table data;
  3 new seeds (the CRT's sinh entry `0x2D85C4`, which the int3 rule dropped, and two indirect-call targets on the Xbox
  Live paths, `0x271472` and `0x30684A`, that were missing in 0.2.0 too). Stub check: 5 stubs, 0 real code.
- **Same races:** the seeded proof race (30 fps, 4:3) and a recorded drive (60 fps tweak, Screen, Hor+, 16,786
  race steps) give step logs identical to 0.2.0's in every race-step field but the host frame time, with every fix in.
- Kernel: thread objects for `GetExitCodeThread`; setjmp buffers of returned frames dropped; `MEM_COMMIT` widens to 16 KB
  host pages; `PhyGetLinkState` reports no link; heap physical addresses carry a tag (the APU no longer reads the arena in
  their place); file buffers in committed extended memory are the title's own. The dashboard launch refusal from FlatOut
  is in the shared kernel but off for this game (`RECOMP_DASHBOARD_LAUNCH=exit`): NFSU2 frees its state before it asks,
  and came back into the menus to crash (`docs/PORTING-nfsu2.md` section 35).
- Renderer: viewport methods write transform constants 58/59; the colour clear value in the surface's format; the PVIDEO
  overlay; a render target the title overwrites with a texture is dropped; the title's scan-out gamma ramp is applied at
  present (NFSU2 loads an identity ramp, so the picture is unchanged).
- Sound: the sample-counter gap fix and loop end; output and DSP-stage limiters linear to 80 %; stereo downmix as the
  Xbox's (no LFE, no dry I3DL2 send; NFSU2's LFE carries only a moment at boot, over 40 dB under the mix, and its I3DL2 send nothing); `RECOMP_APU_BIN_STATS=1` prints each busy mix bin's level and
  each voice's routes.
- Tools: `immscan` lists script-registered C functions and overlapping pushes; `publish_check` is NUL-safe and
  case-blind; the installer kills a stuck child; the overlay test covers Back while a direction is held (fixed here).

## 0.2.0 (2026-12-17)

The port moves to the porting kit's installer and settings menu, runs races at the Xbox's own speed, and the code that came
from other ports is gone: the engine is the sibling NFS Underground port's own, and the game layer was written again for
this game. Installed an earlier version? Open the new installer and choose **Rebuild**: it does not ask for the disc again,
and your saves and settings stay.

### For players

- **New installer.** Drop your disc image or the game's folder on its window: it reads the image where it is, shows what it
  found (game, region, whether this port can use it) before anything is written, and lets you choose where the app, the
  game's files, the saves and the logs go. Each step shows its own bar and time. You can **Stop** at any moment; it then
  removes what it wrote. Opening it again offers **Play**, **Rebuild** and **Remove** (Remove keeps your saves unless you
  tick the box).
- **Saves move to `saves/xboxrecomp/UDATA`** (and `TDATA`). The update **copies** your old saves there: the old files stay
  where they were, and a save that is already in the new place is never overwritten.
- **Settings carry over** from 0.1.x: display mode, gamma, effects, volume, keyboard, the FPS counter, and the game's own
  Options rows and volume levels. The old Frame Rate line is dropped (see "Game speed").
- **New settings menu** over the game: **Back + Start**, **F1** (fn+F1 on a MacBook) or **Cmd+,**. Graphics, Sound,
  Controls, Tweaks and Other, with what each setting does, what you will see and what to watch out for. Every setting
  changes at once, without a restart. At the bottom: Exit Game and Close Menu.
- **The settings menu pauses a race**: opened while you drive, it brings up the game's own pause menu, so the race clock
  stops. Choose Resume Race to drive on. This now includes the start countdown: opened during the race intro, the menu
  pauses the game as soon as the countdown begins (the intro itself ignores the pause). Outside a race the game is left
  alone.
- **New rows:** **Wide view** (**Game's own** by default, or Hor+: the 4:3 height with more at the sides; Hor+ makes races
  come out slightly different, because the game handles the cars it can see differently); **Detail
  Distance** (Original to 8x: detailed models stay farther away); **Motion Blur** (the game's own speed blur, On or Off);
  **Car Reflections: Every frame** (all six sides of the reflection each frame); **Show FPS** with its corner and size;
  **Keyboard as Controller**, with keys you can change and a test for the controller and the keys.
- **Resolution Scale** now goes 1x to 8x; **Picture** is 4:3 (the Xbox's), 16:9 or Screen (your display's shape). Nothing
  is cut off any more: the old 16:10 crop and the movie crop are gone.
- **The race HUD sits nearer the screen edges** on a wide picture (minimap, speedometer, position and lap panels): 40
  points (of 480) farther out than the game's own 16:9 places, at every wide shape; 4:3 is the Xbox layout, centred texts
  stay centred. Found in the first play test: a race started at 4:3 kept its HUD in the middle after a change to 16:9 or
  Screen; it now moves out at once.
- **The game's own Options > Video** has Resolution Scale, Picture and Car Reflections rows; a change in either place shows
  in both.
- **Locked shop parts stay locked.** Car Specialties let you into Spinners and Split Hoods before the game unlocks them;
  Spinners then showed an empty list, an internal part name and the car without tyres. It was a translation bug that
  dropped one check of the game; 0.1.5 had it right.
- **Hold A to skip a movie** (1.5 s).
- **Your volume levels are kept** between runs (the game's own Options > Audio sliders).
- **Game speed: races run at the Xbox's own step**, 30 a second, whatever your Mac does. A race now comes out the same at
  every Resolution Scale, picture shape and effect, and after a hitch (checked step by step). Before, each step took the Mac's
  frame time, so the physics changed with the frame rate.
- **60 fps is a Tweak**, off by default. On an M1 Pro, 3x is the most stable scale for it (4x dips in thick tyre smoke). It changes the game: the cars take about 3 to 6 % longer to reach 60 and 100 km/h,
  so lap times and races can come out a little different. Changed during a race, it starts with the next race.
- **120 fps is removed**: the game steps at least 1/60 s each time, so 120 pictures a second ran the game at double speed.
- **Defaults back to the original:** the car models' level of detail, its switching distances and the reflection's redraw
  pattern are the Xbox's own again. Effects start Off; Master Volume at 100 %.
- **Bloom + AO is removed** from Effects (now Off or Bloom): in the play test the ambient occlusion shaded flat
  road in hard light-and-dark bands under bridges and street lights. A saved Bloom + AO becomes Bloom.
- Removed: Vibration (no row; the runtime cannot scale the rumble yet), Draw Distance (replaced by Detail Distance), the
  Performance Overlay row (now Show FPS), Reset page.

### Technical

- **Own code.** The engine (runtime, lifter, Metal renderer and effects, Mac host, guest kernel, USB pad), the kit's overlay
  and installer, and the tools come from NFS Underground 0.2.0 (`nfsu-xbox-port` `e5b7d5d`), which are its own code. The
  game layer (`engine/src/nfsu2_*`: hooks, step lock, pause, picture, detail, movies, volumes, Options rows) was written
  clean-room from fact sheets about the game. nfsu2-sw's `recomp_manual.c`, nfsu2-ios's host and renderer,
  NFSU2Deadware's patches and the old installer and menu are gone. A structure review found no translated code.
- Lifter: NFSU1's lifter needs two new seeds on this disc beside the 289 of 0.1.x (`0x00150106`, code it gave an empty
  body; `0x00257291`, a setter after a byte table); the stub check notes one reviewed jump-table misdecode (`0x00257295`).
  19,941 functions are translated. A conditional jump reached from two compares of different widths (`cmp cl, 5` and
  `cmp edi, eax`) now reads the compare snapshot instead of a never-taken fallback; this changes 10 functions, among them
  the part-category lock (`sub_00146150`, `docs/PORTING-nfsu2.md` section 32) and a streamed-section skip test (`sub_001CB460`),
  which moves the race start by 4 game steps: a race no longer replays as in earlier 0.2.0 builds.
- Lifter: a conditional jump reached from paths that set the flags with different instructions (`sub` and `cmp`,
  `test` and `cmp`, `inc` and `add`, different carries) now reads the flags each path wrote at its end instead of a
  never-taken fallback. This changes 31 functions, among them the `HUFF` decompressor, a front-end option step and the
  SIMD float minimum and maximum; the seeded proof race and the bridge lap are
  unchanged. A jump that still has no answer is a lift-time warning.
- Step lock: every main-loop step (`sub_001890C0`) gets the title's flip interval in NTSC vblanks; flips are paced to the
  vblanks owed; more than 4 steps behind is given up (a pause, never a burst). The race starts with the rounding carry at 0.
  A step clock feeds the one race-state counter read (a collision tag) and the car sound objects' timers.
- Proof tools: `NFSU2_SEED`, `NFSU2_PAD_STEPS`, `NFSU2_STEP_LOG`, `NFSU2_STALL`, `NFSU2_PROBE`, `NFSU2_SHOTS`,
  `NFSU2_WATCH` (see `AGENTS.md`). The extras that make a race replay exactly (a random state of its own for the sound code
  and one particle emitter, a fixed race start) are on only with `NFSU2_SEED` (decided 2026-12-16).
- Picture: the title's own 16:9 is Vert-; Picture and Wide view follow `xbox_video_aspect()` every frame (projection ratio,
  2D width, HUD offset, a live re-shift of the HUD packages). Detail Distance scales the scenery size test
  (`sub_001C6900`) and divides the car LOD tables.
- Renderer: `nv2a_mtl_no_speed_blur` drops exactly the title's speed-blur composite; Every frame sets every flag of the
  reflection face schedule. Both are drawing only (step logs identical at 1x and 4x).
- Installer fixes found in the end-to-end test: the update screen's changelog scrolls, wrapped items show whole and
  **bold** shows as bold; Remove with "delete my saves" no longer leaves an empty folder; the DMG check says why when the
  DMG cannot be mounted. Space needed: 3.5 GB.
- Docs: a new README, AGENTS.md, `installer/README.md`, the research in `docs/research/`, the migration sections in
  `docs/PORTING-nfsu2.md`. The old patch folder `docs/upstream-patches/` is gone.
- Credits: none of NFSU2Deadware's or SpeedBreaker's code is left, so NFSU2Deadware's license file is removed; the README
  still thanks LeoDeadware.

## 0.1.5 (2026-11-28)

- Settings menu: the Frame Rate help now says that 120 fps needs a Resolution Scale of 2x or less.
- Installed an earlier version? Open the new installer and choose **Rebuild**: it does not ask for the disc again, and
  your saves and settings stay.

## 0.1.4 (2026-11-26)

Two renderer fixes from the Harry Potter Goblet of Fire port.

- Movies: a changed movie frame is never missed. The movie picture is now checked byte by byte (it was sampled), so the
  EA logo no longer stalls for about a quarter of a second as it fades in. Costs about 0.2 ms a frame while a movie plays.
- Full screen: each frame is laid out in the size of the picture it is drawn into, so frames drawn while the window is
  going full screen can no longer fill only the top-left part of the screen.
- Everything else as in 0.1.3. Installed an earlier version? Open the new installer and choose **Rebuild**: it does not
  ask for the disc again, and your saves and settings stay.

## 0.1.3 (2026-11-25)

Engine and tool fixes from the Harry Potter Prisoner of Azkaban and Chamber of Secrets ports. For players: the first
launch of a scene compiles its shaders about 3 times faster (fewer hitches), the renderer follows the original Xbox more
closely, and the build is checked more strictly. In a menu-to-race route on this game none of the rendering fixes changes
what you see; they matter for other titles on the same engine.

- Faster: shaders compile as MSL 3.0, so a program seen for the first time compiles about 3x faster (3 programs: 194 ms ->
  57 ms). `RECOMP_MTL_LANG=<major>.<minor>` overrides; `0` = Metal's default. The `[hitch]` log line also counts pipelines.
- Graphics, closer to the Xbox: depth is clamped per pixel (not per vertex) and pixels outside the clip range are dropped;
  the polygon offset slope follows the render scale; stencil op 0 is ZERO, not KEEP; the alpha test compares rounded 8-bit
  alpha; lighting no longer flips normals facing away; P8 textures are hashed byte by byte, so a changed palette texture is
  never missed. Each has an off switch (`RECOMP_MTL_ZCLAMP_PIXEL=0`, `RECOMP_MTL_ZCULL=0`, `RECOMP_MTL_ZSLOPE=0`,
  `RECOMP_MTL_STENCIL_ZERO=0`, `RECOMP_ATEST_ROUND=0`, `RECOMP_FF_FLIP_NORMALS=1`).
- Graphics: draws with vertex data pushed inline (immediate-mode style) now also work in fixed-function mode.
- Console info: the game is told the video standard is NTSC-M (it read 0 before); only titles that ask see it.
- Safer build: the function finder no longer counts calls from code decoded out of data as proof of a function start (no
  change on this disc: 20,634 functions). New tools `immscan.py` and `seedcheck.py` look for missed functions; on this
  disc there are none. `stubcheck.py` was rerun over every code section: 27 stubs, no real code.
- Debug: `RECOMP_GL_DUMP_SURF=<va,..>` dumps named render targets.
- Not ported: the learned stick range and texture-coordinate generation (CoS/PoA features this game does not use).
- Everything else as in 0.1.2. Installed an earlier version? Open the new installer and choose **Rebuild**: it does not ask
  for the disc again, and your saves and settings stay.

## 0.1.2 (2026-11-24)

Engine fixes from the Harry Potter Chamber of Secrets port:

- Renderer: textures with border addressing get the stage's own border colour (the fragment shader returns
  `SET_TEXTURE_BORDER_COLOR` outside [0, 1]); Metal samplers only have black or white borders.
- Controller: **LB is White, RB is Black** (they were swapped; as on the original controller and in xemu). The keyboard keeps
  Q = White, E = Black. A press shorter than one of the game's frames is still seen, and held for at least two reads.
- Runtime: the file handle table is locked (two threads opening files at once could share a slot); a read on a handle that
  was just closed ends the file instead of failing as a disc error; an event set hands the CPU to the thread it wakes, as
  on the Xbox (a lost wake-up hung CoS at a loading screen).
- Renderer: no copy of a render target that stays bound on a stage no shader reads (CoS: 24 -> 60 fps).
- Log: one `[metal]` line each for border addressing, W-buffer depth and fog-unit use.
  NFSU2 uses no W-buffer depth; its fog is linear with params 1, 1 (factor = coordinate, as drawn
  already), so the CoS fog unit is not ported.
- **The app no longer aborts when a controller disconnects.** Pads are opened and closed on the main thread only
  (sdl2-compat's pad list has no lock; the game thread re-scanned it while the main thread did, and freed it twice); the game
  thread only reads them. The button-glyph check also enumerates pads on the main thread now.
- Lifter: **272 pieces of real code were empty stubs.** A jump into code the disassembler had not marked as a function
  start (often a shared exit like `pop edi; pop esi; ret`) got an empty body: the pops never ran and the caller got its
  stack and registers back wrong. All 272 are seeded; `tools/stubcheck.py` (run by `tools/relift.sh`) fails when one is left.
- Runtime: a skipped wild indirect call at a caller-cleans-up site keeps esp right; timers signal before their DPC and
  inside the lock, and a set resets inside the lock (lost wake-ups), 256 timer slots; file reads and writes hold their handle
  (a close on another thread can no longer free it in use) and read at an offset in one `pread`/`pwrite`; a handle closes
  once; handle slots are handed out next-fit, 65536 of them; a stale Ke object shadow is dropped; the heap refuses a size
  larger than itself.

## 0.1.1 (2026-11-23)

- Lifter: x87 80-bit operands (`fld`/`fstp` of a 10-byte value) were read as 4-byte floats and not stored at all. The C
  runtime's asin/acos load π/2 that way, which in the Harry Potter Chamber of Secrets port turned the player 90° when the stick
  pointed straight along an axis. Now converted exactly (`recomp_ld_f80` / `recomp_st_f80`); 16 loads in this game.

## 0.1.0 (2026-11-19)

First release: the Xbox USA disc of *Need for Speed: Underground 2*, built on the player's Mac.

- Base: nfsu2-ios `85d2cbf` (nfsu2-sw v0.5.13 with the Apple host and Metal renderer).
- NFSU2Deadware's engine patches (render scale, 16:10 without bars, 30/60/120 fps, Metal anisotropic filtering, FXAA, mip
  chains, bloom, ambient occlusion, motion blur, pacing, car LOD, pad input without focus); not its HD textures and
  translation.
- In-game settings menu (Back + Start, F1 or Cmd+,), in the style of SpeedBreaker's: Display, Graphics, Audio, Input and
  Advanced pages, live where the engine allows (Frame Rate and Keyboard as Controller at the next start, marked "restart"),
  Reset page, Quit Game. The game gets no input while it is open.
- Everything the port is built from is in the repository (`engine/`): no download at build time.
- The app keeps everything in `~/Library/Application Support/NFS Underground 2`; logs in `logs/`.
- Installer DMG (no game code): imports the disc image, checks `default.xbe`, lifts and compiles the game with Apple's
  Command Line Tools, puts the app in Applications. macOS 15+.
