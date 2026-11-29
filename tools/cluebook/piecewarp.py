"""The grids of the maps drawn in pieces (pieces_<game>.json), as warp.py's for whole maps: each piece registered
on its page at 200 dpi from its own walls only, then its grid's two polynomials fitted from them (degree 3; a piece
under 8 squares a side degree 1 - too few lines to bend by). Writes pwarp_<game>.json.

    piecewarp.py <game> <pdf>      (run where geo_<game>.txt is; pieces_<game>.json from tools/cluebook)"""
import sys, json, os, numpy as np
sys.path.insert(0, '.')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import warp
from refine import refine
from cluemap import render, ink
from match import geo_blocks


def masked(bk, rects):
    """the map with only the piece's squares' sides"""
    keep = lambda x, y: any(x0 <= x < x1 and y0 <= y < y1 for x0, y0, x1, y1 in rects)
    return {'name': bk['name'], 'sq': [q if keep(i % 16, i // 16) else [0] * len(q) for i, q in enumerate(bk['sq'])]}


def fit_deg(pts, deg):
    keep_terms = [k for k, (i, j) in enumerate(warp.TERMS) if i + j <= deg]
    out = []
    info = {}
    for h, name in ((False, 'x'), (True, 'y')):
        P = np.array([(u, v, m) for u, v, m, hh in pts if hh == h])
        if len(P) < 2 * len(keep_terms): return None, None, {'points': len(P)}
        keep = np.ones(len(P), bool)
        for _ in range(3):
            A = warp.basis(P[keep, 0], P[keep, 1])[:, keep_terms]
            c, *_ = np.linalg.lstsq(A, P[keep, 2], rcond=None)
            r = np.abs(warp.basis(P[:, 0], P[:, 1])[:, keep_terms] @ c - P[:, 2])
            keep = r < max(2.5, 3 * np.median(r[keep]))
        full = np.zeros(len(warp.TERMS))
        full[keep_terms] = c
        res = warp.basis(P[keep, 0], P[keep, 1]) @ full - P[keep, 2]
        info[name + '_points'] = int(keep.sum())
        info[name + '_rms'] = float(np.sqrt((res ** 2).mean()))
        out.append(full)
    return out[0], out[1], info


if __name__ == '__main__':
    g, pdf = sys.argv[1], sys.argv[2]
    here = os.path.dirname(os.path.abspath(__file__))
    spec = json.load(open(os.path.join(here, f'pieces_{g}.json')))
    blocks = {b['name']: b for b in geo_blocks(f'./geo_{g}.txt')}
    pages = {}
    out = {}
    c = float(spec.get('_c', 20))       # (the book's square at 100 dpi)
    for name, pieces in spec.items():
        if name.startswith('_'): continue
        out[name] = []
        for pc in pieces:
            p = pc['page']
            if p == 0:
                # (squares the book leaves blank: the engine draws them from the game's map - no grid to fit)
                out[name].append({'page': 0, 'rects': pc['rects'], 'name': pc.get('name', ''), 'score': 1.0,
                                  'cx': [0.0] * 10, 'cy': [0.0] * 10})
                continue
            if p not in pages: pages[p] = ink(render(pdf, p, 200))
            S = pages[p]
            bk = masked(blocks[name], pc['rects'])
            ox, oy = pc['at'][0] * 2.0, pc['at'][1] * 2.0
            s, X, Y, C = refine(S, bk, ox, oy, 2 * pc.get('c', c))     # (a piece's own square, else the book's)
            r = pc['rects']
            w = max(q[2] for q in r) - min(q[0] for q in r)
            h = max(q[3] for q in r) - min(q[1] for q in r)
            deg = 3 if min(w, h) >= 8 or (max(w, h) >= 16 and min(w, h) >= 5) else 1
            cx, cy, info = fit_deg(warp.measure(S, bk, X, Y, C), deg)
            if cx is not None:
                cx, cy, info = fit_deg(warp.measure(S, bk, X, Y, C, cx, cy, reach=int(C * 0.15)), deg)
            print(name, pc['name'], p, 'score', round(s, 3), 'deg', deg,
                  {k: round(v, 2) for k, v in info.items()}, flush=True)
            if cx is None: continue
            out[name].append({'page': p, 'rects': pc['rects'], 'name': pc['name'], 'score': s,
                              'cx': list(map(float, cx)), 'cy': list(map(float, cy)), **info})
    json.dump(out, open(f'./pwarp_{g}.json', 'w'))
