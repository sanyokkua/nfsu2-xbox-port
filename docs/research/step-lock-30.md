# NFSU2 (Xbox): the game clock and the Xbox step lock (research R1-R2, R3 groundwork)

Branch `wip/research-clock`, 2026-12-15. Marks: **[code]** read in the XBE's disassembly (capstone) or the lifted C;
**[log]** seen in a run log here; **[sim]** the title's arithmetic replayed in Python with float32 rounding at its
stores; **[inferred]** concluded, not proven. Guest addresses are those of the NTSC-U `default.xbe`. No frame-time
claims: every run was on a shared, loaded machine.

**Goal** (the owner): the Xbox's game speed and physics first, frame rate last; never interpolated frames; the default
runs at the Xbox's own rate exactly, so a race replays bit-identically at any host setting; 60 (and 120) fps only as
Tweaks marked "changes game", with the physics difference measured.

**Outcome:** the clock chain is known and the lock gives every race step exactly the Xbox's tick sequence. With the
proof setup of section 5 (`NFSU2_SEED`), two runs of a Quick Race are **bit-identical over 7,554 race steps** (all 16
cars, the random state, the clocks: more than a lap for every racer), also with a 250 ms host stall and at resolution
scale 4x against 1x (section 6). Two inputs had to be taken off the host: the sound code's (and one render
emitter's) draws on the game's random state, and the race-load length.

## 1. The clock chain [code]

| Guest | What |
|---|---|
| `sub_0018A8C0` | **The main loop, for the front end and races alike** (called from `sub_0018A450`, from the entry thread). One iteration per presented frame. `dt = sub_0004ADD0(t_prev, sub_0004ADA0()) x float[0x3409B8]` (ms x 0.001) at `0x18A9D3`, then `sub_001890C0(dt)` at `0x18A9EB`; `t_prev` is re-read right after the step (`0x18A9F3`). So `dt` is the CPU-counter time of the whole previous iteration (world, render, Present and its wait). |
| `sub_0018A6A0` | **Not the front end's loop**: a loading ticker, called from wait loops during loads (`sub_0002A130`, `sub_00049840`, `sub_00137740`, `sub_0018AC60`, `sub_0018B090`, `sub_0018B220`, `sub_001D2780`, `sub_001D8D30`). It reads the title's vblank count `[0x4289AC]`; when 2 or more vblanks passed since its last step (`[0x42A360]`), it steps with `dt = min(n, 4) x unit` and runs a reduced update. In the runs it stepped only in flows 4/5 (loading) [log]. |
| `sub_0004ADA0` | the title's counter: `rdtsc` (through `0x21ADCB`, the XDK's `QueryPerformanceCounter`) shifted right by `[0x3E434C]`, low 32 bits. The shift `[0x3E434C]` (5 in the runs) and `float[0x3E3EB0]` (ms per raw count) are set at boot. `sub_0004ADD0(a, b)` = `max(0, b - a) x 2^shift x [0x3E3EB0]` ms. |
| `sub_001890C0(dt)` | the step (cdecl, `dt` seconds at `[esp+4]`). Unless `[0x428948]` (playback of a recorded step stream): `t = carry [0x4289BC] + dt`; `t = max(t, floor)`, `t = min(t, cap x unit)`; stored as float; `ticks = (int)(float)(t x 3600 + 0.5)` -> `[0x4289B4]`; `q = (int)(float)(ticks x float(1/3600) x 4000 + 0.5)`; `carry = t - q x float(0.00025)` -> `[0x4289BC]`; `[0x428A0C] = ticks x float(1/3600)` (the step in seconds the world reads). With `[0x42894C]` set the ticks are also recorded. |
| `[0x3A4C50]` | the video-standard flag (title value 2): **non-zero = NTSC**: unit `float[0x343EFC]` = 1/60 s and floor `float[0x428EE8]`; **zero = PAL**: unit and floor `float[0x341750]` = 0.02 s. (The fact sheet had the two units the other way round.) Set by `sub_00180A80`. |
| `float[0x428EE8]` | the step floor: 1/60 s (`sub_00180AC0`, `sub_002E3560` copy `[0x3A4C60]`); **1/30 s while a scripted camera sequence plays**: `sub_00044FC0` (the NIS start, table `0x38DC18`) and `sub_001EF3F0` (a race-world setup under some flags) call `sub_00180AA0(30.0)`. In a Quick Race the floor was 1/30 for race steps 0-179 (the race intro) and 1/60 after [log]. |
| `float[0x3A4C64]` | the cap, 3.0 units (50 ms NTSC); read only by `sub_001890C0`. |
| `sub_00184150` | after the world update: `[0x4289B8] += step`; `n = (int)(acc x 60)`, `acc -= n/60`, `n = max(n, 1)`: `[0x3A4C58] += n` (a 60 Hz counter, at least 1 a step), `[0x3A4C5C] = n`; `[0x428A20] += (int)(step x 4000 + 0.5)` (**the game clock, 1/4000 s**); `[0x4289C0]++` (step count). |
| `sub_00098E20` | the title's vblank callback: `[0x4289AC]++`, `[0x4289B0]` = counter. |
| `[0x428E34]` | game flow: 3 front end, 4 and 5 loading a race, 6 racing (`sub_00182200`), 7 leaving it. |

