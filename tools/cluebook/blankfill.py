"""The squares of a made picture (makemaps' GEO<n>_<b>.ppm) whose game walls the book doesn't draw, in blocks of at
least <min> squares joined side to side - the book's blank part of that map, for the engine to draw (page 0 rows).
Prints the rectangles. blankfill.py <geo.txt> <block> <ppm> [min]"""
import sys, numpy as np
from PIL import Image
from scipy.ndimage import label
sys.path.insert(0, '.')
from match import geo_blocks
from assign import rects_of
geo, name, f = sys.argv[1:4]
least = int(sys.argv[4]) if len(sys.argv) > 4 else 6
bk = [b for b in geo_blocks(geo) if b['name'] == name][0]
im = np.asarray(Image.open(f).convert('RGB')).astype(int)
n = im.shape[0]; sq = n / 18.2; o = 1.1 * sq
g = im.mean(2); mx = im.max(2); mn = im.min(2)
ink = (g < np.median(g) - 60) | ((mx - mn > 60) & (g < np.median(g) - 20))
def drawn(x0, y0, x1, y1):
    v = []
    for t in np.linspace(0.3, 0.7, 5):
        px = int(round(o + (x0 + (x1 - x0) * t) * sq)); py = int(round(o + (y0 + (y1 - y0) * t) * sq))
        r = max(2, int(sq * 0.12)); v.append(ink[max(0, py - r):py + r + 1, max(0, px - r):px + r + 1].any())
    return np.mean(v) >= 0.6
core = np.zeros((16, 16), bool); empty = np.zeros((16, 16), bool)
for y in range(16):
    for x in range(16):
        q = bk['sq'][y * 16 + x]
        ws = [drawn(*s) for w, s in ((q[0], (x, y, x + 1, y)), (q[6], (x, y + 1, x + 1, y + 1)),
                                     (q[9], (x, y, x, y + 1)), (q[3], (x + 1, y, x + 1, y + 1))) if w]
        # (no ink inside the square either: the page is blank there, not a room's floor with words)
        X0, Y0 = int(o + x * sq + sq * 0.2), int(o + y * sq + sq * 0.2)
        empty[y, x] = ink[Y0:Y0 + int(sq * 0.6), X0:X0 + int(sq * 0.6)].mean() < 0.01
        core[y, x] = empty[y, x] and bool(ws) and np.mean(ws) < 0.5
# (the squares whose walls the book leaves out, in blocks; then the wall-less blank squares among them)
lab, k = label(core, structure=np.ones((3, 3)))
keep = np.zeros_like(core)
for i in range(1, k + 1):
    if (lab == i).sum() >= least: keep |= lab == i
from scipy.ndimage import binary_dilation
keep = keep | (binary_dilation(keep) & empty & ~core)
grid = np.where(keep, 1, 0)
for y in range(16): print('#', ''.join('.' if v else '#' for v in grid[y]), file=sys.stderr)
print([list(r) for r in rects_of(grid, 1)])
