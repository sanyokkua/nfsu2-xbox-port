# NFSU2 (Xbox): the game clock and the Xbox step lock (research R1-R2, R3 groundwork)

Branch `wip/research-clock`, 2026-12-15. Marks: **[code]** read in the XBE's disassembly (capstone) or the lifted C;
**[log]** seen in a run log here; **[sim]** the title's arithmetic replayed in Python with float32 rounding at its
stores; **[inferred]** concluded, not proven. Guest addresses are those of the NTSC-U `default.xbe`. No frame-time
claims: every run was on a shared, loaded machine.

**Goal** (the owner): the Xbox's game speed and physics first, frame rate last; never interpolated frames; the default
runs at the Xbox's own rate exactly, so a race replays bit-identically at any host setting; 60 (and 120) fps only as
Tweaks marked "changes game", with the physics difference measured.

**Outcome:** the clock chain is known and the lock gives every race step exactly the Xbox's tick sequence (23,459 of
23,459 race steps in five runs). The race is **not yet deterministic**: the sound code draws from the game's random
state on real-time timers, and the load runs a host-dependent number of world steps (sections 6 and 7).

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
| `0x6D940`, `0x6D958` | `sub_0006D910` (a sound object next to "SND: Nitrous", "RoadNoise") | ms since the last frame -> `+0x17C`, timers `+0x174`/`+0x178` that blend a sound position | no: audio [inferred] | real |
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

The step clock (on with the lock; `NFSU2_STEP_CLOCK=0` turns it off) gives the one race-state reader `0x1BA1C7`, in
flow 6 on the step thread, `0x10000000 + vblanks of the race's steps x counts per vblank + the read's index in the
step`; counts per vblank come from the title's own calibration (`1001/60 ms / ([0x3E3EB0] x 2^shift)`). The base is
fixed (NFSU1 took the real counter at the first read): the reader uses the value as a tag, not as a difference, so a
real base would still differ per run.

## 4. The random seed [code]

- One random state, `[0x38E094]` (initial `0x12345678`): xorshift `x ^= 0x1D872B41; x ^= x >> 5; x ^= x << 27` around
  the draws `sub_0004B150` (integer below n) and `sub_0004B190` (float below x); `sub_0004B0D0`/`sub_0004B100` do the
  same on a state passed in (in a race only `sub_001DA8E0`/`sub_001DA900` on a state of their own at `0x80792FE8`,
  from race step 179 [log]).
- Seeded **once at boot**: `sub_00189280` (game init) -> `sub_00189220`: `seed = sub_0004ADA0() + 0x12345678`, recorded in
  the step journal when recording, then `sub_0004D990(seed, 0x38E094)` (the same xorshift). `sub_0018AEA0` reloads the
  state from a played-back journal only. Nothing re-seeds it per race: a race inherits the boot seed advanced by every
  draw of the intros, the menus and the load, so by the wall clock and by how long everything took.
- `NFSU2_SEED=<hex>` (proof tool) writes the state when the flow first enters 4 or 5 (a race load begins); the boot
  seed is logged with `NFSU2_PROBE=1` (`[probe] boot random state ...`).

## 5. The prototype

Files: `engine/src/nfsu2_steplock.c` (new), the pure pacing rules already in `nfsu2_logic.c` (`nfsu2_lock_*`, unit
tests in `engine/tests/nfsu2_logic_test.c`), hooks in `nfsu2_hooks.c`.

- **Step**: `sub_001890C0` is wrapped. For main-loop steps (return address `0x18A9F0`) with the lock, `dt` is replaced
  by the title's last flip interval in NTSC vblanks (`2 x 1001/60000` s in a race, `1001/60000` in the front end); the
  title's own code computes ticks, carry and clocks. The loading ticker's steps (`0x18A735`) and playback mode keep
  their `dt`. Entering a race (the first flow-6 step) the carry `[0x4289BC]` and the 60 Hz remainder `[0x4289B8]` are
  zeroed, so every race starts in the same phase (the front end and the loads leave arbitrary values).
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
- **Proof tools** (each off unless set): `NFSU2_STEP_LOG`, `NFSU2_PAD_STEPS`, `NFSU2_SEED`, `NFSU2_PROBE`,
  `NFSU2_STALL=<race step>:<ms>`, `NFSU2_MEMDUMP`, `NFSU2_FLIP_STATS`. `NFSU2_STEP_LOCK=0|30|60` and `NFSU2_STEP_CLOCK=0`
  are test switches.
- The 60 fps research mode (`NFSU2_FPS60=1` or `NFSU2_STEP_LOCK=60`): see `step-lock-60.md`.

## 6. Evidence

Runs: Quick Race, Circuit, Resort Loop, Peugeot 206, automatic gearbox, resolution scale 1x, window 960x540, menu route
by `RECOMP_PAD_SCRIPT` (wall clock), race input by `NFSU2_PAD_STEPS` (throttle held, steering, brake, handbrake; the
same script in every run), `NFSU2_SEED=1234ABCD`. A throwaway HOME and an APFS clone of the game per run. Five runs:
`x1` (170 s), `d1` and `d2` (300 s, 7637 and 7644 race steps), `p1` and `p2` (120 s, about 2230 race steps).

