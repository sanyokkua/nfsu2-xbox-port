# Porting log: Need for Speed: Underground 2 (Xbox)

Status: 0.2.5.

Each problem of this port that still means something: its cause, the fix, the evidence and the lesson. The text describes the code of
this version. Section numbers are kept because the code, the tests and the changelog name them, so there are gaps.

- Guest addresses are those of the USA `default.xbe` (SHA-1 `428b5a70b9400f19cc5be7679db6c72a6f80a1c9`, 4,038,656 bytes, title id
  `0x4541005A`).
- The addresses and how they were found: [research/](research/). The proof for each settings row:
  [settings-audit-nfsu2.md](settings-audit-nfsu2.md).
- "The proof race" is the seeded Quick Race of [step-lock-30.md](research/step-lock-30.md), section 6. "Identical" means: every field
  before `|` of every line of the step log is equal (all 16 cars, the clocks, the random state), except the host's frame time (`in=`).
- Measured on a MacBook Pro with an M1 Pro. Every run used a throwaway `HOME` and a copy of the game files.

## The code

- `engine/`, `overlay/`, `installer/`, `mac/`, `tools/`, `tests/` and `games/common/` are the porting kit's shared code. `kit.lock` names
  the kit commit and `tools/kit_check.py` compares every file.
- `games/nfsu2/` is this port's own: `hooks.c` (wrappers around the game's functions), `steplock.c` (the clock), `host.c` (pause),
  `logic.c` (pure decisions, unit-tested), `options_game.c` (the game's own Options rows), `options.cpp` (the settings table),
  `seed_functions.json` (function starts the disassembler does not find), `installer/` (the update of an older install).
- The engine's variables are `RECOMP_*`, the game's own are `NFSU2_*`.

Four rules for proofs:

- A picture comparison of two free runs says nothing: two runs of one build differ by 20 to 45 % of the pixels. Compare pictures at the
  same race step of a seeded race, and compare one build with itself first.
- `RECOMP_FB_DUMP` reads the console's memory and is black here, because Metal draws elsewhere. Use `RECOMP_GL_DUMP=<prefix>,<every n>`.
- A check behind a pipe hides its result (`publish_check.sh | tail`). Run checks unpiped.
- `env -i PATH=/usr/bin:/bin` has no `/usr/sbin`: `sysctl` is missing there and the number of compile jobs is empty.

## 7. Lifter: x87 80-bit operands

**Cause.** `fld xword ptr [m80]` was translated as a 4-byte float and `fstp m80` as nothing. The C runtime loads pi/2 that way in asin and
acos, so results for |x| = 1 were near 0.

**Fix.** The lifter emits exact 80-bit loads and stores (`recomp_ld_f80`, `recomp_st_f80` in `recomp_types.h`), with a unit test. This
game has 16 such loads and no store.

## 8. Controller presses and buttons

- LB is the Xbox's White button and RB its Black button; the keyboard follows (Q, E).
- A short press between two reads of the game was lost. Presses are latched and held for two reads (`RECOMP_PAD_LATCH=0` off,
  `RECOMP_PAD_MIN_READS`). `RECOMP_PAD_SCRIPT` does not go through this latch, so scripted runs do not test it.
- Controllers are opened and closed on the main thread only, and the game thread reads them under a lock. `RECOMP_PAD_HOTPLUG_TEST=<ms>`
  attaches and removes a virtual pad that often: 3,586 changes in 120 s without a fault.

## 9. Stub check

**Cause.** The lifter gives every jump or call target it did not detect an empty body. When such a target is real code, the game skips
it: a missing function end can hang the game.

**Fix.** `tools/stubcheck.py` classes every stub after a full lift. An instruction start in real code must be seeded in
`games/nfsu2/seed_functions.json`; the middle of an instruction, data and padding are harmless. Most of the 294 seeds are loop heads and
branch targets that the disassembler had cut off, 23 are function ends.

**State.** 19,839 functions, 5 stubs, 0 real code: three lie in the byte table at `0x00257295` to `0x0025729D`, which was read as code,
and two are data. `tools/switchaudit.py` finds 471 jump tables and none too short; two (`sub_000C5D40`, `sub_001EFF90`) are whole only through the
dispatch table, because one arm is a function of its own.

Two more search tools, `tools/immscan.py` and `tools/seedcheck.py`, found three constants that look like code addresses (`0x4C25D`,
`0x10C2C9`, `0x119144`). All three are false: two are parts of other instructions and one is a plain number.

## 10. Region answer

The kernel answers the video region (`XC_FACTORY_AV_REGION`) with NTSC-M (`0x00400100`). That is right for the USA disc, the only one
supported.

## 11. Shader language

The renderer compiles for Metal Shading Language 3.0 (`RECOMP_MTL_LANG` overrides it). The first shaders took 57 ms in 3.0 against 194 ms with the
system's newest version, and the pictures are the same.

## 12. What the game does not use

Counted over the boot, the menus and a race: every draw uses a vertex program. There is no fixed-function batch, no texture generation, no
point or line batch, no PROJECT3D or bump stage, no signed texture channel, no border addressing, no 8-bit palette texture, no W-buffer and no polygon offset.
The shared renderer handles these, but this game cannot test them.

**Known gap.** The road's vertex program writes its fog value to `oFog.w`, and the renderer reads `oFog.x`, so the fog factor is 0 there.
xemu takes the most significant component written. Reading `.w` changed the road only slightly at the steps compared. A fix needs a check
of every scene.

## 15. Movie frames stood still in a fade

**Cause.** The movies are textures written by the CPU, 640x480. The renderer looked for changes with a sampled hash, which missed 9 of 1,700
changes, 8 of them in a row on the EA logo's fade (about 0.25 s).

**Fix.** Linear textures and 8-bit palette textures are hashed in full. That costs 0.21 ms per movie frame.

## 17. Motion blur and car reflections

**The game's speed blur.** One draw per frame lays a 320x240 zoom-blurred copy of the street over the race picture, before the HUD, with the
blend colour as weight. It starts near 58 mph with a weight of 1/255 and grows to 31/255 at 75 to 90 mph, so it is faint. Weights of
165/255 occur for a few frames of the race's opening. **Motion Blur Off** drops exactly this draw (`speed_blur_composite` in the
renderer): a target at least 640 wide, a 320x240 source, a constant-alpha blend. The game's other uses of its 320x240 targets do not match.
`RECOMP_MTL_BLUR_LOG=1` logs it. In the runs looked at, the copy was the target `0x82F50480`, drawn into `0x83408000` and `0x83664000`. `0x82F9B500` looks alike
but is another effect: it is added every frame at any speed.

