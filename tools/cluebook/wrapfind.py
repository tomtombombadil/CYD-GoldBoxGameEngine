"""Maps the book draws unwrapped (the games' maps wrap round: a keep drawn across the edge - Knights' Vingaard Keep,
its (a) (b) (c) the places it joins itself): every w x w window of the map, wrapping round, matched on the page; each
good window says where the map's square (0, 0) of that copy is. Prints the copies (origins) and the squares each one
draws - piece rows for pieces_<game>.json (a square drawn twice: the copy that drew it better).

    wrapfind.py <game> <pdf> <block> <page> <c at 100 dpi> [w] [min score]"""
import sys, json, numpy as np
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

g, pdf, name, page, c = sys.argv[1:6]
page = int(page); c = float(c)
w = int(sys.argv[6]) if len(sys.argv) > 6 else 5
least = float(sys.argv[7]) if len(sys.argv) > 7 else 0.85
bk = [b for b in geo_blocks(f'geo_{g}.txt') if b['name'] == name][0]
H0, V0 = wall_sides(bk)
L = lines_of(render(pdf, page, 100)); P = fft.rfft2(L)
M = 3


def window(x0, y0):
    t = np.zeros((int(w * c) + 2 * M, int(w * c) + 2 * M)); s = np.zeros_like(t)
    for x in range(w + 1):
        for y in range(w + 1):
            px = M + int(round(x * c)); py = M + int(round(y * c))
            gx, gy = (x0 + x) % 16, (y0 + y) % 16
            if x < w:
                seg = (slice(py - 1, py + 2), slice(px + int(0.2 * c), px + int(0.8 * c)))
                if (gx, gy) in H0 or (gy == 0 and (gx, 16) in H0): t[seg] = 1
                elif 0 < y < w: s[seg] = 1
            if y < w:
                seg = (slice(py + int(0.2 * c), py + int(0.8 * c)), slice(px - 1, px + 2))
                if (gx, gy) in V0 or (gx == 0 and (16, gy) in V0): t[seg] = 1
                elif 0 < x < w: s[seg] = 1
    return t, s


hits = []
for y0 in range(16):
    for x0 in range(16):
        t, s = window(x0, y0)
        if t.sum() < 4 * c: continue
        T = np.conj(fft.rfft2(t, s=L.shape)); S = np.conj(fft.rfft2(s, s=L.shape))
        sc = fft.irfft2(P * T, s=L.shape) / t.sum() - fft.irfft2(P * S, s=L.shape) / max(s.sum(), 1)
        # (every place it matches well - a window may be drawn twice)
        for _ in range(3):
            i = np.unravel_index(np.argmax(sc), sc.shape)
            v = float(sc[i])
            if v < least: break
            px, py = i[1] + M, i[0] + M
            hits.append((v, x0, y0, px - x0 * c, py - y0 * c))
            sc[max(0, i[0] - int(c)):i[0] + int(c), max(0, i[1] - int(c)):i[1] + int(c)] = -9
if os.environ.get('CLUSTER') == '1':
    # Pieces drawn apart (a tower's levels, each its own little grid): the hits grouped by where they put square
    # (0, 0) - each group a piece; a square two pieces draw goes to the better window
    groups = []
    for v, x0, y0, ox, oy in sorted(hits, reverse=True):
        for gr in groups:
            if abs(gr['o'][0] - ox) < 0.25 * c and abs(gr['o'][1] - oy) < 0.25 * c: gr['h'].append((v, x0, y0)); break
        else: groups.append({'o': (ox, oy), 'h': [(v, x0, y0)]})
    groups = [gr for gr in groups if len(gr['h']) >= int(os.environ.get('MINWIN', '2'))]
    best = {}
    for k, gr in enumerate(groups):
        for v, x0, y0 in gr['h']:
            for dx in range(w):
                for dy in range(w):
                    sq = ((x0 + dx) % 16, (y0 + dy) % 16)
                    # (the copy of the square this piece draws: unwrapped, its own origin)
                    ku, kv = (x0 + dx) // 16, (y0 + dy) // 16
                    if v > best.get(sq, (0,))[0]: best[sq] = (v, k, ku, kv)
    from assign import rects_of
    out = []
    for k, gr in enumerate(groups):
        for ku in (0, 1):
            for kv in (0, 1):
                grid = -np.ones((16, 16), int)
                for (x, y), (v, kk, a1, b1) in best.items():
                    if kk == k and a1 == ku and b1 == kv: grid[y, x] = 0
                if (grid == 0).sum() < 2: continue
                o = (gr['o'][0] + ku * 16 * c, gr['o'][1] + kv * 16 * c)
                out.append({'page': page, 'at': [round(o[0], 1), round(o[1], 1)], 'c': c,
                            'rects': [list(r) for r in rects_of(grid, 0)],
                            'score': {f'{x},{y}': round(v, 3) for (x, y), (v, kk, a1, b1) in best.items()
                                      if kk == k and a1 == ku and b1 == kv}})
                print('piece at', [round(q) for q in o], 'windows', len(gr['h']), 'squares', int((grid == 0).sum()),
                      file=sys.stderr)
    print(json.dumps({name: out}))
    sys.exit(0)
# The drawn grid: one origin for it all (the best window's), every good window's squares in that grid's own
# (unwrapped) coordinates; a 16 x 16 block of that grid is a copy of the map - the squares it holds a piece
if not hits: sys.exit('no window matches')
v0, _, _, ox0, oy0 = max(hits)
# (the copies' origins differ by 16 squares: the base origin the best window's, taken to its copy's)
cells = {}
for v, x0, y0, ox, oy in hits:
    ku, kv = round((ox - ox0) / (16 * c)), round((oy - oy0) / (16 * c))
    if abs(ox - ox0 - ku * 16 * c) > 0.4 * c or abs(oy - oy0 - kv * 16 * c) > 0.4 * c: continue   # (astray)
    for dx in range(w):
        for dy in range(w):
            U, V = ku * 16 + x0 + dx, kv * 16 + y0 + dy
            if v > cells.get((U, V), (0,))[0]: cells[(U, V)] = (v,)
copies = {}
for (U, V) in cells:
    copies.setdefault((U // 16, V // 16), set()).add((U % 16, V % 16))
# a square in two copies: the copy that holds more of the map keeps it
order = sorted(copies, key=lambda k: -len(copies[k]))
taken = set()
from assign import rects_of
out = []
for k in order:
    sq = copies[k] - taken
    taken |= sq
    if len(sq) < 3: continue
    grid = -np.ones((16, 16), int)
    for (x, y) in sq: grid[y, x] = 0
    o = (ox0 + k[0] * 16 * c, oy0 + k[1] * 16 * c)
    out.append({'page': page, 'at': [round(o[0], 1), round(o[1], 1)], 'c': c,
                'rects': [list(r) for r in rects_of(grid, 0)]})
    print('copy', k, 'at', [round(v) for v in o], 'squares', len(sq), file=sys.stderr)
blank = [[x, y] for x in range(16) for y in range(16) if (x, y) not in taken]
print('squares no copy draws:', len(blank), file=sys.stderr)
print(json.dumps({name: out}))
