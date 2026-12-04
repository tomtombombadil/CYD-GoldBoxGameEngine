"""The GOG editions of Secret's and Gateway's cluebooks (Tom, 2026-12-04: GOG Secret's and GOG Gateway's books
weren't recognised on his RG DS - their own scans, no text layer). Their maps are the Steam books' maps, printed in
the same places of the same book; only the scan differs. So each Steam row's grid (checked by eye when it was made)
is carried onto the GOG page: the two page pictures registered (SIFT features, a homography near the map), the grid's
points carried across, the game's walls snapped to the GOG page's drawn lines, a degree-3 grid fitted again.

    python3 gog.py rows <tables.cpp> <kMapsN>                      the Steam rows (json)
    python3 gog.py carry <steam pages dir> <gog pages dir> <geo.txt> <rows.json> <pagemap> <out.json>
    python3 gog.py overlay <gog pages dir> <geo.txt> <out.json> <dir>        each map's walls on the GOG page
    python3 gog.py table <out.json> <name> [makemaps output] > rows.cpp    the C++ rows (the names from the Steam
                                                                            book, as makemaps printed them)

pagemap: "same" (page n is page n) or "file.json" ({steam page: [gog page, which half ...]}).
The pages dirs hold page_NN.png - each page's picture the engine cuts maps from (extract.py-style: the whole
picture / the largest). Needs numpy, Pillow, opencv (cv2 - a developer's tool only).
"""
import json
import re
import sys

import numpy as np
from PIL import Image

TERMS = [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (2, 0), (2, 1), (3, 0)]    # (i: u, j: v)


def poly(c, u, v):
    u = np.asarray(u, float) / 16.0
    v = np.asarray(v, float) / 16.0
    return sum(c[k] * u ** i * v ** j for k, (i, j) in enumerate(TERMS))


def fit(u, v, val):
    A = np.stack([(np.asarray(u) / 16.0) ** i * (np.asarray(v) / 16.0) ** j for i, j in TERMS], 1)
    return np.linalg.lstsq(A, np.asarray(val), rcond=None)[0]


def rows(tables, name):
    text = open(tables).read()
    block = re.search(r'const Map ' + name + r'\[\] = \{\n(.*?)\n\};', text, re.S).group(1)
    out = []
    for line in block.split('\n'):
        line = line.strip()
        if not line.startswith('{'):
            continue
        cmt = line.split('//')[1].strip() if '//' in line else ''
        body = line.split('},   //')[0] if '},   //' in line else line.rstrip(',').rstrip('}')
        nums = lambda s: [float(x.rstrip('f')) for x in s.split(',') if x.strip()]
        m = re.match(r'\{(\d+), (\d+), (\d+), \{(.*?)\}, \{(.*?)\}, \{(.*?)\}, (nullptr|"(?:[^"\\]|\\.)*")(.*)', body)
        geo, block_, page = int(m.group(1)), int(m.group(2)), int(m.group(3))
        rest = [int(x) for x in m.group(8).strip(' ,}').split(',') if x.strip()]
        r = {'geo': geo, 'block': block_, 'page': page, 'cx': nums(m.group(4)), 'cy': nums(m.group(5)),
             'name': nums(m.group(6)), 'fix': None if m.group(7) == 'nullptr' else json.loads(m.group(7)),
             'x0': 0, 'y0': 0, 'x1': 16, 'y1': 16, 'pic': 0, 'w': 16, 'h': 16, 'cmt': cmt}
        for k, v in zip(['x0', 'y0', 'x1', 'y1', 'pic', 'w', 'h'], rest):
            r[k] = v
        out.append(r)
    return out


def load_geo(path):
    maps, cur = {}, None
    for line in open(path):
        if line.startswith('B '):
            p = line.split()
            geo = int(re.search(r'GEO(\d*)\.DAX', line).group(1) or 0)
            cur = (geo, int(p[-2]))
            maps[cur] = []
        elif cur is not None and line.strip():
            v = [int(x) for x in line.split()]
            maps[cur].append([v[k * 3] for k in range(4)])      # N E S W wall types
    return maps


def walls(sq, rect):
    """The drawn sides inside rect: ('h', y, x) a wall along the grid line y from x to x + 1, ('v', x, y) ..."""
    x0, y0, x1, y1 = rect
    hs, vs = set(), set()
    for y in range(y0, y1):
        for x in range(x0, x1):
            n, e, s, w = sq[y * 16 + x]
            if n: hs.add((y, x))
            if s: hs.add((y + 1, x))
            if w: vs.add((x, y))
            if e: vs.add((x + 1, y))
    return sorted(hs), sorted(vs)


def ink(img):
    a = np.asarray(img, np.float32)
    return a < 0.55 * np.percentile(a, 90)


