#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Draw our own program icon (a plain mobile-rig control panel, no logo) and save it as a multi-size .ico:  make_icon.py OUT.ico"""
import sys
from PIL import Image, ImageDraw
def draw(n):
    s = n / 256; im = Image.new('RGBA', (n, n), (0, 0, 0, 0)); d = ImageDraw.Draw(im); R = lambda *a: [round(v * s) for v in a]
    d.rounded_rectangle(R(30, 202, 70, 226), radius=round(4 * s), fill=(18, 19, 20, 255))               # feet
    d.rounded_rectangle(R(186, 202, 226, 226), radius=round(4 * s), fill=(18, 19, 20, 255))
    d.rounded_rectangle(R(8, 52, 248, 212), radius=round(18 * s), fill=(42, 43, 47, 255), outline=(10, 10, 12, 255), width=max(1, round(5 * s)))
    d.rounded_rectangle(R(28, 66, 228, 112), radius=round(5 * s), fill=(243, 163, 60, 255))             # lit display
    for i, w in enumerate((70, 104, 40)): d.rectangle(R(40 + i * 64, 80, 40 + i * 64 + min(w, 54), 98), fill=(42, 18, 12, 255))
    d.ellipse(R(92, 122, 164, 194), fill=(14, 14, 15, 255)); d.ellipse(R(100, 130, 156, 186), fill=(170, 171, 177, 255))  # main dial
    d.ellipse(R(118, 160, 132, 174), fill=(90, 91, 96, 255))
    for c in (40, 196):
        d.ellipse(R(c - 18, 136, c + 18, 172), fill=(20, 21, 23, 255)); d.line(R(c, 138, c, 150), fill=(233, 233, 238, 255), width=max(1, round(4 * s)))
    d.rounded_rectangle(R(64, 126, 86, 138), radius=round(3 * s), fill=(85, 87, 93, 255))             # key
    return im
sizes = [16, 24, 32, 48, 64, 128, 256]
draw(256).save(sys.argv[1], format='ICO', sizes=[(n, n) for n in sizes])
print('icon', sys.argv[1])
