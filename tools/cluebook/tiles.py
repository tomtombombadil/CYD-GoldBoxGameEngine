"""tiles.py <pdf> <geo> <page> <map> <x0,y0,x1,y1> <c> [n step k] - each n x n tile of that part of the map searched for on
the page at scale c: the map origin (X, Y) the tile puts there and its share of walls found; tiles of one piece agree"""
import sys, os
import numpy as np
from scipy.signal import fftconvolve
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queen
pdf, geo, p, mid, rect, c = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5], float(sys.argv[6])
n = int(sys.argv[7]) if len(sys.argv) > 7 else 6
st = int(sys.argv[8]) if len(sys.argv) > 8 else 3
k = int(sys.argv[9]) if len(sys.argv) > 9 else 0
x0, y0, x1, y1 = (int(v) for v in rect.split(','))
t = queen.transform(queen.blocks(geo)[mid], k)
R = queen.lines(pdf, p)
for ty in range(y0, y1 - n + 1, st):
    for tx in range(x0, x1 - n + 1, st):
        H = {(x - tx, y - ty) for x, y in t['H'] if tx <= x < tx + n and ty <= y <= ty + n}
        V = {(x - tx, y - ty) for x, y in t['V'] if tx <= x <= tx + n and ty <= y < ty + n}
        if len(H) + len(V) < 2 * n: continue
        Mw, Mo = queen.map_images(H, V, n, n, c)
        A = fftconvolve(R, Mw[::-1, ::-1], 'valid')
        Bo = fftconvolve(R, Mo[::-1, ::-1], 'valid')
        rc = A / max(Mw.sum(), 1)
        sc = rc - 0.5 * Bo / max(Mo.sum(), 1)
        i = np.unravel_index(np.argmax(sc), sc.shape)
        X, Y = int(i[1]) + queen.PAD - tx * c, int(i[0]) + queen.PAD - ty * c
        print('tile %2d,%2d  origin %6.0f %6.0f  walls %.2f score %.2f' % (tx, ty, X, Y, rc[i], sc[i]))
