# The installer app

The porting kit's own macOS installer (SwiftUI, MIT), the same in every port of this series. This port gives it a config
(`installer.json`) and two programs: a **probe** (reads the disc image or folder) and an **install script** (does the
work). The app shows the screens, keeps the manifest, and rolls back exactly what a run wrote. The spec is the porting
kit's [docs/release-and-installer.md](https://github.com/sanyokkua/porting-kit/blob/main/docs/release-and-installer.md)
section 2.

## Files

| File | What it is |
|---|---|
| `Package.swift` | Swift package: library `InstallerCore`, app `InstallerApp`, tests `InstallerCoreTests`. No third-party packages. |
| `Sources/InstallerCore/` | Everything except the windows: config, probe result, line protocol, manifest and `paths.ini`, rollback, changelog list, the screen state machine (`InstallerModel`), `ProcessRunner`, `InstallerSession` (probe, install, remove), `HeadlessRunner`. |
| `Sources/InstallerApp/` | The SwiftUI app: one window, one view per screen. `main.swift` runs the headless runner when `NFSU2_NO_UI=1`. |
| `tests/` | Swift Testing tests. `tests/fixtures/` holds a fake probe and fake install scripts that only create small files (no game data). |
| `installer.json` | This port's config (schema 2, one game `nfsu2`; below). |
| `probe.py` | This port's probe (Python 3.9 standard library, read-only): reads the image in place with `mac/xdvdfs.py` and checks `default.xbe` with `mac/xbe_check.py`. In the DMG it is `kit/bin/probe`. |
| `install_steps.sh` | This port's install script (line protocol): one function per step, the 0.1.x update (saves, settings), the app swap. In the DMG it is `kit/bin/install_steps.sh`. |
| `install_steps.example.sh` | The kit's example script, kept for reference. |
| `build_installer.sh` | Builds and signs `NFS Underground 2 Installer.app`. |
| `test.sh` | Runs `swift test` with the flag the Command Line Tools need. |

The scripts' own tests are in the repository's `tests/` (`test_probe.py`, `test_install_steps.py`, `test_copy_disc.py`,
`test_xdvdfs.py`, `test_build_game.py`): `python3 -IB -m unittest discover -s tests -p 'test_*.py'`.

## One installer, several games (schema 2)

