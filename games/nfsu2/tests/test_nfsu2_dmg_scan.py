# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""tests/dmg_scan.py refuses NFS Underground 2's real disc layout (games/nfsu2/game.json).

Run: /usr/bin/python3 -IB -m unittest discover -s games/nfsu2/tests -p 'test_*.py'
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tests"))
import test_dmg_scan as shared  # noqa: E402
from test_dmg_scan import APP, scan  # noqa: E402


class Nfsu2Scan(shared.ScanCase):
    def test_the_disc_layout_is_refused_through_its_game_json(self):
        self.kit()
        layout = scan.game_patterns.load(ROOT)
        for rel in ("extra/x.bin", "extra/ZZDATA0.BIN", "extra/NFSUNDER/m.dat", "extra/x.awd", "extra/x.bum", "extra/x.btv",
                    "extra/x.rws", "extra/x.kfs"):
            scan.failed = False
            self.put(rel)
            failed, out = self.run_check(scan.check_names, [self.empty_disc], layout)
            self.assertTrue(failed, rel)
            os.remove(os.path.join(self.top, APP, rel))


if __name__ == "__main__":
    unittest.main()
