#!/usr/bin/env python3
"""Build patch2.xp3, the Android script patch for Marco & The Galaxy Dragon.

usage: make_patch2.py [OUT.xp3]   (default: ./patch2.xp3)

The game mounts patch2.xp3, patch3.xp3... after its own patch.xp3 when they
sit next to data.xp3, and files in them take precedence. This archive holds
one script written for this port, patch2/execunityapp.tjs (next to this
file): it replaces the game's script of the same name so that the two Unity
minigames, which are Windows programs, are skipped on Android and the story
goes on. Nothing is read from the game: the archive contains only that
script.

The archive is a plain XP3 (no compression of the files, no encryption),
with the files sorted by name and nothing that depends on the time or the
machine, so the same input gives the same bytes. Only its index is
compressed with zlib; a zlib other than the reference one could in theory
compress it differently, which would change the checksum printed below but
not what the game reads.
"""
import hashlib
import os
import struct
import sys
import zlib

MAGIC = b"XP3\r\n \n\x1a\x8b\x67\x01"
HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "patch2")


def build(src):
    names = sorted(
        os.path.relpath(os.path.join(root, name), src).replace(os.sep, "/")
        for root, _, files in os.walk(src)
        for name in files
        if not name.startswith("."))
    out = bytearray(MAGIC + struct.pack("<Q", 0))
    index = bytearray()
    for name in names:
        with open(os.path.join(src, name), "rb") as f:
            data = f.read()
        pos = len(out)
        out += data
        encoded = name.encode("utf-16le")
        info = struct.pack("<IQQH", 0, len(data), len(data),
                           len(encoded) // 2) + encoded
        segm = struct.pack("<IQQQ", 0, pos, len(data), len(data))
        body = (b"info" + struct.pack("<Q", len(info)) + info +
                b"segm" + struct.pack("<Q", len(segm)) + segm +
                b"adlr" + struct.pack("<QI", 4, zlib.adler32(data)))
        index += b"File" + struct.pack("<Q", len(body)) + body
    index_offset = len(out)
    packed = zlib.compress(bytes(index), 9)
    out += b"\x01" + struct.pack("<QQ", len(packed), len(index)) + packed
    out[len(MAGIC):len(MAGIC) + 8] = struct.pack("<Q", index_offset)
    return bytes(out), names


def main():
    target = sys.argv[1] if len(sys.argv) > 1 else "patch2.xp3"
    data, names = build(SOURCE)
    with open(target, "wb") as f:
        f.write(data)
    print(f"{target}: {len(names)} file(s), {len(data)} bytes, "
          f"SHA-256 {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