So NFSU2 runs one variable step per presented frame, from the CPU counter, in the front end and in races. Unlike
NFSU1 there is no 1.0167 factor: the carry ties the 1/4000 s game clock to `dt` exactly, and the ticks are rounded
around it.

## 2. The Xbox reference

- The title asks D3D for a flip interval of 2 vblanks in a race and 1 in the front end [log: `title's flip interval
  1 -> 2` when flow 4 begins; the Present NOP method's interval field, as in NFSU1]. On an NTSC Xbox that never misses a
  vblank a race iteration is 2 x 1001/60000 s = **1001/30000 s** (33.367 ms), a front-end iteration 1001/60000 s
  [inferred: the console keeps up; not measurable here].
- The title's arithmetic replayed with that constant `dt` (float `0x3D08AB7C`) and the carry at 0 [sim]:

  | `dt` handed to `sub_001890C0` | ticks per step | sim time per step (mean) | game clock per step |
  |---|---|---|---|
  | **1001/30000 s (Xbox race, 2 NTSC vblanks)** | `120 121 120 120 121 120 121 120 121 120 121 120 ...` (120: 53.3 %, 121: 46.7 %) | 120.4666 ticks = 33.463 ms | 133.4666 / 4000 s = `dt` exactly |
  | 1/30 s (2 vblanks of a 60.00 Hz display) | `120 120 121` repeating | 120.3333 ticks | 133.3333 / 4000 s |
  | 1001/60000 s (Xbox front end) | 60 always (the floor binds every other step) | 60 ticks | 67 / 4000 s |
  | the race intro, floor 1/30, `dt` 1001/30000 | the same sequence as without the floor (the floor never binds) | | |

  The jitter of a real console's counter changes a tick only where `t x 3600` sits near a .5 boundary; the carry
  absorbs the rest [inferred].
- Speed against wall time on the Xbox (29.97 steps a second): the game clock `[0x428A20]` runs at **1.0000 x** wall time,
  the sum of the steps (what the physics integrates) at **1.0029 x** (120.4666 ticks vs the 120.12 a step lasts).
- On the Mac the runtime's vblank is 60.00 Hz, so a locked race makes 30.00 steps a second: game clock 1.0010 x, sim
  1.0039 x (0.1 % faster than an Xbox, the same as NFSU1) [log: section 6].

## 3. Every reader of wall time or counters in a race

Sources of time in the XBE [code]: `rdtsc` in `0x21ADCB` (XDK `QueryPerformanceCounter`, used by `sub_0004ADA0`,
`sub_0004D8A0`, `sub_0004F0F0` and three library functions) and other `rdtsc` sites in libraries
(`sub_0013E830`, `0x223E80`, `0x22D470`-`0x22E3B0`, `0x2630C5`, `0x2E60DA`/`0x2E6113`, `0x2F1B70` in D3D); `KeTickCount` (through
`GetTickCount`, `sub_002B1EA0`, and in XNET); `KeQuerySystemTime` (CRT, DSOUND, XNET, XPP); `KeQueryInterruptTime`
(two thread functions at `0x2B1A22`, `0x2B1C0A`); `KeQueryPerformanceCounter` (XNET only); the title's vblank count
`[0x4289AC]`.

`NFSU2_PROBE=1` wraps the readers (`sub_0004ADA0` counter, `sub_0004D8A0` ms since a stamp, `sub_0004F0F0` profiling,
`sub_002B1EA0` GetTickCount, `sub_001842F0` seconds from the vblank count) and the random draws, and prints each call
site (return address / its caller's) the first time it runs in a race or a race load, with the thread. Reached in a
Quick Race (run `d1`, 7637 race steps) [log], classified from the code [code; a read-only sub-agent pass, checked
here at the main points]:

| Reader (return address) | Function | What the value does | Feeds race state | Step clock |
|---|---|---|---|---|
| `0x1BA1C7` | `sub_001BA170` (a support-point search of a collision shape; one of five shape handlers of `sub_001BD850`) | `tag = rand(0xFFFF)` (draw at `0x1BA1BB`) `+ counter`, low 16 bits: a visit tag written into hull vertices (`word [v+0xE]`); a vertex whose old tag equals the new one is not evaluated again | **yes**, rarely (a tag collision, about 1 in 65536 per vertex, changes the support point); the same pattern as NFSU1's `0x7733C` | **yes** |
| `0x18A8D4`, `0x18A8EB`, `0x18A9D8`, `0x18A9F8`, `0x18AC03` | `sub_0018A8C0` main loop | the measured frame time | yes: the step | real: the lock replaces the frame time |
| `0x6D940`, `0x6D958` | `sub_0006D910` (a sound object next to "SND: Nitrous", "RoadNoise") | ms since the last update -> `+0x17C`, timers `+0x174`/`+0x178` | **yes, indirectly**: the timers end in draws on the game's random state (`0x6B144`) [log] | **yes** (`0x6D940`, from the race setup) |
| `0x75E82`, `0x7905F`, `0x91E3A`, `0x9179F`-`0x91811` | interactive music, EA Trax, speech stream, the audio update | stamps; deltas dropped | no: audio | real |
| `0x793CF` | `sub_00079140` (EA Trax shuffle) | dead (overwritten before the draw that follows) | no | real |
| `0x9F673`, `0x9F70A`, `0xA713C`, `0xA71C2`, `0xAB750`, `0xAB7CF`, `0x3EBFE` + `0x3ECE8`, `sub_0004F0F0` | hash lookup, statistics, profiler push/pop | statistics nobody reads | no | real |
| `0x9D26B`, `0xAB015`, `0x1B55C2`, `0x1B58CD`, `0x1C1520`, `0x1EFAA6`, `0x17A4AE`, `0x1818A7`, `0x1818D4`, `0x181983`, `0x1819B7`, `0x186442`, `0x1864BA`, `0x186B8D` | various (`sub_001B55A0` is the physics sub-step loop) | dead: the value is overwritten unused | no | real |
| `0x359B5` | `sub_00035990` (a job with a 0.6 ms time budget; route query [inferred]) | start of a time budget; the job stayed idle in the race | not seen to | real: a step clock would never end the budget |
| `0x183B79`, `0x185A1A` (other thread) | file-read completion callbacks | dead / I/O | no | real |
| `0x18432D` (`sub_001842F0`) from `0x1D7F48`, `0x1D7F5D`, `0x1D8C9C`, `0x1D8CD8` (dropped), `0x1D80A8`, `0x1D80F0` (track streamer stamps), `0x188D08` (file request time) | seconds = vblank count x unit + ms since the last vblank | streaming, I/O statistics | no | real |
| `0x98E25` (vblank DPC thread) | `sub_00098E20` | the vblank stamp `[0x4289B0]` | no | real |
| `GetTickCount` from `0x25214C`, `0x274D26` (other threads) | the XAPI thread and file layer | timeouts | no | real |
| `[0x4289AC]` readers `sub_0017B440`/`sub_0017B570`/`sub_0017B7A0` | pad key repeat (25 vblanks, then every 6) | UI events | not in a scripted race (repeats of a held button were not traced) | real |
| `[0x4289AC]` in `sub_001C1920` (disc-error screen), `sub_0018A6A0` (loading ticker) | UI; loading | not in a race | real |

The step clock (on with the lock; `NFSU2_STEP_CLOCK=0` turns it off) runs from the race setup (section 5) on the step
thread; one NTSC vblank is `1001/60 ms / ([0x3E3EB0] x 2^shift)` counts, the title's own calibration:
- `0x1BA1C7` (collision tag) gets `0x10000000 + the setup's vblanks x counts per vblank + the read's index in the
  step`. The base is fixed: the reader uses the value as a tag, not as a difference.
- `0x6D940` (`sub_0006D910`, a car's sound object) gets its own stamp `+0x180` plus the step clock's advance since that
  object's last update, so its "ms since the last update" is step time. Its timers end in draws on the game's random
  state (`sub_0006B0A0`, `0x6B144`: `[esi+0xC8] = 7`, a float below 700 into `+0x298`, when the object's `+0x70` is above
  9300), so on real time it shifted the race's random sequence (seen at race step 261 before the change) [log].

**The game clock's absolute value** [code]: of the 247 reads of `[0x428A20]` in the XBE, most take differences with a
stamp, but 33 load the absolute value straight into the FPU (`fild [0x428A20]; fmul 0.00025`): for example `0x18F7A2`
stores `now + delay` as float seconds and `0x198129` compares the clock with such a time. A float's rounding depends on
the absolute value, so two runs that enter a race with different clock values can round these times differently. The
proof setup therefore sets the clock to a fixed value at the race setup.

## 4. The random seed [code]

- One random state, `[0x38E094]` (initial `0x12345678`): xorshift `x ^= 0x1D872B41; x ^= x >> 5; x ^= x << 27` around
  the draws `sub_0004B150` (integer below n) and `sub_0004B190` (float below x); `sub_0004B0D0`/`sub_0004B100` do the
  same on a state passed in (in a race only `sub_001DA8E0`/`sub_001DA900` on a state of their own at `0x80792FE8`,
  from race step 179 [log]).
- Seeded **once at boot**: `sub_00189280` (game init) -> `sub_00189220`: `seed = sub_0004ADA0() + 0x12345678`, recorded in
  the step journal when recording, then `sub_0004D990(seed, 0x38E094)` (the same xorshift). `sub_0018AEA0` reloads the
  state from a played-back journal only. Nothing re-seeds it per race: a race inherits the boot seed advanced by every
  draw of the intros, the menus and the load, so by the wall clock and by how long everything took.
- **A race picks its opponents and grid with it**: `sub_0014AED0` (called by the race-mode starters `sub_0014B1F0` ...
  `sub_0014BF50` at the end of the front end) draws through `sub_0010F660` (`0x10F699`; 8 or 9 draws, it retries) and
  `sub_0010F7F0` [log, `NFSU2_PROBE=2`]. Then the race setup `sub_001FA720` -> `sub_001EF3F0` draws the race's own seed
  (`0x1EF4A7` -> `+0xF8`) and places the cars and the traffic (`0x206B1E`, `0x272E8`, ...).
- **Other users of the state** [log]: the sound code (0x66000-0x95FFF; 19 draw sites seen, for example the music
  shuffle `0x793D8` and `sub_00068B60`), a car-render particle emitter (`sub_00203150`, called from the renderer
  `sub_000ADF60` -> `sub_0020A570`), the collision support search (`0x1BA1C0`), the AI and traffic
  (`0x1F0637`, `0x202968`, `0x217713` ...). Two own-state generators run beside it (`sub_001DA8E0`/`sub_001DA900` on a
  state in a heap object, `sub_00206F80`, `0x95024`).
- `NFSU2_SEED=<hex>` (proof tool) sets the state when the opponents are picked and again at the race setup; the boot
  seed is logged with `NFSU2_PROBE`.

## 5. The prototype

Files: `engine/src/nfsu2_steplock.c` (new), the pure pacing rules already in `nfsu2_logic.c` (`nfsu2_lock_*`, unit
tests in `engine/tests/nfsu2_logic_test.c`), hooks in `nfsu2_hooks.c`.

- **Step**: `sub_001890C0` is wrapped. For main-loop steps (return address `0x18A9F0`) with the lock, `dt` is replaced
  by the title's last flip interval in NTSC vblanks (`2 x 1001/60000` s in a race, `1001/60000` in the front end); the
  title's own code computes ticks, carry and clocks. The loading ticker's steps (`0x18A735`) and playback mode keep
  their `dt`. Entering a race (the first flow-6 step) the carry `[0x4289BC]` and the 60 Hz remainder `[0x4289B8]` are
  zeroed, so every race starts in the same phase (the front end and the loads leave arbitrary values).
- **The fixed point**: the race setup `sub_001FA720` (load stage 6 of `sub_0018B840`; the stage is `[0x428E30]`) is
  wrapped. From there the step clock runs (section 3). With `NFSU2_SEED`:
  - the random state is the seed (also set when the opponents are picked, `sub_0014AED0`), the game clock
    `[0x428A20]` = `0x100000` and the 60 Hz counter `[0x3A4C58]` = `0x4000`, the carry and the 60 Hz remainder = 0;
  - the first main-loop step after the setup waits `NFSU2_LOAD_WAIT` ms (default 3000) on the host. Before, stage 6
    waited for streaming a host-dependent number of steps (70 in one run; flow 5 took 141 to 157 steps); after the
    wait the race starts at the 69th step after the setup in every run [log]. The cars stand still during the wait.
- **Presentation draws** (`NFSU2_SOUND_RNG=1`, on with `NFSU2_SEED`): draws whose return address is in the sound code
  (0x66000-0x95FFF) or in the particle emitter (`0x20324E`, `0x20325B`) use a random state of their own; all other
  draws keep `[0x38E094]`. The sound code draws when the sound hardware and the music stream say so (their own clocks,
  on an Xbox too), and the emitter drew a host-dependent number of times from about race step 4040 (its cause was not
  found: its inputs read as deterministic, see section 8). This changes which numbers the race gets compared with the
  same run on the original code, never their distribution; whether the default lock should do it is the owner's call
  (section 7).
- **Pacing**: as NFSU1. The vblank handler `sub_002F1D80` counts host vblanks; the PGRAPH handler `sub_002F22F0` asks
  `nfsu2_steplock_flip` for the interval of every flip (Present NOP method `0x0100`): a picture due or late flips at
  the next vblank, otherwise at the title's interval; more than 4 steps behind is given up and logged (a pause, never
  a burst).
- **Pad**: `XInputGetState` is `sub_00337EEC` (stdcall `(handle, state)`, returns 0 on success; one caller,
  `sub_001C2270`, on the game thread). `NFSU2_PAD_STEPS` writes what it returns in a race (buttons, analog buttons,
  the left stick with `sl`/`sr`), keyed by the race step.
- **Cars**: a table of 16 rigid-body pointers at `0x456048` (the 4 racers and 12 traffic cars of a Quick Race), found
  by diffing RAM at two race steps with the throttle held (`NFSU2_MEMDUMP`). Body `+0x50` position, `+0x60` a second
  point, `+0x70` velocity (m/s), `+0x80` angular velocity, `+0x90` orientation rows [log]. The step log writes all 16
  (12 words each) before `|`.
- **Proof tools** (each off unless set): `NFSU2_STEP_LOG`, `NFSU2_PAD_STEPS`, `NFSU2_SEED`, `NFSU2_LOAD_WAIT`,
  `NFSU2_SOUND_RNG`, `NFSU2_PROBE=1|2` (2: every flow), `NFSU2_STALL=<race step>:<ms>`, `NFSU2_MEMDUMP`,
  `NFSU2_FLIP_STATS`. The step log's host part (after `|`) also carries the load stage and the steps since the setup
  (`fx=`). `NFSU2_STEP_LOCK=0|30|60` and `NFSU2_STEP_CLOCK=0`
  are test switches.
- The 60 fps research mode (`NFSU2_FPS60=1` or `NFSU2_STEP_LOCK=60`): see `step-lock-60.md`.


## 6. Evidence

Runs: Quick Race, Circuit, Resort Loop, Peugeot 206, automatic gearbox, window 960x540, menu route by
`RECOMP_PAD_SCRIPT` (wall clock), race input by `NFSU2_PAD_STEPS` (throttle held, steering, brake, handbrake), the same
script and `NFSU2_SEED=1234ABCD` in every run, 300 s each. A throwaway HOME and an APFS clone of the game per run. The
machine was shared and loaded: rates below are observations, not timing claims. Compared with `cmp2.py`: every
main-loop step from the race setup on, every field before `|` (flow, race step, ticks, step seconds, game clock, 60 Hz
counter, floor, random state, all 16 cars' 12 words each).

**The tick sequence [log]:** in every race step of every run the title's ticks equal the replay of section 2 (first
checked over 23,459 race steps in five runs; the identical logs below carry it on). The front end steps 60 ticks.

**Determinism [log]:**

| Pair | Compared | Result |
|---|---|---|
| `b1` / `b2`, 30 lock, scale 1x | 7,622 steps from the setup = race steps 0-7,553 | **identical**, every field |
| `b1` / `bs`, `bs` with `NFSU2_STALL=2000:250` | 7,621 steps, race steps 0-7,552 | **identical** |
| `b1` / `b4`, `b4` at resolution scale 4x (`scale=400`, "rendering at 4x") | 7,621 steps, race steps 0-7,552 | **identical** |
| `m1` / `m2`, the 60 fps mode (`NFSU2_STEP_LOCK=60`) | 15,149 steps, race steps 0-15,080 | **identical** |

- Every racer finished at least one lap inside the compared range: race steps 3,307 (the player), 4,096, 4,285 and
  4,346 in all four 30 runs (the step where it comes back within 20 m of its start after being more than 300 m away).
- The stall: the step after race step 2000 took 285 ms on the host. The guest's vblank count did not move during it
  (the vblank source is not real time while the game thread is held), so the lock saw no debt; the next step took
  24 ms, the following ones 32-34 ms. No step was given up in the race.
- Rates from race step 300 on: `b1` 30.000 steps/s (sim 1.0039 x wall, game clock 1.0010 x), `b2` 29.998, `b4` 30.000,
  0 late and 0 dropped flips; the 60 mode 60.00 steps/s (sim 1.0000 x wall).
- The race starts at the 69th main-loop step after the setup in every run (the `NFSU2_LOAD_WAIT` wait). Before it the
  setup step counts differed (stage 6 waited 70 steps in one run, flow 5 took 141 to 157 steps in others).

**How the earlier runs failed, and what fixed each [log]:**
1. The opponents and the grid differ: they are picked with the boot-seeded state at the end of the front end
   (`sub_0014AED0`; in `f1`/`f2` the player started from different slots). Fixed by seeding there.
2. Load length: stage 6 waited a host-dependent number of steps, so the game clock and the per-step draws differed
   at the race start. Fixed by the wait at the setup and the fixed clock values.
3. Sound draws (`0x84674` in the load, once or twice; `0x6B144` at race step 261; `0x7A784` and the music shuffle at
   race step 1) and the sound objects' real-time timers. Fixed by the step clock for `0x6D940` and the presentation
   state.
4. With all that, the cars stayed identical over 7,552 race steps (`a1`/`a2`, `a1`/`s1`, `a1`/`x4`), but the random
   state diverged at race steps 4,039-4,044: the particle emitter `sub_00203150` drew (`0x20324E`) a different number
   of times per step (`q1`/`q2` with `NFSU2_PROBE`). Fixed by putting it on the presentation state; its cause stays open.

## 7. For the port

- The default lock (30, the title's interval) gives the Xbox's step sequence; nothing in it depends on the host frame
  rate, the resolution scale or a stall (section 6).
- For a race to replay bit-identically **without** the proof tools, the default would also need what `NFSU2_SEED`
  turns on, minus the seed itself:
  - the presentation random state (sound and the one emitter). This is a change against the original code (the
    original lets sound timing shift the AI's numbers; on an Xbox this is not reproducible either). Owner's decision:
    recommended on, as it changes only which run of a random sequence a race gets, not the game's rules or physics;
  - a fixed start for the race: the load wait is a host stall at a loading screen (harmless), but setting the game
    clock and the 60 Hz counter at the race setup is a change to the title's state; without it the race depends on the
    front end's length through the float times of section 3. Not proven to matter in practice: the clock was always
    fixed in the passing runs.
- **Decision (owner, 2026-12-16): both stay proof-only.** The presentation random state and the fixed race start
  are on only with `NFSU2_SEED`. Players run the title's own code: their race seed comes from the boot counter, so
  every race differs anyway, and the proof runs already show that scale, picture shape, Detail Distance and stalls
  leave a race unchanged.
- Replays across sessions also need the same opponents and grid, which the title draws from its boot seed; that is
  the game's own randomness and should stay random outside the proof tools.

## 8. What is not proven

- The cause of the particle emitter's (`sub_00203150`) host-dependent draw count: its inputs (`[0x4289C8]`, the detail
  level `[0x3EA648]`, the game clock) read as deterministic. It is called from the renderer; how often per step was not
  measured. It is visual only [inferred from its callers and module], so it is handled, not explained.
- That nothing else host-timed draws from the game's state in other races, tracks, modes, weather, or with collisions
  the script did not produce: one track, one car, one input script, 7,553 race steps.
- Whether the absolute game clock really changes a race (section 3) was not tested by running without the fixed value.
- That a real Xbox never misses a vblank in a race (so 120/121 ticks always): inferred.
- The direct `rdtsc` sites in libraries (`sub_0013E830`, `0x223E80`-`0x22E3B0`, `0x2630C5`, `0x2E60DA`) were not probed.
  The PAL branch was never run. Pad key repeat (vblank count) in a race was not traced.
- The stall test did not put the lock in debt (the guest's vblanks paused with the host); a stall that the vblank
  source does see was not produced.
