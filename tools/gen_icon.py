#!/usr/bin/env python3
"""Launcher icon: 25x25, four greys like the system icons. Two flippers and a ball."""
import os
from PIL import Image, ImageDraw
K, D, L, O = (0, 0, 0, 255), (85, 85, 85, 255), (170, 170, 170, 255), (255, 255, 255, 255)
im = Image.new('RGBA', (25, 25), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
for s in (0, 1):
    m = lambda x: 24 - x if s else x
    d.line([(m(3), 15), (m(10), 20)], fill=K, width=5)
    d.ellipse(sorted([m(1), m(5)])[:1] + [13] + sorted([m(1), m(5)])[1:] + [17], fill=K)
    d.line([(m(3), 15), (m(9), 19)], fill=O, width=2)
d.ellipse([7, 1, 17, 11], fill=K); d.ellipse([8, 2, 16, 10], fill=L); d.ellipse([9, 3, 13, 7], fill=O); d.point([(14, 9), (15, 8), (13, 9)], fill=D)
im.save(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/resources/images/menu_icon.png')
