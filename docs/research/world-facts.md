# Picture and world: pause, detail distance, picture shape

Facts about the USA `default.xbe` (SHA-1 `428b5a70...`) and what the port builds on them. How each fact was found is given with it:
**disassembly**, **xref** (a scan of the program for calls and absolute references), **watched** (guest memory read by `NFSU2_WATCH`
in a running game), **frames** (pictures of a run). The parts keep their numbers R5, R4 and R7, because the code names them.

## Dev tool: `NFSU2_WATCH=<dir>`

In `games/nfsu2/hooks.c`, once per rendered frame:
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
| world clock | `[0x3A4C74]` world steps (+1 per world step), `[0x3A4C68]` float seconds, `[0x428A00]` ~4000/s; updated at `0x184257-0x1842D9` (in `sub_00184150`), reset at race load (near `0x180B13`); all three frozen in the title's pause menu | disassembly + watched (snapshots in pause equal; it stops 3 steps after a Start press and resumes after Resume Race) |
| scripted camera | `[0x38DBB0]` (also +0x18, +0x30 of it) is set from the race intro through the countdown to about 3 s after the green light (race step 0 to about 419 on the test grid; green at about 330) | watched |
| Start in that time | the intro's fly-by ignores it; from the countdown on it opens the title's Pause menu | tried with the controller at race steps 40, 150 and 270 |

Not found: a race timer that reads 0 before the green light. A search of all 64 MB for floats and ints growing at the
rates of a race time (seconds, 1/30, 1/60, 1/1000, 1/3600, 1/4000) and for start stamps found only the world clock,
which counts from the race's load. (`0x3FB570` stops in pause too, but it is a draw counter.)

### Design (`games/nfsu2/host.c`, `nfsu2_pause_pad_state`)

- It runs after each successful `XInputGetState` (wrapper `sub_00337EEC` in `hooks.c`) and decides once per game step (a
  change of `[0x4289C0]`). The decision itself is `nfsu2_pause_read` in `logic.c`, unit-tested.
- Race clock = `[0x3A4C74]` when the flow is 6, else 0. "Driving" = the clock moved since the last step.
- When the menu opens while driving, Start (`0x10`) is OR-ed into the gamepad's buttons and the packet number changed.
- When the press is not taken while the scripted camera runs, it is sent again as long as the menu stays open.

No code in this program references the timer wake word that NFS Underground needs, so there is no timer watchdog.

### Proof

- Opened while driving: `Start sent`, then `the game is paused (race clock stopped at 929)`. The title's Pause menu ("Resume Race") is on the
  screen after the settings menu closes. Opened again there: no second Start.
- Opened at race step 270 (countdown): paused at once. Opened at step 40 (fly-by): the sixth press is taken, at step 276.
- Against a pause by the controller the race goes on exactly the same (PORTING-nfsu2.md, section 21).
- `NFSU2_PAUSE_TEST=<race step>:open|close|shot,...` repeats it at fixed race steps.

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

### Design (`games/nfsu2/hooks.c`)

`nfsu2_detail_distance` (the row, or `NFSU2_DETAIL_DISTANCE`) is read every frame before the title's frame:
- scenery: the `sub_001C6900` wrapper multiplies the size by the factor (`nfsu2_detail_size`), so each model and the
  cut-offs hold that many times as far;
- cars: the nine table floats are divided by the factor (checked once against the original values; if they differ the
  cars keep the original distances and a line says so).

Factors 1, 2, 4, 6, 8; 1 writes back the original values (bit-exact).

### Proof

- Live and exact: on the start grid of Resort Loop the scaled sizes equal the title's own at factor 1. At 8 about 39,000 more scenery sizes per
  60 frames pass the highest cut-off (`[lod]` lines).
