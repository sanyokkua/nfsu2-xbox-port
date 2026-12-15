# NFSU2 (Xbox): what 60 fps (and 120) would mean for the game clock (R3 groundwork)

2026-12-15, branch `wip/research-clock`. Marks as in `step-lock-30.md`. The owner's rules: no interpolated frames; 60
and 120 fps only as Tweaks marked "changes game", with the physics difference measured.

## 1. Why a faster picture means a different step [code]

One step, one world update, one render and one Present per iteration of the main loop `sub_0018A8C0`
(`step-lock-30.md`, section 1). Without interpolation, 60 pictures a second need 60 steps a second, so the step must
halve. The title decides the step itself from `dt`: 1 vblank (1001/60000 s) is below nothing it clamps, but the step
is then quantised by its own rounding.

## 2. The 1-vblank step, replayed [sim] and run [log]

| Mode | `dt` | ticks per step | sim time per wall second (60.00 / 59.94 Hz display) | game clock `[0x428A20]` per wall second |
|---|---|---|---|---|
| Xbox race (the 30 lock) | 1001/30000 | 120/121 (mean 120.4666) | 1.0039 / 1.0029 | 1.0010 / 1.0000 |
| **60: 1 NTSC vblank** | 1001/60000 | **60 always** | **1.0000 / 0.9990** | **1.0050 / 1.0040** |
| 60 during the race intro (floor 1/30) | 1001/60000 | 120 always | 2.0 (the intro at double speed) | 2.0 |

- At 60 every step is exactly 60 ticks: the carry measured against the 1/4000 s game clock goes negative (`q` = 67 for
  a 60-tick step, 66.67 exact) and the floor 1/60 s catches every step. So the 60 mode is "60 ticks a step":
  simulation at wall time on a 60.00 Hz display, the game clock 0.5 % fast (0.4 % at 59.94 Hz).
- Against the Xbox's own race: the simulation advances 0.39 % slower per wall second (60 x 60 vs 30 x 120.4666 ticks),
  the game clock 0.40 % faster, and every integration step is half as long. The steps are a different integration of
  the same physics: not the Xbox's car behaviour bit for bit.
- The race intro (and every scripted camera sequence) raises the floor to 1/30 s (`sub_00044FC0`): a 1-vblank loop
  would still step 120 ticks and play the intro at twice its speed. The prototype's 60 mode therefore keeps 2 vblanks
  per step while the floor is 1/30 (`step_vblanks` in `nfsu2_steplock.c`).
- The 60 Hz counter `[0x3A4C58]` (`sub_00184150`) adds at least 1 a step: at 60 steps a second it stays a 60 Hz
  counter (at 30 it adds 2 a step).

- **Not measured.** The 60 mode is built (`NFSU2_STEP_LOCK=60`) but was not run: the measurement needs two runs on
  the same race input that are deterministic within each mode, and the 30 lock is not deterministic yet
  (`step-lock-30.md`, section 6). The numbers above are the title's arithmetic replayed. Still to measure, as NFSU1's
  study did: the speed after 5 and 10 s of full throttle, distance covered and lap time with the same input, at 30
  and at 60.

## 3. 120 fps (a half-vblank step)

- With the title's floor of 1/60 s a 1/120 s `dt` is raised to 1/60: **120 steps of 60 ticks a second = the game at 2x**.
  So 120 is impossible without writing the title's floor [sim].
- With the floor lowered to 1/120 s: `dt` 1001/120000 gives 30 and 31 ticks
  (mean 30.375), the game clock again `dt` exactly [sim]. Integer ticks allow it; but:
  - the title writes the floor itself (1/60 at every camera-sequence end and race setup, 1/30 during them), so a 120
    mode has to keep overriding it, and during the intro (1/30) must step 4 vblanks per step;
  - the 60 Hz counter adds at least 1 a step, so it would run at 120 Hz (2x) [code]; its readers were not traced;
  - the per-step quantities (a step 4 times shorter than the Xbox's) change the physics further than 60 does.
  Possible in the arithmetic, not as the original. Not prototyped and not run.

## 4. Recommendation

- Default: the 30 lock (the Xbox's step sequence). 60 fps: a Tweak "60 fps (changes game)", using the 1-vblank step
  (60 ticks, the intro at 2 vblanks). 120: not offered; it needs the floor overridden and leaves the 60 Hz counter at
  twice its rate.
