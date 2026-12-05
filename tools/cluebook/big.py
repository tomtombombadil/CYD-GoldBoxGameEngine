"""Secret of the Silver Blades' big areas (Tom, 2026-12-04: "start on the Crevasses and continue until you're
finished with the Secret maps"): the Crevasses, the Ruins of Old Verdigris and the Mines are one 16 x 16 map whose
step scripts move the party across it - the place is the script's counters 0x4CFD / 0x4CFE, x wrapping at 99. The
cluebook draws the corridors by those counters, x unwrapped; the engine's play::big_pos gives the party's place on
that drawing (x + 100 * laps - dx, y - dy). A row's grid is fitted here:

    1. walk the area in the play simulator (every side of every place, the encounters marked done):
       GAME=3 SAVE=A AREA=5 BLOCK=80 NOWH=1 MS=3000 BIGSET=4CA5=FF,4CA6=FF BIGKEY=4C05,4C6B BIGWALK=-1,-1 \\
           playsim <SECRET folder> > walk.txt
    2. python3 big.py unwrap walk.txt <x0> <y0> cells.json        the places unwrapped from a way in (its book x, y)
    3. python3 big.py fit <page.png> <crop x0,y0,x1,y1> cells.json fit.json      the drawing's scale and place:
       the walked places on its drawn lines (a chamfer search), checked on the book's own [x,y] labels
    4. python3 big.py row fit.json <page png size W,H> <dx> <dy> <w> <h>        the Map row's grid (Steam)
    5. python3 big.py carry <steam page.png> <gog page.png> row.json cells.json out.json   onto the GOG scan

The pictures and walks are scratch (the books' and the game's); only the grids go in cluebook_tables.cpp and
layout/rows.json ("big": true). Needs numpy, opencv, Pillow.
"""
import json
import sys
from collections import deque

import numpy as np


def unwrap(walk, x0, y0, out):
    adj = {}
    for line in open(walk):
        f = line.split()
        if f and f[0] == 'STEP':
            a = (int(f[1]) % 1000, int(f[2]))
            b = (int(f[5]) % 1000, int(f[6]))
            if a != b:
                adj.setdefault(a, set()).add(b)

    def d(a, b):
        v = (b - a) % 100
        return v - 100 if v > 50 else v
    start = (int(x0), int(y0))
    U = {start: start}
    q = deque([start])
    bad = 0
    while q:
        a = q.popleft()
        for b in adj.get(a, ()):
            ub = (U[a][0] + d(a[0], b[0]), U[a][1] + d(a[1], b[1]))
            if b not in U:
                U[b] = ub
                q.append(b)
            elif U[b] != ub:
                bad += 1
    print(len(U), 'places,', bad, 'reached at two laps')
    json.dump([[k[0], k[1], v[0], v[1]] for k, v in U.items()], open(out, 'w'))


def fit(page, crop, cells, out):
    import cv2
    x0, y0, x1, y1 = [int(v) for v in crop.split(',')]
    im = cv2.imread(page, 0)[y0:y1, x0:x1]
    dt = cv2.distanceTransform(1 - (im < 110).astype(np.uint8), cv2.DIST_L2, 3)
    B = np.array([(c, d) for a, b, c, d in json.load(open(cells)) if 0 <= c <= 260], float)
    H, W = dt.shape

    def score(sx, sy, ox, oy):
        X = (ox + sx * B[:, 0]).astype(int)
        Y = (oy + sy * B[:, 1]).astype(int)
        ok = (X >= 0) & (X < W) & (Y >= 0) & (Y < H)
        dd = np.full(len(B), 50.0)
        dd[ok] = dt[Y[ok], X[ok]]
        return np.minimum(dd, 15).mean()
    best = (1e9,)
    for sx in np.arange(4.0, 8.6, 0.1):
        for sy in np.arange(4.0, 9.0, 0.2):
            for ox in range(-200, 400, 8):
                for oy in range(-400, 400, 8):
                    s = score(sx, sy, ox, oy)
                    if s < best[0]:
                        best = (s, sx, sy, ox, oy)
    for _ in range(3):
        s, sx, sy, ox, oy = best
        for a in np.arange(-0.1, 0.11, 0.02):
            for b in np.arange(-0.2, 0.21, 0.04):
                for c in range(-8, 9):
                    for e in range(-8, 9):
                        v = score(sx + a, sy + b, ox + c, oy + e)
                        if v < best[0]:
                            best = (v, sx + a, sy + b, ox + c, oy + e)
    s, sx, sy, ox, oy = best
    print('mean distance %.2f px; a square %.3f x %.3f px' % (s, sx, sy))
    json.dump({'sx': sx, 'sy': sy, 'ox': ox + x0, 'oy': oy + y0}, open(out, 'w'))


def row(fitj, size, dx, dy, w, h):
    f = json.load(open(fitj))
    W, H = [int(v) for v in size.split(',')]
    dx, dy = int(dx), int(dy)
    # (a place's centre at ox + sx * x; grid line u at the place u's left edge: x = u + dx, less half a place)
    cx = [(f['ox'] + f['sx'] * (dx - 0.5)) / W, 0, 0, 0, 16 * f['sx'] / W, 0, 0, 0, 0, 0]
    cy = [(f['oy'] + f['sy'] * (dy - 0.5)) / H, 16 * f['sy'] / H, 0, 0, 0, 0, 0, 0, 0, 0]
    json.dump({'cx': cx, 'cy': cy, 'dx': dx, 'dy': dy, 'w': int(w), 'h': int(h)}, sys.stdout)


def carry(steam_png, gog_png, rowj, out):
    import cv2
    from PIL import Image
    sys.path.insert(0, __file__.rsplit('/', 1)[0])
    import gog
    r = json.load(open(rowj))
    sa = np.asarray(Image.open(steam_png).convert('L'))
    gb = np.asarray(Image.open(gog_png).convert('L'))
    SW, SH, GW, GH = sa.shape[1], sa.shape[0], gb.shape[1], gb.shape[0]
    pa, pb = gog.sift_pairs(sa, gb, (min(1600 / max(SW, SH), 1), min(1600 / max(GW, GH), 1)))
    uu, vv = np.meshgrid(np.arange(0, r['w'] + 0.01), np.arange(0, r['h'] + 0.01))
    uu, vv = uu.ravel(), vv.ravel()
    sx, sy = gog.poly(r['cx'], uu, vv) * SW, gog.poly(r['cy'], uu, vv) * SH
    mx, my = (sx.max() - sx.min()) * .1, (sy.max() - sy.min()) * .1
    near = (pa[:, 0] > sx.min() - mx) & (pa[:, 0] < sx.max() + mx) & (pa[:, 1] > sy.min() - my) & (pa[:, 1] < sy.max() + my)
    Hm, inl = cv2.findHomography(pa[near], pb[near], cv2.RANSAC, 4.0)
    print('matches', int(inl.sum()), 'of', int(near.sum()))
    g = cv2.perspectiveTransform(np.float32(np.stack([sx, sy], 1))[None], Hm)[0]
    r['cx'] = list(gog.fit(uu, vv, g[:, 0] / GW))
    r['cy'] = list(gog.fit(uu, vv, g[:, 1] / GH))
    json.dump(r, open(out, 'w'))


if __name__ == '__main__':
    cmd = sys.argv[1]
    {'unwrap': unwrap, 'fit': fit, 'row': row, 'carry': carry}[cmd](*sys.argv[2:])
