# NFSU2 (Xbox) research R4, R5, R7: detail distance, pause, picture shape

Research for the 0.2.0 migration (2026-12-15). NTSC-U `default.xbe` only (SHA-1 `428b5a70...`). How each fact was found
is given with it: **disassembly** (capstone over the XBE), **xref** (a scan of the XBE for calls and absolute
references), **watched** (guest memory read by the dev tool `NFSU2_WATCH` in a running game), **frames** (presented
frames of a run). Proof status at the end of each part.

## Dev tool: `NFSU2_WATCH=<dir>`

In `engine/src/nfsu2_hooks.c` (`watch_frame`, once per rendered frame):
- logs flow changes (`[watch] frame N, t s: flow a -> b, step S`) and the race intro word (`NIS a -> b`);
- `<dir>/peek`: lines of hex addresses, or `A+off` (read the word at A, add off); a `[peek]` line on each change;
- request files, taken every 8 frames: `snap` (content = label; writes the 64 MB of guest memory to
  `<dir>/<label>.bin`), `shot` (one overlay shot), `key` (content = a key name, pressed and released), `f1`;
- `[proj]` lines: each view type's m00/m11 when they change (`sub_000A33F0`);
- `[lod]` lines every 60 frames: the scenery sizes `sub_001C6900` returned over 1 and at 32 or more, before and after
  the Detail Distance factor.

It changes nothing in the game; the files let a script drive the overlay without a keyboard.

## R5: flow state, race clock, pad read, pause

| What | Address | Found by |
|---|---|---|
| `XInputGetState` | `sub_00337EEC` (stdcall `(handle, state)`, `ret 8`; 0 on success, `0x48F` not connected; packet number to `state+0`, gamepad to `state+4`) | disassembly |
| its only call site | `0x001C2322`, the title's pad poll (return value ignored); the other reference is the `.XTLID` table at `0x47BE0C` | xref |
| game flow | `[0x428E34]`: 0 -> 1 -> 3 (front end) -> 4 -> 5 (race load, intro start) -> 6 (race) | watched (every run); code compares it with 3 and 6 often |
| step count | `[0x4289C0]`, +1 per game step; keeps running in the pause menu | watched |
| world clock | `[0x3A4C74]` world steps (+1 per world step), `[0x3A4C68]` float seconds, `[0x428A00]` ~4000/s; updated at `0x184257-0x1842D9` (in the fact sheet's `sub_00184150`), reset at race load (near `0x180B13`); all three frozen in the title's pause menu | disassembly + watched (snapshots in pause equal; it stops 3 steps after a Start press and resumes after Resume Race) |
| race intro | `[0x38DBB0]` = 1 while the race intro camera sequence plays (also +0x18, +0x30 of it), 0 after | watched |

Not found: a race timer that reads 0 before the green light. A search of all 64 MB for floats and ints growing at the
rates of a race time (seconds, 1/30, 1/60, 1/1000, 1/3600, 1/4000) and for start stamps found only the world clock,
which counts from the race's load. The world clock plus the intro word stands in for NFSU1's race clock: "not
started" = flow is not 6 or the intro plays. (`0x3FB570` stops in pause too, but is a draw counter: one `inc` per FEng
object while `[[0x449438]] == 4`; rejected.)

### Design (`engine/src/nfsu2_host.c`, `nfsu2_pause_pad_state`)

NFSU1's pause, with NFSU1's pure decision `nfsu2_pause_read` (`nfsu2_logic.c`) unchanged:
- runs after each successful `XInputGetState` (wrapper `sub_00337EEC` in `nfsu2_hooks.c`);
- one decision per game step (a change of `[0x4289C0]`);
- race clock = `[0x3A4C74]` when flow is 6 and the intro word is 0, else 0;
- "driving" = the clock moved since the last step; "stopped" = it did not;
- on "press", Start (`0x10`) is OR-ed into the gamepad's buttons and the packet number changed, for the steps
  `nfsu2_pause_read` asks for; the log lines are NFSU1's.

