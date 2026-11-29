"""The made pictures checked against the game's own maps: every wall the game has should be drawn. For each picture
makemaps wrote (GEO<n>_<block>.ppm, square sq, kMargin 1.1), the squares whose game walls have no ink on them.

    qa.py <geo.txt> <makemaps out dir> [min squares]      (prints the maps with missing walls and their grids)"""
import sys, glob, os, re
import numpy as np
from PIL import Image
sys.path.insert(0, '.')
from match import geo_blocks

geo, d = sys.argv[1], sys.argv[2]
least = int(sys.argv[3]) if len(sys.argv) > 3 else 4
B = {b['name']: b for b in geo_blocks(geo)}
for f in sorted(glob.glob(os.path.join(d, 'GEO*.ppm'))):
    m = re.search(r'GEO(\d+)_(\d+)\.ppm', f)
    name = (f'GEO{m[1]}.DAX' if m[1] != '0' else 'GEO.DAX') + ':' + m[2]
    if name not in B: continue
    im = np.asarray(Image.open(f).convert('RGB')).astype(int)
    n = im.shape[0]; sq = n / (16 + 2.2); o = 1.1 * sq
    g = im.mean(2); mx = im.max(2); mn = im.min(2)
    ink = (g < np.median(g) - 60) | ((mx - mn > 60) & (g < np.median(g) - 20))
    def drawn(x0, y0, x1, y1):
        v = []
        for t in np.linspace(0.3, 0.7, 5):
            px = int(round(o + (x0 + (x1 - x0) * t) * sq)); py = int(round(o + (y0 + (y1 - y0) * t) * sq))
            r = max(2, int(sq * 0.12))
            v.append(ink[max(0, py - r):py + r + 1, max(0, px - r):px + r + 1].any())
        return np.mean(v) >= 0.6
    bk = B[name]; grid = []; miss = 0
    for y in range(16):
        row = ''
        for x in range(16):
            q = bk['sq'][y * 16 + x]
            sides = [(q[0], (x, y, x + 1, y)), (q[6], (x, y + 1, x + 1, y + 1)), (q[9], (x, y, x, y + 1)),
                     (q[3], (x + 1, y, x + 1, y + 1))]
            ws = [drawn(*s) for w, s in sides if w]
            if not ws: row += ' '
            elif np.mean(ws) < 0.5: row += '.'; miss += 1
            else: row += '#'
        grid.append(row)
    if miss >= least:
        print(f'{name}: {miss} squares with walls not drawn')
        for r in grid: print('    |' + r + '|')
