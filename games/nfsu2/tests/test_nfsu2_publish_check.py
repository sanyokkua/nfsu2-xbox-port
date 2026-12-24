# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""tools/publish_check.sh refuses NFS Underground 2's real disc layout (games/nfsu2/game.json).

Run: /usr/bin/python3 -IB -m unittest discover -s games/nfsu2/tests -p 'test_*.py'
"""
import os
import shutil
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tests"))
import test_publish_check as shared  # noqa: E402


class Nfsu2PublishCheck(shared.PublishCase):
    def test_the_disc_layout_is_still_caught(self):
        shutil.copytree(os.path.join(shared.REPO, "games", "nfsu2"), os.path.join(self.root, "games", "nfsu2"),
                        ignore=shutil.ignore_patterns("*.c", "*.cpp", "*.h", "tests"))
        rels = ("NFSUNDER/a.txt", "B3/s.txt", "x.BIN", "x.awd", "x.bum", "x.btv", "x.rws", "x.lwd", "x.hwd", "x.kfs", "x.m2v",
                "x.txd", "x.xwb", "x.dat")
        for rel in rels:
            self.write(rel)
        code, fails = self.check()
        self.assertEqual(code, 1)
        for rel in rels:
            self.assertTrue(any(l.endswith(rel) for l in fails), (rel, fails))


if __name__ == "__main__":
    unittest.main()
