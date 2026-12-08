"""Where each map's key starts in a cluebook with no text (Tom, 2026-12-07: the Map Markers view opens such a book's
page "at 1 column width at the beginning of where it starts the marker descriptions"). The Steam edition's key boxes
(keys_<game>.json, from its text layer) are carried onto the other scan's pages: the two page pictures registered
(SIFT features, a homography), the first entry's column - its left and right edges and its top - carried across and
written as thousandths of the page.

    python3 keycols.py <keys.json> <steam.pdf> <shift> <out.json> <overlay dir> <other.pdf> [<other part 2.pdf> ...]

shift: the other book's page = the Steam page + shift, counted across its parts. Needs numpy, opencv, pypdfium2 (a
developer's tool only).
"""
import json
import sys

import cv2
import numpy as np
import pypdfium2 as pdfium


def render(doc, i, width=1400):
    page = doc[i]
    w, h = page.get_size()
    img = page.render(scale=width / w).to_numpy()
    return cv2.cvtColor(img, cv2.COLOR_RGB2GRAY) if img.ndim == 3 and img.shape[2] == 3 else cv2.cvtColor(img, cv2.COLOR_RGBA2GRAY) if img.ndim == 3 else img, w, h


def homography(a, b):
    sift = cv2.SIFT_create(6000)
    ka, da = sift.detectAndCompute(a, None)
    kb, db = sift.detectAndCompute(b, None)
    if da is None or db is None:
        return None, 0
    good = [m for m, n in cv2.BFMatcher().knnMatch(da, db, k=2) if m.distance < 0.75 * n.distance]
    if len(good) < 12:
        return None, len(good)
    src = np.float32([ka[m.queryIdx].pt for m in good]).reshape(-1, 1, 2)
    dst = np.float32([kb[m.trainIdx].pt for m in good]).reshape(-1, 1, 2)
    H, mask = cv2.findHomography(src, dst, cv2.RANSAC, 6.0)
    return H, int(mask.sum()) if mask is not None else 0


def main():
    keys = json.load(open(sys.argv[1]))
    steam = pdfium.PdfDocument(sys.argv[2])
    shift = int(sys.argv[3])
    out_path, odir = sys.argv[4], sys.argv[5]
    parts = [pdfium.PdfDocument(p) for p in sys.argv[6:]]
    def other(n):                       # (page n, from 1, across the parts)
        for d in parts:
            if n <= len(d):
                return d, n - 1
            n -= len(d)
        return None, 0
    cache = {}
    rows = []
    # (sections numbered as keys.py's table numbers them: those with maps)
    for si, sec in enumerate([x for x in keys['sections'] if x['maps']]):
        if not sec['entries']:
            continue
        first = int(sec['entries'][0]['boxes'][0][0])
        # (the first entry printed as a line of words - a lone number inside a map's drawing is no key's start)
        wide = [x['boxes'][0] for x in sec['entries'] if x['boxes'][0][3] - x['boxes'][0][1] >= 100]
        b = wide[0] if wide else sec['entries'][0]['boxes'][0]
        page = int(b[0])
        # (the column: every box of the section on that page that starts within 12 pt of the first one's left)
        col = [x['boxes'][0] for x in sec['entries'] if int(x['boxes'][0][0]) == page and abs(x['boxes'][0][1] - b[1]) < 12]
        x0, x1, y0 = min(c[1] for c in col), max(c[3] for c in col), b[2]
        x1 = max(x1, x0 + 150)          # (a short last line alone: a column is never that narrow)
        if page not in cache:
            a, w, h = render(steam, page - 1)
            d, i = other(page + shift)
            if d is None:
                cache[page] = None
            else:
                g, gw, gh = render(d, i)
                H, n = homography(a, g)
                cache[page] = (a, w, g, H, n)
        if cache[page] is None or cache[page][3] is None:
            print('section %d page %d: no match' % (si, page))
            continue
        a, w, g, H, n = cache[page]
        s = a.shape[1] / w
        pts = np.float32([[x0 * s, y0 * s], [x1 * s, y0 * s], [x0 * s, (y0 + 60) * s]]).reshape(-1, 1, 2)
        q = cv2.perspectiveTransform(pts, H).reshape(-1, 2)
        gx0, gx1, gy = q[0][0] / g.shape[1], q[1][0] / g.shape[1], q[0][1] / g.shape[0]
        row = {'section': si, 'steam_page': page, 'page': page + shift, 'dpage': page - first, 'x0': int(round(gx0 * 1000)),
               'x1': int(round(gx1 * 1000)), 'y': int(round(gy * 1000)), 'inliers': n, 'title': sec['title'][:30]}
        rows.append(row)
        vis = cv2.cvtColor(g, cv2.COLOR_GRAY2BGR)
        cv2.rectangle(vis, (int(q[0][0]), int(q[0][1])), (int(q[1][0]), int(q[2][1])), (0, 0, 255), 3)
        cv2.imwrite('%s/s%02d_p%02d.jpg' % (odir, si, page + shift), cv2.resize(vis, (700, int(700 * vis.shape[0] / vis.shape[1]))))
    json.dump(rows, open(out_path, 'w'), indent=1)
    # (the engine's rows - cluebook_keys.cpp's kCols...: section, pages on from the key's first page, the column's
    # left, right and top in thousandths of the page)
    for r in rows:
        print('    {%d, %d, %d, %d, %d},' % (r['section'], r['dpage'], r['x0'], r['x1'], r['y']))


main()
