#!/usr/bin/env python3
"""tools/ext_icons/neighbourchat.py -- the Neighbor window's Chat tab icon (programmer art, our own).

usage: python3 tools/ext_icons/neighbourchat.py      (from the repo root; standard library only)

Writes src/ext/ui/Dialog/Sprite/Extensions/NeighbourChat.png: 16 x 16 RGBA, a white silhouette with
antialiased alpha and no outline, like the game's 16 x 16 tab icons beside it (the Goods and People tabs
use the game's own StorageTab and ResidenceTab by name; the game has no speech icon). The picture: a speech
bubble, three dots cut into it. Drawn at 8x and box-filtered down for the soft edges. Then rerun
tools/ext_sprites_bake.py.
"""
import os
import struct
import zlib

OUT = os.path.join("src", "ext", "ui", "Dialog", "Sprite", "Extensions", "NeighbourChat.png")
W = H = 16
S = 8


def bubble(x, y):
    """The bubble: a rounded rectangle (1..15 wide, 1.5..11.5 high, corners of radius 3.5) and a tail
    under its left side."""
    left, right, top, bottom, r = 1.0, 15.0, 1.5, 11.5, 3.5
    if left <= x <= right and top <= y <= bottom:
        cx = min(max(x, left + r), right - r)
        cy = min(max(y, top + r), bottom - r)
        if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
            return True
    # The tail: a triangle from the bubble's bottom edge (x 3.5..8) down to its point at (2.5, 15).
    if bottom - 0.5 <= y <= 15.0:
        t = (y - (bottom - 0.5)) / (15.0 - (bottom - 0.5))
        x0 = 3.5 + (2.5 - 3.5) * t
        x1 = 8.0 + (2.5 - 8.0) * t
        return x0 <= x <= x1
    return False


def inside(x, y):
    if not bubble(x, y):
        return False
    for dx in (4.5, 8.0, 11.5):   # the three dots, cut out
        if (x - dx) ** 2 + (y - 6.5) ** 2 <= 1.35 ** 2:
            return False
    return True


def png(path, w, h, rgba):
    raw = b"".join(b"\x00" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)

    data = b"\x89PNG\r\n\x1a\n"
    data += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    data += chunk(b"IDAT", zlib.compress(raw, 9))
    data += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(data)


def main():
    out = bytearray()
    for py in range(H):
        for px in range(W):
            hits = 0
            for sy in range(S):
                for sx in range(S):
                    if inside(px + (sx + 0.5) / S, py + (sy + 0.5) / S):
                        hits += 1
            a = round(255 * hits / (S * S))
            out += bytes((255, 255, 255, a))
    png(OUT, W, H, bytes(out))
    print("wrote", OUT)


if __name__ == "__main__":
    main()