The timer watchdog is not ported: no code in the XBE references NFSU1's timer wake word offset (`0x10C0`), and the
pause worked in every run without it. That NFSU2 has no lost-timer case at all is not proven.

### Proof

Run world-r3 (`NFSU2_WATCH`, overlay opened by the `f1` request file):

```
[watch] frame 4023, 78.5 s: flow 5 -> 6, step 4021
[watch] frame 4023, 78.5 s: NIS 0 -> 1, step 4021
[pause] menu opened, no Start: not driving (flow 6, race clock 0, not started)
[watch] frame 4450, 92.8 s: NIS 1 -> 0, step 4448
[pause] menu opened while driving (race clock 926, step 4878): Start sent
[pause] the game is paused (race clock stopped at 929, step 4882)
[pause] menu opened, no Start: not driving (flow 6, race clock 929, stopped: paused or finished)
```

The last line is the overlay opened again while the title's pause menu is up: no second Start. Frames:
`shots/world-r3/03-pause169.png` (the title's Pause menu, "Resume Race", after the overlay closed); the same in run
world-r2 (`shots/world-r2/pause-screen-1547.png`). The pause was sent and taken twice more in r3 (race clock 1142 and
1358). Not checked: the race end (results screen), split screen, `NFSU2_PAUSE_TEST` (it counts race steps, which the
step lock stub does not give yet).

## R4: Detail Distance

| What | Address | Found by |
|---|---|---|
| scenery size | `sub_001C6900`, cdecl `(object, &centre, radius)`: d = centre - object position (`+0x60`), plane normal `+0x70`; 0 when outside; else L = abs(d) - r and size = L > r ? A / L x r : A, with A = `[object+0x80]`; truncated to int | disassembly |
| its only caller | `0x001C6A9A` in `sub_001C69C0` (radius = `[model+0x3C] + [0x35CC4C]`): draws nothing at size <= 1; then cut-offs 0x10 / 0x11 / 0x17 / 0x20 by flags and the detail level (`sub_00098E40` = `[0x3EA648]`); picks the model at `+0x30 / +0x34 / +0x38` by size; also compares size / `[x+0x98]` with `[0x35CC5C]` | xref + disassembly |
| car tables | `.rdata` `0x35EBA4` {120, 45, 20, 0}, `0x35EBB4` {80, 40, 20, 0}, `0x35EBC4` 18 (`0x35EBC8` = 0.7 is not part of it) | disassembly (values) |
| their readers | `sub_0020BC50` (`0x20C13C` reads EBC4, `0x20C167` / `0x20C179` EBA4) and `sub_00204D60` (`0x205033` EBC4, `0x20505E` / `0x205077` EBB4); no other reference | xref |
| car size | `sub_00098370` (thiscall view, position, radius 3.0): A = `[view+0xC]`, set in `sub_000A33F0` from `sub_000A33A0(fov word)` = (`[0x39CDE0]` = 640 / 2) / tan(fov / 2), the focal length in 640-wide pixels | disassembly |

So the car measure is a size in 640-wide (640x480) pixels. For scenery, A (`[object+0x80]`) was not traced to its
writer; the code shape is the same (A / distance x radius), but "640x480 pixels" for scenery is not proven by
disassembly.

### Design (`nfsu2_hooks.c`)

NFSU1's: `volatile float nfsu2_detail_distance` (-1 = not set: `NFSU2_DETAIL_DISTANCE` via `nfsu2_detail_factor`,
else 1). Read every frame (`detail_frame`, before the title's frame):
- scenery: the `sub_001C6900` wrapper multiplies the size by the factor (`nfsu2_detail_size`), so each model and the
  cut-offs hold that many times as far;
- cars: the nine table floats are divided by the factor (checked once against the original values; if they differ the
  cars keep the original distances and a line says so).

Factors 1, 2, 4, 6, 8; 1 writes back the original values (bit-exact). The overlay row exists already (Graphics,
row 10).

### Proof

Run world-r4, Resort Loop start grid, the title's pause menu up (the world still), 16:9, Detail changed on the overlay
row (x1 -> x8 -> x1); `[lod]` lines per 60 frames:

```
[detail] distance x8
[lod] frames 5101-5160, detail x8: scenery sizes > 1: 88380 original, 88380 scaled; >= 32: 49020, 88260
[detail] distance x1 (original)
[lod] frames 5521-5580, detail x1: scenery sizes > 1: 88380 original, 88380 scaled; >= 32: 49020, 49020
```

- Live and exact: the factor reaches the drawer the frame it is set, and at x1 the scaled sizes equal the title's own
  (the counts are equal; the table check logged no mismatch).
- At x8 about 39,000 more scenery sizes per 60 frames (650 a frame) pass the highest cut-off (32): those objects are
  taken as near for the model choice.
- Frames `shots/world-r4/00-grid-169-detail1.png`, `01-grid-169-detail8.png`, `02-grid-169-detail1-again.png`: no
  visible difference at this place. The two x1 frames differ from each other (rain, lights: 1.45 % of pixels) more
  than x1 from x8 (0.93 %); pixels that differ at x8 while both x1 frames agree: 8 of 4 million. So the later model
  swaps are **not shown in a frame**: at this place the finer and coarser models (or the fog) look the same. A place
  with a visible pop-in (a building or tree changing model while driving) was not found in the time.

What "drawing only" means here and what was checked: the wrapper changes only the return value of `sub_001C6900`,
whose only caller is the drawer; the car tables are read only by `sub_0020BC50` and `sub_00204D60`. Not checked here:
whether those two car functions feed anything but the model choice (they are called from `0x21045E`, `0x2106BC`,
`0x2108C4`, `0x21091D`); the step logs of another agent are to settle it.

## R7: picture shape

### How the title does widescreen

| What | Address | Found by |
|---|---|---|
| `XGetVideoFlags` | `0x0021AEA8`: `ExQueryNonVolatileSetting(8)` (through the stub `0x2216DC`), returns `(flags >> 16) & 0x5F`; callers `0x0A26C2` (device creation) and `0x225E63` | disassembly + xref |
| read once | at device creation `sub_000A2680`: `[0x3EA5DC]` = flags; bit 0 -> D3D present flag `0x10` and byte `[0x406CD4]` = 1; bit `0x40` -> 60 Hz. The D3D mode search at `0x2F1B06` needs video flag `0x10000` for present flag `0x10`. The device reset at `0xA3B5F` reads `[0x3EA5DC]` again (not the kernel) | disassembly |
| projection | `sub_000A33F0` (thiscall, `ret 0x10`), per view from the frame `sub_000AEA90` (`0xAEB7C`; 22 views at `0x3F5AC0`, stride `0x70`): reads `[0x3EA5DC]` bit 0 at `0xA3474`; vertical ratio k = 0.5625 (`0x3F100000`) widescreen, else 0.75; x 0.5 when `[0x3EA648]` == 3; view types 1, 2, 4, 5, 6, 7 (player cameras): fov x 1.1 and k x `[0x34A978]` = 1.21; types 9 and 10: k = `0x3F19A956` (~0.6). m00 (`+0x40`) = 1 / tan(F x mult / 2), m11 (`+0x54`) = -1 / tan(F x k / 2) (sin/cos `sub_0004B260` / `sub_0004B320` of angle words, ftol `sub_002A68EC`); the frustum follows | disassembly + watched (`[proj]`) |
| 2D pass | `sub_000AE590` (`0xAEB9B`, `0xAEBF8`): reads bit 0 at `0xAE5B4`; x scale 576 / `[0x3996AC]` (853) widescreen, else 576 / 640, times `[0x406CC8]`; y 448 / 480 | disassembly |
| loading screen | `sub_001C1920` (`0xAEADB`): bit 0 at `0x1C1A74`, x scale `[0x35CA44]` = 0.675264 (576 / 853) | disassembly |
| HUD shift | readers of byte `[0x406CD4]`: `0xC659C` (when flow != 3 calls `sub_0013A3C0("Chyron_IG.fng")`) and `0x10AC71` (the HUD screen constructor, its own package, e.g. `HUD_SingleRace.fng`). `sub_0013A3C0(name)` finds the loaded package (`sub_0013A230`, 0 if not loaded), walks its objects, and moves each one left of the centre by -106.6667 (`0xC2D55555`) and right of it by +106.6667 through `sub_001243C0(object, track 2, &vector, relative 1)` (return `0x13A4E9`): a change of the position keys, once, when the package is built | disassembly + watched (log) |

Measured (`[proj]`, player view types 1/4/6): m00 = 1.220650 (`3F9C3E41`) at 16:9 and at 4:3; m11 = -2.211182
(`C00D8400`) at 16:9 and -1.573160 (`BFC95D4C`) at 4:3. **The title's own 16:9 is Vert-**: the horizontal angle is
the 4:3 one and the vertical angle shrinks (frames: the 4:3 picture shows the same width of the scene and more height).
Its 2D is drawn at 853 wide and squeezed into 640 (anamorphic), and the HUD's side objects move to the 16:9 edges.

### Design (`nfsu2_hooks.c`, `picture_frame` and wrappers)

One value, `xbox_video_aspect()` (the Picture row: 4:3, 16:9 or the screen's own shape), read every frame before the
title's frame:
- widescreen rules on above 4:3: bit 0 of `[0x3EA5DC]` and byte `[0x406CD4]` follow the shape (the D3D device keeps
  the widescreen present flag it was made with);
- 4:3: the title's own 4:3 (bit off); 16:9: the title's own 16:9, nothing changed (the original words written back);
- in between (Screen, e.g. 1.547 or 1.6): the title's rules with this shape's numbers:
  - projection: the widescreen ratio 0.5625 (and its x 0.5, x 1.21 variants) scaled to 1 / shape
    (`nfsu2_wide_ratio`, written to the builder's local before it is read, in the `sub_0004B320` wrapper at return
    `0x000A3518`); types 9 and 10 untouched;
  - 2D: `[0x3996AC]` = 480 x shape, `[0x35CA44]` = 576 / (480 x shape) (the menu un-squeeze);
  - HUD: the offset 320 x (shape x 3/4 - 1) (`nfsu2_wide_shift`; the title's own 106.67 at 16:9, bit-exact
    `0x42D55555`) in the `sub_001243C0` wrapper;
- live HUD: the packages built so far are remembered; when the shape changes, each one still loaded (found with the
  title's own `sub_0013A230`) is moved again by the difference through the title's own `sub_0013A3C0`;
- square pixels and the present area: the renderer's existing use of `xbox_video_aspect()` (unchanged).

When the device was made 4:3 (`RECOMP_WIDESCREEN=0`) the hooks leave the title alone.

**Hor+ (option, off):** `NFSU2_WIDE_VIEW=1` (then `NFSU2_HORPLUS=1`) scales the view camera's angle word (`[[view+0x40]+0xC4]`) by shape x 3/4
for the duration of `sub_000A33F0`, so the vertical angle is the 4:3 one at every shape and the horizontal one grows.
This conflicts with "16:9 like the game's own 16:9": the title's own 16:9 is Vert-. It also widens the car LOD focal
length (`[view+0xC]`) in step with the wider angle. An experiment, not the default.

### Proof

Projection words (`[proj]`, player view type 1, camera settled on the grid):

| Run | Picture | m00 | m11 |
|---|---|---|---|
| world-r5, device made 4:3 (`RECOMP_WIDESCREEN=0`), the true original | 4:3 | `3F9C3E41` (1.220650) | `BFC95D4C` (-1.573160) |
| world-r4 / r3, widescreen device, Picture 4:3 | 1.333 | `3F9C3E41` | `BFC95D4C` |
| world-r2 / r3, Picture 16:9 (the title's own) | 1.778 | `3F9C3E41` | `C00D8400` (-2.211182) |
| world-r2, Picture Screen (display 1728x1117) | 1.547 | `3F9C3E41` | `BFF114C2` (-1.883446) |

4:3 on the widescreen device equals the true original bit for bit; 16:9 is the title's own (nothing changed); Screen
sits between them as the title's rule gives it (m11 / m00 ratio 1.543 vs the title's 1.811 at 16:9 and 1.289 at 4:3,
both of which carry the title's own 1.21 factor).

Frames, same paused place (world-r4, Resort Loop grid, 2560x1600 window shots, Mac window 16:10):
- `shots/world-r4/00-grid-169-detail1.png` (16:9, letterboxed), `03-grid-43.png` (4:3, pillarboxed),
  `04-grid-screen1547.png` (Screen 1.547, near full window);
- the title's pause panel keeps its proportions at every shape (panel width / picture height 1.11 at 4:3 and 16:9):
  square pixels, the menu un-squeezed; nothing is cut at the sides (4:3 shows the same scene width as 16:9, plus
  height: Vert-, as the title does);
- `shots/world-r5/00-grid-device-43-original.png`: the true original 4:3 (another moment of the grid; same panel
  place as r4's 4:3).

HUD (the title hides it in its pause menu, so it was checked driving, world-r3):
- `shots/world-r3/08-racescreen.png` (Screen 1.547), `09-race43.png` (4:3), `10-race169.png` (16:9): minimap,
  speedometer and the lap panel inside the picture at every shape, at the 4:3 safe area at 4:3, at the edges at 16:9;
- the shape was changed mid-race each time and the HUD followed without a new race:
  `[picture] HUD package HUD_SingleRace.fng on screen: moved by -106.67 more (now 0.00)` and back
  (`moved by 106.67 more (now 106.67)`, `moved by -55.39 more (now 51.28)`).
- `Chyron_IG.fng` (the race-start banner) is not loaded later in the race and is not re-shifted then; it is built
  again with the current shape.

Hor+ (`NFSU2_WIDE_VIEW=1` (then `NFSU2_HORPLUS=1`), world-r7, same grid): m11 = `BFC95D4C` (the 4:3 one) at every shape; m00 = 0.915469 at
16:9 (ideal 1.220650 x 0.75 = 0.915488; the angle word is an integer), 1.051947 at 1.547, `3F9C3E41` at 4:3. Frames
`shots/world-r7/00-horplus-169.png`, `01-horplus-screen1547.png`, `02-horplus-43.png`: the scene widens at the 4:3
height, nothing squeezed. A first version scaled the angle itself (not its tangent) and gave m00 0.769 at 16:9, 16 %
too wide; fixed by `nfsu2_hor_plus_word`. Not checked under Hor+: culling at the picture edges while driving, the HUD
(same as without it), cut scenes.

## Not proven

- R5: the race end (results), split screen, the career mode; `NFSU2_PAUSE_TEST` (needs the step lock's race step);
  that NFSU2 never loses a timer firing (watchdog not ported).
- R5: the race clock is the world clock, not a race timer; it reads 0 only through the intro word and the flow. A
  race without an intro sequence (if any) would count as "driving" from the load (the clock moves during the
  countdown); then opening the menu in the countdown sends Start, which the title's own pause accepts.
- R4: no frame shows a later model swap (see above); scenery "640x480 pixels" not traced to A's writer; "drawing
  only" for the car tables' two readers is left to the step logs.
- R7: Screen and the HUD shift were seen at 1.547 only (the display here); 16:10 (1.6) and wider than 16:9 (e.g. 21:9)
  not run. Front end, loading screen and movies at Screen not checked by frame (the 2D width and loading scale are
  written, not looked at). Split screen (ratio x 0.5) not checked. The D3D device keeps the widescreen present flag
  at 4:3 (no visible effect found; the picture at 4:3 equals the original's projection).
- The `[proj]` and `[lod]` numbers come from one place (Resort Loop start); other tracks not checked.
