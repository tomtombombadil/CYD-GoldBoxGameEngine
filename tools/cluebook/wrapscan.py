"""Where a map left out is drawn, unwrapped or in any pieces: for each page and square size, how many of the map's
5 x 5 windows (wrapping round) match somewhere on it (score >= 0.85). The best page / size then goes to wrapfind.py.

    wrapscan.py <game> <pdf> <blocks,> <pages,> <c,c,...>      (halved pages: quick)"""
import sys, numpy as np
sys.path.insert(0, '.')
from cluemap import render
from locate import wall_sides, page_lines
from match import geo_blocks
from scipy import fft
import os
from cluemap import ink as ink_of


def lines_of(im):
    """the page's straight lines; INK=1: all its ink, thickened (walls drawn as rows of trees or dots)"""
    if os.environ.get('INK') == '1':
        from scipy.ndimage import binary_dilation
        return binary_dilation(ink_of(im), iterations=2).astype(float)
    return page_lines(im)

g, pdf, names, pages, cs = sys.argv[1], sys.argv[2], sys.argv[3].split(','), sys.argv[4], sys.argv[5]
pages = [int(p) for p in pages.split(',')]; cs = [float(x) for x in cs.split(',')]
w = 5; D = 2; M = 2
Ls = {}
for p in pages:
    L = lines_of(render(pdf, p, 100)); h, ww = L.shape[0] // D * D, L.shape[1] // D * D
    L = L[:h, :ww].reshape(h // D, D, ww // D, D).max(axis=(1, 3))
    if L.mean() >= 0.01: Ls[p] = L
shape = (max(L.shape[0] for L in Ls.values()), max(L.shape[1] for L in Ls.values()))
PF = {p: fft.rfft2(L, s=shape) for p, L in Ls.items()}
import os
TURNS = [int(k) for k in os.environ.get('TURNS', '0').split(',')]   # (0 - 7: quarter turns, 4 + mirrored)


def turned(H, V, k):
    pts = [((x, y), (x + 1, y)) for x, y in H] + [((x, y), (x, y + 1)) for x, y in V]
    def T(p):
        x, y = p
        if k & 4: x = 16 - x
        for _ in range(k & 3): x, y = 16 - y, x
        return x, y
    H2, V2 = set(), set()
    for a, b in pts:
        a, b = T(a), T(b)
        if a[1] == b[1]: H2.add((min(a[0], b[0]) % 16, a[1] % 16))
        else: V2.add((a[0] % 16, min(a[1], b[1]) % 16))
    return H2, V2


for bk in geo_blocks(f'geo_{g}.txt'):
  if bk['name'] not in names: continue
  for k in TURNS:
    H0, V0 = turned(*wall_sides(bk), k)
    res = []
    for c100 in cs:
        c = c100 / D
        count = {p: 0 for p in PF}
        for y0 in range(0, 16, 2):
            for x0 in range(0, 16, 2):
                t = np.zeros((int(w * c) + 2 * M, int(w * c) + 2 * M)); s = np.zeros_like(t)
                for x in range(w + 1):
                    for y in range(w + 1):
                        px = M + int(round(x * c)); py = M + int(round(y * c))
                        gx, gy = (x0 + x) % 16, (y0 + y) % 16
                        if x < w:
                            seg = (slice(py, py + 1), slice(px + int(0.2 * c), px + int(0.8 * c) + 1))
                            if (gx, gy) in H0 or (gy == 0 and (gx, 16) in H0): t[seg] = 1
                            elif 0 < y < w: s[seg] = 1
                        if y < w:
                            seg = (slice(py + int(0.2 * c), py + int(0.8 * c) + 1), slice(px, px + 1))
                            if (gx, gy) in V0 or (gx == 0 and (16, gy) in V0): t[seg] = 1
                            elif 0 < x < w: s[seg] = 1
                if t.sum() < 2 * c: continue
                T = np.conj(fft.rfft2(t, s=shape)); S = np.conj(fft.rfft2(s, s=shape))
                for p, Pp in PF.items():
                    sc = fft.irfft2(Pp * T, s=shape) / t.sum() - fft.irfft2(Pp * S, s=shape) / max(s.sum(), 1)
                    if sc.max() >= 0.85: count[p] += 1
        for p, n in count.items(): res.append((n, p, c100))
    res.sort(reverse=True)
    print(bk['name'], 'turn', k, 'best (windows of 64, page, c):', res[:4], flush=True)
