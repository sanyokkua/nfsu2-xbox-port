#!/usr/bin/python3 -IB
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Gives the settings of NFS Underground 2 0.1.x and 0.2.x (player/settings.ini) the key names of the settings menu now.

    /usr/bin/python3 -IB games/nfsu2/installer/migrate_settings.py <player folder>/player
    /usr/bin/python3 -IB games/nfsu2/installer/migrate_settings.py --snapshot <player folder>/player

games/nfsu2/installer/migrate.sh runs it at the end of every install and rebuild; it prints LOG lines (the installer's
protocol) and exits 1 when a file could not be read or written. A file with no old key is left as it is, so a later run
never touches what the player changed since. Values stay as they are: the choices have the same names. Key bindings and
lines it does not know stay too. The old file is kept as settings-before-0.2.4.ini (never replaced).
--snapshot (before_swap.sh) copies settings.ini to settings.ini.old unless a copy is there. When the new
app has saved since (settings.ini has no old name), the move reads the copy and puts what settings.ini says by now over it.
The copy is deleted once the new file is in place.
Python 3.9 standard library only.
"""
import os
import sys

SETTINGS = "settings.ini"
SNAPSHOT = "settings.ini.old"
BACKUP = "settings-before-0.2.4.ini"

OPTIONS = "nfsu2x_options.txt"

# old key -> new key: 0.2.x first, then 0.1.x (the newer name wins when a file has both)
RENAMED = {"NFSU2_" + k: "RECOMP_" + k for k in (
    "FULLSCREEN", "SCREEN", "FPS_COUNTER", "FPS_CORNER", "FPS_SIZE", "GAMMA", "EFFECTS", "VOLUME", "KEYBOARD")}
FROM_01 = ("fullscreen", "gamma", "effects", "volume", "keyboard", "fps_counter")
RENAMED.update({k: "RECOMP_" + k.upper() for k in FROM_01})
# Gone, or not the same any more: the frame-rate limit before the step lock (its default was 60; the game runs at the
# Xbox's 30 fps now and 60 fps is a tweak that changes the game, so an old 60 must not turn it on), the draw distance
# (Detail Distance has other steps) and 0.1.5's motion blur switch.
DROPPED = {"fps": "the game runs at the Xbox's 30 fps; 60 fps is a Tweak",
           "NFSU2_FPS_CAP": "the game runs at the Xbox's 30 fps; 60 fps is a Tweak",
           "draw": "replaced by Detail Distance", "NFSU2_DRAW_DISTANCE": "replaced by Detail Distance",
           "blur": "replaced by Motion Blur", "NFSU2_BLUR_OFF": "replaced by Motion Blur"}
# player/nfsu2x_options.txt of 0.1.5: the six volume levels keep their values under new keys; vibration is not a setting.
OPTIONS_RENAMED = {"menu_music": "volume_menu", "game_music": "volume_game", "speech": "volume_speech",
                   "sfx": "volume_effects", "tires": "volume_tires", "engine": "volume_engine"}
OPTIONS_DROPPED = ("vibration",)
# Early 0.2.x wrote every key, also the untouched ones. Enter is A only now; on Start too, one press selected and paused.
OLD_START = ("key.start", "P|Return|Keypad Enter")


def key_of(line):
    s = line.strip()
    return s.split("=", 1)[0].strip() if s and s[0] not in ";#" and "=" in s else None


def read_ini(text):
    return {key_of(l): l.split("=", 1)[1].strip() for l in text.splitlines() if key_of(l)}


def has_old(text):
    return any(k in RENAMED or k in DROPPED for k in read_ini(text))


def age(key):
    """0: a name of today (or unknown), 1: 0.2.x, 2: 0.1.x."""
    return 0 if key not in RENAMED else 2 if key in FROM_01 else 1


def merge(old, now):
    """(the settings file, what the log says): `old` with today's names, under what `now` says already."""
    later = read_ini(now)
    best = {}                                          # new name -> the newest of its names in `old`
    for key in read_ini(old):
        name = RENAMED.get(key, key)
        if name not in best or age(key) < age(best[name]):
            best[name] = key
    out, said = [], []
    for line in old.splitlines():
        key = key_of(line)
        if key is None:
            out.append(line)
            continue
        if key in DROPPED:
            said.append("dropped %s (%s)" % (key, DROPPED[key]))
            continue
        name = RENAMED.get(key, key)
        if best[name] != key or name in later:
            if name != key:
                said.append("dropped the old %s (%s is already set)" % (key, name))
            continue
        value = line.split("=", 1)[1].strip()
        if (key, value) == OLD_START:
            said.append("Enter is A only now, not Start too")
            continue
        if name == "RECOMP_EFFECTS" and value == "ssao":
            value = "bloom"                            # Bloom + AO: the AO was removed in 0.2.1
        if name != key:
            said.append("%s is now %s" % (key, name))
        out.append("%s=%s" % (name, value))
    known = set(out)
    out += [l for l in now.splitlines() if l.strip() and l not in known]
    return "".join(l + "\n" for l in out), said


