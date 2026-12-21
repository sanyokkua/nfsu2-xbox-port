# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Tests of installer/install_steps.sh: the settings and saves migration, the app swap, the rebuild disc check.

The script only defines functions when it is sourced, so each test sources it in bash with PORT_* pointing at a
temporary folder. Run: /usr/bin/python3 -IB -m unittest discover -s tests -p 'test_*.py'
"""
import os
import subprocess
import tempfile
import unittest

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "installer", "install_steps.sh")
OLD_KEYS = ["fullscreen", "gamma", "effects", "volume", "keyboard", "fps_counter"]
# every key NFSU2 0.1.5 wrote to player/settings.ini, in the order the old menu wrote them, with the new name or None
OLD_015 = [("fullscreen", "NFSU2_FULLSCREEN"), ("fps", None), ("draw", None), ("gamma", "NFSU2_GAMMA"),
           ("effects", "NFSU2_EFFECTS"), ("blur", None), ("volume", "NFSU2_VOLUME"),
           ("keyboard", "NFSU2_KEYBOARD"), ("fps_counter", "NFSU2_FPS_COUNTER")]


def bash(code, env):
    """Source the script, run `code`; (exit code, stdout lines)."""
    full = dict(os.environ, **env)
    r = subprocess.run(["/bin/bash", "-c", 'source "$1"; ' + code, "_", SCRIPT], env=full, capture_output=True,
                       text=True)
    return r.returncode, r.stdout.splitlines()


def write(path, text=""):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def read(path):
    with open(path) as f:
        return f.read()


class Base(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self._tmp.cleanup)
        self.t = os.path.realpath(self._tmp.name)
        self.env = {
            "HOME": os.path.join(self.t, "home"),
            "PORT_DATA": os.path.join(self.t, "game"),
            "PORT_SAVES": os.path.join(self.t, "saves"),
            "PORT_WORK": os.path.join(self.t, "game", "work"),
            "PORT_APP": os.path.join(self.t, "apps", "NFS Underground 2.app"),
            "PORT_MODE": "rebuild",
        }


class SettingsTable(unittest.TestCase):
    def test_the_table_lists_every_old_key(self):
        _, lines = bash('for e in "${SETTINGS_MAP[@]}"; do echo "${e%% *}"; done', {})
        self.assertEqual(lines, OLD_KEYS)


class MigrateSettings(Base):
    def run_migration(self, text, table):
        ini = os.path.join(self.t, "player", "settings.ini")
        write(ini, text)
        code = "SETTINGS_MAP=(%s); migrate_settings \"%s\"" % (" ".join('"%s"' % e for e in table), ini)
        rc, out = bash(code, self.env)
        self.assertEqual(rc, 0)
        return ini, out

    def test_renames_old_keys_and_keeps_the_rest(self):
        ini, out = self.run_migration("gamma=modern\nvolume=7\nother=1\n", ["gamma picture_gamma"])
        self.assertEqual(read(ini), "picture_gamma=modern\nvolume=7\nother=1\n")
        self.assertTrue(any(l.startswith("LOG ") and "picture_gamma" in l for l in out))
        self.assertFalse(os.path.exists(ini + ".part"))

    def test_running_twice_changes_nothing_more(self):
        ini, _ = self.run_migration("gamma=modern\n", ["gamma picture_gamma"])
        once = read(ini)
        bash('SETTINGS_MAP=("gamma picture_gamma"); migrate_settings "%s"' % ini, self.env)
        self.assertEqual(read(ini), once)

    def test_the_new_key_wins_over_a_stale_old_one(self):
        ini, _ = self.run_migration("gamma=old\npicture_gamma=new\n", ["gamma picture_gamma"])
        self.assertEqual(read(ini), "picture_gamma=new\n")

    def test_the_old_frame_rate_is_dropped_so_the_game_starts_at_30(self):
        ini = os.path.join(self.t, "settings.ini")
        write(ini, "fps=60\ngamma=modern\nNFSU2_FPS_CAP=60\n")
        rc, out = bash('migrate_settings "%s"; migrate_settings "%s"' % (ini, ini), self.env)
        self.assertEqual((rc, read(ini)), (0, "NFSU2_GAMMA=modern\n"))
        self.assertEqual(len([l for l in out if l.startswith("LOG Settings: dropped")]), 2)

    def test_draw_distance_and_motion_blur_are_dropped_by_both_names(self):
        ini = os.path.join(self.t, "settings.ini")
        write(ini, "draw=2\nNFSU2_DRAW_DISTANCE=2\nblur=on\nNFSU2_BLUR_OFF=0\nvolume=7\n")
        rc, out = bash('migrate_settings "%s"' % ini, self.env)
        self.assertEqual((rc, read(ini)), (0, "NFSU2_VOLUME=7\n"))
        self.assertEqual(len([l for l in out if l.startswith("LOG Settings: dropped")]), 4)

    def test_a_whole_0_1_5_settings_file(self):
        """All nine keys of 0.1.5 with values as the old menu wrote them: six are renamed, three are gone."""
        ini = os.path.join(self.t, "settings.ini")
        values = {"fullscreen": "1", "fps": "60", "draw": "2", "gamma": "modern", "effects": "ssao", "blur": "on",
                  "volume": "70", "keyboard": "2", "fps_counter": "1"}
        write(ini, "".join("%s=%s\n" % (k, values[k]) for k, _ in OLD_015))
        rc, _ = bash('migrate_settings "%s"; migrate_settings "%s"' % (ini, ini), self.env)
        values["effects"] = "bloom"                            # Bloom + AO was removed: it becomes Bloom
        want = "".join("%s=%s\n" % (new, values[k]) for k, new in OLD_015 if new)
        self.assertEqual((rc, read(ini)), (0, want))

    def test_bloom_and_ao_becomes_bloom(self):
        """A 0.2.0 test install saved Effects as ssao; that choice is gone, so it loads as Bloom."""
        ini = os.path.join(self.t, "settings.ini")
        write(ini, "NFSU2_EFFECTS=ssao\nNFSU2_VOLUME=7\n")
        rc, out = bash('migrate_settings "%s"; migrate_settings "%s"' % (ini, ini), self.env)
        self.assertEqual((rc, read(ini)), (0, "NFSU2_EFFECTS=bloom\nNFSU2_VOLUME=7\n"))
        self.assertEqual(len([l for l in out if "is now Bloom" in l]), 1)

    def test_the_table_has_no_key_the_old_game_never_wrote(self):
        _, lines = bash('for e in "${SETTINGS_MAP[@]}"; do echo "${e%% *}"; done', {})
        self.assertEqual(set(lines), {k for k, new in OLD_015 if new})

    def test_every_new_key_is_a_setting_of_the_overlay_table(self):
        table = read(os.path.join(os.path.dirname(SCRIPT), "..", "engine", "src", "overlay", "nfsu2_options.cpp"))
        _, lines = bash('for e in "${SETTINGS_MAP[@]}"; do echo "${e#* }"; done', {})
        self.assertEqual(len(lines), 6)
        for new in lines:
            self.assertIn('"%s"' % new, table)

    def test_the_real_table_renames_every_key_and_keeps_values(self):
        ini = os.path.join(self.t, "settings.ini")
        write(ini, "".join("%s=v_%s\n" % (k, k) for k in OLD_KEYS) + "other=1\n")
        rc, _ = bash('migrate_settings "%s"; migrate_settings "%s"' % (ini, ini), self.env)
        want = ["NFSU2_FULLSCREEN", "NFSU2_GAMMA", "NFSU2_EFFECTS", "NFSU2_VOLUME", "NFSU2_KEYBOARD",
                "NFSU2_FPS_COUNTER"]
        text = "".join("%s=v_%s\n" % (n, k) for n, k in zip(want, OLD_KEYS)) + "other=1\n"
        self.assertEqual((rc, read(ini)), (0, text))

    def test_no_file_is_not_an_error_and_is_not_created(self):
        ini = os.path.join(self.t, "none.ini")
        rc, _ = bash('migrate_settings "%s"' % ini, self.env)
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(ini))


    def test_a_write_that_failed_is_done_by_the_next_run_and_then_once_only(self):
        """No marker: the old keys are the marker. A run that cannot write (here: the folder is read-only) leaves the
        file as it was, so the next install renames the keys, and a third run changes nothing (hp1-xbox-port
        3ee53ae, the shell form)."""
        ini = os.path.join(self.t, "player", "settings.ini")
        write(ini, "gamma=modern\nother=1\n")
        os.chmod(os.path.dirname(ini), 0o555)
        try:
            rc, out = bash('migrate_settings "%s"' % ini, self.env)
        finally:
            os.chmod(os.path.dirname(ini), 0o755)
        self.assertEqual((rc, read(ini)), (0, "gamma=modern\nother=1\n"))
        self.assertFalse(os.path.exists(ini + ".part"))
        rc, out = bash('migrate_settings "%s"' % ini, self.env)
        self.assertEqual((rc, read(ini)), (0, "NFSU2_GAMMA=modern\nother=1\n"))
        self.assertEqual(len([l for l in out if "is now NFSU2_GAMMA" in l]), 1)
        rc, out = bash('migrate_settings "%s"' % ini, self.env)
        self.assertEqual((rc, read(ini), out), (0, "NFSU2_GAMMA=modern\nother=1\n", []))

class MigrateSaves(Base):
    SAVE = "UDATA/4541005A/p1/p1.nfs"

    def test_copies_old_saves_and_keeps_the_original(self):
        write(os.path.join(self.env["PORT_DATA"], self.SAVE), "save")
        write(os.path.join(self.env["PORT_DATA"], "TDATA/a.bin"), "t")
        rc, out = bash("migrate_saves", self.env)
        self.assertEqual(rc, 0)
        self.assertEqual(read(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", self.SAVE)), "save")
        self.assertEqual(read(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", "TDATA/a.bin")), "t")
        self.assertEqual(read(os.path.join(self.env["PORT_DATA"], self.SAVE)), "save")
        self.assertEqual(len([l for l in out if l.startswith("LOG ")]), 2)
        self.assertFalse([l for l in out if l.startswith("CREATED")])   # saves are never announced
        self.assertFalse(os.path.exists(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", "UDATA.part")))

    def test_never_replaces_saves_that_are_already_there(self):
        write(os.path.join(self.env["PORT_DATA"], self.SAVE), "old")
        write(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", self.SAVE), "new")
        rc, _ = bash("migrate_saves", self.env)
        self.assertEqual(rc, 0)
        self.assertEqual(read(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", self.SAVE)), "new")

    def test_nothing_to_copy_creates_nothing(self):
        rc, _ = bash("migrate_saves", self.env)
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(self.env["PORT_SAVES"]))


class MigrateOptions(Base):
    def run_migration(self, text):
        f = os.path.join(self.t, "player", "nfsu2x_options.txt")
        write(f, text)
        rc, out = bash('migrate_options "%s"; migrate_options "%s"' % (f, f), self.env)
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(f + ".part"))
        return f, out

    def test_the_five_rows_stay_as_they_are_and_vibration_goes(self):
        f, out = self.run_migration("reflections=1\nvibration=70\nscale=250\nfxaa=0\naniso=8\nsquare=1\n")
        self.assertEqual(read(f), "reflections=1\nscale=250\nfxaa=0\naniso=8\nsquare=1\n")
        self.assertEqual(len([l for l in out if l.startswith("LOG Options: dropped vibration")]), 1)

    def test_a_file_with_nothing_to_change_is_not_touched(self):
        text = "reflections=1\nvolume_menu=0.5\nvolume_engine=1.0\n"
        f = os.path.join(self.t, "player", "nfsu2x_options.txt")
        write(f, text)
        before = os.stat(f).st_mtime_ns
        rc, out = bash('migrate_options "%s"' % f, self.env)
        self.assertEqual((rc, read(f), out), (0, text, []))
        self.assertEqual(os.stat(f).st_mtime_ns, before)

    def test_the_old_volume_lines_get_the_new_keys(self):
        f, out = self.run_migration("vibration=0\nmenu_music=0.8\ngame_music=0.7\nspeech=1\nsfx=0.5\ntires=0.2\n"
                                    "engine=0.9\nfxaa=1\n")
        self.assertEqual(read(f), "volume_menu=0.8\nvolume_game=0.7\nvolume_speech=1\nvolume_effects=0.5\n"
                                  "volume_tires=0.2\nvolume_engine=0.9\nfxaa=1\n")
        self.assertEqual(len([l for l in out if l.startswith("LOG Options: volume levels")]), 1)

    def test_no_file_is_not_an_error_and_is_not_created(self):
        f = os.path.join(self.t, "none.txt")
        rc, _ = bash('migrate_options "%s"' % f, self.env)
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(f))

    def test_finish_migrates_the_players_files_in_the_home_folder(self):
        player = os.path.join(self.env["HOME"], "Library", "Application Support", "NFS Underground 2", "player")
        write(os.path.join(player, "settings.ini"), "fps=60\ngamma=warm\n")
        write(os.path.join(player, "nfsu2x_options.txt"), "vibration=50\nfxaa=1\n")
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        os.makedirs(os.path.dirname(self.env["PORT_APP"]))
        rc, out = bash("step_finish", self.env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(read(os.path.join(player, "settings.ini")), "NFSU2_GAMMA=warm\n")
        self.assertEqual(read(os.path.join(player, "nfsu2x_options.txt")), "fxaa=1\n")


class SwapApp(Base):
    def test_first_install_puts_the_new_app_in_place_and_announces_it_first(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        os.makedirs(os.path.dirname(self.env["PORT_APP"]))   # the installer makes the app's folder
        rc, out = bash("swap_app", self.env)
        self.assertEqual(rc, 0)
        self.assertEqual(read(os.path.join(self.env["PORT_APP"], "new.txt")), "n")
        self.assertEqual(out, ["CREATED " + self.env["PORT_APP"]])

    def test_rebuild_replaces_the_old_app_and_leaves_no_old_copy(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")
        rc, _ = bash("swap_app", self.env)
        self.assertEqual(rc, 0)
        self.assertEqual(sorted(os.listdir(self.env["PORT_APP"])), ["new.txt"])
        self.assertFalse(os.path.exists(os.path.join(self.env["PORT_WORK"], "app.old")))

    def test_finish_without_a_new_app_keeps_the_old_one(self):
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")
        os.makedirs(self.env["PORT_WORK"])
        rc, out = bash("step_finish", self.env)
        self.assertEqual(rc, 1)
        self.assertTrue(any(l.startswith("ERROR ") for l in out))
        self.assertTrue(os.path.exists(os.path.join(self.env["PORT_APP"], "old.txt")))


class SwapSafety(Base):
    def new_app(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")

    def test_a_stop_signal_during_the_swap_is_ignored_and_the_new_app_lands(self):
        self.new_app()
        code = 'mv() { command mv "$@"; [ "$1" = "$PORT_APP" ] && kill -TERM $$; return 0; }; swap_app'
        rc, out = bash(code, self.env)
        self.assertEqual(rc, 0)
        self.assertEqual(os.listdir(self.env["PORT_APP"]), ["new.txt"])
        self.assertEqual(out, ["CREATED " + self.env["PORT_APP"]])

    def test_a_failed_rename_puts_the_old_app_back_and_announces_nothing(self):
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")
        os.makedirs(self.env["PORT_WORK"])                       # no app.new: the second move fails
        rc, out = bash("swap_app", self.env)
        self.assertEqual(rc, 1)
        self.assertEqual(os.listdir(self.env["PORT_APP"]), ["old.txt"])
        self.assertFalse([l for l in out if l.startswith("CREATED")])
        self.assertTrue(any(l.startswith("ERROR ") for l in out))

    def test_the_old_app_is_never_announced(self):
        self.new_app()
        _, out = bash("swap_app", self.env)
        self.assertFalse([l for l in out if "app.old" in l])


class StepApp(Base):
    def test_a_leftover_app_new_does_not_block_the_step(self):
        kit = os.path.join(self.t, "kit")
        write(os.path.join(kit, "VERSION"), "1.0\n")
        write(os.path.join(kit, "mac", "make_icon.sh"), "#!/bin/bash\nexit 0\n")
        write(os.path.join(kit, "mac", "assemble_app.sh"), '#!/bin/bash\ntouch "$4/built"\n')
        write(os.path.join(self.env["PORT_WORK"], "app.new", "stale.txt"), "s")
        env = dict(self.env, PORT_KIT=kit, PORT_DATA=self.env["PORT_DATA"])
        rc, out = bash("step_app", env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(os.listdir(os.path.join(self.env["PORT_WORK"], "app.new")), ["built"])


class MigrateSavesMerge(Base):
    def test_a_missing_file_is_copied_next_to_one_that_is_already_there(self):
        write(os.path.join(self.env["PORT_DATA"], "UDATA/a/old.dat"), "old-a")
        write(os.path.join(self.env["PORT_DATA"], "UDATA/b/only.dat"), "only")
        write(os.path.join(self.env["PORT_SAVES"], "xboxrecomp/UDATA/a/old.dat"), "NEW-a")
        rc, _ = bash("migrate_saves", self.env)
        self.assertEqual(rc, 0)
        base = os.path.join(self.env["PORT_SAVES"], "xboxrecomp", "UDATA")
        self.assertEqual(read(os.path.join(base, "a/old.dat")), "NEW-a")      # never replaced
        self.assertEqual(read(os.path.join(base, "b/only.dat")), "only")      # merged in
        self.assertEqual(read(os.path.join(self.env["PORT_DATA"], "UDATA/a/old.dat")), "old-a")


class SettingsWriteFailure(Base):
    def test_a_failed_write_leaves_the_settings_as_they_were(self):
        ini = os.path.join(self.t, "settings.ini")
        write(ini, "gamma=modern\n")
        rc, out = bash('printf() { return 1; }; migrate_settings "%s"' % ini, self.env)
        self.assertEqual((rc, read(ini)), (0, "gamma=modern\n"))
        self.assertFalse(os.path.exists(ini + ".part"))


class FinishOrder(Base):
    def test_the_migrations_run_after_the_swap_and_cannot_cost_the_app(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_DATA"], "UDATA/a.dat"), "x")
        write(self.env["PORT_SAVES"], "not a folder")               # the saves copy cannot work
        os.makedirs(os.path.dirname(self.env["PORT_APP"]))
        rc, out = bash("step_finish", self.env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(read(os.path.join(self.env["PORT_APP"], "new.txt")), "n")
        self.assertTrue(any(l.startswith("LOG Saves:") for l in out))
        self.assertLess([i for i, l in enumerate(out) if l.startswith("CREATED")][0],
                        [i for i, l in enumerate(out) if l.startswith("LOG Saves:")][0])


class DiscStepOnRebuild(Base):
    def test_missing_program_is_a_plain_error(self):
        os.makedirs(self.env["PORT_DATA"])
        env = dict(self.env, PORT_KIT=os.path.join(self.t, "kit"))
        rc, out = bash("step_disc", env)
        self.assertEqual(rc, 1)
        self.assertTrue(out[0].startswith("ERROR ") and "Reinstall" in out[0])



class DiscCheck(Base):
    """step_disc on install: the probe's answer again (the player may have swapped the file since it was chosen)."""

    def probe(self, answer):
        kit = os.path.join(self.t, "kit")
        write(os.path.join(kit, "bin", "probe"), "import sys\nprint(%r)\n" % answer)
        return dict(self.env, PORT_KIT=kit, PORT_SOURCE=os.path.join(self.t, "disc.iso"), PORT_MODE="install")

    def test_the_chosen_game_passes(self):
        env = dict(self.probe('{"verdict": "ok", "game_id": "nfsu2"}'), PORT_GAME="nfsu2")
        rc, out = bash("step_disc", env)
        self.assertEqual(rc, 0, out)

    def test_another_game_on_the_same_path_is_refused(self):
        env = dict(self.probe('{"verdict": "ok", "game_id": "other"}'), PORT_GAME="nfsu2")
        rc, out = bash("step_disc", env)
        self.assertEqual(rc, 1)
        self.assertTrue(out[-1].startswith("ERROR This disc image now holds another game"), out)

    def test_a_bad_verdict_says_the_probes_message(self):
        env = dict(self.probe('{"verdict": "wrong_game", "game_id": "", "message": "Not this one."}'), PORT_GAME="nfsu2")
        rc, out = bash("step_disc", env)
        self.assertEqual((rc, out[-1]), (1, "ERROR Not this one."))


