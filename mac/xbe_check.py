#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
"""Check that a default.xbe is the NFS Underground 2 NTSC-U build this port is made for.

Every section's raw size and the SHA-1 digest stored in its header must match the reference (taken from the USA disc's
default.xbe; the title id is 0x4541005A in every region). Region and media patches (extract-xiso applies one by default)
change the certificate and a few .text bytes but leave the stored digests alone, so they still pass; the
script says whether .text is pristine (its data matches its stored digest) or patched.
The other sections' data must match their stored digests too.
Exit 0 = supported, 5 = NFS Underground 2, another build or region, 4 = another game, 2 = not an XBE.
    python3 -IB mac/xbe_check.py <default.xbe>     (also imported by installer/probe.py: check(data))"""
import hashlib, struct, sys

TITLE_ID = 0x4541005A
REF = [  # (name, raw size, stored digest)
    (".text", 2970052, "e45cba2e644d006be4b0c918622ee3c51f80c912"),
    ("D3D", 66808, "ccce2a5bd11ef666a1aab2dab2930545e28518ab"),
    ("XGRPH", 1768, "00541f93308d963115a4f6fc80f8d3ef8a3b95ca"),
    ("XNET", 78368, "360fe1e9fb3f4238a7f43d613567feae140a19a5"),
    ("XONLINE", 124672, "8ac6477666f72ffad695285ead6e60624019a4b9"),
    ("DSOUND", 42092, "2b5b73ffe97b63283fc340dd8172413107b303ee"),
    ("XPP", 37192, "74cc1223180e6cf715fac94fa4a2bb172fc9b3ea"),
    (".rdata", 312884, "a031588df13f1ba2605b51369e9e5746bf7ac387"),
    (".data", 314536, "7c704fd267ee509b9ad932edf06c7465593a2a2d"),
    ("XON_RD", 5476, "15df8405265193b014cb3cecd7db63a5fa54ab5d"),
    ("DOLBY", 29036, "c8c9142dccbd31bdca9a2d94e0acc47c2048d615"),
    (".data1", 176, "7f154b1a51860a1447b77e7ba73968fd275ec053"),
    ("$$XTIMAGE", 10240, "1ece2d127b430b6f4662eeb8c0ac0e84bd983e48"),
    (".XTLID", 2120, "efd01481f45633bfc70106138673e45b921a2360"),
]

def check(b):
    """(exit code, message) for the bytes of a default.xbe."""
    if b[:4] != b"XBEH":
        return 2, "not an XBE"
    try:
        base, = struct.unpack_from("<I", b, 0x104)
        cert, = struct.unpack_from("<I", b, 0x118)
        count, at = struct.unpack_from("<II", b, 0x11C)
        tid, = struct.unpack_from("<I", b, cert - base + 8)
    except struct.error:
        return 2, "not an XBE"
    if tid != TITLE_ID:
        return 4, f"title {tid:#x}: not NFS Underground 2"
    if count != len(REF):
        return 5, f"NFS Underground 2 with {count} sections: another build or region (only the USA disc is supported)"
    text_pristine = True
    for i, (name, size, digest) in enumerate(REF):
        o = at - base + i * 56
        raw, rsz = struct.unpack_from("<II", b, o + 12)
        stored = b[o + 36:o + 56]
        if rsz != size or stored.hex() != digest:
            return 5, f"section {name} differs: another build or region (only the USA disc is supported)"
        same = hashlib.sha1(struct.pack("<I", rsz) + b[raw:raw + rsz]).digest() == stored
        if name == ".text":
            text_pristine = same
        elif not same:
            return 5, f"section {name}'s data does not match its digest: a modified executable"
    return 0, f"NFS Underground 2 USA ({'pristine' if text_pristine else 'media/region-patched'} .text)"


def main(path):
    code, msg = check(open(path, "rb").read())
    print(f"xbe_check: {'OK, ' if code == 0 else ''}{msg}")
    return code

if __name__ == "__main__":
    if len(sys.argv) != 2: sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