**Car reflections.** The game keeps a table of 4 rows with 6 flags (`0x39CE20`; the row is `[0x3EA5E8] mod [0x39CE18]`) and redraws the cube
faces whose flag is set: three faces every frame, the other three every second frame. A face that is not redrawn keeps its last picture, as
on the Xbox. **Every frame** sets all flags; the disc's rows come back with Off and On. Cube faces copied per frame: 5.06 with On, 6.88 with Every frame.

Both only draw: the proof race is identical On against Off and On against Every frame, at 1x and 4x, over about 4,500 race steps.

| Choice, GPU time per frame | 1x | 4x |
|---|---|---|
| Defaults (Blur On, Reflections On) | 3.79 ms | 14.25 ms |
| Motion Blur Off | 3.77 ms | 14.01 ms |
| Car Reflections Every frame | 3.95 ms | 14.35 ms |

Not known: the game's exact rule from speed to weight, and how the blur looks on an Xbox.

## 18. Hooks where a plain translation does not work

- The C runtime's `memmove`, linked twice (`sub_002A7EE0`, `sub_002A9450`): it jumps through a table by a register value. Native `memmove`.
- The fence wait of the graphics library (`sub_002E8F20`): the wait goes to the runtime's command executor.
- The vblank and graphics interrupt handlers (`sub_002F1D80`, `sub_002F22F0`): they run at a raised interrupt level, so they never
  interleave, as on the Xbox. The second also gives the step lock the interval of each flip.
