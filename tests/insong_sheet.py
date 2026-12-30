#!/usr/bin/env python3
"""Draws what Insong offers as piano rolls: insong_sheet.py <offers dir> <out.png> <example>:<number> ..."""
import json, sys
from PIL import Image, ImageDraw, ImageFont
src, out, want = sys.argv[1], sys.argv[2], sys.argv[3:]
W, H, cols = 900, 330, 2
rows = (len(want) + 1) // 2
img = Image.new("RGB", (W * cols, H * rows), "white")
d = ImageDraw.Draw(img)
font = ImageFont.load_default(size=15)
for k, w in enumerate(want):
    name, i = w.split(":")
    o = json.load(open(f"{src}/{name}.json"))[int(i) - 1]
    x0, y0 = (k % cols) * W + 10, (k // cols) * H + 24
    w_, h_ = W - 20, H - 34
    X = lambda t: x0 + t / o["beats"] * w_
    Y = lambda p: y0 + h_ - (p - 26) / (98 - 26) * h_
    for b in range(int(o["beats"]) + 1):
        d.line([X(b), y0, X(b), y0 + h_], fill="#bbb" if b % 4 == 0 else "#eee")
    for c in o["chords"]:
        d.text((X(c[0]) + 3, y0 + h_ - 18 - 60), c[2], fill="#555", font=font)
    for notes, col in ((o["parts"][0], "#9db7d5"), (o["parts"][1], "#444"), (o["parts"][2], "#e0622d"), (o["melody"], "#1c8a4a")):
        for s, l, p, v in notes:
            d.rectangle([X(s), Y(p) - 4, X(s + l) - 1, Y(p)], fill=col)
    d.text((x0, y0 - 20), f"{name} {i}: {', '.join(o['manner'])}   fit {o['fit']:.2f}", fill="black", font=font)
img.save(out)