def score(dark, cx, cy, hs, vs, W, H, tol):
    """The share of the walls' sample points with ink within tol pixels across the line."""
    hit = tot = 0
    t = np.linspace(0.2, 0.8, 7)
    for (y, x) in hs:
        px = poly(cx, x + t, y + 0 * t) * W
        py = poly(cy, x + t, y + 0 * t) * H
        for a, b in zip(px, py):
            tot += 1
            ys = slice(max(0, int(b) - tol), int(b) + tol + 1)
            if 0 <= int(a) < W and dark[ys, int(a)].any():
                hit += 1
    for (x, y) in vs:
        px = poly(cx, x + 0 * t, y + t) * W
        py = poly(cy, x + 0 * t, y + t) * H
        for a, b in zip(px, py):
            tot += 1
            xs = slice(max(0, int(a) - tol), int(a) + tol + 1)
            if 0 <= int(b) < H and dark[int(b), xs].any():
                hit += 1
    return hit / max(tot, 1)


def sift_pairs(a, b, scale):
    import cv2
    sa = cv2.resize(a, None, fx=scale[0], fy=scale[0], interpolation=cv2.INTER_AREA)
    sb = cv2.resize(b, None, fx=scale[1], fy=scale[1], interpolation=cv2.INTER_AREA)
    s = cv2.SIFT_create(nfeatures=40000)
    ka, da = s.detectAndCompute(sa, None)
    kb, db = s.detectAndCompute(sb, None)
    m = cv2.BFMatcher().knnMatch(da, db, k=2)
    good = [p[0] for p in m if len(p) == 2 and p[0].distance < 0.75 * p[1].distance]
    pa = np.float32([ka[g.queryIdx].pt for g in good]) / scale[0]
    pb = np.float32([kb[g.trainIdx].pt for g in good]) / scale[1]
    return pa, pb


def snap(dark, cx, cy, hs, vs, W, H, reach):
    """Each wall's middle moved across to the drawn line nearest it (within reach px): the points to fit again."""
    us, vs_, xs, ys = [], [], [], []
    for (y, x) in hs:
        for t in (0.25, 0.5, 0.75):
            a, b = poly(cx, x + t, y) * W, poly(cy, x + t, y) * H
            ai = int(round(a))
            col = [(abs(d), d) for d in range(-reach, reach + 1)
                   if 0 <= int(b) + d < H and 0 <= ai < W and dark[int(b) + d, max(0, ai - 2):ai + 3].sum() >= 3]
            if col:
                d = min(col)[1]
                us.append(x + t); vs_.append(y); xs.append(a); ys.append(b + d)
    for (x, y) in vs:
        for t in (0.25, 0.5, 0.75):
            a, b = poly(cx, x, y + t) * W, poly(cy, x, y + t) * H
            bi = int(round(b))
            row = [(abs(d), d) for d in range(-reach, reach + 1)
                   if 0 <= int(a) + d < W and 0 <= bi < H and dark[max(0, bi - 2):bi + 3, int(a) + d].sum() >= 3]
            if row:
                d = min(row)[1]
                us.append(x); vs_.append(y + t); xs.append(a + d); ys.append(b)
    return np.array(us), np.array(vs_), np.array(xs), np.array(ys)


_feat = {}


def features(path, scale):
    import cv2
    if (path, scale) not in _feat:
        a = np.asarray(Image.open(path).convert('L'))
        s = cv2.SIFT_create(nfeatures=15000)
        k, d = s.detectAndCompute(cv2.resize(a, None, fx=scale, fy=scale, interpolation=cv2.INTER_AREA), None)
        _feat[(path, scale)] = (np.float32([p.pt for p in k]) / scale, d)
    return _feat[(path, scale)]


def best_page(steam_png, gog_dir):
    """The GOG page a Steam picture is printed on: the most features agreeing on one homography."""
    import cv2
    import glob
    pa, da = features(steam_png, 0.5)
    best = (0, None)
    for g in sorted(glob.glob(f'{gog_dir}/page_*.png')):
        pb, db = features(g, 0.4)
        m = cv2.BFMatcher().knnMatch(da, db, k=2)
        good = [p[0] for p in m if len(p) == 2 and p[0].distance < 0.75 * p[1].distance]
        if len(good) < 12:
            continue
        _, inl = cv2.findHomography(pa[[q.queryIdx for q in good]], pb[[q.trainIdx for q in good]], cv2.RANSAC, 8.0)
        n = int(inl.sum()) if inl is not None else 0
        if n > best[0]:
            best = (n, int(re.search(r'page_(\d+)', g).group(1)))
    return best


