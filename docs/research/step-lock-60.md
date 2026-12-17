# NFSU2 (Xbox): what 60 fps (and 120) would mean for the game clock (R3 groundwork)

2026-12-15, branch `wip/research-clock`. Marks as in `step-lock-30.md`. The owner's rules: no interpolated frames; 60
and 120 fps only as Tweaks marked "changes game", with the physics difference measured.

## 1. Why a faster picture means a different step [code]

One step, one world update, one render and one Present per iteration of the main loop `sub_0018A8C0`
(`step-lock-30.md`, section 1). Without interpolation, 60 pictures a second need 60 steps a second, so the step must
halve. The title decides the step itself from `dt`: 1 vblank (1001/60000 s) is below nothing it clamps, but the step
is then quantised by its own rounding.

## 2. The 1-vblank step, replayed [sim]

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

## 2a. Measured: the 60 mode against the 30 lock [log]

Runs `b1` (30) and `m1`/`m2` (60), the proof setup of `step-lock-30.md` section 5 (same seed, same race setup), the
same input in sim time: the 30 script's race steps mapped to 60 steps (`r` stays `r` up to 180, the intro, then
`180 + 2 (r - 180)`; lengths alike).

- **60 is deterministic too:** `m1`/`m2` are identical over 15,149 steps (race steps 0-15,080), every car.
- **Rates:** 60.00 steps a second, simulation 1.0000 x wall time (the 30 lock: 1.0039 x). So the game runs **0.39 %
  slower** in wall time at 60 on this 60 Hz display, as replayed.
- **Identical through the start:** the intro (race steps 0-179) steps alike in both modes (2 vblanks, 120/121 ticks),
  and every car stays bit-identical up to race step 200 while the cars stand on the grid. From race step 201 the
  racers and four of the traffic cars differ (sim 6.7 s, the parked cars settling), the other eight traffic cars from
  race step 208-322 (sim up to 8.7 s in the 60 run).
- **The launch** (all four racers, same full throttle): at 60 the cars move about 0.06 s earlier (the green light falls
  in a different step) and are 1-2 km/h faster up to 12.5 s, then about 1 km/h slower. The one racer that hit nobody
  in either run (`c3`, an AI car) reaches 100 km/h **2.6 % later** at 60 (8.341 s against 8.131 s after it starts),
  60 km/h 5.9 % later, and drives its first lap in 144.76 s against 145.43 s (-0.46 %).
- **The race then diverges completely:** at 60 the player and two AI cars collide about 14.5 s in, which they do not
  at 30. The player's first lap takes 125.33 s at 60 against 110.66 s at 30, the other two AI cars +16.5 % and
  +10.0 %. Positions are hundreds of metres apart after 60 s. These numbers measure the divergence, not a steady
  physics bias.

So 60 is a different game in the owner's sense: the same rules, but a different integration of the car physics
(about 2-6 % in the measured acceleration), a 0.4 % slower simulation in wall time, and from the first contact a
different race. It is a Tweak "changes game", off by default.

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
  (60 ticks, the intro at 2 vblanks); measured above. 120: not offered; it needs the floor overridden and leaves the
  60 Hz counter at twice its rate.
- Not measured: a straight-line test free of traffic and AI contact (top speed, braking distance), other cars, the
  manual gearbox. One track, one input script.