- The gamma table (`sub_002F0D10`) goes to the renderer. This game loads an identity table, so Gamma Original is the plain picture.
- The end of a frame (`sub_002EB7F0`, the library's public Swap, called from six places): the picture shape travels with its frame.
- The sound command post (`sub_0032EB65`) and the sound channel reset (`sub_0033518D`): the hardware's answer comes from the runtime.
- The stream reader (`sub_00072F90`): another thread writes the pending bytes and the descriptor pointer. The reader can see the bytes before
  the pointer and crash. The hook answers "nothing to read now" until the pointer is usable (`nfsu2_stream_desc_usable`, unit-tested). The
  pointer alone decides.

## 19. Game clock: Xbox step lock

**Cause.** The main loop `sub_0018A8C0` measures the last frame with the CPU counter and gives it to the step `sub_001890C0`. The step works in
1/3600 s, with a carry, a floor of 1/60 s (1/30 s in camera sequences) and a cap of 50 ms. So the physics followed the Mac: different in
every run and with every slow frame. On the Xbox a race flips every second NTSC vblank: 1001/30000 s, which gives 120 or 121 ticks.

**Fix** (`steplock.c`; rules in `logic.c`, `nfsu2_lock_*`):

- Each main-loop step gets the game's own flip interval in NTSC vblanks: two in a race, one in the front end. The game's code computes ticks, carry
  and clocks. Entering a race sets the carry and the 60 Hz remainder to 0, so each race starts in the same phase.
- A late picture goes out at the next vblank. More than 4 steps behind is given up and logged: the game pauses there, it never runs a burst.
- Two readings of the CPU counter that feed the race's state read a step clock instead ([step-lock-30.md](research/step-lock-30.md),
  section 3).
- **Frame Rate 60** (`NFSU2_FPS60=1`): one vblank per step, exactly 60 ticks; two during the race intro, or it would play at double speed. A change
  during a race starts with the next one.
- **120 is not offered.** With the floor of 1/60 s, 120 steps a second run the game at twice its speed
  ([step-lock-60.md](research/step-lock-60.md), section 3).

**Evidence.** In 23,459 race steps of five runs the ticks equal the replayed Xbox sequence. From race step 300 on: 30.000 steps a second, no flip late or dropped.
The simulation runs at 1.0039 times real time on the Mac's 60.00 Hz vblank (Xbox, 59.94 Hz: 1.0029 times). At 60 a car takes about 3 to 6 %
longer to reach 100 and 60 km/h, and the race differs completely after the first contact.

Not proven: that an Xbox never misses a vblank in a race; a straight-line test of 60 against 30 without traffic.

## 20. Determinism

**Cause.** With equal ticks two runs still differed. The game draws opponents and grid from a random state that it seeds once at boot
from the CPU counter; the race load waits a number of steps that depends on the host; the sound code and one particle emitter draw from
the same random state on their own time.

**Tool.** `NFSU2_SEED=<hex>`, for proof runs only: it sets the random state when the opponents are picked (`sub_0014AED0`) and at the race setup
(`sub_001FA720`), sets the clocks there to fixed values, waits `NFSU2_LOAD_WAIT` ms (3000) once, and gives sound and that emitter a random state of their own
(`NFSU2_SOUND_RNG`). Players always run the game's own code.

| Pair | Race steps compared | Result |
|---|---|---|
| two runs, 30 | 7,553 | identical |
| with a host stall of 250 ms (`NFSU2_STALL`) | 7,552 | identical |
| with a host stall of 3 s | 4,550 | identical |
| 1x against 4x | 7,552 | identical |
| quiet Mac against 10 and 20 busy processes | 4,631 and 4,643 | identical |
| two runs, 60 | 15,080 | identical |

Other tools: `NFSU2_STEP_LOG`, `NFSU2_PAD_STEPS`, `NFSU2_SHOTS`, `NFSU2_PAD_RECORD` and `NFSU2_PAD_REPLAY` (each row of a recording is checked; a bad
row turns the replay off with a message), `NFSU2_PAUSE_TEST`, `NFSU2_PROBE`, `NFSU2_WATCH`, `NFSU2_FLIP_STATS`, `NFSU2_MEMDUMP`.

Not proven: why the emitter's number of draws depends on the host; other tracks, modes and weather.

## 21. The settings menu pauses a race

**Facts.** The game has no timer that reads 0 before the green light. The world clock `[0x3A4C74]` counts from the race's load and stops in the
game's pause menu. While the scripted camera runs (words at `0x38DBB0`, from the intro to about 3 s after the green light), the fly-by ignores Start and the
countdown takes it.

**Fix** (`host.c`; decision `nfsu2_pause_read` in `logic.c`). After the game's controller read, once per step: when the flow is 6 (racing), the
world clock moves and the menu was opened, Start is added to the controller state. The game opens its own pause menu, which stops the world. When a press during the
scripted camera is not taken, it is sent again while the menu stays open.

