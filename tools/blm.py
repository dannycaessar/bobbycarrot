#!/usr/bin/env python3
"""Dump a .blm level from BobbyCarrot.jar as a 16x16 hexadecimal grid.

usage: python3 tools/blm.py BobbyCarrot.jar normal01 [egg01 ...]
"""
import sys
import zipfile


def dump(z, name):
    data = z.read(name)
    if len(data) < 260:
        print(f"{name}: too short ({len(data)} bytes)")
        return
    body = data[4:4 + 256]
    print(f"--- {name} (header {data[:4].hex()}) ---")
    for y in range(16):
        row = " ".join(f"{v:02x}" for v in body[y * 16:(y + 1) * 16])
        print(f"{y:02d} {row}")


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1
    with zipfile.ZipFile(sys.argv[1]) as z:
        for name in sys.argv[2:]:
            if not name.endswith(".blm"):
                name += ".blm"
            dump(z, name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
