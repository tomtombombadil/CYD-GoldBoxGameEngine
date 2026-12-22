"""The Dark Queen's cluebook maps (Tom, 2026-11-29: "go ahead with #1"). Its maps are GEO.GLB's (glbtxt.cpp), 10 x 10
to 39 x 20 squares, several of its levels packed into one map (Luminari's nine pods, the Palace of the Thenol King's
rings, Hawkbluff's levels), and the book draws them on no printed grid - so the other games' checker (16 x 16, a
grid found on the page) doesn't serve. Here: the page's lines (locate.py's page lines, at 200 dpi pooled to 100) searched
for a map's walls at a size and place (search), the places found kept in pieces_QUEEN.json (page, map, the square's
size c and the map's (0, 0) X, Y in the page's 100-dpi pixels, the squares that page draws, our own name for them),
then each piece's grid fitted from its walls (degree 3, degree 1 under 8 squares a side), the squares each piece
draws found from the page (its walls there and its open sides empty), the rest of a map's walled squares left to the
engine (page 0), and the Dark Queen's rows written into src/engine/cluebook_tables.cpp (table).

    queen.py search <pdf> <geo_QUEEN.txt> <page> <x0> <y0> <x1> <y1> [ids] [c0 c1 step]   (ORIENT=1: all 8 ways)
    queen.py table <pdf> <geo_QUEEN.txt> <src/engine/cluebook_tables.cpp>
    queen.py overlay <pdf> <geo_QUEEN.txt> <out.png>       (each piece's walls in red over its page - scratch)

Positions only; the pictures are the player's own PDF's."""
import sys, os, re, json
import numpy as np
from scipy.signal import fftconvolve
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cluemap import render, ink, runs_mask


def page_lines(im):
    """locate.py's: the ink in straight runs of 12 pixels or more, thickened by 2"""
    from scipy.ndimage import binary_dilation
    m = ink(im)
    return binary_dilation(runs_mask(m, 12, 1) | runs_mask(m, 12, 0), iterations=2).astype(float)

HERE = os.path.dirname(os.path.abspath(__file__))
PAD = 12
TERMS = [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (2, 0), (2, 1), (3, 0)]   # cluebook.cpp's poly
GLB = 255   # cluebook::kGlb


def blocks(path):
    out, cur = {}, None
    for line in open(path):
        if line.startswith('B '):
            p = line.split()
            cur = {'id': int(p[2]), 'w': int(p[4]), 'h': int(p[5]), 'sq': []}
            out[cur['id']] = cur
        else:
            cur['sq'].append(list(map(int, line.split())))
    return out


def sides(bk):
    """the walled sides: H (x, y) - the top of square (x, y); V (x, y) - its left"""
    H, V, w = set(), set(), bk['w']
    for y in range(bk['h']):
        for x in range(w):
            q = bk['sq'][y * w + x]
            if q[0]: H.add((x, y))
            if q[6]: H.add((x, y + 1))
            if q[9]: V.add((x, y))
            if q[3]: V.add((x + 1, y))
    return H, V


def transform(bk, k):
    """k: 0 as it is, 1 transposed, 2 flipped across, 3 flipped down, 4 turned 180, 5 / 6 turned a quarter, 7 the
    other diagonal"""
    H, V = sides(bk)
    w, h = bk['w'], bk['h']
    W, Hh = (h, w) if k in (1, 5, 6, 7) else (w, h)

    def pt(X, Y):
        if k in (1, 5, 6, 7): X, Y = Y, X
        if k in (2, 4, 5, 7): X = W - X
        if k in (3, 4, 6, 7): Y = Hh - Y
        return X, Y
    nH, nV = set(), set()
    for (x, y) in H:
        a, b = pt(x, y), pt(x + 1, y)
        (nH if a[1] == b[1] else nV).add((min(a[0], b[0]), min(a[1], b[1])))
    for (x, y) in V:
        a, b = pt(x, y), pt(x, y + 1)
        (nV if a[0] == b[0] else nH).add((min(a[0], b[0]), min(a[1], b[1])))
    return {'id': bk['id'], 'w': W, 'h': Hh, 'H': nH, 'V': nV}