**Evidence.** Opened at race step 8,400, the cars and the random state did not change for 80 s. Opened at step 270 (countdown): paused at
once. Opened at step 40 (fly-by): five presses ignored, the sixth taken at step 276. A pause through the menu is exact: against a pause by the controller the
step logs are identical over 2,224 race steps at 30 and 3,852 at 60.

Not tested: the results screen, split screen, drag and drift starts, a menu opened on the loading screen.

## 22. Aspect Ratio and Wide view

**Facts.** The game has a widescreen mode of its own, read once when the graphics device is made: vertical ratio 0.5625 instead of 0.75,
2D drawn 853 wide and squeezed into 640, HUD side objects moved out by 106.67. This 16:9 keeps the 4:3 width of the view and shows less above and below.
Addresses: [world-facts.md](research/world-facts.md), R7.

**Fix** (`picture_frame` in `hooks.c`, every frame, from the shape that travels with the frame):

- 4:3 and 16:9 (the default) are the game's own. Screen, between them, uses the game's rules with the numbers of that shape.
- **Wide view** has two choices: **Game's own** (the default) and **Hor+**, which keeps the 4:3 height of the view and widens it. The camera's angle word is
  widened only for the horizontal read and put back before the vertical one. The focal length that picks the car models reads the original word.
- **HUD after a change of shape.** The game moves a HUD package only while its widescreen byte `[0x406CD4]` is set, so a race begun at 4:3 kept its HUD in
  the middle. The byte is now always 1: every package passes `sub_0013A3C0`, which only remembers it at 4:3. When the shape changes, each loaded
  package is moved by the difference.
- **HUD position.** On a wide picture the side objects stand 40 units (of 480) farther out than the game's own: 146.67 at 16:9, 104.00 at 16:10,
  91.28 at 1.547. 4:3 keeps the Xbox's layout (`nfsu2_hud_edge_shift`, unit-tested).

**Evidence.** The projection words at 4:3 equal those of a device made 4:3, bit for bit. Under Game's own the proof race is identical at every shape.
Under Hor+ the game also moves traffic it can now see: replays of one drive at two shapes part after 2,500 to 4,500 race steps, first in the last bits of
one traffic car.

Not proven: Screen at shapes other than 1.547, split screen, cut scenes and the picture's edges under Hor+.

## 23. Detail Distance

**Cause.** The game swaps scenery and cars to simpler models by their size in 640-wide pixels. At a Mac's resolution the swaps show close to the camera.

**Fix** (`hooks.c`). The result of `sub_001C6900`, the size of a scenery object, is multiplied by the factor; its only caller is the drawer. The nine
values of the cars' distance tables (`0x35EBA4`, `0x35EBB4`, `0x35EBC4`) are divided by it. The tables are checked first, and Original
writes them back bit for bit.

**Evidence.** Identical over 4,775 race steps at Original, 4x and 8x. At race step 4,000 a taxi 40 m ahead is the coarse model at Original and the
detailed one at 4x and 8x. No measurable cost. In 14 pictures of another race at most 0.14 % of the pixels differ, mostly on cars, so the effect is small.

Not proven: where the scenery size's scale (`[object+0x80]`) is written.

## 25. Movies and the hold-A skip

**Facts.** The intro movies are VP6 files that the game decodes itself: 2.8 to 9.9 ms a frame on an M1 Pro, about 30 frames a second, colours right. No
replacement decoder is needed. A movie is on the screen while `[0x3FBBF4]` is not 0 and `[0x3FBBFC]` is 1. For a file it cannot play, the game sends the front end the message
`0xC3960EB9`, which ends the movie screen.

**Behaviour.** Holding **A** (Cross) for 1.5 s on any controller, or its key, ends the movie through that same message, once per movie. `NFSU2_SKIP=0` turns
it off. The public notice (`PSA.vp6`) and the Career's first story movie (`scene01.vp6`) end on a single press of A by the game's own rule. There is no progress bar. The hold counts anew
from each movie's first frame, so A held down skips one movie after the other.

## 26. Volumes kept between runs

**Cause.** The game's six volume levels live only in a profile, so each start without one reset them.

**Fix.** The levels (block `0x406CE8`: speech, menu music, game music, effects, engine, tires) are saved in `nfsu2x_options.txt` as `volume_*` when a
slider changes. They are handed back once at start through the game's own `sub_00076A70`. After a restart the menu music shows 80 % as saved.

Not proven: the hand-over when a saved profile is loaded.

