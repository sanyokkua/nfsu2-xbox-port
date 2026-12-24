# NFS Underground 2 for Mac

*Need for Speed: Underground 2* (EA Black Box, 2004), the original Xbox version, running natively on Apple Silicon Macs.

![A night race in Bayview, Resolution Scale 4x, Picture 16:9](docs/screenshots/race-city.jpg)

**[Download the installer](https://github.com/sanyokkua/nfsu2-xbox-port/releases/latest)** ·
[Install](#install) · [Settings menu](#the-settings-menu) · [Performance](#performance) ·
[Known issues](#known-issues-and-limits) · [How it works](#how-it-works) · [Build from source](#build-from-source) ·
[Changelog](CHANGELOG.md)

**Version 0.2.4.** Experimental, worked on when time allows; **not actively supported**.

## Contents

- [The game](#the-game)
- [This port](#this-port)
- [Screenshots](#screenshots)
- [What you need](#what-you-need)
- [Install](#install), [update from 0.1.x](#update-from-01x)
- [Play](#play): [controls](#controls), [the settings menu](#the-settings-menu), [saving and quitting](#saving-and-quitting)
- [Performance](#performance)
- [Your files](#your-files)
- [Known issues and limits](#known-issues-and-limits)
- [How it works](#how-it-works) and [architecture](#architecture)
- [Build from source](#build-from-source)
- [Documentation](#documentation)
- [Thanks](#thanks), [license](#license), [legal notice](#legal-notice)

## The game

*Need for Speed: Underground 2* opens up the night: Bayview is a city you drive around freely between races, finding
shops, events and other racers on the way. You race circuits, sprints, drift and drag events, the new street X and
Underground Racing League races, and outrun rivals in the open city. The Career takes you from a borrowed car to the top
of the scene, and the money you win goes into body kits, paint, vinyls, neon and performance parts. Quick Race lets you
play any mode at once.

## This port

The game's own program, translated from the Xbox's x86 code into C and compiled for your Mac. **It is not an emulator:**
there is no virtual Xbox. The game runs as a normal Mac app, with the disc's own cars, city, music, text and movies. You
bring your own disc image; the installer builds the game on your Mac.

On top of the original it adds what makes it play well on a Mac:

- **The Xbox's own speed and physics**: races run at the Xbox's 30 steps a second whatever your Mac does, so a race is the
  same as on the console. 60 fps is an optional tweak (it changes the game: the cars take about 3 to 6 % longer to reach 60 and 100 km/h).
- **A sharper, wider picture**: 4:3, 16:9 or your screen's own shape (nothing is ever cut off), a wider view to the sides
  (Hor+), up to 8x the Xbox's resolution, anti-aliasing, 16x texture filtering, and a Detail Distance setting that keeps
  detailed models farther away.
- **Optional effects**: bloom, a choice of gamma; the game's own motion blur and car reflections can
  be switched.
- **A settings menu over the game**, opened with Back + Start, F1 or Cmd+,. In a race it pauses the game. Every setting
  changes at once, with help on each.
- **The game's own Options > Video** gains Resolution Scale, Picture and Car Reflections rows; hold **A** to skip a movie;
  your volume levels are kept between runs.
- **Controllers and keyboard**: any controller macOS knows; the keyboard, with keys you can change.
- **An installer app** that reads your disc image, builds the game and can rebuild or remove it later, keeping your saves.

Status of 0.2.4 (races come out exactly as in 0.2.3), on an M1 Pro with macOS 27 (checked with scripted input and four play tests with a pad; the evidence is in
[docs/PORTING.md](docs/PORTING.md)):

| Area | Status |
|---|---|
| Boot, intro movies, menus, profiles | work; hold A skips a movie |
| Quick Race (circuit) | works, at 30 and at 60 fps; a race replays step for step at any picture setting |
| Free roam | works: driven across the city in the play tests |
| Career, saves | works: Career races, shops and garage played, saved and loaded in the play tests |
| Controller and keyboard | played with a pad in the play tests; keyboard checked with scripted input |
| Settings menu | every row proven or marked in the running game: [docs/settings-audit.md](docs/settings-audit.md) |
| Installer | 0.2.4, headless from the DMG: install, Stop, Rebuild, the update from 0.2.3 (saves, settings, options and keys kept), Remove with and without the saves; refuses a wrong disc, a copied install, and Rebuild or Remove while the game runs. The update from 0.1.5 was checked on 0.2.1; the window's choose and update screens seen |

Only the **USA Xbox disc** works (the European and Japanese editions have another program). Only Apple Silicon Macs.

## Screenshots

| | |
|---|---|
| ![A race past a hotel, the picture in the window's own shape](docs/screenshots/race-hotel.jpg) | ![Free roam at the start of the Career, 47 mph](docs/screenshots/free-roam.jpg) |
| A circuit race; Picture "Screen" fills a 16:10 window | Free roam at the start of the Career |
| ![The game's Options > Video with the port's three rows](docs/screenshots/game-options-video.jpg) | ![The game's own 16:9 next to Hor+](docs/screenshots/wide-view.jpg) |
| The game's own Options > Video: Resolution Scale, Picture, Car Reflections | Wide view: the game's own 16:9 (left) and Hor+ (right), same place |
| ![The settings menu over a paused game](docs/screenshots/settings-menu.jpg) | ![Resolution Scale with size, tier and the best step for this display](docs/screenshots/settings-scale.jpg) |
| The settings menu (F1, Cmd+, or Back + Start), opened in free roam: the game pauses | Resolution Scale: each step's size and tier, and the best step for this display (0.2.3, 16" MacBook Pro) |

Taken on an M1 Pro from test runs (a window, Resolution Scale 4x unless the shot says otherwise); the menu from the owner's play test (full screen, 5x).

## What you need

| | |
|---|---|
| Mac | Apple Silicon (M1 or newer). Intel Macs are not supported |
| macOS | 15 (Sequoia) or newer |
| Apple's Command Line Tools | needed to build the game on your Mac; the installer checks and tells you how to get them (`xcode-select --install`, about 1 GB). Xcode itself is not needed |
| Disk space | about 2.6 GB when installed (the game's files are 2.5 GB, the app 28 MB); the install needs up to 2.9 GB while it builds, and the installer asks for 3.5 GB free |
| Memory | 8 GB is enough: the whole game (graphics memory included, Apple Silicon shares one memory) uses about 350 MB at Resolution Scale 1x, about 0.5 GB at the default 4x, 0.8 GB at 6x and 1.2 GB at 8x ([Performance](#performance)) |
| The game | your own disc image (ISO) or a folder with the files of the **USA Xbox release** of *Need for Speed: Underground 2*. Nothing of the game is included |

## Install

1. **Download** `NFS-Underground-2-0.2.4.dmg` from [Releases](https://github.com/sanyokkua/nfsu2-xbox-port/releases/latest),
   open it. **NFS Underground 2 Installer** runs right from the disk image: copying it to Applications is not
   needed. It is not a launcher: once the game is installed you can delete it; open it from the DMG again to update or
   remove the game.
2. **Open it.** The installer isn't notarized by Apple, so the first time macOS refuses. Close that message (don't move it to
   the Trash), go to **System Settings > Privacy & Security**, scroll to the message about it, click **Open Anyway** and
   confirm.
3. **Drop your disc image** (`.iso`, `.xiso`, `.bin`/`.cue`) or a folder with the game's files on the window, or click
   Choose. The installer reads the image where it is (nothing is unpacked next to it) and shows what it found before
   anything is written: game, region, and whether this port can use it. Other editions and other games are refused.
4. **Check where it goes.** The app goes to Applications; the game's files, saves and logs go to
   `~/Library/Application Support/NFS Underground 2/`. You can change each place. Press **Install**.
5. **Wait a few minutes.** The installer copies the game's files, translates the game's program to C, compiles it and builds
   the app, with a bar and the time of each step (about 3 minutes 40 seconds on an M1 Pro). "Show details" shows what it is
   doing. You can **Stop** at any time: it removes what it wrote.
6. **Play.** NFS Underground 2 opens when it is ready (you can untick that). You can delete the disc image and the installer
   afterwards. Opening the installer again offers **Play**, **Rebuild** (after an update; it does not need the disc again and
   keeps your saves and settings) and **Remove** (it keeps your saves unless you tick the box).

If Apple's Command Line Tools are missing, the installer says so: open Terminal, type `xcode-select --install`, wait until it
finishes and press Try again.

| | |
|---|---|
| ![Choose your disc](docs/screenshots/installer-choose.png) | ![Already installed: Rebuild with 0.2.0](docs/screenshots/installer-update.png) |
| Drop or choose your disc image | Opening it over an earlier version: Rebuild keeps your saves and settings |

The app's icon is made from the game's own title image on your disc.

### Update from 0.1.x

Open the new installer. It finds the earlier install and offers **Rebuild with 0.2.4**; it does not ask for the disc again.

- **Saves:** 0.1.x kept the game's saves in `game/UDATA` (and `game/TDATA`). The game now keeps them in
  `saves/xboxrecomp/UDATA` and `TDATA`. Rebuild **copies** them there: the old files stay where they were, and a save that is
  already in the new place is never overwritten.
- **Settings** carry over (display mode, gamma, effects, volume, keyboard, the FPS counter, and the game's own Options rows
  and volume levels). The old Frame Rate line is dropped: races now run at the Xbox's 30 fps, and 60 fps is a Tweak you turn
  on yourself. The old Draw Distance, Motion Blur and Vibration lines are dropped too; their new rows start at the defaults.

## Play

### Controls

**A controller** works as on the Xbox: anything macOS knows (Xbox, PlayStation, MFi). Connect it before or while the game
runs. A modern pad's bumpers stand in for the original controller's White and Black buttons: **LB is White, RB is Black**.

| Controller (PS4 name) | In the game |
|---|---|
| Right trigger (R2) | throttle |
| Left trigger (L2) | brake, reverse |
| Left stick | steer; menus |
| D-pad | menus (in free roam it also opens the phone, as on the Xbox) |
| A (Cross) | e-brake; select in menus; **hold** to skip a movie |
| B (Circle) | nitrous; back in menus |
| X (Square) / Y (Triangle) | shift up / shift down; help in menus |
| Black (R1) / White (L1) | look back / change camera |
| Start (Options) | pause |
| Back (Share) | reset car |

**The keyboard** drives the game when no controller is connected (Settings > Controls can make it always or never):

| Key | Xbox controller | In the game |
|---|---|---|
| W / S | right / left trigger | throttle / brake and reverse |
| A / D, arrows | left stick | steering, menus |
| Return, Keypad Enter | A | e-brake; select |
| Esc, Backspace | B | nitrous; back |
| Space / Left Shift | X / Y | shift up / shift down |
| E / Q | Black / White | look back / change camera |
| P | Start | pause |
| Tab | Back | reset car |
| I J K L | right stick | |

Keys can be changed in the settings menu (Controls: choose a control, press Accept, then the new key).

### The settings menu

| | Controller | Keyboard and mouse |
|---|---|---|
| Open and close | **Back + Start** together (Share + Options on a PS4 pad) | **F1** (on a MacBook **fn+F1**) or **Cmd+,** |
| Choose a section | D-pad up/down on the sections, **A** to go in | arrows up/down, Enter, or the mouse |
| Choose a setting | D-pad or left stick up/down | arrows up/down, or the mouse |
| Change it | D-pad or left stick left/right, **A** | arrows left/right, Enter, or click the arrows |
| Back to the sections | **B**, or **LB** | Esc, or Q |
| Exit Game / Close Menu buttons | **RB** | E, Tab |
| Close | **B** on the sections | Esc on the sections |

The menu has three parts (sections, a section's settings, the Exit Game / Close Menu buttons); a frame shows which one
you are in. The mouse pointer is hidden over the game, at once (also with a still mouse, after a switch to full screen
or Cmd+Tab back), and shows while the menu is open.

- **In a race the game pauses** behind the menu, on its own pause menu; choose Resume Race (or press Start) to drive on, as
  on the Xbox. During the race intro, in the game's own pause menu and outside a race the game is left as it is.
- Under the list, the chosen setting says **what it does, what you will see and what to watch out for**.
- **Every setting changes at once**, without a restart. 60 fps changed during a race starts with the next race, so a race
  never changes its physics halfway.
- The choices go from the Xbox's own (or Off) on the left to more on the right. At the bottom: **Exit Game** (it asks
  first) and **Close Menu**.

| Section | Setting | Choices (default in bold) |
|---|---|---|
| Graphics | Display mode | Window, **Full Screen** (F11 also switches it, for this run) |
| | Resolution Scale | 1x, 1.5x, 2x, 2.5x, 3x, 4x, 5x, 6x, 7x, 8x; each choice shows its size and tier ("5x  4267×2400  4K"), the help the best step for your display. **First start: the best step for your display, at most 6x** (below). On an M1 Pro 6x still holds the game's 30 fps; 7x and 8x drop below it (the game then runs slower). With the 60 fps tweak, 3x is the most stable |
| | Picture | 4:3 (the Xbox's), **16:9**, Screen (your display's shape, up to 16:9: no bars on a 16:10 Mac). Never cut |
| | Wide view | **Game's own** (the Xbox's 16:9: the 4:3 width with less above and below), Hor+ (the 4:3 height with more at the sides; races can come out slightly different). Only at 16:9 and Screen |
| | Show FPS | **Off**, On (also **Cmd+Option+F**): frames shown each second on top, the slowest frame of that second in milliseconds below |
| | FPS Corner, FPS Size | **Top left**, top right, bottom left, bottom right; Small, **Medium**, Large |
| | Anti-Aliasing | Off, **On** |
| | Anisotropic Filtering | Off, 2x, 4x, 8x, **16x** |
| | Square Pixels | Off, **On** |
| | Car Reflections | Off, **On** (the Xbox's: some sides of the reflection every frame, the others every other frame), Every frame (all six sides each frame) |
| | Detail Distance | Original, 2x, **4x**, 6x, 8x: how far detailed buildings, trees, signs and cars stay before the game swaps to simpler models |
| | Gamma | **Original**, Modern (brighter), Warm |
| | Effects | **Off**, Bloom |
| | Motion Blur | Off, **On** (the game's own speed blur) |
| Sound | Master Volume | 0% to 100%, **100%** (the game's own sliders for music, speech and effects are in its Options > Audio) |
| Controls | Keyboard as Controller | Off, **Without a controller**, Always |
| | Pad diagram, key list, Test controller and keys, Reset keys | the test ends when you hold **B** for a second, or press Esc |
| Tweaks | 60 fps | **Off** (the Xbox's 30 fps), On (changes the game: the cars take about 3 to 6 % longer to reach 60 and 100 km/h) |
| Other | Game files, Saves, Logs | open the folder in Finder (behind the game; the menu says so) |
| | About, Reset all settings | |

**Resolution Scale on the first start** follows your display: the smallest step whose picture has as many lines as the
display's own pixels in a 16:9 picture (1x is 853×480 at 16:9, 640×480 at 4:3), but never above 6x, the highest step
that held the game's 30 fps in the busiest part of the test race on an M1 Pro. A 1080p display starts at 2.5x, a
1440p display or a 13" MacBook Air at 3x, a 16" MacBook Pro at 5x, a 5K display at 6x; a 6K or 8K display also starts at 6x. A step you chose yourself (in the menu or in
Options > Video, also in 0.2.2) is kept; **Reset all settings** goes back to the display's step.

Resolution Scale, Picture and Car Reflections are also rows of the game's own **Options > Video**; changing them in either
place changes both. Anti-Aliasing, Anisotropic Filtering and Square Pixels are in the settings menu only. The game's own
volume sliders (Options > Audio) are kept between runs. How each row was proven: [docs/settings-audit.md](docs/settings-audit.md).

### Saving and quitting

The game saves the way it always did: in its menus (profiles, Career). To quit, use **Exit Game** in the settings menu,
**Cmd+Q**, or close the window. Progress since your last save is lost, as when an Xbox is switched off.

## Performance

Measured on 2026-12-16 on a MacBook Pro M1 Pro (32 GB), macOS 27, a window, in the same seeded Quick Race (median of
three alternated runs on an idle CPU, first race on an empty shader cache):

| Setting | Frames | GPU time per frame (p50) | Graphics memory | The whole game |
|---|---|---|---|---|
| The Xbox's picture (4:3, 1x, no effects) | 30 fps, 33.33 ms each (p99 33.77 ms) | 2.4 ms | 336 MB | 347 MB |
| 60 fps tweak, 1x | 60 fps after the race intro (the intro runs at 30 by design), p99 17.0 to 17.8 ms | 2.6 ms | 336 MB | 350 MB |
| 16:9 or Screen, 1x | 30 fps | 2.4 to 2.5 ms | about 325 MB | |
| 2x | 30 fps | 4.2 ms | 364 MB | 380 MB |
| 3x | 30 fps | 7.5 ms | 415 MB | 435 MB |
| Defaults (4x, 16:9, Effects Off, Detail 4x) | 30 fps (p99 34.1 ms) | 10.8 to 10.9 ms | 458 to 481 MB | 0.5 GB |
| 4x with Bloom | 30 fps | 11.8 ms | 494 MB | 0.5 GB |
| Detail Distance Original / 8x (defaults otherwise) | 30 fps | 11.6 / 9.0 ms | 458 MB | 0.5 GB |
| 6x | 29.99 fps (a few late frames caught up) | 13.4 ms | 696 MB | 0.8 GB |
| 8x | 29.4 fps: **the game runs about 2 % slower** (p99 63 ms) | 21.7 ms | 969 MB | 1.2 GB |

**In play with the 60 fps tweak** (the owner's play test on 2026-12-17, the same M1 Pro, full screen, Picture Screen,
Hor+, Bloom, free roam and Career races): **3x held a steady 60 fps**. 4x held 60 too, except in thick tyre smoke (a
burnout), where it dropped to about 30 for a moment. 5x and 7x dropped below 60 more often. For 60 fps on an M1 Pro, choose
3x; for the Xbox's 30, 6x still holds.

GPU figures vary by 2 to 3 ms between runs of the same setting, so Effects and Detail Distance cost nothing measurable
here. The whole bench: [docs/settings-audit.md](docs/settings-audit.md), section 4.

GPU time per frame with the game's own effects (Quick Race, one lap, a window; one run each, so differences under about
0.3 ms are noise):

| Choice | 1x | 4x |
|---|---|---|
| Defaults (Motion Blur On, Car Reflections On) | 3.79 ms | 14.25 ms |
| Motion Blur Off | 3.77 ms | 14.01 ms |
| Car Reflections Every frame | 3.95 ms | 14.35 ms |

- The races are paced by frames, as on the Xbox. A Mac that can't draw a frame in time makes the whole game slower, not just
  the picture: choose a lower Resolution Scale if the FPS counter shows less than 30 (or 60 with the tweak).
- Each scale, picture shape and Motion Blur or Car Reflections choice gives exactly the same race (checked step by step).
- Install: about 3 minutes 40 seconds (translate about 3 minutes 15 seconds, compile about 25 seconds).
- Older Macs (M1, M2 without Pro), external displays and 60 Hz-only displays were not measured.

More numbers: [docs/PORTING.md](docs/PORTING.md), "Performance".

## Your files

Everything is in `~/Library/Application Support/NFS Underground 2/` (`game/`, `saves/` and `logs/` can be elsewhere if you
changed them at install; `paths.ini` says where):

| File or folder | What |
|---|---|
| `install.json` | the installer's record of what it made; Rebuild and Remove use it |
| `paths.ini` | where the game's files, saves and logs are |
| `game/` | the disc's files (and, from 0.1.x, the old `UDATA`/`TDATA` saves, kept as they were) |
| `saves/` | the game's saves: `saves/xboxrecomp/UDATA/4541005a` (profiles and Career) and `saves/xboxrecomp/TDATA` |
| `player/` | `settings.ini` (the settings menu), `nfsu2x_options.txt` (the game's Options > Video rows and its volume levels) |
| `cache/` | the shader cache |
| `logs/` | `nfsu2.log` (and the five runs before it) and the installer's logs |

To back up your progress, copy `saves/`. To remove the game, use **Remove** in the installer, or delete
**NFS Underground 2** from Applications and this folder.

## Known issues and limits

- **The settings menu pauses a race from the start countdown on**: during the intro fly-by it waits and pauses as the
  countdown starts; it does not pause the game's own pause menu or anything outside a race. The results screen and split
  screen were not checked.
- **The 60 fps tweak changes the game**: every step is half as long and the cars take about 3 to 6 % longer to reach 60
  and 100 km/h, so lap times and races can come out a little different. It is off by default. The default (30 fps) is the Xbox's own.
  **There is no 120 fps**: the game would run at double speed.
- **Played by one person on one Mac.** Four play tests with a pad (2026-12-16, 17 and 19: Quick Race, Career races, free
  roam across the city, shops, garage, the 0.2.1 settings menu and sound) found no open glitch. One track (Resort Loop, Quick Race circuit) and one car carry
  the step-by-step proofs.
- **No Vibration row**: this runtime has no way to scale the controller's rumble. Vibration with a real pad was not checked
  on 0.2.0.
- **No controller button pictures**: the game shows the Xbox's own button pictures; the runtime has no hook to replace them.
- **No progress bar for the hold-A movie skip**: hold A for 1.5 s. Some movies (the public notice, the Career's first story
  movie) end on a plain A press, by the game's own rule.
- **Volumes at a profile load:** the saved volume levels are handed to the game at start (seen working); handing them over
  when a saved profile is loaded is written but was not seen run.
- **Saves from 0.1.5:** the update copies them to the new place (checked file by file), but loading a real 0.1.5 profile in
  the game after the update was not tested.
- **Two races with the same input can differ in traffic**: the race start moves by a step with load timing. Physics and
  controls are not affected.
- **The profile-name keyboard** shows no labels on several keys (not investigated).
- **The installer window:** Stop in the middle of the compile step and a full install clicked through the window were not
  driven by a script; the same steps in headless mode were.
- **Picture:** Screen was checked on a 1.547 display only; 16:10 and displays wider than 16:9 (which get bars) were not
  run. Under Hor+ the culling at the picture's edges while driving and the cut scenes were not checked.
- **Wide view Hor+ changes races slightly**: the game handles the cars it can see a little differently from the ones it
  can't, and Hor+ shows more at the sides. A replay of one recorded drive comes out the same at every picture shape
  with the game's own view, but not under Hor+ (the cars part after about 40 to 75 seconds). The physics are the same.
  Hor+ is a choice; the game's own view is the default.
- **Detail Distance** moves the model swaps farther out (seen on a taxi ahead in a race), but objects still swap to
  simpler models in the distance, as on the Xbox; only a few places were compared.
- **The first-start Resolution Scale** reads the display the game opens on, before the settings: it assumes the default
  16:9 Picture, and it is not worked out again when the window moves to another display (the help follows the display).
  Measured on one M1 Pro; a slower Mac can need a lower step.
- **Performance was measured on one M1 Pro.** Resolution Scale above 4x needs a fast Mac; with the 60 fps tweak, 4x and up
  drop below 60 in thick tyre smoke there (see [Performance](#performance)).
- **Settings checked only in part** ([docs/settings-audit.md](docs/settings-audit.md)): Display mode, Show FPS, Master
  Volume and Reset all settings use code proven in the NFS Underground port, not re-run here; Keyboard as Controller Off
  and Always, Gamma Warm and Resolution Scale 5x and 7x were not benched; 60 fps above 1x was checked only in play. The race functions shown for most
  pad buttons (e-brake, nitrous, shifts, look back, camera, reset) follow NFS Underground; no NFSU2 controller screen was
  found to check them against.
- **Xbox Live:** the port is offline (the console reports no network link). Xbox Live, Yes, Create New Account, OK closes
  the game, where the Xbox would leave it for the dashboard: the game shuts itself down before it asks, so it cannot go
  back to its menus.
- **Only the USA Xbox disc.**
- **Licences:** see [License](#license). Parts of the runtime from nfsu1-sw and nfsu2-ios have no license upstream.

## How it works

The Xbox runs the game's program, an x86 file called `default.xbe`, on an Intel CPU with Microsoft's kernel and an NVIDIA
graphics chip. A Mac has none of these, so:

- **The program is translated once, on your Mac.** xboxrecomp's translator reads `default.xbe`, finds its 19,839 functions
  and writes each as C. Apple's compiler turns that C into ARM code. The download holds none of the game.
- **A runtime stands in for the Xbox.** What the game asks of the Xbox's kernel (threads, files, saves, timers) is done with
  macOS. The memory layout is the Xbox's own, so the game's pointers work unchanged.
- **Graphics:** the game still writes the Xbox graphics chip's command lists. The runtime reads them and this project's
  Metal renderer draws them on your Mac's GPU at a higher resolution, with the picture effects on top.
- **The game clock:** each race step gets exactly the Xbox's frame time (two NTSC vblanks), and steps are paced to a 60 Hz
  clock like the console's, so a race is the same on every Mac and at every setting.
- **Sound:** the Xbox's audio chip is emulated (xemu's code) and played through SDL.
- **Hand-written parts:** a few dozen of the game's functions are wrapped by hand (`games/nfsu2/hooks.c`): the picture
  shape and wide view, the pause, the detail distance, the step lock, the movie skip, the volumes, the extra Options > Video
  rows, and places where a straight translation doesn't work.

The engine (runtime, renderer, Mac host, settings menu, installer) is shared with the sibling
[NFS Underground](https://github.com/sanyokkua/nfsu-xbox-port) port; the game layer was written for this game.

### Architecture

From your disc to the app (once, when you install):

```mermaid
flowchart LR
    ISO["your disc image<br/>(Xbox, USA)"] -->|"read in place, checked"| GAME["the disc's files<br/>Application Support"]
    GAME -->|"default.xbe"| LIFT["xboxrecomp's translator<br/>(Python + Capstone)"]
    LIFT --> C["the game's code as C"]
    C --> CLANG["clang<br/>(Command Line Tools)"]
    KIT["installer kit: the runtime, the Mac host<br/>and the settings menu, compiled; SDL"] --> CLANG
    CLANG --> APP["NFS Underground 2.app<br/>(icon from the disc's title image)"]
```

While you play:

```mermaid
flowchart TB
    subgraph mac["Mac host (engine/src/apple, overlay/)"]
        EV["main thread: window, keyboard,<br/>controllers (SDL)"]
        MENU["settings menu (overlay/)"]
        PLAYER["player folder, settings.ini"]
    end
    subgraph game["the game (translated to C)"]
        CODE["the game's functions<br/>+ hand-written hooks"]
    end
    subgraph runtime["Xbox runtime (xboxrecomp)"]
        KRN["kernel: threads, files, saves, timers"]
        PAD["controller (USB pad)"]
        APU["audio chip (from xemu)"]
        PB["graphics command lists"]
    end
    EV --> PAD --> CODE
    EV -->|"Back+Start, F1"| MENU
    CODE --> KRN
    CODE --> APU --> OUT["SDL sound"]
    CODE --> PB --> MTL["Metal renderer<br/>+ picture effects"]
    MENU -->|"drawn over the frame"| MTL
    MTL --> SCREEN["your screen"]
```

| Folder | What |
|---|---|
| `engine/` | the runtime (`xboxrecomp/`), the Mac host (`src/`), tests (`tests/`) |
| `games/nfsu2/` | the game's own code: hooks, step lock, settings table (`options.cpp`), pads, seeds, tests |
| `overlay/` | the porting kit's settings menu (Dear ImGui and the Roboto font) |
| `installer/`, `mac/` | the installer app, its disc probe and the scripts it runs on your Mac (copy, build, icon, app) |
| `tools/` | for developers: dependencies, release build, relift and stub check, boot check, the DMG, the publish check |
| `tests/` | the DMG check (`dmg_no_game_code.sh`) and the installer scripts' tests |
| `docs/` | how the port was made ([PORTING.md](docs/PORTING.md)), the research behind it (`research/`), the settings proof ([settings-audit.md](docs/settings-audit.md)), screenshots |

## Build from source

On an Apple Silicon Mac with macOS 15+, Apple's Command Line Tools, [Homebrew](https://brew.sh) and your own disc image:

```sh
brew install cmake ninja
python3 -m venv .venv && .venv/bin/pip install 'capstone<6'
python3 mac/copy_disc.py <your .iso> game/nfsu2       # the disc's files
tools/build_deps.sh                    # SDL3 + sdl2-compat -> build/deps
GAME_XBE=game/nfsu2/default.xbe tools/build_release.sh nfsu2   # translate, stub check, build -> build/release/nfsu2/nfsu2_recomp
tools/smoke.sh nfsu2                   # boot check: 75 s, START presses, the settings menu, the last frame not black
tools/play.sh nfsu2                    # play this build (its own player folder)
tools/make_dmg.sh                      # the installer DMG, checked by tests/dmg_no_game_code.sh
installer/test.sh                      # the installer's tests (temp folders only)
```

The engine's environment variables start with `RECOMP_`, the game's own with `NFSU2_`. Diagnostics: `RECOMP_FPS_LOG=1` (frame and GPU times), `RECOMP_FRAME_CSV=<file>`, `RECOMP_GL_DUMP=<prefix>,<frames>`,
`NFSU2_STEP_LOG=<file>` with `NFSU2_SEED` and `NFSU2_PAD_STEPS` (race determinism logs), `NFSU2_SHOTS=<stem>:<step>,...`
(pictures at fixed race steps), `NFSU2_OVERLAY_SCRIPT` with `NFSU2_OVERLAY_SHOT` (scripted menu steps and shots). The
installer without a window: `NFSU2_NO_UI=1` with `NFSU2_IMPORT_ISO=<image>` and `NFSU2_INSTALL_DIR=<folder>`. Full list:
[AGENTS.md](AGENTS.md) and [docs/PORTING.md](docs/PORTING.md).

## Documentation

| Document | What |
|---|---|
| [CHANGELOG.md](CHANGELOG.md) | changes per version |
| [docs/PORTING.md](docs/PORTING.md) | how the port was made: each problem, its cause, the fix and the evidence; performance; licence blockers |
| [docs/settings-audit.md](docs/settings-audit.md) | how each setting was proven in the running game |
| [docs/research/](docs/research/) | the game's clock and step lock, the 60 fps study, pause, picture shape, detail distance, movies, volumes, Options rows |
| [installer/README.md](installer/README.md) | the installer app: files, tests, headless mode |
| [AGENTS.md](AGENTS.md) | for developers and coding agents working on this repository |
| [porting kit](https://github.com/sanyokkua/porting-kit) | the method, the installer and settings-menu templates, and the lessons from this and the other ports |

## Thanks

To everyone whose work this is built on:

| Project | Author | What it gives this port | License |
|---|---|---|---|
| [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) | sp00nz | the Xbox translator and runtime | MIT |
| [nfsu1-sw](https://github.com/antoxa2584x/nfsu1-sw) and [nfsu2-sw](https://github.com/antoxa2584x/nfsu2-sw) | antoxa2584x (Anton Artemov) | made these games run outside the Xbox: how the game is translated, and the lifter and runtime fixes that remain (this port's 0.1.x was built on nfsu2-sw; the hooks, kernel and timing are rewritten and ours) | no license file; used with credit under this project's GPL-3.0-or-later |
| [nfsu2-ios](https://github.com/myUdav4iik/nfsu2-ios) | myUdav4iik | brought this game to Apple devices first; generic engine changes in `engine/xboxrecomp` as far as they remain (the renderer and Mac host here are written from scratch) | no license file; as above |
| [nfsu1-android](https://github.com/cherepavel/nfsu1-android) | cherepavel | ideas behind runtime fixes in `engine/xboxrecomp` (our code is written from descriptions) | GPL-3.0-or-later |
| [NFSU2Deadware](https://github.com/LeoDeadware/NFSU2Deadware) | LeoDeadware | made this game a Mac game first, and the idea of building it on the player's Mac (no code left) | MIT |
| [xemu](https://github.com/xemu-project/xemu) | xemu team | the audio chip in xboxrecomp | LGPL-2.1-or-later |
| [reUndr-ps5](https://github.com/bystritskiy/reUndr-ps5) | bystritskiy | the disc check by the executable's section digests (the idea) | MIT |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut | draws the settings menu | MIT |
| [Roboto](https://fonts.google.com/specimen/Roboto) | Google | the settings menu's font | Apache-2.0 |
| [Capstone](https://github.com/capstone-engine/capstone) | Capstone team | reads the x86 code for the translator | BSD-3-Clause |
| [SDL](https://github.com/libsdl-org/SDL), [sdl2-compat](https://github.com/libsdl-org/sdl2-compat) | SDL team | window, input, controllers, sound | Zlib |

Other ports in this series: [NFS Underground](https://github.com/sanyokkua/nfsu-xbox-port),
[NFS Hot Pursuit 2](https://github.com/sanyokkua/nfs-hp2-ps2-port),
[ProStreet](https://github.com/sanyokkua/speedbreaker-prostreet).

## License

GPL-3.0-or-later as a whole ([LICENSE](LICENSE), [NOTICE](NOTICE)). The installer, the settings menu and the parts of
`engine/` written for this project (named in [NOTICE](NOTICE)) are MIT ([LICENSES/MIT.txt](LICENSES/MIT.txt)). The files of
nfsu1-sw and nfsu2-ios that remain keep their authorship and have no license file upstream;
[docs/PORTING.md](docs/PORTING.md) ("GPL and licence blockers") lists them. **If you reuse this code, keep the credit to
those projects and their links.** xboxrecomp's xemu parts stay under the LGPL-2.1: the installer links them on your Mac, so
they can be relinked with your own versions. The license texts are in [LICENSES/](LICENSES/) and in the installer; details
in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Legal notice

Unofficial fan project, not affiliated with or endorsed by Electronic Arts or Microsoft. *Need for Speed* and *Underground*
are trademarks of Electronic Arts Inc.; Xbox is a trademark of Microsoft. This repository and its releases contain no game
code and no game data: you need your own legally obtained copy of the game, and the game is built from it on your own Mac.
