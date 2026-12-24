# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""NFS Underground 2's real copy list (games/nfsu2/game.json), run through the shared tests of tests/test_copy_disc.py.

Run: /usr/bin/python3 -IB -m unittest discover -s games/nfsu2/tests -p 'test_*.py'
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tests"))
import test_copy_disc as shared  # noqa: E402

class Nfsu2CopyList(shared.GameListTests):
    GAME = "nfsu2"
    DISC = {"default.xbe": b"XBEH" + b"\x01" * 100, "NFSUNDER": {"ZDIR.BIN": b"z"}, "B3": {"B3.xbe": b"b"},
            "update.xbe": b"XBEH-update", "dashupdate.xbe": b"XBEH-dash"}
    COPIED = ["B3/B3.xbe", "NFSUNDER/ZDIR.BIN", "default.xbe"]
    FOLDER = (("nfsunder/zdir.bin", b"z"), ("b3/b3.xbe", b"b"), ("default.xbe", b"X"), ("update.xbe", b"U"))
    FOLDER_COPIED = ["b3/b3.xbe", "default.xbe", "nfsunder/zdir.bin"]
    REQUIRED = "NFSUNDER"

    def tool(self):
        return shared.COPY


if __name__ == "__main__":
    unittest.main()