**The lock does what it should [log]:**
- In every race step of all five runs (23,459 steps) the title's ticks equal the replay of section 2 exactly
  (0 differences; mean 120.4665). The front end steps 60 ticks (2310 of 2310 steps of flow 3 in `d1`); the loading
  flows 4/5 step 120/121 (the title has asked for 2 vblanks since flow 4).
- Pacing: from race step 300 to the end, `d1` made 7335 steps in 244.55 s of wall time (29.993 steps/s, 59.991
  vblanks/s), `d2` 7342 in 244.74 s (30.000, 59.999); 4 and 0 late flips; 0 dropped steps. "Given up" happened only
  in the first steps after boot. The machine was loaded: these are observations, not timing
  claims.
- Speed: the sum of the race steps came to 1.0037-1.0039 x wall time and the game clock to 1.0008-1.0010 x, as
  computed in section 2 for a 60.00 Hz display.

**Determinism is NOT yet reached [log].** Two runs with the same seed and pad script do not give the same step-log
field 1:

| Pair | Random state at race step 0 | First difference |
|---|---|---|
| `d1`/`d2` | differs | racers 1-3 and all traffic at race step 0 (the traffic at different places); the player's car identical until race step 328 |
| `p1`/`d2` (same random state through the load) | equal | racers 1-3 and the traffic at race step 0 (small differences in one coordinate for the racers); the random state from race step 285; the player's car from 328 |
| `d1`/`p2` (same random state through the load) | equal | all cars at race step 0 (`p2`'s player car stood elsewhere: the wall-clock menu route probably drifted) ; the random state from race step 261 |

Three host-dependent inputs were found:
1. **Sound draws on the game's random state.** At race step 261 `p2` made one extra draw from `sub_0006B0A0`
   (`0x6B144`: a float below 700 into a sound object's `+0x298`, next to the engine-gear sound code `sub_0006AFD0`); at
   race step 285 `p1` drew 26 times from the support search `sub_001BD9xx` and `d2` (probe off) ended with another
   state. The sound objects' timers run on real time: `sub_0006D910` reads the counter at `0x6D940`/`0x6D958` and turns
   the milliseconds since its last frame into the timers `+0x174`/`+0x178`. When a timer fires, the sound code draws
   from `[0x38E094]`, so the race's random sequence depends on how much real time passed. In the loading flow 4 the
   same: `sub_00084620` (`0x84674`) drew once in `p2` and twice in `p1`. On a console the frame time is constant, so
   this is deterministic there [inferred].
2. **The loading phase runs a host-dependent number of steps.** Flow 5 took 141 to 157 main-loop steps in the five
   runs (the streaming load finishes when it finishes). Each of them is a world step with the cars placed, so even with
   the same random state the racers stood slightly differently at race step 0 (`p1`/`d2`).
3. **The game clock enters a race with a host-dependent value** (`[0x428A20]` at race step 0: 181,862 to 184,065 /
   4000 s, from the front end's length). Whether a race reader depends on its absolute value was not checked.

Not run (they need determinism first): the stall check (`NFSU2_STALL`) and the 1x vs 4x resolution scale check. The
tools are in place.

## 7. Next steps (for the lock to become deterministic)

1. Route the sound objects' counter reads `0x6D940`/`0x6D958` (`sub_0006D910`) through the step clock in a race (the
   Xbox's frame time instead of the host's), and look for other sound timers that lead to draws on `[0x38E094]` (the
   probe's draw list per step, `dr=`, shows them). The step clock's base must then be the real counter at the first race
   read (as NFSU1), not a constant: `sub_0006D910` takes differences, and a constant base would make one huge step at
   the switch. With that base the tag reader `0x1BA1C7` stays deterministic for tags written in the race (a constant
   offset cancels in its equality test).
2. Make the load deterministic, or start the comparison after it: either the same step clock for the loading flows
   4/5 (the sound draws), plus a fixed number of world steps between "cars placed" and race step 0, or compare runs
   whose flow-5 step counts are equal. The first needs a look at the load state machine `sub_0018B840` (its states 5,
   6 and 9; 9 queues `sub_00182200`, which sets flow 6).
3. Then: the determinism pair over a whole race, the stall, 1x vs 4x.

## 8. What is not proven

- Determinism: not reached (section 6). The design has to be extended as section 7 describes before the lock can be
  called bit-identical.
- That the Xbox never misses a vblank in a race (so 120/121 ticks always): inferred, not measured on hardware.
- The step clock's one reader `0x1BA1C7` was found by reading code; it was not seen to change a result.
- The classification of the readers in section 3 comes from reading the code. The direct `rdtsc` sites in libraries
  (`sub_0013E830`, `0x223E80`-`0x22E3B0`, `0x2630C5`, `0x2E60DA`) were not probed.
- The PAL branch (`[0x3A4C50]` = 0) was read in the code, never run.
- Held-button repeats (`sub_0017B440`, vblank count) in a race: not traced.
