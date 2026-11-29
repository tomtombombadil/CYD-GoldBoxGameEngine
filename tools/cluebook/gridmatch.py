"""Every numbered grid the book draws (its column numbers in the text layer: cluemap.grids) matched against every
piece of every game map of the same size, at every place in the 16 x 16: the book's own numbers say where the grid is
and how big - no search over the page. A drawn grid that matches no part of any map is reported too.

    gridmatch.py <game> <pdf> [pages,] [min score]     (in the checker's folder: geo_<game>.txt)"""
import sys, subprocess, numpy as np
sys.path.insert(0, '.')
from cluemap import render, grids
from locate import wall_sides, page_lines
from match import geo_blocks

g, pdf = sys.argv[1], sys.argv[2]
n = int(subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout.split('Pages:')[1].split()[0])
pages = [int(p) for p in sys.argv[3].split(',')] if len(sys.argv) > 3 and sys.argv[3] else range(1, n + 1)
least = float(sys.argv[4]) if len(sys.argv) > 4 else 0.75
B = geo_blocks(f'geo_{g}.txt')
W = {b['name']: wall_sides(b) for b in B}


def score(L, H, V, ox, oy, c, x0, y0, w, h):
    """walls of the map's (x0..x0+w, y0..y0+h) on the drawn lines at (ox, oy), the inner open sides off them"""
    hit = n_w = miss = n_o = 0
    Hh, Ww = L.shape
    for x in range(w + 1):
        for y in range(h + 1):
            for horiz in (True, False):
                if horiz and x == w or not horiz and y == h: continue
                gx, gy = x0 + x, y0 + y
                wall = (gx, gy) in (H if horiz else V)
                outer = (horiz and y in (0, h)) or (not horiz and x in (0, w))
                vals = []
                for t in (0.3, 0.5, 0.7):
                    px, py = (ox + (x + t) * c, oy + y * c) if horiz else (ox + x * c, oy + (y + t) * c)
                    px, py = int(round(px)), int(round(py))
                    if 0 <= px < Ww and 0 <= py < Hh: vals.append(L[py, px])
                if not vals: continue
                v = float(np.mean(vals))
                if wall: hit += v; n_w += 1
                elif not outer: miss += v; n_o += 1
    if n_w < 6: return -1
    return hit / n_w - miss / max(n_o, 1)


from piecefind import rect_template
from scipy import fft

for p in pages:
    try:
        gs = [q for q in grids(pdf, p, 100 / 72) if q['across'] >= 3]
    except Exception:
        continue
    if not gs: continue
    L = page_lines(render(pdf, p, 100))
    P = fft.rfft2(L)
    for q in gs:
        c = q['c']; w = min(q['across'], 16); h = min(q['down'] or q['across'], 16)
        ex = q['x0'] - 0.5 * c
        ey = q['y0'] - 0.5 * c if q['y0'] is not None else q['ytop'] + 0.6 * c
        best = []
        for b in B:
            H, V = W[b['name']]
            for hh in sorted({h, h - 1, h + 1} - {0, 17}):
                for x0 in range(0, 17 - w):
                    for y0 in range(0, 17 - hh):
                        r = (x0, y0, x0 + w, y0 + hh)
                        t, sm = rect_template(H, V, r, c, 3)
                        if t.sum() < 6 * c: continue
                        T = np.conj(fft.rfft2(t, s=L.shape)); S = np.conj(fft.rfft2(sm, s=L.shape))
                        sc = fft.irfft2(P * T, s=L.shape) / t.sum() - fft.irfft2(P * S, s=L.shape) / max(sm.sum(), 1)
                        # (only near where the book's numbers put the grid)
                        y_lo, y_hi = int(max(0, ey - 3 - c)), int(ey - 3 + c)
                        x_lo, x_hi = int(max(0, ex - 3 - c)), int(ex - 3 + c)
                        win = sc[y_lo:y_hi, x_lo:x_hi]
                        if win.size == 0: continue
                        i = np.unravel_index(np.argmax(win), win.shape)
                        px, py = x_lo + i[1] + 3, y_lo + i[0] + 3
                        best.append((float(win[i]), b['name'], r, round(px - x0 * c), round(py - y0 * c)))
        best.sort(reverse=True)
        top = best[0] if best else (0,)
        print(f'page {p} grid {w}x{h} c {c:.1f} at {ex:.0f},{ey:.0f}:', 'MATCH' if top[0] >= least else 'none',
              [(round(s, 2), nme, r, x, y) for s, nme, r, x, y in best[:3]], flush=True)