def carry(steam_dir, gog_dir, geo, rows_json, pagemap, out):
    import cv2
    maps = load_geo(geo)
    rs = json.load(open(rows_json))
    pm = None if pagemap in ('same', 'auto') else json.load(open(pagemap))
    found = {}
    cache = {}
    res = []
    for r in rs:
        sp = r['page']
        if pagemap == 'auto':
            k = (sp, r['pic'])
            if k not in found:
                found[k] = best_page(f"{steam_dir}/page_{sp:02d}{'' if r['pic'] == 0 else '_' + str(r['pic'])}.png", gog_dir)
                print('page', k, '->', found[k], flush=True)
            gp, half = found[k][1], None
            if gp is None:
                print('no page for', r['cmt']); continue
        elif pm is None:
            gp, half = sp, None
        else:
            e = pm.get(f"{sp}:{r['pic']}") or pm.get(str(sp))
            if e is None:
                print('no page for', r['cmt']); continue
            gp, half = e[0], (e[1] if len(e) > 1 else None)
        key = (sp, r['pic'], gp)
        sa = np.asarray(Image.open(f"{steam_dir}/page_{sp:02d}{'' if r['pic'] == 0 else '_' + str(r['pic'])}.png").convert('L'))
        gb = np.asarray(Image.open(f'{gog_dir}/page_{gp:02d}.png').convert('L'))
        SW, SH = sa.shape[1], sa.shape[0]
        GW, GH = gb.shape[1], gb.shape[0]
        if key not in cache:
            k = 1600.0 / max(SW, SH), 1600.0 / max(GW, GH) * (2 if half is not None else 1)
            cache[key] = sift_pairs(sa, gb, (min(k[0], 1.0), min(k[1], 1.0)))
        pa, pb = cache[key]
        # the Steam grid's points, in Steam pixels
        uu, vv = np.meshgrid(np.arange(r['x0'], r['x1'] + 0.01, 0.5), np.arange(r['y0'], r['y1'] + 0.01, 0.5))
        uu, vv = uu.ravel(), vv.ravel()
        sx, sy = poly(r['cx'], uu, vv) * SW, poly(r['cy'], uu, vv) * SH
        # the matches near the map (its box, a quarter larger)
        bx0, bx1, by0, by1 = sx.min(), sx.max(), sy.min(), sy.max()
        mx, my = (bx1 - bx0) * 0.25, (by1 - by0) * 0.25
        near = (pa[:, 0] > bx0 - mx) & (pa[:, 0] < bx1 + mx) & (pa[:, 1] > by0 - my) & (pa[:, 1] < by1 + my)
        Hm, inl = cv2.findHomography(pa[near], pb[near], cv2.RANSAC, 4.0) if near.sum() >= 12 else (None, None)
        ninl = int(inl.sum()) if inl is not None else 0
        if Hm is None or ninl < 25:
            Hm, inl = cv2.findHomography(pa, pb, cv2.RANSAC, 6.0)
            ninl = -int(inl.sum())
        q = cv2.perspectiveTransform(np.float32(np.stack([sx, sy], 1))[None], Hm)[0]
        cx = fit(uu, vv, q[:, 0] / GW)
        cy = fit(uu, vv, q[:, 1] / GH)
        sq = maps[(r['geo'], r['block'])]
        hs, vs = walls(sq, (r['x0'], r['y0'], r['x1'], r['y1']))
        dark = ink(gb)
        unit = abs(poly(cx, r['x1'], r['y0']) - poly(cx, r['x0'], r['y0'])) * GW / max(r['x1'] - r['x0'], 1)
        before = score(dark, cx, cy, hs, vs, GW, GH, 2)
        # snapped to the drawn lines, twice (a quarter square, then less)
        for reach in (max(3, int(unit * 0.2)), max(2, int(unit * 0.1))):
            u2, v2, x2, y2 = snap(dark, cx, cy, hs, vs, GW, GH, reach)
            if len(u2) < 30:
                break
            # (the carried grid's points kept too, lightly, where no wall is - the grid stays whole)
            U = np.concatenate([u2, uu]); V = np.concatenate([v2, vv])
            X = np.concatenate([x2, poly(cx, uu, vv) * GW]); Y = np.concatenate([y2, poly(cy, uu, vv) * GH])
            wgt = np.concatenate([np.ones(len(u2)), 0.15 * np.ones(len(uu))])
            A = np.stack([(U / 16.0) ** i * (V / 16.0) ** j for i, j in TERMS], 1) * wgt[:, None]
            cx = np.linalg.lstsq(A, X / GW * wgt, rcond=None)[0]
            cy = np.linalg.lstsq(A, Y / GH * wgt, rcond=None)[0]
        after = score(dark, cx, cy, hs, vs, GW, GH, 2)
        steam = score(ink(sa), r['cx'], r['cy'], hs, vs, SW, SH, 2)
        o = dict(r)
        o.update({'page': gp, 'pic': 0, 'cx': [float(c) for c in cx], 'cy': [float(c) for c in cy],
                  'inliers': ninl, 'score_carried': round(before, 3), 'score': round(after, 3),
                  'score_steam': round(steam, 3), 'unit_px': round(unit, 1)})
        res.append(o)
        print(f"{r['cmt']:<22} p{sp}->{gp} inl {ninl:5d}  steam {steam:.3f}  carried {before:.3f}  snapped {after:.3f}  "
              f"sq {unit:.1f}px", flush=True)
    json.dump(res, open(out, 'w'), indent=1)


