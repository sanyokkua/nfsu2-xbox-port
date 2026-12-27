# Development

Build, run, test and release. How the parts fit together: [Architecture](architecture.md). Rules: [AGENTS.md](../AGENTS.md).

## What you need

- A Mac with Apple Silicon, macOS 15 or newer, Apple's Command Line Tools and [Homebrew](https://brew.sh).
- Your own disc image of the supported version ([game notes](games/nfsu2.md#supported-discs)).

## Build and run

From the root of the repository. Disc files go to the ignored folder `game/<id>/`.

```sh
brew install cmake ninja
python3 -m venv .venv && .venv/bin/pip install 'capstone<6' pytest
tools/build_deps.sh                                          # SDL into build/deps
/usr/bin/python3 -IB mac/copy_disc.py --game nfsu2 <disc image> game/nfsu2
GAME_XBE=game/nfsu2/default.xbe tools/build_release.sh nfsu2   # translate and build
HOME=<throwaway folder> tools/play.sh nfsu2                  # play this build
```

After a change to the seeds or the translator:

```sh
tools/relift.sh nfsu2                                        # full translation again, stub check, rebuild
RECOMP_GEN_DIR="$PWD/build/gen/nfsu2" .venv/bin/python tools/stubcheck.py nfsu2
.venv/bin/python tools/switchaudit.py nfsu2                  # must report 0 short switches
```

## Tests

```sh
ctest --test-dir build/release/nfsu2
RECOMP_NO_DIALOG=1 tools/smoke.sh nfsu2 75                   # start the game; look at the pictures it saves
installer/test.sh
.venv/bin/python -IB -m unittest discover -s tests -p 'test_*.py'
.venv/bin/python -IB -m unittest discover -s games/nfsu2/tests -p 'test_*.py'
(cd engine/xboxrecomp && ../../.venv/bin/python -m pytest tools/recomp tools/disasm)
```

To compare two builds, record a session with `NFSU2_PAD_RECORD=<file>`, replay it with `NFSU2_PAD_REPLAY=<file>` in both, and compare the race steps of the
two `NFSU2_STEP_LOG` files without the field `in=`: that is the Mac's own frame time. `tools/record_play.sh --replay` compares `in=` too, so it reports a
difference for equal races of this game. The whole route: [step-lock-30.md](research/step-lock-30.md), section 6.

For a proof that a race did not change, follow [step-lock-30.md](research/step-lock-30.md), section 6.

## Diagnostics

| Variable | What it does |
|---|---|
| `NFSU2_NO_UI=1` | the installer without a window |
| `NFSU2_IMPORT_ISO`, `NFSU2_INSTALL_DIR`, `NFSU2_DATA_DIR` | its disc image, the folder for the app, the folder of the game files. With a throwaway `HOME` it stops unless `NFSU2_INSTALL_DIR` is set |
| `NFSU2_ACTION` | `install`, `rebuild` or `remove` |
| `NFSU2_DELETE_SAVES=1` | `remove` deletes saves and settings too |
| `NFSU2_STOP_AFTER=<step>` | stop after an install step |
| `NFSU2_OVERLAY_SCRIPT="<seconds>:<action>,..."` | drive the settings menu |
| `NFSU2_OVERLAY_SHOT=<prefix>` | where `shot` in that script saves its pictures |
| `RECOMP_NO_DIALOG=1` | a fatal message goes to the log, not to a window |
| `RECOMP_GAME_DIR` | the folder with the game's files (a test run) |
| `RECOMP_GAME_LOCK=<folder>` | `smoke.sh` waits for this lock: one game at a time |
| `RECOMP_FPS_LOG=1`, `RECOMP_FRAME_CSV=<file>` | frame times |
| `RECOMP_GL_DUMP=<prefix>,<every n>` | save frames |
| `RECOMP_PAD_SCRIPT`, `RECOMP_PAD_PRESS` | scripted controller input |
| `NFSU2_SEED=<hex>` | fixed random state, for proofs only |
| `NFSU2_PAD_STEPS` | input at fixed race steps |
| `NFSU2_STEP_LOG=<file>` | one line per game step |
| `NFSU2_SHOTS=<stem>:<step>,...` | pictures at fixed race steps |
| `NFSU2_PAD_RECORD`, `NFSU2_PAD_REPLAY` | record and replay the controller |
| `NFSU2_PAUSE_TEST`, `NFSU2_PROBE`, `NFSU2_WATCH`, `NFSU2_STALL` | proof tools ([log](PORTING-nfsu2.md#20-determinism)) |
| `NFSU2_FPS60=1`, `NFSU2_WIDE_VIEW=1`, `NFSU2_DETAIL_DISTANCE`, `NFSU2_MOTION_BLUR` | set a settings row |
| `NFSU2_SKIP=0` | no hold-A movie skip |

## Make the installer

```sh
tools/make_dmg.sh <disc image>   # needs committed files; checks that no game code is inside
```

It writes `build/dmg/NFS-Underground-2-<version>.dmg` and its `.sha256`.

## Release

1. Change the version in `VERSION`, `installer/installer.json`, `games/nfsu2/menu.json` and `README.md`, and write `CHANGELOG.md`.
2. `python3 tools/kit_check.py .` and `tools/publish_check.sh`.
3. In the porting kit: `/usr/bin/python3 -IB tools/docs_check.py --release <this repo>`.
4. Make the installer, install from it with a throwaway `HOME`, play.
5. Push, tag and release only after explicit approval.

The full list: the porting kit's [release-and-installer.md](https://github.com/sanyokkua/porting-kit/blob/main/docs/release-and-installer.md).
