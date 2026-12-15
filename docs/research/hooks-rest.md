# NFSU2 hooks: movies, volumes, Options > Video rows

Written 2026-12-16. NTSC-U XBE only. [log] = seen in a run log, [shot] = seen in a frame, [inferred] = read from the
disassembly, not seen run.

## Movies

- The intro movies are `MOVIES\ealogo.vp6`, `THX_LOGO.vp6`, `PSA.vp6` and `FMVOpening.vp6`; the title builds each path
  with `sub_00129610` (cdecl buffer, size, name) [log].
- The lifted VP6 decoder (`sub_002618F0`, cdecl decoder, data, size, width, height) is fast enough on an M1 Pro:
  FMVOpening 2.8-3.2 ms mean per frame, worst 3.9-5.6 ms, 30.0 frames a second; PSA 3.5-9.9 ms mean, worst 45 ms, 29.1-30.4
  frames a second while other builds loaded the machine (load average 8) [log, run hooks-mv1]. No FFmpeg and no native
  colour rows are needed. Colours are right (EA, THX, PSA, FMVOpening frames) [shot]. Movie black is the title's studio
  range from its own tables (dark grey against the black bars); not changed.
- Hold A for 1.5 s to skip: a movie is on while `[0x3FBBF4]` is set and `[0x3FBBFC]` is 1; the skip sends the title's
  own "cannot play" message (thiscall `sub_00166300` on the front end `0x406C60`, message `0xC3960EB9`, 0, as
  `sub_0016CD70` does). Once per movie, armed again by the next file name or decoder. The A level comes from the
  title's own pad reads (`sub_00337EEC`, XINPUT_STATE +6), so pads, keyboard and scripts all count.
  Skipped: ealogo, THX_LOGO, FMVOpening [log]. No progress bar: the renderer has no hook for one. `NFSU2_SKIP=0` off.

## Volumes

- The six levels are floats in the block `0x406CE8` (+4 speech, +8 menu music, +0xC game music, +0x10 effects, +0x14
  engine, +0x18 tires), handed to the audio manager `[0x391F84]` by `sub_00076A70` (thiscall, block, ret 4) from each
  Audio slider and from the profile load (`sub_00141070`, return `0x00141262`) [inferred]. The manager keeps a pointer
  to the block (+0x38, set in `sub_00076AE0`) and reads it live (`0x132C32`) [inferred].
- Kept in `nfsu2x_options.txt` as `volume_speech|menu|game|effects|engine|tires=<0..1>`. A slider change saves [log];
  the saved levels go back in at the profile load and, for a player without a profile, once at start [log].
  The installer renames the 0.1.5 lines (`menu_music` ...) to these keys.

## Options > Video rows

- `sub_000CE8D0` builds Options > Video (Screen Size only, plus the colour calibration panel). Three rows are added
  after it: Resolution Scale (1x .. 8x), Picture (4:3, 16:9, Screen) and Car Reflections (Off, On), built like the
  Gameplay screen's rows (`sub_0003ED50(0x54)`, `sub_0012AF20`, `sub_0015B2E0`) with private copies of the Speedometer
  Units row's method table `0x34EFD0`. Their message (`sub_000B5140`) and refresh (`sub_000B51A0`, thiscall, no stack
  arguments) methods are wrapped. The calibration panel's three objects are hidden.
- Text: the title's lookup `sub_001105C0` (hash in edx) answers the port's own hashes `0x4E465300 + n` with strings in
  guest memory; Off/On are the title's `0xCCFA`/`0x63C`. No language-chunk patch.
- Each row changes the same value as the settings menu (scale and reflections through `nfsu2_option_set`, Picture
  through the menu's own row), live [shot]; a change in the settings menu shows in the game's row at the next frame.
- Not offered: Vibration (no rumble scale in this runtime, and no settings-menu row), Anti-Aliasing, Anisotropic and
  Square Pixels (settings menu only).
