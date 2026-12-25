#!/usr/bin/env python3
"""Draws the launcher icons (no imaging library needed): python3 tools/make-icons.py"""
import math
import os
import struct
import zlib

SIZES = (86, 108, 128, 172)
SCALE = 4  # supersampling factor
TOP = (27, 42, 58)
BOTTOM = (14, 124, 134)
WHITE = (255, 255, 255)


def coverage(x, y):
    """Returns (inside the disc, on a white shape) for a point in [-1, 1]."""
    r = math.hypot(x, y)
    if r > 0.96:
        return False, False
    if r < 0.13:
        return True, True
    # Two pairs of arcs facing left and right, like sound being cancelled.
    angle = abs(math.degrees(math.atan2(y, abs(x))))
    for inner, outer in ((0.28, 0.37), (0.52, 0.61)):
        if inner <= r <= outer and angle <= 48:
            return True, True
    return True, False


def render(size):
    big = size * SCALE
    rows = []
    for py in range(size):
        row = bytearray([0])  # PNG filter type
        for px in range(size):
            red = green = blue = alpha = 0
            for sy in range(SCALE):
                for sx in range(SCALE):
                    x = ((px * SCALE + sx + 0.5) / big) * 2 - 1
                    y = ((py * SCALE + sy + 0.5) / big) * 2 - 1
                    inside, white = coverage(x, y)
                    if not inside:
                        continue
                    if white:
                        colour = WHITE
                    else:
                        t = (y + 1) / 2
                        colour = [TOP[i] + (BOTTOM[i] - TOP[i]) * t for i in range(3)]
                    red += colour[0]
                    green += colour[1]
                    blue += colour[2]
                    alpha += 1
            if alpha:
                row += bytes([int(red / alpha), int(green / alpha), int(blue / alpha),
                              int(255 * alpha / (SCALE * SCALE))])
            else:
                row += bytes(4)
        rows.append(bytes(row))
    return b"".join(rows)


def chunk(kind, data):
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "icons")
    for size in SIZES:
        png = (b"\x89PNG\r\n\x1a\n"
               + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
               + chunk(b"IDAT", zlib.compress(render(size), 9))
               + chunk(b"IEND", b""))
        folder = os.path.join(root, "%dx%d" % (size, size))
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "harbour-quietude.png"), "wb") as out:
            out.write(png)


if __name__ == "__main__":
    main()
