"""Each square of a map to the place (page, origin, square size) whose drawn lines agree best with the square's own
walls and open sides (assign.square_score) - when that agreement is good, else the engine draws it. For pieces drawn
on plain paper (no dotted grid for assign.inside to go by). Prints the pieces_<game>.json entry.

    wallassign.py <game> <pdf> <block> <min> name:page:x:y:c ...     ("min" e.g. 0.8)"""
import sys, json, numpy as np
sys.path.insert(0, '.')
from cluemap import render
from locate import page_lines
from match import geo_blocks
from assign import square_score, rects_of
g, pdf, name, least = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
bk = [b for b in geo_blocks(f'geo_{g}.txt') if b['name'] == name][0]
places = []; Ls = {}
for spec in sys.argv[5:]:
    nm, p, x, y, c = spec.rsplit(':', 4); p = int(p)
    if p not in Ls: Ls[p] = page_lines(render(pdf, p, 100))
    places.append((nm, p, float(x), float(y), float(c)))
S = np.array([[[square_score(bk, x, y, Ls[p], ox, oy, c) for x in range(16)] for y in range(16)]
              for nm, p, ox, oy, c in places])
grid = np.where(S.max(0) >= least, S.argmax(0), -1)
# (a stray square of a piece amid another's: its neighbours' piece)
for _ in range(2):
    g2 = grid.copy()
    for y in range(16):
        for x in range(16):
            nb = [grid[yy, xx] for yy in range(y - 1, y + 2) for xx in range(x - 1, x + 2) if 0 <= xx < 16 and 0 <= yy < 16]
            k = max(set(nb), key=nb.count)
            if nb.count(k) >= 6 and k != grid[y, x] and (k < 0 or S[k, y, x] >= least - 0.1): g2[y, x] = k
    grid = g2
for y in range(16): print('#', ''.join('.' if v < 0 else str(v) for v in grid[y]), file=sys.stderr)
out = [{'page': p, 'at': [x, y], 'c': c, 'rects': [list(r) for r in rects_of(grid, k)], 'name': nm}
       for k, (nm, p, x, y, c) in enumerate(places) if (grid == k).any()]
rest = [list(r) for r in rects_of(grid, -1)]
if rest: out.append({'page': 0, 'rects': rest, 'name': ''})
print(json.dumps({name: out}))
