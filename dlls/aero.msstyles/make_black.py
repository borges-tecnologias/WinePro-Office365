#!/usr/bin/env python3
"""Regenerate the black_*.bmp images (Aero Dark) from the blue_*.bmp ones.

Neutral colors are inverted into the dark palette of BLACK_INI, the blue accent is kept.
"""
import glob
import os
import struct

DARK = (45, 45, 48)     # replaces white: "Window" in BLACK_INI
THUMB = (85, 85, 90)    # scroll bar thumbs have to stand out from their track
LIGHT = (232, 232, 232)  # replaces black: "WindowText" in BLACK_INI


def recolor(rgb, dark, keep_white):
    low, high = min(rgb), max(rgb)
    if keep_white and low >= 250:   # glyphs shown on top of the accent color
        return rgb
    return tuple(min(255, (low * d + (255 - high) * l) // 255 + c - low)
                 for c, d, l in zip(rgb, dark, LIGHT))


def convert(data, name):
    offset, = struct.unpack_from('<I', data, 10)
    width, height, _, bpp, compression = struct.unpack_from('<iiHHI', data, 18)
    assert bpp in (24, 32) and compression in (0, 3), name
    dark = THUMB if 'scrollbar_thumb' in name else DARK
    out, size = bytearray(data), bpp // 8
    stride = (width * size + 3) & ~3
    for y in range(abs(height)):
        for pos in range(offset + y * stride, offset + y * stride + width * size, size):
            out[pos:pos + 3] = recolor(tuple(data[pos:pos + 3][::-1]), dark, 'glyph' in name)[::-1]
    return out


assert recolor((255, 255, 255), DARK, False) == DARK and recolor((0, 0, 0), DARK, False) == LIGHT
os.chdir(os.path.dirname(os.path.abspath(__file__)))
for path in sorted(glob.glob('blue_*.bmp')):
    with open(path, 'rb') as f:
        image = convert(f.read(), path)
    with open(path.replace('blue_', 'black_', 1), 'wb') as f:
        f.write(image)