def merge_options(text):
    """(nfsu2x_options.txt with today's keys, what the log says)."""
    out, said, there = [], [], read_ini(text)
    for line in text.splitlines():
        key = key_of(line)
        if key in OPTIONS_DROPPED:
            said.append("dropped %s (not in this version)" % key)
        elif key in OPTIONS_RENAMED:
            name = OPTIONS_RENAMED[key]
            if name not in there:
                out.append("%s=%s" % (name, line.split("=", 1)[1].strip()))
                said.append("%s is now %s" % (key, name))
        else:
            out.append(line)
    return "".join(l + "\n" for l in out), said


def write_new(path, text):
    """`text` at `path`, whole or not at all, never over a file already there."""
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(text)
    try:
        os.link(tmp, path)
    finally:
        os.unlink(tmp)


def text_of(path):
    if not os.path.isfile(path):
        return ""
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def snapshot(player):
    path, copy = os.path.join(player, SETTINGS), os.path.join(player, SNAPSHOT)
    if os.path.isfile(path) and not os.path.lexists(copy):
        write_new(copy, text_of(path))


def replace(path, text):
    tmp = path + ".migrate.tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(text)
    os.replace(tmp, path)


def migrate_options(player):
    path = os.path.join(player, OPTIONS)
    text, said = merge_options(text_of(path))
    if said or any(k in OPTIONS_RENAMED for k in read_ini(text_of(path))):
        replace(path, text)
    return ["LOG Options: %s." % s for s in said]


def migrate(player):
    path, copy, backup = (os.path.join(player, n) for n in (SETTINGS, SNAPSHOT, BACKUP))
    now = text_of(path)
    # Old names in the live file: the old app wrote it last, and it is whole. A copy an earlier, stopped install left is
    # older, and a setting the live file does not name is back at its default.
    old = now if has_old(now) else text_of(copy) or now
    said = []
    if has_old(old):
        new, said = merge(old, "" if old == now else now)
        if not os.path.lexists(backup):
            write_new(backup, old)
        replace(path, new)
    if os.path.lexists(copy):
        os.remove(copy)
    return ["LOG Settings: %s." % s for s in said]


def main(argv):
    if len(argv) == 3 and argv[1] == "--snapshot":
        try:
            snapshot(argv[2])
        except OSError as e:
            print("LOG The settings could not be copied before the update (%s)." % e.strerror)
            return 1
        return 0
    if len(argv) != 2:
        sys.exit(__doc__)
    try:
        for line in migrate(argv[1]) + migrate_options(argv[1]):
            print(line)
    except OSError as e:
        print("LOG The settings of the earlier version could not be moved (%s)." % e.strerror)
        return 1                                       # the install keeps its pending mark and tries again
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