`installer.json` schema 2 keeps the installer-wide fields at the top (`title`, `prefix`, `platform`, `version`,
`bundle_id`, `accepts`, `probe`, `install`, `steps`) and lists the games in `games[]`: `id`, `title`, `prefix`,
`bundle_id`, optional `targets` (default: `/Applications/{title}.app` and `~/Library/Application Support/{title}/game`,
`saves`, `logs`, where `{title}` is the game's title), `space_needed_mb`, optional `legacy_install`. A schema 1 file
(one game, targets at the top) is read as a list of one game, so single-game ports need no change.

- The probe is the installer's. It prints `game_id` (a `games[].id`); the app takes that game's targets, player folder,
  `install.json`, `paths.ini` and legacy marker. Remove and Rebuild act on one game and never touch another's folders.
  A probe answer `not_ready` (a known game whose port is not finished) is refused with its message.
- The install script gets `PORT_GAME=<id>` (not set for a schema 1 config).
- With several games installed, the app starts on a list with Rebuild, Remove and Info per game, and Install another
  game. Headless: `<PREFIX>_GAME=<id>`. An install takes the game from the probe (a `<PREFIX>_GAME` naming another game
  is exit 2); Rebuild and Remove need it unless exactly one game is installed.

## This port's config

- Schema 2 with one game, `nfsu2` (app bundle id `io.github.sanyokkua.nfsu2`, the 0.2.2 app's), so the app, the player
  folder and the records of a 0.2.2 install stay the same; the probe prints `game_id` `nfsu2`.
- `title` "NFS Underground 2", `prefix` `NFSU2`, `platform` Xbox, `version` the same as `VERSION` (`tools/make_dmg.sh`
  refuses a mismatch). Accepts `.iso`, `.xiso`, `.bin`, `.cue` and folders.
- Steps (weights set the overall bar): Check Command Line Tools, Check the disc, Copy game files, Translate the game code
  to C, Compile, Build the app, Finish.
- Targets, each changeable: the app `/Applications/NFS Underground 2.app`; `game`, `saves` and `logs` in
  `~/Library/Application Support/NFS Underground 2/`. Space needed: 3,500 MB (the disc's files are 2.5 GB; the build
  peaks at about 2.9 GB).
- `legacy_install`: an install of 0.1.x (no `install.json`) is found by `game/default.xbe`; `keep` is `UDATA` and `TDATA`,
  so Remove and rollback never delete the old saves unless the player ticks "delete saves".

What `install_steps.sh` does besides the build:

- **Saves:** 0.1.x kept them in `<game>/UDATA` and `TDATA`. The game now uses `<saves>/xboxrecomp/UDATA` and `TDATA`
  (`kernel_path.c`). The script copies them there, file by file; never moves; never over a file that is already there.
- **Settings:** renames six `settings.ini` keys of 0.1.x (`fullscreen`, `gamma`, `effects`, `volume`, `keyboard`,
  `fps_counter`) to their `NFSU2_*` names, and drops `fps`/`NFSU2_FPS_CAP`, `draw`/`NFSU2_DRAW_DISTANCE` and
  `blur`/`NFSU2_BLUR_OFF` (an old 60 fps must not turn the 60 fps tweak on). In `player/nfsu2x_options.txt` it drops
  `vibration` and renames the six volume lines (`menu_music` ... to `volume_menu` ...). Safe to run any number of times.
- **App swap:** the new app is built in `$PORT_WORK` and swapped in as the very last action, so a failed rebuild never
  leaves the player without an app.

## Tests

```bash
./test.sh                 # all tests
./test.sh --filter Rollback
```

The Command Line Tools have Swift Testing but not XCTest, and plain `swift test` fails with "plugin for module
'TestingMacros' not found". `test.sh` passes the plugin folder the Tools ship:

```bash
swift test -Xswiftc -plugin-path -Xswiftc "$(xcode-select -p)/usr/lib/swift/host/plugins/testing"
```

With full Xcode, plain `swift test` works. The tests use temp folders only (never `~/Library` or `/Applications`) and
include an end-to-end run of the real process runner with the fake scripts: success, failure (exit 3), stop (exit 4),
rebuild and remove. On 2026-12-16: 113 tests in 18 suites pass. The stop test (`stopEndsTheWholeGroupWithSigterm`,
under 5 s) can fail under heavy load in the full parallel suite; it passes alone.

SwiftUI's `@State` macro needs a plugin that the Command Line Tools do not ship, so the app keeps its state in one
`ObservableObject` (`AppState`) instead.

## Build

```bash
./build_installer.sh <out dir> [--config installer.json] [--changelog CHANGELOG.md] [--kit <kit folder>]
```

Builds the release binary (arm64, minimum macOS 15), assembles `NFS Underground 2 Installer.app` (Info.plist from the
config, `Resources/installer.json`, the changelog and the kit when given) and signs it ad hoc. The app is not notarised: on
first open the player uses System Settings > Privacy & Security > Open Anyway. For a release use `tools/make_dmg.sh`: it
builds the kit (`tools/kit.py`), the app with `CHANGELOG.md` and the DMG, and runs `tests/dmg_no_game_code.sh`.

The app shows the `## <version> (<date>)` sections of `CHANGELOG.md` newer than the installed version on the update
screen, as a list of their `- ` items (other lines are not shown): write each version's player-facing items as `- ` lines.

## Headless mode (tests)

Set `NFSU2_NO_UI=1`. The app runs the same model without a window, prints one line per state change and exits.

| Variable | Meaning |
|---|---|
| `NFSU2_IMPORT_ISO` | The source (image or folder). Needed for `install`. |
| `NFSU2_INSTALL_DIR` | Folder for the app (default `/Applications`, or `~/Applications` if not writable). |
| `NFSU2_DATA_DIR` | The game data target. |
| `NFSU2_ACTION` | `install` (default), `rebuild` or `remove`. |
| `NFSU2_STOP_AFTER` | A step id: stop when it is done, to test rollback. |
| `NFSU2_DELETE_SAVES` | `1` with `remove`: also delete saves and settings. |
| `NFSU2_RESOURCES` | Folder with `installer.json` when the binary runs outside an app bundle (`swift run`). |

Use a throw-away `HOME`: the manifest and `paths.ini` go to `$HOME/Library/Application Support/NFS Underground 2/`.

Exit codes: 0 done (or removed); 2 the probe said no, or a missing/unknown setting; 3 the install failed and was
rolled back, or a rebuild/remove found nothing installed; 4 stopped and rolled back.

## Notes

- **Change...** on the "Where it goes" screen keeps the default leaf name (`game`, `saves`, `logs`, the app's name) inside
  the chosen folder, so a chosen folder like Documents is never itself a target. Two targets must not overlap.
- Rollback never removes an ancestor of the saves folder as a whole: it removes the other contents and keeps the saves.
  Remove with "delete my saves" also deletes the player folder when nothing else is left in it.
- After the script exits, anything still running in its process group is stopped (SIGTERM, then SIGKILL after 5 s)
  before a rollback starts.
- Headless `install` over an existing install exits 2; use `rebuild` or `remove`. Headless Stop happens between steps only.
- The install log is `<logs>/install-<date>-<time>.log`; it stays after a failed or stopped run.
- Known limits (kit feedback, 2026-12-16): the window has no app-folder override for tests; killing the installer app
  leaves the install script running; the Choose screen says the installer "offers" the Command Line Tools, while the
  script asks the player to run `xcode-select --install`.
