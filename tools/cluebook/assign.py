"""Which piece draws each square of a map drawn in pieces (the Sewers' strips, a dungeon and its caverns that
interlock): each square's four sides read at each piece's place on its page (a wall on a drawn line, an open side
off one); the best piece if it reads well, else its neighbours'. Then the owner grid cut into rectangles.

    from assign import owners, rects_of
    grid = owners(block, [(page_lines, light_ink, ox, oy, c), ...])   # -1: no piece draws it
    rects_of(grid, k) -> [(x0, y0, x1, y1)]                 # piece k's squares as rectangles"""
import numpy as np


def side_val(L, x0, y0, x1, y1):
    H, W = L.shape
    n = 7
    vs = []
    for t in np.linspace(0.25, 0.75, n):
        px, py = int(round(x0 + (x1 - x0) * t)), int(round(y0 + (y1 - y0) * t))
        if 0 <= px < W and 0 <= py < H: vs.append(L[py, px])
        else: return None
    return float(np.mean(vs))


def square_score(bk, x, y, L, ox, oy, c):
    q = bk['sq'][y * 16 + x]
    sides = [(q[0], (x, y, x + 1, y)), (q[6], (x, y + 1, x + 1, y + 1)), (q[9], (x, y, x, y + 1)),
             (q[3], (x + 1, y, x + 1, y + 1))]
    agree = []
    for wall, (a, b, cc, d) in sides:
        v = side_val(L, ox + a * c, oy + b * c, ox + cc * c, oy + d * c)
        if v is None: return 0.0
        agree.append(v if wall else 1 - v)
    return float(np.mean(agree))


def inside(G, x, y, ox, oy, c):
    """the share of the square's sides with ink on them (the grid's dots, its lines, a hatching): a square of a
    drawn map is ringed by them, blank paper or type isn't"""
    H, W = G.shape
    v = []
    X, Y = ox + x * c, oy + y * c
    for t in np.linspace(0.15, 0.85, 15):
        for px, py in ((X + t * c, Y), (X + t * c, Y + c), (X, Y + t * c), (X + c, Y + t * c)):
            px, py = int(round(px)), int(round(py))
            if not (1 <= px < W - 1 and 1 <= py < H - 1): return 0.0
            v.append(G[py - 1:py + 2, px - 1:px + 2].any())
    return float(np.mean(v))


def owners(bk, places, ring=0.7):
    """places: (lines, light ink, ox, oy, c) a piece. A square goes to the piece whose drawing it is inside (its
    sides ringed with ink); inside two (a strip's hatched margin over its neighbour's squares), the one whose lines
    are the map's walls."""
    S = np.array([[[square_score(bk, x, y, L, ox, oy, c) for x in range(16)] for y in range(16)]
                  for L, G, ox, oy, c in places])
    I = np.array([[[inside(G, x, y, ox, oy, c) for x in range(16)] for y in range(16)]
                  for L, G, ox, oy, c in places])
    from scipy.ndimage import label
    allowed = I >= ring
    for _ in range(len(places) + 1):
        grid = -np.ones((16, 16), int)
        for y in range(16):
            for x in range(16):
                ks = [k for k in range(len(places)) if allowed[k, y, x]]
                if ks: grid[y, x] = max(ks, key=lambda k: S[k, y, x])
        # a piece is one drawing: what it wins away from its largest part (its place on the page running over
        # another piece's drawing) isn't its
        changed = False
        for k in range(len(places)):
            lab, n = label(grid == k)
            if n < 2: continue
            sizes = [(lab == i).sum() for i in range(1, n + 1)]
            keep = 1 + int(np.argmax(sizes))
            stray = (lab > 0) & (lab != keep)
            allowed[k][stray] = False
            changed = True
        if not changed: break
    return grid, S


def rects_of(grid, k):
    """piece k's squares as few rectangles (greedy: the largest first)"""
    m = grid == k
    out = []
    while m.any():
        best = None
        for y0 in range(16):
            for x0 in range(16):
                if not m[y0, x0]: continue
                for y1 in range(y0 + 1, 17):
                    if not m[y0:y1, x0].all(): break
                    x1 = x0 + 1
                    while x1 < 16 and m[y0:y1, x1].all(): x1 += 1
                    a = (x1 - x0) * (y1 - y0)
                    if not best or a > best[0]: best = (a, (x0, y0, x1, y1))
        x0, y0, x1, y1 = best[1]
        m[y0:y1, x0:x1] = False
        out.append(best[1])
    return out


if __name__ == '__main__':
    # assign.py <pdf> <geo.txt> <block> <c at 100 dpi> page:ox:oy ...
    import sys
    sys.path.insert(0, '.')
    from cluemap import render
    from locate import page_lines
    from match import geo_blocks
    pdf, geo, name, c = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
    bk = [b for b in geo_blocks(geo) if b['name'] == name][0]
    Ls = {}
    places = []
    for spec in sys.argv[5:]:
        p, ox, oy = spec.split(':')
        p = int(p)
        if p not in Ls:
            im = render(pdf, p, 100)
            g = im.mean(2)
            Ls[p] = (page_lines(im), g < np.median(g) - 10)
        places.append((*Ls[p], float(ox), float(oy), c))
    grid, S = owners(bk, places)
    for y in range(16): print(''.join('.' if v < 0 else str(v) for v in grid[y]))
    for k in range(len(places)): print(k, rects_of(grid, k))