## 27. Rows in the game's Options > Video

After `sub_000CE8D0` builds the screen, three rows are added the way the game builds its Gameplay rows: Resolution Scale, Aspect Ratio and Car Reflections.
Their text comes from the game's own lookup (`sub_001105C0`), which answers the port's text numbers. The rows keep the method table of the
Speedometer Units row (`0x34EFD0`) and are told apart by their address, kept until the row's destructor runs. Each row changes the same value as the settings menu,
in both directions. The colour calibration panel is hidden.

## 28. Installer and update

- The DMG holds no game code: the installer copies the disc's files, translates `default.xbe`, compiles it and puts the finished app in place last.
  `tests/dmg_no_game_code.sh` checks each DMG for the disc's file names and hashes, pieces of the program and translated code. It fails on purpose-made bad
  DMGs. It ignores disc files under 64 bytes, because every empty file has the same hash.
- The disc is recognised by the title id and the digests of the program's 14 sections (`mac/xbe_check.py`).
- **Update.** Rebuild finds an existing install, keeps saves and settings and does not ask for the disc. From 0.1.x it copies `game/UDATA` and `TDATA` to
  `saves/xboxrecomp/`, never over an existing file. `games/nfsu2/installer/migrate_settings.py` renames the setting keys and volume lines, drops the choices that are gone
  and keeps the old file as `settings-before-0.2.4.ini`; it can run twice.
- While the game runs, install, Rebuild and Remove are refused. The last step cannot be stopped, so an app is never left without its settings.
- When the translation's register headers are not the installer's own, Rebuild translates again.

| Case, without a window, throwaway `HOME` | Result |
|---|---|
| Install, then make a profile | the next start loads the profile |
| Stop after the copy and at the start of the compile | only empty folders and the log stay |
| Another game's disc | refused |
| Rebuild; update from an earlier version | saves and settings byte-identical, or under today's names; the profile loads |
| Remove, saves kept | app and game files gone; saves, settings and the player's own files stay |
| Remove with saves | nothing of the game is left |

Install times: 221 to 258 s on a quiet Mac, 432 to 778 s with other work running. Not driven by a script: Stop in the middle of
the compile, a whole install by clicks in the window, a profile of 0.1.5 loaded in the game.

## 30. The race start moves with load timing

**30.1 Straight light edges on the road** are the game's own data. The road's street light is baked into the vertex colours of large
triangles: bright values under the lamps, dark ones under the bridges. Inputs, textures and samplers of these draws were checked one by one, and no setting draws the
edges. Motion Blur On softens them at speed. Whether an Xbox shows them the same way is not proven. A second cause of bands, ambient occlusion, is section 33.
The headlight is a 128x64 picture (`0x024DA080`) times a vertex light, cut hard at the projector's depth, and then comes the 320x240 reflection. The cut falls where the
picture is black, so the headlight draws no visible hard edge.

**30.2** The pause through the settings menu is exact: see section 21.

**30.3 The start.** The game clock at race step 0 differs between runs by 67 or 134 units (1/4000 s), one or two steps of the front end. Cause: load stage 6 waits
for the streamer's "done" call (`sub_001CB6B0`), which can come a step later. With the same start the races are identical; with another one, a traffic
car differs from about step 27 to 201 on. Holding this one call back by a step reproduces it exactly. For a player it means that two equal
drives can meet different traffic; physics and controls are untouched. Compare the clock at race step 0 before you compare two logs.

## 32. A locked shop category opened: a lifter flag join

**Seen.** In a Career, the shop category Spinners opened although it should be locked: an empty row named `HATCHBACK02 TI` and a car without tyres.

**Cause.** `sub_00146150` counts the unlocked parts of a category. Two paths meet at the `jne` at `0x001461F9`: one compared 8 bits, the other 32. The
lifter could not merge compares of different widths, so the jump was never taken and every part counted.

**Fix.** Each path into such a join keeps its own operands, or writes the flags it set into variables that the join's readers use (`translator.py`, `lifter.py`). A reader
that still has no answer stays on a fallback, and the lift prints `WARNING flag join`. Tests: `test_flag_join.py`, and `test_flag_join_runtime.py`, which runs
the translated joins against a model of the x86 flags.

**Effect.** 41 functions changed; 23 of them are data read as code. The ones with a known job:

