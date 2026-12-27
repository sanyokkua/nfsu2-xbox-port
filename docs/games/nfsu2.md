# Game notes: Need for Speed: Underground 2 (Xbox)

Facts about this game for developers and AI agents. How each was found: [the log](../PORTING-nfsu2.md).

## The game

| | |
|---|---|
| Developer, publisher | EA Black Box, Electronic Arts |
| Year | 2004 ([Wikipedia](https://en.wikipedia.org/wiki/Need_for_Speed:_Underground_2)) |
| Engine | EA Black Box engine (porting kit: `docs/engines/nfs-blackbox.md`) |
| Original picture and speed | 640x480; races run one step every two NTSC vblanks, about 30 a second |
| Files the port uses | `default.xbe` (the program) and the folders `B3` and `NFSUNDER` |

## Supported discs

| Version | Works | Program | SHA-1 or SHA-256 of the program |
|---|---|---|---|
| Xbox, USA, title id `0x4541005A` | yes | `default.xbe`, 4,038,656 bytes | SHA-1 `428b5a70b9400f19cc5be7679db6c72a6f80a1c9` |
| European and Japanese editions | no | another program | |

How the installer recognises the disc: the title id and the digests of the program's sections
([`games/nfsu2/game.json`](../../games/nfsu2/game.json), `mac/xbe_check.py`), not the digest of the whole file.

## What is special in this game

- **Clock.** The game takes one step per frame, with the time of the previous frame. The port gives it the Xbox's flip
  interval in NTSC vblanks ([research](../research/step-lock-30.md)).
- **Frame Rate 60** halves the step. It is a Tweak, off by default ([research](../research/step-lock-60.md)). There is no 120 fps: the game
  takes steps of at least 1/60 s.
- **Aspect Ratio.** The game's own 16:9 keeps the 4:3 width and shows less above and below. The **Wide view** setting adds Hor+.
- **Own Options rows.** Resolution Scale, Aspect Ratio and Car Reflections are also in the game's Options > Video.
- **Saves:** `saves/xboxrecomp/UDATA/4541005a` and `TDATA`. An update from 0.1.x copies them there from `game/`.
- **Settings files:** `player/nfsu2x_options.txt` (Resolution Scale, Anti-Aliasing, Anisotropic Filtering, Square Pixels, Car Reflections,
  volume levels) and `player/settings.ini` (every other row, and the keys).

## Traps

| What happens | Why | What to do |
|---|---|---|
| The race does not replay the same way | The race start can move by a step with load timing | Compare the clock at race step 0 before you compare the rest |
| A proof run is exact but a player's run differs | `NFSU2_SEED` gives sound and one particle emitter their own random state | Use `NFSU2_SEED` for proofs only, never for players |
| The HUD stays in the middle after an Aspect Ratio change | The game only moves HUD packages when its widescreen byte is set | Keep the byte set; the hook skips the move at 4:3 |
| A frame dump from `RECOMP_FB_DUMP` is black | It reads guest memory, and Metal draws elsewhere | Use `RECOMP_GL_DUMP=<prefix>,<every n>` |

## Addresses and hooks

Valid only for the program above. How we know: read in the code, seen in a run, or concluded. More in
[research](../research/world-facts.md).

| What | Address | How we know |
|---|---|---|
| Main loop, one pass per frame | `sub_0018A8C0` | read in the code |
| Game step, takes the frame time | `sub_001890C0` | read in the code |
| Game flow (3 front end, 6 racing) | `0x428E34` | seen in a run |
| World clock, stops in the pause menu | `0x3A4C74` | seen in a run |
| Random state | `0x38E094` | read in the code |
| Controller read, `XInputGetState` | `sub_00337EEC` | read in the code |
| Projection, reads the video flags every frame | `sub_000A33F0` | read in the code |
| HUD side shift | `sub_0013A3C0` | read in the code |
| Widescreen byte | `0x406CD4` | seen in a run |
| Public Swap of the graphics library | `sub_002EB7F0` | read in the code |
| Scenery detail size | `sub_001C6900` | read in the code |
| Options > Video builder | `sub_000CE8D0` | read in the code |
| Volume levels block | `0x406CE8` | read in the code |
| Streaming lock | `0x42876C` | read in the code |
| Asynchronous files: call back when done | `sub_002535AC` | read in the code |

## Fixes

| Problem | Cause | Fix | Log |
|---|---|---|---|
| x87 80-bit values loaded wrong | lifter | exact 80-bit loads | [7](../PORTING-nfsu2.md#7-lifter-x87-80-bit-operands) |
| Races changed with the Mac's frame rate | the step took the Mac's frame time | Xbox step lock | [19](../PORTING-nfsu2.md#19-game-clock-xbox-step-lock) |
| Locked shop parts opened | a lifter flag join | the lifter keeps each path's flags | [32](../PORTING-nfsu2.md#32-a-locked-shop-category-opened-a-lifter-flag-join) |
| Hard light and dark bands on the road | ambient occlusion, an effect the game does not have | Bloom works without it | [33](../PORTING-nfsu2.md#33-no-ambient-occlusion-hard-bands-on-the-road) |
| Rarely the game stood still before the opening movie | the game takes two locks in crossed order | the streaming lock always first | [39](../PORTING-nfsu2.md#39-the-game-could-stand-still-for-ever-in-a-movie) |
