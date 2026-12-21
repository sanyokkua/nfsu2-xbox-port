# AGENTS.md: NFS Underground 2 (Xbox) for Mac

*Need for Speed: Underground 2* (Xbox, USA) as a native Apple Silicon macOS app, by static recompilation: xboxrecomp's
lifter turns the game's `default.xbe` into C, a runtime stands in for the Xbox (kernel, NV2A graphics chip, audio, USB pad),
a Metal renderer and a Mac host draw and run it. The player supplies their own disc image; the DMG holds no game code.
Read [README.md](README.md) first (Known issues and limits), then [docs/PORTING.md](docs/PORTING.md) (how it was made, the
evidence, the licence blockers), [docs/settings-audit.md](docs/settings-audit.md) and [docs/research/](docs/research/) (the
game's facts with their addresses). Method, platform and engine notes: the porting kit
(https://github.com/sanyokkua/porting-kit): `docs/games/nfs-underground-2-xbox.md`, `docs/platforms/xbox.md`,
`docs/engines/nfs-blackbox.md`, `docs/migration.md`.

The engine, overlay, installer and tools are those of the sibling NFS Underground port
(https://github.com/sanyokkua/nfsu-xbox-port, `e5b7d5d`); a fix there is usually a fix here, and the other way round.

## Status (0.2.3 unreleased, 2026-12-21)

| Area | Status |
|---|---|
| Boot, movies, menus, Quick Race, Career, free roam | work on an M1 Pro, macOS 27 (scripted input; owner play tests 2026-12-16/17/19, no open glitch) |
| Game speed | the Xbox's step lock: 30 steps a second, bit-identical races (`docs/PORTING.md` "Game clock", "Determinism") |
| 60 fps tweak | experimental, off by default; cars take about 3-6 % longer to reach 60 and 100 km/h; 120 fps not offered (the title's 1/60 floor makes it 2x) |
| Settings menu (kit overlay) | HP1's overlay (39ef497, byte-identical `overlay/`): pointer hidden over the game at once, Resolution Scale with sizes, tiers and the display's best step, first start at that step capped at 6x (measured); every row live (no restart); every row proven or marked in `docs/settings-audit.md`; bench ladder there |
| Pause from the menu | in a race, from the start countdown on; not during the intro fly-by or the title's own pause |
| In-game Options > Video | Resolution Scale, Picture, Car Reflections rows, in step with the settings menu |
| Installer (kit) | HP1's app (schema 2, one game `nfsu2`); Swift tests 143/143, Python tests 136/136; headless clean install and the update from 0.2.2 (saves and settings kept) checked from the DMG on 2026-12-21; Stop, Remove and the 0.1.5 update checked on 0.2.1 |
| Own code | the game layer (`engine/src/nfsu2_*`) written clean-room from fact sheets; engine, renderer, host and kernel are NFSU1's own |
| HP1 backport (0.2.3) | engine fixes (`docs/PORTING.md` sections 36, 38) and the overlay and installer (sections 37, 38); races identical to master, also under CPU load and a 3 s stall (no APU lock needed) |
| FlatOut backport (0.2.1) | lifter, kernel, renderer, sound and overlay fixes from `flatout-xbox-port`; races identical to 0.2.0 (proof race, owner replay); `docs/PORTING.md` section 35 |
| Effects | Off / Bloom; Bloom + AO removed 2026-12-17 (it shaded road in bands, `docs/PORTING.md` section 33) |
| Not done | performance on one M1 Pro (with 60 fps: 3x steady, 4x dips in tyre smoke); remaining unlicensed upstream (below) |

## Layout

- `engine/`: `src/` the game's hooks (`nfsu2_hooks.c`), the step lock (`nfsu2_steplock.c`), pure decisions with unit tests
  (`nfsu2_logic.c`), the pause and host glue (`nfsu2_host.c`), the game's Options rows (`nfsu2_options_game.c`), the Mac
  host (`src/apple/`), the options table (`src/overlay/nfsu2_options.cpp`); `xboxrecomp/` the runtime and lifter (sp00nz's,
  with nfsu1-sw's and our changes); `gen/` the translated code (ignored, never committed); `config/seed_functions.json`
  seeds; `tests/` CTest sources.
- `overlay/` the kit's settings menu (Dear ImGui, Roboto). `installer/`, `mac/` the kit's installer app, its probe and the
  scripts it runs on the player's Mac (disc check, copy, build, icon, app). `tools/` dependencies, release build, relift and
  stub check, smoke, play, bench, DMG, publish check. `tests/` DMG and script tests. `docs/` porting log, settings audit,
  research, DMG read-me, screenshots.
- The binary is `nfsu2_recomp`; every variable has the `NFSU2_` prefix (the installer's too).

## Build, test, DMG

- Dependencies: `tools/build_deps.sh` (SDL3, sdl2-compat into `build/deps`); `python3 -m venv .venv && .venv/bin/pip install 'capstone<6'`.
  The disc's files: `python3 mac/copy_disc.py <image> game/extracted`.
- Build: `tools/build_release.sh` (translate, stub check, build; stops when a stub is real code). After a seed change:
  `tools/relift.sh`. Tests: `ctest` in the build folder; installer: `installer/test.sh`; scripts:
  `python3 -IB -m unittest discover -s tests -p 'test_*.py'`.
- Boot check: `tools/smoke.sh` (75 s). Play: `tools/play.sh`. Frame times: `tools/bench.sh <binary> <stage> <label>` on a quiet Mac.
- DMG: `tools/make_dmg.sh`, checked by `tests/dmg_no_game_code.sh`. Before every commit and push: `tools/publish_check.sh`
  (unpiped).

## Proof tools (all off unless set)

| Variable | What |
|---|---|
| `NFSU2_SEED=<hex>` | sets the game's random state when the opponents are picked and at the race setup, fixes the game clock and the 60 Hz counter there, waits `NFSU2_LOAD_WAIT` ms (3000) so the load ends in the same step, and puts the sound code's and one particle emitter's draws on a state of their own (`NFSU2_SOUND_RNG`). Proof only (owner's decision 2026-12-16): never on for players |
| `NFSU2_PAD_STEPS=<file>` | the pad state `XInputGetState` returns in a race, keyed by race step (buttons, analog buttons, left stick) |
| `NFSU2_STEP_LOG=<file>` | one line per main-loop step: flow, race step, ticks, step, game clock, 60 Hz counter, floor, random state, all 16 car bodies (before `\|`); host facts after it |
| `NFSU2_STALL=<race step>:<ms>` | a host stall at that race step |
| `NFSU2_PROBE=1\|2` | prints each clock reader's and random draw's call site the first time it runs in a race (2: in every flow) |
| `NFSU2_SHOTS=<stem>:<step>,...` | the picture (and `RECOMP_GL_DUMP_SURF` targets) at those race steps |
| `NFSU2_WATCH=<dir>` | flow and intro changes, `[proj]` and `[lod]` lines; request files `peek`, `snap`, `shot`, `key`, `f1` drive a run without a keyboard |
| others | `NFSU2_MEMDUMP`, `NFSU2_FLIP_STATS`; test switches `NFSU2_STEP_LOCK=0\|30\|60`, `NFSU2_STEP_CLOCK=0`, `NFSU2_SKIP=0`; `NFSU2_OVERLAY_SCRIPT`, `NFSU2_OVERLAY_SHOT`, `NFSU2_SMOKE_SECONDS`, `NFSU2_PAD_HOTPLUG_TEST`; renderer `RECOMP_MTL_BLUR_LOG=1`, `RECOMP_DRAW_STATS`, `RECOMP_GL_DUMP`, `RECOMP_FPS_LOG`, `RECOMP_FRAME_CSV` |

The proof route: `docs/research/step-lock-30.md` section 6 (Quick Race, Circuit, Resort Loop, Peugeot 206, `NFSU2_SEED=1234ABCD`,
the same `NFSU2_PAD_STEPS`), compared field by field before `|`.

## Working rules

- **Shared game lock.** One game process at a time on this Mac, across all sessions and worktrees: take the workspace's
  lock directory (`scratch/nfsu-game.lock`, made with `mkdir`; if it exists, wait) before starting the game and remove it
  when the process has exited (`trap ... EXIT INT TERM`; never SIGKILL a lock holder). Give every worktree its own build folder.
- **Throwaway `HOME`** for every run of the built game or the installer; set `NFSU2_GAME_DIR` to an APFS clone of the disc's
  files. Never touch `~/Library/Application Support/NFS Underground 2` of the owner or anything in the games folder.
- **No game code or data** in a commit or release: no discs, `default.xbe`, `engine/gen/`, game files. Never run anything
  from an untrusted unpacked copy.
- **Clean-room rule for foreign code.** Do not copy, translate or "adapt" code from other ports (nfsu2-sw, nfsu2-ios,
  NFSU2Deadware, this repo's own 0.1.x tree, nfsu1-android, any other port) into this repo. Ideas and facts may be used; a
  change that would come from their code is written from a behaviour description by someone who has not seen that code
  (method: porting kit `docs/migration.md`, "Removing other ports' code"). A fact sheet holds the title's facts, not the old
  author's design (call order, log strings, return addresses, recognition methods). NFSU1's own code (MIT, ours) may be
  shared. Recompilers, emulators and maintained MIT libraries stay, credited. Keep NOTICE, THIRD_PARTY_NOTICES.md, the
  README's Thanks and the About lines (`g_about` in `nfsu2_options.cpp`) in step with what is really in the tree.
- **Determinism check before merging engine changes** (anything in `engine/src`, `engine/xboxrecomp`, the lifter or the
  overlay glue that can touch the game's logic, clock, input or graphics commands): run the proof route above with the
  build before and after, default lock and `NFSU2_FPS60=1`: every car, the clocks and the random state must be identical
  word by word. Any difference is a bug until explained. No physics or gameplay change: the 60 fps tweak is the only,
  labelled exception.
- **A setting may only make the game better, never worse.** What cannot be proven goes off by default and is marked
  experimental. Choices rise from left to right, the original first. Keep `docs/settings-audit.md` equal to the README table.
- **Copy protection:** none to remove here. Do not add anything about it.
- Measure before claiming; say what was not verified. A fix that removes a feature is not a fix. Facts, absolute dates, no
  local paths or personal data in docs.
- **Git:** small commits on a feature branch; local merges into `master` are fine; `tools/publish_check.sh` before each
  commit. Push, tag, release or a visibility change only with the owner's explicit OK, each time. No attribution lines in commits.

## Docs to update after each piece of work

`README.md` (status table, Known issues and limits, settings table), `CHANGELOG.md`, `VERSION` and `installer/installer.json`
(same version), `docs/PORTING.md` (cause, fix, evidence, licence blockers), `docs/settings-audit.md` for changed rows,
`.recomp.json` (validate against https://recomp.fyi/schema/v1.json), `NOTICE`, `THIRD_PARTY_NOTICES.md` and `g_about` for
credits, and the porting kit's `docs/games/nfs-underground-2-xbox.md` and the generic lessons.

## Licence blockers (details: `docs/PORTING.md`, "GPL and licence blockers")

- nfsu1-sw (lifter and runtime fixes) and nfsu2-ios (generic engine changes, as far as they remain): no license file
  upstream; used with credit under GPL-3.0-or-later. Write them again, or get the authors' leave, before any other licence.
- xemu's APU in xboxrecomp: LGPL-2.1-or-later; keep it relinkable (object files in the installer kit).
- cherepavel's nfsu1-android is GPL-3.0-or-later: ideas only, no code.

## Links

- Releases: https://github.com/sanyokkua/nfsu2-xbox-port/releases
- Sibling port of the same engine: https://github.com/sanyokkua/nfsu-xbox-port