| Function | What it does |
|---|---|
| `sub_00146150` | the lock of a part category. For slot `0x1D` (spinners) it keeps parts whose attribute `0xCE7D8DB5` is the car's type and whose attribute `0xEBB03E66` is the hash of `SPINNER` (`0xC8D1A75E`) |
| `sub_00052820` | a step in a front-end option that skips values by a mode |
| `sub_0017D350` | the `HUFF` decompressor |
| `sub_002D6F30`, `sub_002D72F0` | minimum and maximum of a list of floats |
| `sub_001CB460` | walks the streamed track sections (list `+0x29C`, count `+0x298`); in the modes 1 and 3 of `+0x168` it skips the letters X and Y and the numbers 2400, 2500 and 2600 |

`sub_001CB460` now skips these sections, as the x86 code does, so the race starts 4 steps earlier; whether an
Xbox starts at the same clock is not proven. The lift still prints such warnings, most of them for data read as
code (`XON_RD`) and for entries that are only aliases.

**Lesson.** A never-taken jump looks like a rule of the game. Look at the lift's warnings and at the disc's code before you call it one.

## 33. No ambient occlusion: hard bands on the road

**Seen.** With an ambient occlusion pass the road under bridges and lamps showed hard light and dark bands. Bloom alone did not.

**Cause.** The pass was the renderer's, not the game's. It turns stored depth into distance with a guessed range and predicts the surface around each pixel. On a long flat
road that prediction is not exact, so clean road counts as hidden. A prediction in stored depth did not remove the bands either.

**Fix.** Bloom is Off or On, and the row always sets `RECOMP_AO=0`. The renderer keeps the pass for tests (`RECOMP_AO=1`,
`RECOMP_POST_DEBUG`).

## 35. Shared fixes that change this game

- **Xbox Live account.** Choosing Create New Account asks the console for its dashboard (page 7). The game has stopped its threads and freed its
  memory by then, as before a reboot. Going back to the title ends in wild calls, so this port ends the app there (`RECOMP_DASHBOARD_LAUNCH=exit` in
  `game.c`). The other Xbox Live screens open and close.
- **Sound mix.** This game mixes into the front, centre and rear bins. The bass bin is silent and the reverb send is dropped, so nothing is lost. The output
  limiter works only above 80 % of full scale. Over 150 s of the proof race the peak was -5.3 dBFS and no sample was above 0.8.
- **Padding read as code.** About 100 pieces of padding before jump tables were read as functions. A search of the program for each address that went
  found one real use: the C runtime's sinh descriptor names `0x2D85C4`, which is a seed now. `0x271472` and `0x30684A`, used on the Xbox Live screens, are seeds too.

## 36. Backport from the HP1 port (2026-12-21, 0.2.3)

Shared engine fixes and what they mean for this game:

- **Lifter:** narrow multiply and divide, shift counts, the flags after a shift by zero. This game has 674 divide sites, none of them narrow. A divide fault is
  logged as `[DIV]`; no run logged one.
- **Registers in one block per thread** (`recomp_cpu.h`): a translated function takes its address once. The thread look-ups fell from 135,947 to 26,001.
  The lift is made again when its copy of this header is not the engine's.
- **Stalls:** interrupts from the USB controller run their follow-up at once, not at the next vblank, and an event waits for the thread it woke. Both paths
  could cost 150 ms in another game.
- `RECOMP_HITCH_PROF=<file>` samples every thread while a flip is late; `tools/hitch_report.py` reads the file.
- **Pictures** at the same race step can differ by a traffic light's phase, crowd poses or a glow behind the HUD, also between two runs of one build.

Open, in shared code: the walk that finds live flags is recursive, so a function with over 1,000 flag-keeping branches in a row would stop the
lift. This game has none.

## 37. Settings menu: pointer and first scale step

- **Pointer.** SDL hides the pointer only at the next mouse event, so a still pointer could stay over the game. The host also asks macOS to hide it until the mouse
  moves, only over the game's content. `sdl2_key_test` checks the order of the calls.