_lines = {}


def lines(pdf, p):
    """the page's lines at 100 dpi (found at 200, pooled)"""
    if p not in _lines:
        L = page_lines(render(pdf, p, 200))
        h, w = L.shape[0] // 2 * 2, L.shape[1] // 2 * 2
        _lines[p] = L[:h, :w].reshape(h // 2, 2, w // 2, 2).max(axis=(1, 3)).astype(np.float32)
    return _lines[p]


def map_images(H, V, w, h, c):
    """the map's walls (Mw) and its open inner sides (Mo) drawn at c pixels a square, PAD round"""
    Mw = np.zeros((int(h * c) + 2 * PAD + 2, int(w * c) + 2 * PAD + 2), np.float32)
    Mo = np.zeros_like(Mw)
    for x in range(w + 1):
        for y in range(h + 1):
            px, py = PAD + int(round(x * c)), PAD + int(round(y * c))
            if x < w:
                seg = (slice(py - 1, py + 2), slice(px + int(0.2 * c), px + int(0.8 * c)))
                if (x, y) in H: Mw[seg] = 1
                elif 0 < y < h: Mo[seg] = 1
            if y < h:
                seg = (slice(py + int(0.2 * c), py + int(0.8 * c)), slice(px - 1, px + 2))
                if (x, y) in V: Mw[seg] = 1
                elif 0 < x < w: Mo[seg] = 1
    return Mw, Mo


def search(pdf, geo, p, box, ids=None, c0=13, c1=24, step=0.5, orient=False):
    """the best places of the maps' walls in that box of page p: (score, map, k, c, X, Y) - the score the walls'
    share of the box's lines and of the map's walls (their harmonic mean) less the open sides crossed"""
    B = blocks(geo)
    x0, y0, x1, y1 = box
    R = lines(pdf, p)[y0:y1, x0:x1]
    K, one, Rc = R[::-1, ::-1], np.ones_like(R), max(float(R.sum()), 1.0)
    best = []
    for mid, bk in B.items():
        if ids and mid not in ids: continue
        for k in (range(8) if orient else [0]):
            t = transform(bk, k)
            for c in np.arange(c0, c1 + 1e-6, step):
                Mw, Mo = map_images(t['H'], t['V'], t['w'], t['h'], c)
                if R.shape[0] > Mw.shape[0] or R.shape[1] > Mw.shape[1]: continue
                A = fftconvolve(Mw, K, 'valid')
                Bo = fftconvolve(Mo, K, 'valid')
                Sw = fftconvolve(Mw, one, 'valid')
                So = fftconvolve(Mo, one, 'valid')
                pr, rc = A / Rc, A / np.maximum(Sw, 20 * c)
                sc = 2 * pr * rc / np.maximum(pr + rc, 1e-6) - 0.5 * Bo / np.maximum(So, 10 * c)
                i = np.unravel_index(np.argmax(sc), sc.shape)
                best.append((round(float(sc[i]), 3), mid, k, float(c), x0 - (int(i[1]) - PAD), y0 - (int(i[0]) - PAD)))
    best.sort(reverse=True)
    return best


def basis(u, v):
    u, v = np.asarray(u, float) / 16.0, np.asarray(v, float) / 16.0
    return np.stack([u ** i * v ** j for i, j in TERMS], 1)


def ev(cf, u, v):
    return float(basis([u], [v])[0] @ np.asarray(cf))


def fit_piece(L, H, V, pc):
    """the piece's grid: x / y as fractions of the page picture, from its walls' lines near where pc puts them"""
    c, X, Y = pc['c'], pc['X'], pc['Y']
    x0, y0, x1, y1 = pc['rect']
    R = max(2, int(0.3 * c))
    pts = []
    for (x, y) in H:
        if not (x0 <= x < x1 and y0 <= y <= y1): continue
        for t in (0.3, 0.5, 0.7):
            ix, iy = int(round(X + (x + t) * c)), int(round(Y + y * c))
            if iy - R < 0 or iy + R + 1 > L.shape[0] or ix < 1 or ix + 2 > L.shape[1]: continue
            prof = L[iy - R:iy + R + 1, ix - 1:ix + 2].sum(1)
            if prof.sum() >= 1: pts.append((x + t, y, iy - R + (prof * np.arange(len(prof))).sum() / prof.sum(), True))
    for (x, y) in V:
        if not (x0 <= x <= x1 and y0 <= y < y1): continue
        for t in (0.3, 0.5, 0.7):
            ix, iy = int(round(X + x * c)), int(round(Y + (y + t) * c))
            if ix - R < 0 or ix + R + 1 > L.shape[1] or iy < 1 or iy + 2 > L.shape[0]: continue
            prof = L[iy - 1:iy + 2, ix - R:ix + R + 1].sum(0)
            if prof.sum() >= 1: pts.append((x, y + t, ix - R + (prof * np.arange(len(prof))).sum() / prof.sum(), False))
    deg = 3 if min(x1 - x0, y1 - y0) >= 8 else 1
    kt = [k for k, (i, j) in enumerate(TERMS) if i + j <= deg]
    out = []
    for isy, size in ((False, L.shape[1]), (True, L.shape[0])):
        P = np.array([(u, v, m) for u, v, m, hh in pts if hh == isy])
        keep = np.ones(len(P), bool)
        for _ in range(4):
            A = basis(P[keep, 0], P[keep, 1])[:, kt]
            cf, *_ = np.linalg.lstsq(A, P[keep, 2], rcond=None)
            res = np.abs(basis(P[:, 0], P[:, 1])[:, kt] @ cf - P[:, 2])
            keep = res < max(1.2, 3 * np.median(res[keep]))
        full = np.zeros(10)
        full[kt] = cf
        out.append(full / size)
    return out[0], out[1]


def square_scores(L, H, V, pc, cx, cy):
    """each square of the piece's rectangle: how well the page shows it (a wall side's line there, an open side's
    none), and its walls' count"""
    W, Hh = L.shape[1], L.shape[0]

    def support(u0, v0, u1, v1):
        s = []
        for t in (0.3, 0.5, 0.7):
            u, v = u0 + (u1 - u0) * t, v0 + (v1 - v0) * t
            ix, iy = int(round(ev(cx, u, v) * W)), int(round(ev(cy, u, v) * Hh))
            s.append(L[iy - 1:iy + 2, ix - 1:ix + 2].max() if 1 <= ix < W - 1 and 1 <= iy < Hh - 1 else 0)
        return float(np.mean(s))
    x0, y0, x1, y1 = pc['rect']
    S = {}
    for y in range(y0, y1):
        for x in range(x0, x1):
            sd = [((x, y, x + 1, y), (x, y) in H), ((x, y + 1, x + 1, y + 1), (x, y + 1) in H),
                  ((x, y, x, y + 1), (x, y) in V), ((x + 1, y, x + 1, y + 1), (x + 1, y) in V)]
            sc = [support(*s) if wall else 1 - support(*s) for s, wall in sd]
            S[(x, y)] = (float(np.mean(sc)), sum(1 for _, wall in sd if wall))
    return S


def rects(cells):
    """a set of squares as rectangles: runs along each row, a run merged down while the rows below have it"""
    left, out = set(cells), []
    for (x, y) in sorted(cells, key=lambda q: (q[1], q[0])):
        if (x, y) not in left: continue
        x1 = x
        while (x1 + 1, y) in left: x1 += 1
        y1 = y
        while all((i, y1 + 1) in left for i in range(x, x1 + 1)): y1 += 1
        for j in range(y, y1 + 1):
            for i in range(x, x1 + 1): left.discard((i, j))
        out.append((x, y, x1 + 1, y1 + 1))
    return out


def pieces_of(pdf, geo):
    """pieces_QUEEN.json's pieces, each with its grid and the squares it draws; by map"""
    B = blocks(geo)
    P = json.load(open(os.path.join(HERE, 'pieces_QUEEN.json')))['pieces']
    by = {}
    for pc in P:
        by.setdefault(pc['map'], []).append(pc)
    for m, pcs in by.items():
        bk = B[m]
        H, V = sides(bk)
        best = {}
        for i, pc in enumerate(pcs):
            L = lines(pdf, pc['page'])
            pc['cx'], pc['cy'] = fit_piece(L, H, V, pc)
            for q, (s, nw) in square_scores(L, H, V, pc, pc['cx'], pc['cy']).items():
                if s >= 0.8 and nw and s > best.get(q, (0, 0))[0]: best[q] = (s, i)
        # (each piece's rectangle cut to the squares the page shows best for it; where two meet, the one first in
        # pieces_QUEEN.json keeps the squares - rectangles, so the table stays short)
        taken = set()
        for i, pc in enumerate(pcs):
            mine = [q for q, (s, j) in best.items() if j == i]
            if not mine:
                pc['rects'] = []
                continue
            x0, y0 = min(q[0] for q in mine), min(q[1] for q in mine)
            x1, y1 = max(q[0] for q in mine) + 1, max(q[1] for q in mine) + 1
            cells = {(x, y) for y in range(y0, y1) for x in range(x0, x1)} - taken
            pc['rects'] = rects(cells)
            taken |= cells
        # (the rest of the map, walled squares or not - fewer rectangles - the engine draws from the game's map)
        walled = {(x, y) for y in range(bk['h']) for x in range(bk['w'])
                  if any(bk['sq'][y * bk['w'] + x][k] for k in (0, 3, 6, 9))}
        rest = {(x, y) for y in range(bk['h']) for x in range(bk['w'])} - taken
        by[m] = (pcs, [r for r in rects(rest) if any((x, y) in walled for x in range(r[0], r[2]) for y in range(r[1], r[3]))])
    return by, B


def flt(v):
    t = f'{v:.6g}'
    return t + ('f' if any(ch in t for ch in '.e') else '.0f')


def table(pdf, geo, out):
    by, B = pieces_of(pdf, geo)
    first = {m: min(pc['page'] for pc in pcs) for m, (pcs, _) in by.items()}
    L = []
    for m in sorted(by, key=lambda m: (first[m], m)):
        pcs, blank = by[m]
        w, h = B[m]['w'], B[m]['h']
        for pc in pcs:
            for r in pc['rects']:
                whole = tuple(r) == (0, 0, w, h)
                nm = '"' + pc['name'].replace('"', '\\"') + '"'
                L.append(f'    {{cluebook::kGlb, {m}, {pc["page"]}, {{' + ', '.join(flt(v) for v in pc['cx']) + '}, {' +
                         ', '.join(flt(v) for v in pc['cy']) + f'}}, {{0, 0, 0, 0}}, {nm}, {r[0]}, {r[1]}, {r[2]}, '
                         f'{r[3]}, 0, {w}, {h}}},   // GEO.GLB:{m}')
        for r in blank:
            L.append('    {cluebook::kGlb, ' + f'{m}, 0, {{' + ', '.join(['0.0f'] * 10) + '}, {' + ', '.join(['0.0f'] * 10) +
                     f'}}, {{0, 0, 0, 0}}, nullptr, {r[0]}, {r[1]}, {r[2]}, {r[3]}, 0, {w}, {h}}},   // GEO.GLB:{m}')
    src = open(out).read()
    name = 'kMapsQueen'
    block = f'const Map {name}[] = {{\n' + '\n'.join(L) + '\n};\n'
    src = re.sub(r'const Map kMapsQueen\[\] = \{\n.*?\n\};\n', '', src, flags=re.S)
    src = src.replace('}  // namespace\n\nconst Book kBooks[]', block + '}  // namespace\n\nconst Book kBooks[]')
    src = re.sub(r'    \{games::Game::DarkQueenOfKrynn,.*\n', '', src)
    n = len(L)
    asp = 1650 / 1274      # (its pages' picture, 1650 x 1274)
    src = src.replace('};\nconst int kBookCount', f'    {{games::Game::DarkQueenOfKrynn, 32, {asp:.4f}f, {name}, {n}, 0}},\n'
                      '};\nconst int kBookCount')
    # (the books' own list only - kLayouts after it has games::Game lines too: 0.264.0 counted them, a book too many)
    k = len(re.findall(r'^    \{games::Game::', src.split('const Book kBooks[]')[1].split('const int kBookCount')[0], flags=re.M))
    src = re.sub(r'const int kBookCount = \d+;', f'const int kBookCount = {k};', src)    # (the sizeof form left as it is)
    open(out, 'w').write(src)
    print(f'{n} rows, {len(by)} maps:', ', '.join(f'{m} ({len(pcs)} pieces, {len(bl)} blank)' for m, (pcs, bl) in by.items()))


def overlay(pdf, geo, out):
    from PIL import Image, ImageDraw
    by, B = pieces_of(pdf, geo)
    ims = []
    for m, (pcs, _) in by.items():
        H, V = sides(B[m])
        for pc in pcs:
            im = Image.fromarray(render(pdf, pc['page'], 100).astype('uint8')).convert('RGB')
            d = ImageDraw.Draw(im)
            W, Hh = im.size
            P = lambda u, v: (ev(pc['cx'], u, v) * W, ev(pc['cy'], u, v) * Hh)
            for r in pc['rects']:
                for (x, y) in H:
                    if r[0] <= x < r[2] and r[1] <= y <= r[3]: d.line([P(x, y), P(x + 1, y)], fill=(255, 0, 0), width=2)
                for (x, y) in V:
                    if r[0] <= x <= r[2] and r[1] <= y < r[3]: d.line([P(x, y), P(x, y + 1)], fill=(255, 0, 0), width=2)
            xs = [P(u, v)[0] for r in pc['rects'] for u in (r[0], r[2]) for v in (r[1], r[3])]
            ys = [P(u, v)[1] for r in pc['rects'] for u in (r[0], r[2]) for v in (r[1], r[3])]
            cr = im.crop((int(max(0, min(xs) - 10)), int(max(0, min(ys) - 10)), int(min(W, max(xs) + 10)),
                          int(min(Hh, max(ys) + 10))))
            ImageDraw.Draw(cr).text((2, 2), f'{m} p{pc["page"]} {pc["name"]}', fill=(0, 0, 255))
            ims.append(cr)
    cols = 4
    rows = [ims[i:i + cols] for i in range(0, len(ims), cols)]
    s = Image.new('RGB', (max(sum(i.width + 6 for i in r) for r in rows), sum(max(i.height for i in r) + 6 for r in rows)),
                  '#888')
    y = 0
    for r in rows:
        x = 0
        for i in r:
            s.paste(i, (x, y))
            x += i.width + 6
        y += max(i.height for i in r) + 6
    s.save(out)


if __name__ == '__main__':
    a = sys.argv
    if a[1] == 'search':
        ids = [int(i) for i in a[9].split(',')] if len(a) > 9 and a[9] else None
        rng = tuple(map(float, a[10:13])) if len(a) > 12 else (13, 24, 0.5)
        for r in search(a[2], a[3], int(a[4]), tuple(map(int, a[5:9])), ids, *rng, orient=bool(os.environ.get('ORIENT')))[:8]:
            print(r)
    elif a[1] == 'table':
        table(a[2], a[3], a[4])
    elif a[1] == 'overlay':
        overlay(a[2], a[3], a[4])
