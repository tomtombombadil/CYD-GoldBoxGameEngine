"""A map the book draws only in part (Pool of Radiance's castles: their rings, the mazes left blank): the squares
inside the book's drawing (assign.inside - its grid dots, lines or hatching round them) as a piece, the rest as the
squares the engine draws from the game's map (page 0). Prints the pieces_<game>.json entry.

    drawnpart.py <game> <pdf> <block> <page> <x> <y> <c at 100 dpi> <name>"""
import sys, json, numpy as np
sys.path.insert(0, '.')
from cluemap import render
from assign import inside, rects_of
g, pdf, name, page, ox, oy, c, title = sys.argv[1:9]
page = int(page); ox = float(ox); oy = float(oy); c = float(c)
im = render(pdf, page, 100); gr = im.mean(2); G = gr < np.median(gr) - 10
I = np.array([[inside(G, x, y, ox, oy, c) for x in range(16)] for y in range(16)])
grid = np.where(I >= 0.7, 0, 1)
for y in range(16): print('#', ''.join('#' if v == 0 else '.' for v in grid[y]), file=sys.stderr)
entry = [{'page': page, 'at': [ox, oy], 'c': c, 'rects': [list(r) for r in rects_of(grid, 0)], 'name': title},
         {'page': 0, 'rects': [list(r) for r in rects_of(grid, 1)], 'name': ''}]
print(json.dumps({name: entry}))