- **Resolution Scale.** The game draws at 480 lines. Square Pixels widen the picture to its shape, so 1x is 853x480 at 16:9 and 640x480 at 4:3. A frame at 5x is 4267x2400.
  Until the player chooses a step, each start takes the smallest one that reaches the display's lines, at most 6x (`GAME_SCALE_SMOOTH_MAX`
  in `games/nfsu2/game.cmake`), and 4x when the display is not known. The step is worked out once per run, so the menu and the game always agree.
  The measurements behind the cap:
  [settings audit](settings-audit-nfsu2.md#resolution-scale-cap).

Not tested: two displays of different shape. The first step is read from the display macOS names before the window exists.

## 38. Settings file, proof under load

- `settings.ini` holds only rows that differ from their default, so a later default reaches the player. A row set back to its default leaves the file. The game's own
  rows are in `nfsu2x_options.txt`; `scale=` is written only once the player chose a step or used Reset to default.
- **Sound and randomness.** The game draws random numbers when sounds end, so a busy Mac could change a proof race. In seeded runs the sound code has its own random state,
  and the race stays identical under load (table in section 20). No lock between sound and picture is needed.

## Performance

M1 Pro, built-in display, 1280x720 or 1280x960 window, AC power, a quiet Mac, the first race with an empty shader cache. Race part only, median of three
runs. "Xbox picture" is 4:3 at 1x without added effects. The scale rows change only the scale.

| Setting | fps | frame time p50 / p99, ms | GPU p50 / p99, ms | late flips / vblanks given up | memory, whole game |
|---|---|---|---|---|---|
| Xbox picture | 30.00 | 33.33 / 33.77 | 2.4 / 3.4 | 0 / 0 | 347 MB |
| Frame Rate 60, 1x | 60.00 after the intro | 16.67 / 17.0-17.8 | 2.6 / 3.6 | 0 / 0 | 350 MB |
| 2x | 30.00 | 33.34 / 34.12 | 4.2 / 6.65 | 0 / 0 | 380 MB |
| 3x | 30.00 | 33.33 / 34.08 | 7.5 / 11.55 | 0 / 0 | 435 MB |
| 4x | 30.00 | 33.33 / 34.08 | 10.8 / 15.9 | 0 / 0 | 520-540 MB |
| 6x | 29.99 | 33.34 / 34.36 | 13.4 / 15.8 | 23 / 0 | 780-820 MB |
| 8x | 29.43 | 33.34 / 63.2 | 21.7 / 27.75 | 43 / 68 | 1,198 MB |

At 8x the Mac misses vblanks and the step lock gives them up, so the game runs about 2 % slower. The intro of a race at 60 runs at 30 by the game's own
rule. GPU times vary by 2 to 3 ms between runs of one setting; Bloom and Detail Distance cost less than that.

Frame Rate 60, full screen, by the frame counter in play: 3x stays at 60; 4x fell to about 30 for a moment in thick tyre smoke; 5x and 7x fell below 60 more often.

**First race on a new Mac.** A shader is compiled when it is first needed, which can hold single frames: 4 frames over 40 ms in 40 s, the longest 213 ms. From the second
start on they are prepared before the game begins, and no frame was over 34 ms.

Not measured: other Macs, external displays.

## 39. The game could stand still for ever in a movie

**Cause: two locks in crossed order, in the game's own code.** The main thread holds the streaming lock (`0x42876C`, taken in `sub_00186D00`) and wants the
lock of a file queue. The file thread holds that queue's lock in `sub_002535AC` ("call me back when the operation is done").
When the operation is done already, it runs the callback at once, and
`sub_00183B70` wants the streaming lock. Each waits for the other. Seen once in 144 starts, before `FMVOpening`, in both threads' stacks.

**Fix.** The hook `sub_002535AC` takes the streaming lock first for streaming's two callbacks (`0x185A10`, `0x183B70`). The lock is recursive, the game runs these callbacks
without a lock everywhere else, and nothing in there waits for the disc.

| Starts with the file thread held at that place | Stopped |
|---|---|
| without the hook | 5 of 72, with the same pair of locks |
| with the hook | 0 of 48 |

**The voice report, in the shared sound code.** The mixer could report a voice as finished that the game had just switched on. NFS Underground stopped in a movie
for that reason. The kit's fix is in this port too; here the fault never showed.

**Not explained:** one stop in the first movie (`ealogo`), without voice events in its log. It was not seen again in 92 starts with both fixes, 32 of them with a 20 s
pause in that movie.

## 40. Equal races, slightly different pictures

Pictures at the same race step can differ on the cars between two runs of one build. The game draws only some sides of the reflection in each frame, and the number of
frames before the race varies. With all sides drawn in every frame (Car Reflections: Every frame) 6 pictures in 2 runs had no differing pixel. Use that choice for picture
comparisons.
