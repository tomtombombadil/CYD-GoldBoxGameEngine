"""The book's numbered grids read from its text layer, as the book numbers them - any first number, wrapping past 15
(Pools of Darkness's Tower of Marcus: "7 8 ... 15 0 1"), each a run of numbers going up by one, evenly spaced; the
column numbers above and the row numbers beside paired. Then every such grid matched against every game map at
exactly the squares its numbers name - their walls on the page's lines, their open sides off them.

    labelgrids.py <game> <pdf> [pages,] [min]      -> the grids, their best maps; MATCH ones as pieces_<game>.json rows"""
import sys, re, json, subprocess, numpy as np
sys.path.insert(0, '.')
from cluemap import render, words
from locate import wall_sides, page_lines
from match import geo_blocks

S = 100 / 72


def runs(nums, axis):
    """nums: (x, y, n); runs along axis (0: across - same y, x rising) of n rising by one mod 16, even spacing"""
    other = 1 - axis
    groups = []
    for t in sorted(nums, key=lambda q: q[other]):
        for gr in groups:
            if abs(gr[0][other] - t[other]) < 4: gr.append(t); break
        else: groups.append([t])
    out = []
    for gr in groups:
        gr = sorted(gr, key=lambda q: q[axis])
        i = 0
        while i < len(gr):
            run = [gr[i]]
            for j in range(i + 1, len(gr)):
                if (gr[j][2] - run[-1][2]) % 16 == 1 or (gr[j][2] == run[-1][2] + 1):
                    d = gr[j][axis] - run[-1][axis]
                    if len(run) == 1 or abs(d - (run[-1][axis] - run[-2][axis])) < 0.3 * d: run.append(gr[j])
            if len(run) >= 3:
                c = (run[-1][axis] - run[0][axis]) / (len(run) - 1)
                if 10 < c < 45: out.append({'pos': [r[axis] for r in run], 'at': np.mean([r[other] for r in run]),
                                            'n': [r[2] for r in run], 'c': c})
            i += max(1, len(run))
    return out


def grids(pdf, page):
    ws = [((a + c) / 2 * S, (b + d) / 2 * S, int(w)) for a, b, c, d, w in words(pdf, page) if re.fullmatch(r'\d{1,2}', w)
          and int(w) < 48]
    tops = runs(ws, 0); lefts = runs(ws, 1)
    out = []
    for t in tops:
        c = t['c']
        # (the row numbers: a column just left of the top run's first number, below it, the same spacing)
        cand = [l for l in lefts if abs(l['c'] - c) < 0.15 * c and t['pos'][0] - 1.6 * c < l['at'] < t['pos'][0]
                and t['at'] < l['pos'][0] < t['at'] + 2 * c]
        if not cand: continue
        l = min(cand, key=lambda l: l['pos'][0])
        cols = [v % 16 for v in t['n']]; rows = [v % 16 for v in l['n']]
        out.append({'page': page, 'c': c, 'cols': cols, 'rows': rows,
                    'x': t['pos'][0] - 0.5 * c, 'y': l['pos'][0] - 0.5 * c})     # (the first square's corner)
    return out


def score(L, H, V, g, dx, dy):
    """the map's walls for the grid's labelled squares on the drawn lines, the inner open sides off them"""
    c = g['c']; hit = nw = miss = no = 0
    Hh, Ww = L.shape
    nc, nr = len(g['cols']), len(g['rows'])
    for i in range(nc + 1):
        for j in range(nr + 1):
            for horiz in (True, False):
                if horiz and i == nc or not horiz and j == nr: continue
                gx = g['cols'][i] if i < nc else g['cols'][-1] + 1
                gy = g['rows'][j] if j < nr else g['rows'][-1] + 1
                st = H if horiz else V
                wall = (gx, gy) in st or (gx % 16, gy % 16) in st or (gx % 16 + 16 * (gx % 16 == 0), gy) in st \
                    or (gx, gy % 16 + 16 * (gy % 16 == 0)) in st
                outer = (horiz and j in (0, nr)) or (not horiz and i in (0, nc))
                v = []
                for t in (0.3, 0.5, 0.7):
                    px, py = (g['x'] + dx + (i + t) * c, g['y'] + dy + j * c) if horiz else \
                             (g['x'] + dx + i * c, g['y'] + dy + (j + t) * c)
                    px, py = int(round(px)), int(round(py))
                    if 0 <= px < Ww and 0 <= py < Hh: v.append(L[py, px])
                if not v: continue
                v = float(np.mean(v))
                if wall: hit += v; nw += 1
                elif not outer: miss += v; no += 1
    return hit / nw - miss / max(no, 1) if nw >= 5 else -1


if __name__ == '__main__':
    g, pdf = sys.argv[1], sys.argv[2]
    n = int(subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout.split('Pages:')[1].split()[0])
    pages = [int(p) for p in sys.argv[3].split(',')] if len(sys.argv) > 3 and sys.argv[3] else range(1, n + 1)
    least = float(sys.argv[4]) if len(sys.argv) > 4 else 0.75
    B = geo_blocks(f'geo_{g}.txt'); W = {b['name']: wall_sides(b) for b in B}
    found = []
    for p in pages:
        gs = grids(pdf, p)
        if not gs: continue
        L = page_lines(render(pdf, p, 100))
        for gr in gs:
            best = []
            for b in B:
                H, V = W[b['name']]
                for dx in range(-4, 5, 2):
                    for dy in range(-4, 5, 2):
                        best.append((score(L, H, V, gr, dx, dy), b['name'], dx, dy))
            best.sort(reverse=True)
            s, nm, dx, dy = best[0]
            gr.update({'x': gr['x'] + dx, 'y': gr['y'] + dy, 'block': nm, 'score': round(s, 3)})
            print(f"page {p} cols {gr['cols'][0]}..{gr['cols'][-1]} rows {gr['rows'][0]}..{gr['rows'][-1]} c {gr['c']:.1f}:",
                  'MATCH' if s >= least else 'none', [(round(a, 2), b) for a, b, _, _ in best[:3]], flush=True)
            if s >= least: found.append(gr)
    json.dump(found, open(f'/tmp/labelgrids_{g}.json', 'w'))
