"""Finds the game's maps drawn in pieces (a column or row range of a map; Curse's Tilverton halves, its Sewers' three
strips ...): every full-height and full-width strip of each map, correlated with each page's lines.
piecefind.py <cluebook.pdf> <geo.txt> <square px at 100 dpi> <pages,> <blocks,|""> <out.json> [WxH,...]
(the last: pieces of those sizes anywhere in a map - a tower's levels side by side)"""
import sys, json, numpy as np
sys.path.insert(0, '.')
from cluemap import render
from locate import wall_sides, page_lines
from match import geo_blocks
from scipy import fft

def rect_template(H, V, r, c, M):
    x0, y0, x1, y1 = r
    w, h = x1 - x0, y1 - y0
    shape = (int(h * c) + 2 * M, int(w * c) + 2 * M)
    t = np.zeros(shape); s = np.zeros(shape)
    for x in range(x0, x1 + 1):
        for y in range(y0, y1 + 1):
            px = M + int(round((x - x0) * c)); py = M + int(round((y - y0) * c))
            if x < x1:
                seg = (slice(py - 1, py + 2), slice(px + int(0.2 * c), px + int(0.8 * c)))
                if (x, y) in H: t[seg] = 1
                elif y not in (y0, y1): s[seg] = 1
            if y < y1:
                seg = (slice(py + int(0.2 * c), py + int(0.8 * c)), slice(px - 1, px + 2))
                if (x, y) in V: t[seg] = 1
                elif x not in (x0, x1): s[seg] = 1
    return t, s

def rects(minw=3, sizes=None):
    """every full-height / full-width strip; or with sizes ([(w, h)]) every place of a piece that size"""
    out = []
    if sizes:
        for w, h in sizes:
            for y in range(0, 17 - h):
                for x in range(0, 17 - w):
                    out.append((x, y, x + w, y + h))
        return out
    for a in range(0, 16):
        for b in range(a + minw, 17):
            if (a, b) == (0, 16): continue
            out.append((a, 0, b, 16)); out.append((0, a, 16, b))
    return out

if __name__ == '__main__':
    pdf, geo, c = sys.argv[1], sys.argv[2], float(sys.argv[3])
    pages = [int(p) for p in sys.argv[4].split(',')]
    want = set(sys.argv[5].split(',')) if sys.argv[5] else None
    blocks = [b for b in geo_blocks(geo) if not want or b['name'] in want]
    # DOWN=2 (environment): the lines found at 100 dpi, then halved (a 2 x 2 block's most) - four times quicker,
    # positions to 2 pixels; (x, y) in the results stay 100 dpi's
    import os
    down = int(os.environ.get('DOWN', '1'))
    def lines(p):
        L = page_lines(render(pdf, p, 100))
        if down > 1:
            h, w = L.shape[0] // down * down, L.shape[1] // down * down
            L = L[:h, :w].reshape(h // down, down, w // down, down).max(axis=(1, 3))
        return L
    Ls = {p: lines(p) for p in pages}
    Ls = {p: L for p, L in Ls.items() if L.mean() >= 0.02 / down}     # (pages with drawn lines enough)
    c /= down
    shape = (max(L.shape[0] for L in Ls.values()), max(L.shape[1] for L in Ls.values()))
    PF = {p: fft.rfft2(L, s=shape) for p, L in Ls.items()}
    sizes = [tuple(map(int, z.split('x'))) for z in sys.argv[7].split(',')] if len(sys.argv) > 7 else None
    res = []
    M = 3
    for bk in blocks:
        H, V = wall_sides(bk)
        for r in rects(sizes=sizes):
            t, s = rect_template(H, V, r, c, M)
            ts, ss = t.sum(), max(s.sum(), 1)
            if ts < (6 if sizes else 20) * c: continue     # (c: this run's square)
            T = np.conj(fft.rfft2(t, s=shape)); S = np.conj(fft.rfft2(s, s=shape))
            for p, P in PF.items():
                sc = fft.irfft2(P * T, s=shape, workers=-1) / ts - fft.irfft2(P * S, s=shape, workers=-1) / ss
                i = np.unravel_index(np.argmax(sc), sc.shape)
                res.append((float(sc[i]), p, bk['name'], r, (int(i[1]) + M) * down, (int(i[0]) + M) * down))
        best = sorted([q for q in res if q[2] == bk['name']], reverse=True)[:4]
        print(bk['name'], [(round(a, 2), p, r, x, y) for a, p, _, r, x, y in best], flush=True)
    json.dump(res, open(sys.argv[6], 'w'))