class GameRunning(Base):
    """The settings and saves move only while the game is not running (it writes them on quit): the install refuses
    at its start and before the swap, and waits (Stop still works) at the end of the app step (hp1-xbox-port 5983904)."""

    def setUp(self):
        super().setUp()
        self.procs = []
        self.addCleanup(self.stop_all)

    def stop_all(self):
        for p in self.procs:
            if p.poll() is None:
                p.kill()
                p.wait()

    def start_game(self, seconds=30):
        """A process run from inside the installed app, as the game is."""
        exe = os.path.join(self.env["PORT_APP"], "Contents", "MacOS", "nfsu2_recomp")
        if not os.path.exists(exe):                # a small program of our own (a copied system one is not run)
            os.makedirs(os.path.dirname(exe), exist_ok=True)
            src = os.path.join(self.t, "game.c")
            write(src, "#include <stdlib.h>\n#include <unistd.h>\nint main(int c, char **v) { sleep(atoi(v[1])); return 0; }\n")
            subprocess.run(["/usr/bin/clang", "-o", exe, src], check=True)
        p = subprocess.Popen([exe, str(seconds)])
        self.procs.append(p)
        return p

    def test_game_running_sees_only_this_app(self):
        self.assertEqual(bash("game_running", self.env)[0], 1)
        p = self.start_game()
        self.assertEqual(bash("game_running", self.env)[0], 0)
        other = dict(self.env, PORT_APP=os.path.join(self.t, "apps", "NFS Underground 2 2.app"))
        self.assertEqual(bash("game_running", other)[0], 1)    # another app whose name starts the same
        p.kill(); p.wait()
        self.assertEqual(bash("game_running", self.env)[0], 1)

    def test_the_disc_step_refuses_while_the_game_runs(self):
        self.start_game()
        for mode in ("rebuild", "install"):
            rc, out = bash("step_disc", dict(self.env, PORT_MODE=mode))
            self.assertEqual(rc, 1)
            self.assertTrue(out[0].startswith("ERROR ") and "Quit NFS Underground 2" in out[0], out)

    def test_finish_refuses_before_the_swap_and_moves_nothing(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_DATA"], "UDATA", "s.sav"), "s")
        ini = os.path.join(self.env["HOME"], "Library", "Application Support", "NFS Underground 2", "player",
                           "settings.ini")
        write(ini, "gamma=modern\n")
        self.start_game()
        rc, out = bash("step_finish", self.env)
        self.assertEqual(rc, 1)
        self.assertTrue(any(l.startswith("ERROR ") and "Quit NFS Underground 2" in l for l in out), out)
        self.assertFalse([l for l in out if l.startswith("CREATED")])
        self.assertTrue(os.path.exists(os.path.join(self.env["PORT_APP"], "Contents", "MacOS", "nfsu2_recomp")))
        self.assertTrue(os.path.exists(os.path.join(self.env["PORT_DATA"], "UDATA", "s.sav")))            # not copied
        self.assertFalse(os.path.exists(os.path.join(self.env["PORT_SAVES"], "xboxrecomp", "UDATA")))
        self.assertEqual(read(ini), "gamma=modern\n")                                                      # not renamed
        self.assertTrue(os.path.exists(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt")))

    def test_the_wait_ends_when_the_game_quits(self):
        self.start_game(2)
        rc, out = bash("wait_for_game", dict(self.env, PORT_GAME_WAIT="20"))
        self.assertEqual(rc, 0, out)
        self.assertTrue(out and out[0].startswith("PROGRESS ") and "Quit NFS Underground 2" in out[0], out)

    def test_the_wait_gives_up_with_a_plain_error(self):
        self.start_game()
        rc, out = bash("wait_for_game", dict(self.env, PORT_GAME_WAIT="2"))
        self.assertEqual(rc, 1)
        self.assertTrue(out[-1].startswith("ERROR ") and "Quit NFS Underground 2" in out[-1], out)

    def test_no_game_no_wait(self):
        self.assertEqual(bash("wait_for_game", self.env), (0, []))


class FinishIsWhole(Base):
    """Finish is the commit: a Stop signal anywhere in it, or after it, is ignored (the app does not send one there,
    but one sent just before can arrive), so it never ends between the swap and the saves and settings move
    (hp1-xbox-port 5983904, 6f8612e)."""

    MOVES = 'migrate_saves() { echo "LOG moved"; }; migrate_settings() { :; }; migrate_options() { :; }; '

    def test_a_stop_signal_at_the_start_of_finish_is_ignored(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")
        code = self.MOVES + 'find() { kill -TERM $$; command find "$@"; }; step_finish'
        rc, out = bash(code, self.env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(os.listdir(self.env["PORT_APP"]), ["new.txt"])
        self.assertEqual(out, ["CREATED " + self.env["PORT_APP"], "LOG moved"])

    def test_a_stop_signal_right_after_the_swap_is_ignored(self):
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        write(os.path.join(self.env["PORT_APP"], "old.txt"), "o")
        code = 'migrate_saves() { kill -TERM $$; echo "LOG moved"; }; migrate_settings() { :; }; migrate_options() { :; }; step_finish'
        rc, out = bash(code, self.env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(out[-1], "LOG moved")

    def test_a_stop_signal_after_finish_is_ignored_to_the_end(self):
        """Finish is the last step: a Stop signal that arrives after it (one sent just before it began) must not end
        the script between the swap and its DONE line."""
        write(os.path.join(self.env["PORT_WORK"], "app.new", "new.txt"), "n")
        os.makedirs(os.path.dirname(self.env["PORT_APP"]))   # the installer makes the app's folder
        code = self.MOVES + 'run_step finish; kill -TERM $$; echo "still here"'
        rc, out = bash(code, self.env)
        self.assertEqual(rc, 0, out)
        self.assertEqual(out[-2:], ["DONE finish", "still here"])


if __name__ == "__main__":
    unittest.main()
