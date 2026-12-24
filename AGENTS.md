# AGENTS.md: NFS Underground 2 (Xbox) for Mac

## What it is

*Need for Speed: Underground 2* (Xbox, USA) as a native Apple Silicon macOS app by static recompilation. The player
supplies their own disc image. xboxrecomp's lifter turns `default.xbe` into C; our runtime, Metal renderer and Mac host
run it.

- Id `nfsu2` (binary `nfsu2_recomp`), engine variables `RECOMP_*`, game and installer variables `NFSU2_*`.
- Version: 0.2.4 (`VERSION`), released.
- Status: playable (Quick Race, Career, free roam); 30 steps a second, bit-identical races.

## Read first

- [README.md](README.md): "Known issues and limits".
- [docs/PORTING.md](docs/PORTING.md): cause, fix and evidence for every step.
- [docs/settings-audit.md](docs/settings-audit.md): every settings row and its proof.
- [docs/research/](docs/research/): the game's facts with their addresses.
- PORTING "GPL and licence blockers": what keeps the licence from changing.
- The porting kit (https://github.com/sanyokkua/porting-kit): `docs/shared-code.md`, `docs/platforms/xbox.md`,
  `docs/engines/nfs-blackbox.md`, `docs/games/nfs-underground-2-xbox.md`.

## Shared code

- The files listed in `kit.lock` (under `engine/ overlay/ installer/ mac/ tools/ tests/ games/common/`) are the porting
  kit's and are **never edited here**.
- A shared fix goes into the kit first, with its test, then to all ports in batches (the kit's
  `tools/kit_sync.py pull`). `tools/kit_check.py` stops a push or a DMG while a shared file differs.
- This repo owns: `games/nfsu2/` (hooks, seeds, settings table, tests, upgrade, step lock, host glue),
  `installer/installer.json`, `docs/`, README, CHANGELOG, VERSION, the licences and notices.

## Commands

From the repo root; disc files go to the ignored `game/<id>/`.

```sh
python3 -m venv .venv && .venv/bin/pip install 'capstone<6' pytest
tools/build_deps.sh                                          # SDL3, sdl2-compat -> build/deps
python3 mac/copy_disc.py --game nfsu2 <disc image> game/nfsu2
GAME_XBE=game/nfsu2/default.xbe tools/build_release.sh nfsu2 # lift (when stale) and build
tools/relift.sh nfsu2                                        # after a build: full lift again, stub check, rebuild
ctest --test-dir build/release/nfsu2
installer/test.sh
.venv/bin/python -IB -m unittest discover -s tests -p 'test_*.py'
.venv/bin/python -IB -m unittest discover -s games/nfsu2/tests -p 'test_*.py'
(cd engine/xboxrecomp && ../../.venv/bin/python -m pytest tools/recomp tools/disasm)
RECOMP_NO_DIALOG=1 tools/smoke.sh nfsu2 75                   # boot check with frame dumps
HOME=<scratch> tools/play.sh nfsu2                           # play this build
tools/record_play.sh nfsu2 <dir>                             # record a session
tools/record_play.sh --replay nfsu2 <dir>                    # IDENTICAL, or the first tick that differs
tools/make_dmg.sh <disc image>                               # installer DMG, checked for game code
python3 tools/kit_check.py .
tools/publish_check.sh                                       # before every push
```

## Traps

- After a lift: `RECOMP_GEN_DIR="$PWD/build/gen/nfsu2" tools/stubcheck.py nfsu2` (no stub may be real code),
  `tools/switchaudit.py nfsu2`.
- One lift at a time, also across games: the toolkit's intermediate output folders are shared.
- Look at the smoke test's frame dumps: a run can pass and still draw the wrong picture. A replay counts as progress
  only while it is identical to its recording.
- Proof route: `docs/research/step-lock-30.md` section 6 (`NFSU2_SEED=1234ABCD`, the same `NFSU2_PAD_STEPS`,
  `NFSU2_STEP_LOG`), default lock and `NFSU2_FPS60=1`; compare field by field before `|`. Other switches: PORTING.
- `NFSU2_SEED` is a proof tool only (owner's decision): never on for players.
- Take the workspace's game lock for timing and proof runs (`RECOMP_GAME_LOCK=<folder>` for `smoke.sh`); never SIGKILL a
  lock holder; give every worktree its own build folder.
- The 60 fps tweak changes how the cars accelerate: off by default, experimental; 120 fps is not offered.
- Credits changed: keep the About lines (`g_about`, `games/nfsu2/options.cpp`), NOTICE and README Thanks in step.
- A fact sheet for a rewrite holds the game's facts, not an old author's design (the kit's `docs/migration.md`).

## Hard rules

- No game code or data in any commit or release (discs, executables, game files, lifted C).
- No physics or gameplay change in the default. A setting may only make the game better; what cannot be proven is off by
  default and marked experimental. Choices rise from left to right, the original first.
- A change that can touch logic, clock, input or graphics commands: the seeded replay must stay identical before and
  after (step logs), and pictures at the same steps must match or each difference be explained.
- Throwaway `HOME` for every run of a built game or the installer (`RECOMP_NO_DIALOG=1` when scripted). Never touch real
  saves. Never run Windows executables. Stop only your own processes, by id, never by name pattern.
- Own code only: no code from other ports; ideas and facts may be used. Draw with Metal directly.
- Small commits on a feature branch. No push, tag, release or repository change without the owner's OK, each time. No
  attribution lines in commits.
- After a piece of work, update README (status, known issues), CHANGELOG, the porting log, settings audit,
  `.recomp.json` and the kit's game notes.
- Licence: GPL-3.0-or-later as a whole (inherited GPL parts), own files MIT (SPDX line); keep every licence and credit
  (NOTICE, THIRD_PARTY_NOTICES.md).
