#!/usr/bin/env python3
"""Draws the pictures of FDraw's tools: 20 x 18 dots, 16 colours. Needs Pillow.   tools/icons.py
Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)"""
import struct
from PIL import Image, ImageDraw
V = [0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13]      # the VDI's colours in GEM's standard format


def pack(im, planes):
    b, wide = b'', (im.width + 7) // 8
    for y in range(im.height):
        for k in range(planes):
            r = [0] * wide
            for x in range(im.width):
                p = im.getpixel((x, y))
                if (V[p] if planes == 4 else p) >> k & 1:
                    r[x >> 3] |= 128 >> (x & 7)
            i = 0
            while i < wide:
                j = i
                if r[i] in (0, 255):
                    while j < wide and r[j] == r[i]:
                        j += 1
                    b += bytes([(128 if r[i] else 0) | (j - i)])
                else:
                    while j < wide and r[j] not in (0, 255):
                        j += 1
                    b += bytes([128, j - i] + r[i:j])
                i = j
    return struct.pack('>8H', 1, 8, planes, 2, 372, 372, im.width, im.height) + b


def draw(name, f):
    im = Image.new('P', (24, 18), 0)
    f(ImageDraw.Draw(im))
    open(name + '.IMG', 'wb').write(pack(im.crop((2, 0, 22, 18)), 4))


draw('SEL', lambda d: d.polygon([(8, 2), (8, 14), (11, 11), (13, 16), (15, 15), (13, 10), (17, 10)], 0, 1) or d.polygon([(9, 4), (9, 12), (11, 10), (12, 9), (14, 9)], 1))
draw('LIN', lambda d: d.line([(4, 14), (19, 3)], 1, 2))
draw('BOX', lambda d: d.rectangle([4, 3, 19, 14], 5, 1))
draw('RBX', lambda d: d.rounded_rectangle([4, 3, 19, 14], 4, 6, 1))
draw('OVL', lambda d: d.ellipse([3, 3, 20, 14], 2, 1))
draw('PLY', lambda d: d.polygon([(4, 13), (8, 3), (15, 6), (20, 4), (17, 14)], 3, 1))
draw('FRE', lambda d: d.line([(3, 12), (5, 7), (8, 5), (10, 8), (10, 12), (13, 13), (16, 10), (17, 6), (20, 4)], 4, 2))
draw('ABC', lambda d: (d.rectangle([6, 3, 17, 4], 1), d.rectangle([6, 3, 7, 6], 1), d.rectangle([16, 3, 17, 6], 1), d.rectangle([11, 3, 12, 14], 1), d.rectangle([9, 14, 14, 15], 1)))
