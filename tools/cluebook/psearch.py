"""A part of a Dark Queen map searched for over a whole page (queen.py's search takes whole maps in a box):
    psearch.py <pdf> <geo_QUEEN.txt> <page> <map> <x0,y0,x1,y1 - the part's squares> [c0 c1 step] [k]
prints the best places: score, c, the map's (0, 0) X, Y at 100 dpi (as pieces_QUEEN.json's), the part's walls found"""
import sys, os
import numpy as np
from scipy.signal import fftconvolve
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queen

def main():
    pdf, geo, p, mid, rect = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
    c0, c1, st = (float(v) for v in sys.argv[6:9]) if len(sys.argv) > 8 else (12, 24, 0.5)
    k = int(sys.argv[9]) if len(sys.argv) > 9 else 0
    x0, y0, x1, y1 = (int(v) for v in rect.split(','))
    t = queen.transform(queen.blocks(geo)[mid], k)
    H = {(x - x0, y - y0) for x, y in t['H'] if x0 <= x < x1 and y0 <= y <= y1}
    V = {(x - x0, y - y0) for x, y in t['V'] if x0 <= x <= x1 and y0 <= y < y1}
    R = queen.lines(pdf, p)
    best = []
    for c in np.arange(c0, c1 + 1e-6, st):
        Mw, Mo = queen.map_images(H, V, x1 - x0, y1 - y0, c)
        if Mw.shape[0] > R.shape[0] or Mw.shape[1] > R.shape[1]: continue
        A = fftconvolve(R, Mw[::-1, ::-1], 'valid')
        Bo = fftconvolve(R, Mo[::-1, ::-1], 'valid')
        loc = fftconvolve(R, np.ones_like(Mw), 'valid')
        Sw, So = max(Mw.sum(), 1), max(Mo.sum(), 1)
        pr, rc = A / np.maximum(loc, 1), A / Sw
        sc = 2 * pr * rc / np.maximum(pr + rc, 1e-6) - 0.5 * Bo / So
        i = np.unravel_index(np.argmax(sc), sc.shape)
        best.append((round(float(sc[i]), 3), float(c), int(i[1]) + queen.PAD - x0 * c, int(i[0]) + queen.PAD - y0 * c,
                     round(float(rc[i]), 2)))
    best.sort(reverse=True)
    for b in best[:4]: print('score %.3f c %.1f X %.1f Y %.1f walls %.2f' % b)

main()