def overlay(gog_dir, geo, out_json, d):
    import os
    from PIL import ImageDraw
    os.makedirs(d, exist_ok=True)
    maps = load_geo(geo)
    for i, r in enumerate(json.load(open(out_json))):
        im = Image.open(f"{gog_dir}/page_{r['page']:02d}.png").convert('RGB')
        W, H = im.size
        dr = ImageDraw.Draw(im)
        hs, vs = walls(maps[(r['geo'], r['block'])], (r['x0'], r['y0'], r['x1'], r['y1']))
        t = np.linspace(0, 1, 6)
        for (y, x) in hs:
            dr.line(list(zip(poly(r['cx'], x + t, y + 0 * t) * W, poly(r['cy'], x + t, y + 0 * t) * H)), fill=(255, 0, 0), width=2)
        for (x, y) in vs:
            dr.line(list(zip(poly(r['cx'], x + 0 * t, y + t) * W, poly(r['cy'], x + 0 * t, y + t) * H)), fill=(255, 0, 0), width=2)
        xs = poly(r['cx'], np.array([r['x0'], r['x1']]), np.array([r['y0'], r['y1']])) * W
        ys = poly(r['cy'], np.array([r['x0'], r['x1']]), np.array([r['y0'], r['y1']])) * H
        m = 40
        crop = im.crop((int(min(xs)) - m, int(min(ys)) - m, int(max(xs)) + m, int(max(ys)) + m))
        crop.save(f"{d}/{i:02d}_{r['geo']}_{r['block']}_{r['x0']}_{r['y0']}.png")


def names_of(makemaps_out):
    """The names the Steam book prints, from makemaps' output: {(geo, block, x0, y0, x1, y1): name}."""
    out, cur = {}, None
    for line in open(makemaps_out):
        m = re.match(r'GEO(\d*)\.DAX:(\d+) square', line)
        if m:
            cur = (int(m.group(1) or 0), int(m.group(2)))
        m = re.match(r'  name (.*) \((\d+),(\d+) - (\d+),(\d+)\)$', line.rstrip('\n'))
        if m and cur:
            out[cur + tuple(int(m.group(k)) for k in range(2, 6))] = m.group(1)
    return out


def table(out_json, name, makemaps_out=None):
    # (a book with no text layer: every row says its name - the Steam book's own, as makemaps read it)
    names = names_of(makemaps_out) if makemaps_out else None
    def f(v):
        s = repr(float(v))
        return (s if ('e' in s or '.' in s) else s + '.0') + 'f'
    print(f'const Map {name}[] = {{')
    for r in json.load(open(out_json)):
        if names is not None and r['fix'] is None:
            r['fix'] = names.get((r['geo'], r['block'], r['x0'], r['y0'], r['x1'], r['y1']), '')
        fix = 'nullptr' if r['fix'] is None else json.dumps(r['fix'])
        tail = ''
        extra = [r['x0'], r['y0'], r['x1'], r['y1'], r['pic'], r['w'], r['h']]
        if extra != [0, 0, 16, 16, 0, 16, 16]:
            while extra and extra[-1] == [0, 0, 16, 16, 0, 16, 16][len(extra) - 1]:
                extra.pop()
            tail = ', ' + ', '.join(str(e) for e in extra)
        print(f"    {{{r['geo']}, {r['block']}, {r['page']}, {{{', '.join(f(c) for c in r['cx'])}}}, "
              f"{{{', '.join(f(c) for c in r['cy'])}}}, {{0.0f, 0.0f, 0.0f, 0.0f}}, {fix}{tail}}},   // {r['cmt']}")
    print('};')


if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'rows':
        json.dump(rows(sys.argv[2], sys.argv[3]), sys.stdout, indent=1)
    elif cmd == 'carry':
        carry(*sys.argv[2:8])
    elif cmd == 'overlay':
        overlay(*sys.argv[2:6])
    elif cmd == 'table':
        table(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else None)
