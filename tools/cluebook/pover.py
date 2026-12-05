"""pover.py <pdf> <geo> <page> <map> <x0,y0,x1,y1> <c> <X> <Y> <out.png> [k] - the part's walls in red on the page (100 dpi)"""
import sys, os
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queen
from cluemap import render
pdf, geo, p, mid, rect, c, X, Y, out = sys.argv[1:10]
k = int(sys.argv[10]) if len(sys.argv) > 10 else 0
p, mid, c, X, Y = int(p), int(mid), float(c), float(X), float(Y)
x0, y0, x1, y1 = (int(v) for v in rect.split(','))
t = queen.transform(queen.blocks(geo)[mid], k)
im = Image.fromarray(np.asarray(render(pdf, p, 100)).astype(np.uint8)).convert("RGB")
d = ImageDraw.Draw(im)
for x, y in t['H']:
    if x0 <= x < x1 and y0 <= y <= y1: d.line([X + x * c, Y + y * c, X + (x + 1) * c, Y + y * c], fill=(255, 0, 0), width=2)
for x, y in t['V']:
    if x0 <= x <= x1 and y0 <= y < y1: d.line([X + x * c, Y + y * c, X + x * c, Y + (y + 1) * c], fill=(255, 0, 0), width=2)
im.save(out)