- Drawing only: the step logs at Original, 4x and 8x are identical, and a taxi 40 m ahead changes from the coarse to the detailed model
  ([settings audit](../settings-audit-nfsu2.md#3-detail-distance-default)).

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

### Design (`games/nfsu2/hooks.c`, `picture_frame` and wrappers)

One value, the shape of the frame being drawn (`xbox_video_frame_aspect()`, from the Aspect Ratio row: 4:3, 16:9 or the screen's own shape), is
read every frame before the title's frame:
- widescreen rules on above 4:3: bit 0 of `[0x3EA5DC]` follows the shape (the D3D device keeps the widescreen present
  flag it was made with). Byte `[0x406CD4]` is always 1, so every HUD package passes `sub_0013A3C0`; at 4:3 its wrapper
  only remembers the package;
- 4:3: the title's own 4:3 (bit off); 16:9: the title's own 16:9, nothing changed (the original words written back);
- in between (Screen, e.g. 1.547 or 1.6): the title's rules with this shape's numbers:
  - projection: the widescreen ratio 0.5625 (and its x 0.5, x 1.21 variants) scaled to 1 / shape
    (`nfsu2_wide_ratio`, written to the builder's local before it is read, in the `sub_0004B320` wrapper at return
    `0x000A3518`); types 9 and 10 untouched;
  - 2D: `[0x3996AC]` = 480 x shape, `[0x35CA44]` = 576 / (480 x shape) (the menu un-squeeze);
  - HUD, on every wide shape: the offset 320 x (shape x 3/4 - 1) + 40 (`nfsu2_hud_edge_shift`: 146.67 at 16:9; the
    title's own is 106.67) in the `sub_001243C0` wrapper;
- live HUD: the packages built so far are remembered; when the shape changes, each one still loaded (found with the
  title's own `sub_0013A230`) is moved again by the difference through the title's own `sub_0013A3C0`;
- square pixels and the present area follow the same shape in the renderer.

When the device was made 4:3 (`RECOMP_WIDESCREEN=0`) the hooks leave the title alone.

**Wide view: Hor+** (`NFSU2_WIDE_VIEW=1`; the default is the game's own, 0). The projection builder reads the camera's angle word
(`[[view+0x40]+0xC4]`) twice. The word is widened by shape x 3/4 (its tangent) for the horizontal read and put back before the vertical
one, so the vertical angle is the 4:3 one at every shape. The focal length for the car models reads the original word.

### Proof

Projection words (`[proj]`, player view type 1, camera settled on the grid):

| Run | Shape | m00 | m11 |
|---|---|---|---|
| device made 4:3 (`RECOMP_WIDESCREEN=0`), the true original | 4:3 | `3F9C3E41` (1.220650) | `BFC95D4C` (-1.573160) |
| widescreen device, 4:3 | 1.333 | `3F9C3E41` | `BFC95D4C` |
| 16:9 (the title's own) | 1.778 | `3F9C3E41` | `C00D8400` (-2.211182) |
| Screen (display 1728x1117) | 1.547 | `3F9C3E41` | `BFF114C2` (-1.883446) |

4:3 on the widescreen device equals the true original bit for bit; 16:9 is the title's own (nothing changed); Screen
sits between them as the title's rule gives it (m11 / m00 ratio 1.543 vs the title's 1.811 at 16:9 and 1.289 at 4:3,
both of which carry the title's own 1.21 factor).

Frames at the same paused place (Resort Loop grid):
- the title's pause panel keeps its proportions at every shape, and nothing is cut at the sides (4:3 shows the same scene width as
  16:9, plus height);
- driving, the minimap, the speedometer and the lap panel are inside the picture at every shape: at the 4:3 safe area at 4:3, at the
  edges at 16:9;
- a change of shape during a race moves the HUD at once (`[picture] HUD package HUD_SingleRace.fng on screen: moved by ...`).
  `Chyron_IG.fng` (the race-start banner) is not loaded later in the race; it is built again with the current shape.

Hor+, same grid: m11 = `BFC95D4C` (the 4:3 one) at every shape; m00 = 0.915469 at 16:9 (ideal 1.220650 x 0.75 = 0.915488; the angle word
is an integer), 1.051947 at 1.547, `3F9C3E41` at 4:3. The scene widens at the 4:3 height, nothing is squeezed. The angle's
tangent must be scaled, not the angle: scaling the angle itself is 16 % too wide.

## Not proven

- R5: the race end (results), split screen, the drag and drift starts.
- R4: where the scenery's scale A (`[object+0x80]`) is written, so that its unit is 640x480 pixels is concluded from the code's shape.
- R7: Screen and the HUD shift were seen at 1.547 only. Shapes of 1.6 and wider than 16:9 were not run. Front end, loading screen and movies
  at Screen were not checked by frame, split screen (ratio x 0.5) neither. Under Hor+ the picture's edges while driving and cut
  scenes were not checked.
- The `[proj]` and `[lod]` numbers come from one place (Resort Loop start).
