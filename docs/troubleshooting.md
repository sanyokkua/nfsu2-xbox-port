# Troubleshooting

## Installing

| Problem | What to do |
|---|---|
| macOS says the installer cannot be opened | Allow it once: see [macOS blocks the installer](#macos-blocks-the-installer) |
| macOS says the file is damaged | Delete it and download it again from [Releases](https://github.com/sanyokkua/nfsu2-xbox-port/releases/latest) |
| Command Line Tools are missing | Open Terminal, type `xcode-select --install`, wait until it finishes, press **Try again** in the installer |
| The installer refuses your disc image | It must be the USA Xbox disc, as `.iso`, `.xiso`, `.bin`, `.cue`, or a folder copied from the disc: see "Supported discs" in the [game notes](games/nfsu2.md#supported-discs) |
| Not enough disk space | Free the amount the installer asks for. Part of it is needed only while installing |
| The installer says the game is running | Quit **NFS Underground 2** first, then try again |
| The installation stops with an error | Try once more. If it stops again, report it with the installer's log (below) |

### macOS blocks the installer

The installer is not checked by Apple, so macOS blocks it the first time. Do this only with a file from this project's
[Releases](https://github.com/sanyokkua/nfsu2-xbox-port/releases/latest) page. The picture is an example: your installer has another name.

1. Open the installer once and close the message with **Done**.
2. Open **System Settings > Privacy & Security** and scroll down to **Security**. Click **Open Anyway** next to the installer's name.

   <img src="screenshots/macos/1-privacy-and-security.webp" width="480" alt="The Security section of Privacy & Security, with Open Anyway next to the blocked installer">

3. macOS asks once more. Click **Open Anyway**.

   <img src="screenshots/macos/2-open-anyway.webp" width="260" alt="macOS asks whether to open the installer, with the buttons Open Anyway and Done">

4. Confirm with Touch ID or your Mac password. The installer opens, and macOS does not ask for this copy again.

   <img src="screenshots/macos/3-touch-id-or-password.webp" width="260" alt="macOS asks for Touch ID or an administrator's password">

You do not need to change **Allow applications from**.

## Playing

| Problem | What to do |
|---|---|
| The game runs slowly | Lower **Resolution Scale** in the settings menu |
| The controller does nothing | Check it in the settings menu: **Controls > Test controller and keys** |
| The settings menu does not open with F1 | On a MacBook press **fn+F1**, or use **Cmd+,** |
| A setting made things worse | **Other > All settings > Reset to default** |
| A start stays black in the first movie | Quit and start again |
| The first start after an update takes longer | This can happen: the graphics are prepared again |
| Short stops in the first race on a new Mac | Some graphics are prepared when they are first needed. From the second start on they are ready before the game begins |

## Known issues

| What you see | When | What to do |
|---|---|---|
| The game closes | Xbox Live, then Yes, Create New Account and OK | Do not use Xbox Live. The port is offline |
| The picture drops frames, or the game runs slow | High Resolution Scale, most with a Frame Rate of 60 and tyre smoke | Choose a lower scale; 3x was steady at 60 on an M1 Pro |
| Races come out a little different | **Frame Rate** is 60, or **Wide view** is on **Hor+** (more of the street at the sides) | Set Frame Rate to 30 and Wide view to **Game's own** for the Xbox's own behaviour |
| Traffic differs between two tries of the same race | The race start moves slightly with loading time | Nothing to do; your car's physics do not change |
| Some keys on the profile-name keyboard have no label | Entering a profile name | Cause unknown |
| Button pictures show Xbox buttons | With any controller | Use the table in the [Player guide](player-guide.md#controls) |
| No progress bar while you skip a movie | Holding A | Hold for about 1.5 seconds. Some movies end on a single press |
| No vibration setting | Always | Rumble strength cannot be changed |
| Buildings and cars still change shape far away | As on the Xbox | Raise **Detail Distance** |
| The menu does not pause the game | In the game's own pause menu and outside a race | Nothing to do |

**Not tested:** other Macs than an M1 Pro; external displays; displays wider than 16:9; split screen; the pause at the end of
a race; cut scenes and the edges of the picture with the wider **Wide view**; loading a profile from version 0.1.5 after an update; controllers other than a
PlayStation 4 one, two controllers at once and unplugging one during play; whether the saved volume levels return when you load a profile. What some buttons do in a race was not checked against the game's own help screen.

## Logs and reports

1. Write down what you did, what you expected and what happened.
2. Open the logs: settings menu, **Other > Logs**. If the game does not start, open the `logs` folder in Finder
   ([where it is](player-guide.md#files-and-folders)). If an installation failed, click **Show log** in the installer. The game's last log is `nfsu2.log`; `nfsu2.log.1` to `.5` are the ones before it. The installer writes a file named
   `install-` with the date.
3. Open an [issue](https://github.com/sanyokkua/nfsu2-xbox-port/issues) with the game, the port's version, your Mac, the macOS
   version, a screenshot and the log.

Read the log before you attach it: it can contain folder names of your Mac. Never attach game files.
