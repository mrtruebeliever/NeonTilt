#!/usr/bin/env python3
"""Launcher icon: 25x25, four greys like the system icons. Two flippers and a ball.

In Dark Mode the launcher shows the negative of it, so the insides are open
(transparent) and the ball has a shaded edge instead of a white highlight.
"""
import os
from PIL import Image, ImageDraw
N = 25
K, D, OPEN = (0, 0, 0, 255), (85, 85, 85, 255), (0, 0, 0, 0)
im = Image.new('RGBA', (N, N), OPEN)


def disc(cx, cy, r):
    return {(x, y) for y in range(N) for x in range(N) if ((x - cx) / r) ** 2 + ((y - cy) / r) ** 2 <= 1}


def put(cells, c):
    for xy in cells:
        im.putpixel(xy, c)


ball = disc(12, 6, 4.3)
put(disc(12, 6, 5.6), K)
put(ball, OPEN)
put(ball - disc(10.6, 4.6, 4.4), D)
mask = Image.new('L', (N, N), 0)
d = ImageDraw.Draw(mask)
for w, r, v in ((5, 3, 1), (2, 1, 2)):               # the outline, then the inside
    d.line([(3, 15), (8, 19)], fill=v, width=w)
    d.ellipse([3 - r, 15 - r, 3 + r, 15 + r], fill=v)
    d.ellipse([9 - r, 20 - r, 7 + r, 18 + r], fill=v)
for y in range(N):
    for x in range(12):
        v = mask.getpixel((x, y))
        if v:
            for xx in (x, N - 1 - x):
                im.putpixel((xx, y), K if v == 1 else OPEN)
im.save(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/resources/images/menu_icon.png')
