# Movies, volumes, Options > Video rows

Facts about the USA `default.xbe`. [log] = seen in a run's log, [shot] = seen in a frame, [inferred] = read from the disassembly, not seen run.

## Movies

- The intro movies are `MOVIES\ealogo.vp6`, `THX_LOGO.vp6`, `PSA.vp6` and `FMVOpening.vp6`; the title builds each path
  with `sub_00129610` (cdecl buffer, size, name) [log].
- The lifted VP6 decoder (`sub_002618F0`, cdecl decoder, data, size, width, height) is fast enough on an M1 Pro:
  FMVOpening 2.8-3.2 ms mean per frame, worst 3.9-5.6 ms, 30.0 frames a second; PSA 3.5-9.9 ms mean, worst 45 ms, 29.1-30.4
  frames a second on a busy Mac [log]. No other decoder is needed. Colours are right (EA, THX, PSA, FMVOpening frames) [shot]. Movie black is the title's studio
  range from its own tables (dark grey against the black bars); not changed.
- **Hold A for 1.5 s to skip** (any controller, or its key; once per movie; `NFSU2_SKIP=0` turns it off). A movie is on the screen while `[0x3FBBF4]` is
  not 0 and `[0x3FBBFC]` is 1. For a movie it cannot play, the title sends its front end (`0x406C60`) the message `0xC3960EB9` through
  `sub_00166300` (in `sub_0016CD70`); the skip ends a movie the same way. The controller's A level is at +6 of the XINPUT_STATE that `sub_00337EEC` fills, so
  controllers, keyboard and scripts all count. Skipped: ealogo, THX_LOGO, FMVOpening [log].
- PSA and the career's first story movie (`scene01.vp6`) end on an A press by the title's own rule, before the 1.5 s hold [log].
- There is no progress bar for the hold.

## Volumes

- The six levels are floats in the block `0x406CE8` (+4 speech, +8 menu music, +0xC game music, +0x10 effects, +0x14
  engine, +0x18 tires), handed to the audio manager `[0x391F84]` by `sub_00076A70` (thiscall, block, ret 4) from each
  Audio slider and from the profile load (`sub_00141070`, return `0x00141262`) [inferred]. The manager keeps a pointer
  to the block (+0x38, set in `sub_00076AE0`) and reads it live (`0x132C32`) [inferred].
- Kept in `nfsu2x_options.txt` as `volume_speech|menu|game|effects|engine|tires=<0..1>`. A slider change saves [log];
  the saved levels go back in once at start, at the first frame where the audio manager exists and the block holds
  the defaults (non-zero), through `sub_00076A70` as a slider does [log: "(from the file, at start)"; shot: menu music
  at 80 % after a restart]. The hand-over at a profile load (return `0x00141262`) was not seen run.

## Options > Video rows

- `sub_000CE8D0` builds Options > Video (Screen Size only, plus the colour calibration panel). Three rows are added
  after it: Resolution Scale (1x .. 8x), Aspect Ratio (4:3, 16:9, Screen) and Car Reflections (Off, On, Every frame),
  built like the Gameplay screen's rows (`sub_0003ED50(0x54)`, `sub_0012AF20`, `sub_0015B2E0`) and given the Speedometer Units row's
  own method table `0x34EFD0`. Only that table holds its message (`sub_000B5140`, slot 1) and refresh (`sub_000B51A0`,
  slot 3, thiscall, no stack arguments) methods, and the title calls them only through it [inferred: no direct call, no
  other table]. Both are wrapped and tell the port's rows by their address, kept from the build until the row's
  destructor (`sub_0012B7E0`, slot 0) [log]. The calibration panel's three objects are hidden.
- Text: the title's lookup `sub_001105C0` (hash in edx) answers the port's own hashes `0x4E465300 + n` with strings in
  guest memory; Off/On are the title's `0xCCFA`/`0x63C`. No language-chunk patch.
- Each row changes the same value as the settings menu (scale and reflections through `nfsu2_option_set`, Aspect Ratio
  through the menu's own row), live [shot]; a change in the settings menu shows in the game's row at the next frame
  [shot]. The rows are forgotten when the screen's list frees them (`sub_0012B7E0`); leaving and opening the screen
  three times showed no fault [log].
- Only in the settings menu: Anti-Aliasing, Anisotropic Filtering and Square Pixels.

## Free roam (career start)

- Career from the main menu, new profile, `scene01.vp6`, then the world at the Bayview speedway car park (flow 6):
  driving at 47 mph in second gear [shot], 30.0 frames a second over 27 s and 30.2 over 5 s (frame counter against
  wall clock) [log]; no fault in 4 minutes. The dpad opens the phone (SMS) screen, as on the Xbox.
