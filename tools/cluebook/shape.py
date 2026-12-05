"""shape.py <pdf> <geo> <page> <map> <c0 c1 step> <k> [BOX=x0,y0,x1,y1] - a map found by its shape: its walkable squares (not
reached from the map's edge through sides without walls) on the page's white, the rest on its texture (Hulderfolk Wood:
the forest round the paths)"""
import sys, os
import numpy as np
from collections import deque
from scipy.signal import fftconvolve
from scipy.ndimage import uniform_filter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queen
from cluemap import render
pdf, geo, p, mid = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
c0, c1, st = (float(v) for v in sys.argv[5:8]); k = int(sys.argv[8])
t = queen.transform(queen.blocks(geo)[mid], k); w, h = t['w'], t['h']; H, V = t['H'], t['V']
out = set(); q = deque()
for x in range(-1, w + 1):
    for y in (-1, h): out.add((x, y)); q.append((x, y))
for y in range(h):
    for x in (-1, w): out.add((x, y)); q.append((x, y))
while q:
    x, y = q.popleft()
    for dx, dy, wall in ((1, 0, (x + 1, y) in V), (-1, 0, (x, y) in V), (0, 1, (x, y + 1) in H), (0, -1, (x, y) in H)):
        nx, ny = x + dx, y + dy
        if -1 <= nx <= w and -1 <= ny <= h and (nx, ny) not in out and not wall:
            out.add((nx, ny)); q.append((nx, ny))
walk = np.array([[0 if (x, y) in out else 1 for x in range(w)] for y in range(h)], np.float32)
print('walkable squares', int(walk.sum()), 'of', w * h)
g = np.asarray(render(pdf, p, 100)).astype(np.float32)
if g.ndim == 3: g = g.mean(2)
Wt = 1 - uniform_filter(255 - g, 9) / 255.0          # white
Wt = (Wt > 0.9).astype(np.float32)
bx = [int(v) for v in os.environ['BOX'].split(',')] if os.environ.get('BOX') else [0, 0, Wt.shape[1], Wt.shape[0]]
Wt = Wt[bx[1]:bx[3], bx[0]:bx[2]]
best = []
for c in np.arange(c0, c1 + 1e-6, st):
    M = np.kron(walk, np.ones((int(round(c)), int(round(c))), np.float32))
    if M.shape[0] > Wt.shape[0] or M.shape[1] > Wt.shape[1]: continue
    O = 1 - M
    a = fftconvolve(Wt, M[::-1, ::-1], 'valid') / M.sum()
    b = fftconvolve(Wt, O[::-1, ::-1], 'valid') / max(O.sum(), 1)
    sc = a - b
    i = np.unravel_index(np.argmax(sc), sc.shape)
    best.append((round(float(sc[i]), 3), float(c), bx[0] + int(i[1]), bx[1] + int(i[0]), round(float(a[i]), 2), round(float(b[i]), 2)))
best.sort(reverse=True)
for b in best[:2]: print('k%d score %.3f c %.1f X %d Y %d white on paths %.2f off %.2f' % ((k,) + b))
