"""A map the book draws as many little pieces (a keep's storeys, a tower's levels, an area's "minis"): wrapfind's
pieces (CLUSTER=1) on the given pages, each named by the heading printed just above it (its words from the text
layer), squares two pieces claim to the better window, the rest for the engine (page 0). Writes pieces_<game>.json.

    autominis.py <game> <pdf> <block> <c> <w> <min score> <min windows> page[,page] [name prefix]"""
import sys, json, os, subprocess, numpy as np
sys.path.insert(0, '.')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cluemap import words
from assign import rects_of
g, pdf, block, c, w, least, minwin, pages = sys.argv[1:9]
prefix = sys.argv[9] if len(sys.argv) > 9 else ''
here = os.path.dirname(os.path.abspath(__file__))
claims = {}     # square -> (score, piece key)
pieces = {}
for p in pages.split(','):
    env = dict(os.environ, CLUSTER='1', MINWIN=minwin, DETAIL='1')
    r = subprocess.run(['python3', os.path.join(here, 'wrapfind.py'), g, pdf, block, p, c, w, least], capture_output=True,
                       text=True, env=env)
    (_, ent), = json.loads(r.stdout.strip().splitlines()[-1]).items()
    for k, pc in enumerate(ent):
        key = (int(p), tuple(pc['at']))
        pieces[key] = pc
        for x0, y0, x1, y1 in pc['rects']:
            for y in range(y0, y1):
                for x in range(x0, x1):
                    s = pc.get('score', {}).get(f'{x},{y}', 0.9)
                    if s > claims.get((x, y), (0,))[0]: claims[(x, y)] = (s, key)
S = 100 / 72
out = []
keys = list(pieces)
for k, key in enumerate(keys):
    pc = pieces[key]
    grid = -np.ones((16, 16), int)
    for (x, y), (s, kk) in claims.items():
        if kk == key: grid[y, x] = 0
    if (grid == 0).sum() < 2: continue
    rects = [list(r) for r in rects_of(grid, 0)]
    # (the name: the words just above the piece's top left)
    x0 = min(r[0] for r in rects); y0 = min(r[1] for r in rects)
    px, py = pc['at'][0] + x0 * pc['c'], pc['at'][1] + y0 * pc['c']
    cand = [(wd[3] * S, wd[0] * S, wd[4]) for wd in words(pdf, key[0])
            if py - 2.2 * pc['c'] < wd[3] * S < py + 0.2 * pc['c'] and px - 1.5 * pc['c'] < wd[0] * S < px + 4 * pc['c']]
    line = []
    if cand:
        ymax = max(q[0] for q in cand)
        line = [q[2] for q in sorted(cand, key=lambda q: q[1]) if abs(q[0] - ymax) < 6]
    name = (prefix + ' '.join(line)).strip(' ,')
    out.append({'page': key[0], 'at': pc['at'], 'c': pc['c'], 'rects': rects, 'name': name})
    print(name or '(no name)', rects, file=sys.stderr)
grid = np.zeros((16, 16), int)
for e in out:
    for x0, y0, x1, y1 in e['rects']: grid[y0:y1, x0:x1] = 1
rest = [list(r) for r in rects_of(grid, 0)]
if rest: out.append({'page': 0, 'rects': rest, 'name': ''})
p = os.path.join(here, f'pieces_{g}.json')
d = json.load(open(p)) if os.path.exists(p) else {'_': 'see pieces_CURSE.json', '_c': 20}
d[block] = out
open(p, 'w').write(json.dumps(d, indent=1) + '\n')
