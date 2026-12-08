"""Marker finding, stage 1: the digit-sized pieces of ink of every map of a book, clustered, on a sheet to be named."""
import sys, os, json, pickle
import numpy as np
import cv2
from PIL import Image
from sklearn.cluster import KMeans

WORK = os.environ.get('MARKERS_WORK', '.')      # the scratch folder: <book>.txt and <book>/ from makemaps, work/
S = 64
MARGIN = 1.1
FAINT = 28

def load(path, sq):
    im = np.asarray(Image.open(path).convert('L')).astype(np.uint8)
    f = S / sq
    im = cv2.resize(im, None, fx=f, fy=f, interpolation=cv2.INTER_LANCZOS4)
    blur = cv2.GaussianBlur(im, (0, 0), 2.0)
    im = cv2.addWeighted(im, 1.8, blur, -0.8, 0)          # (sharpened)
    return im

def ink(im):
    paper = np.median(im)
    d = np.abs(im.astype(int) - int(paper)).astype(np.uint8)
    t, m = cv2.threshold(d, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
    # (fainter print too: darker - on a dark map, lighter - than its own neighbourhood by a margin)
    src = im if paper > 127 else 255 - im
    loc = cv2.adaptiveThreshold(src, 255, cv2.ADAPTIVE_THRESH_GAUSSIAN_C, cv2.THRESH_BINARY_INV, 2 * S + 1, FAINT)
    return ((m > 0) | (loc > 0)).astype(np.uint8)

def pieces(im):
    m = ink(im)
    L = int(0.75 * S)
    hl = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((1, L), np.uint8))
    vl = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((L, 1), np.uint8))
    walls = cv2.dilate(hl | vl, np.ones((3, 3), np.uint8))
    rest = m & (1 - walls)
    n, lab, st, cen = cv2.connectedComponentsWithStats(rest, connectivity=8)
    out = []
    for i in range(1, n):
        x, y, w, h, a = st[i]
        if not (0.2 * S <= h <= 0.6 * S and 0.03 * S <= w <= 0.95 * S): continue
        if a < 0.004 * S * S: continue
        # (inside the grid only: the row and column numbers stand in the margin)
        cx, cy = x + w / 2, y + h / 2
        if not (MARGIN * S <= cx <= m.shape[1] - MARGIN * S and MARGIN * S <= cy <= m.shape[0] - MARGIN * S): continue
        g = (lab[y:y + h, x:x + w] == i).astype(np.uint8) * 255
        out.append((x, y, w, h, g))
    return out, m, walls

def feat(p):
    x, y, w, h, g = p
    v = cv2.resize(g, (14, 20), interpolation=cv2.INTER_AREA).astype(float).ravel() / 255
    return np.concatenate([v, [3.0 * w / h]])

if __name__ == '__main__':
    book = sys.argv[1]
    k = int(sys.argv[2]) if len(sys.argv) > 2 else 40
    maps = {}
    for line in open(f'{WORK}/{book}.txt'):
        if line.startswith('GEO'):
            nm = line.split(' ')[0]; sq = int(line.split('square ')[1].split(',')[0])
            g, b = nm.replace('.DAX', '').split(':')
            maps[f'{g}_{b}'] = sq
    allp = []
    for nm, sq in maps.items():
        im = load(f'{WORK}/{book}/{nm}.ppm', sq)
        ps, m, _ = pieces(im)
        for p in ps: allp.append((nm, p))
    X = np.array([feat(p) for _, p in allp])
    km = KMeans(n_clusters=min(k, len(X)), n_init=4, random_state=1).fit(X)
    pickle.dump((maps, allp, km.labels_, km.cluster_centers_), open(f'{WORK}/work/{book}.pk', 'wb'))
    # the sheet: a row a cluster, its count and 24 samples
    rows = []
    for c in range(km.n_clusters):
        idx = np.where(km.labels_ == c)[0]
        row = np.full((44, 60 + 24 * 34), 255, np.uint8)
        cv2.putText(row, f'{c}:{len(idx)}', (2, 28), cv2.FONT_HERSHEY_SIMPLEX, 0.5, 0, 1)
        for j, i in enumerate(idx[:24]):
            g = allp[i][1][4]
            hh = 36; ww = max(1, min(30, int(g.shape[1] * hh / g.shape[0])))
            row[4:4 + hh, 60 + j * 34:60 + j * 34 + ww] = 255 - cv2.resize(g, (ww, hh))
        rows.append(row)
    half = (len(rows) + 1) // 2
    a = np.vstack(rows[:half]); b = np.vstack(rows[half:] + [np.full((44, rows[0].shape[1]), 255, np.uint8)] * (half - (len(rows) - half)))
    cv2.imwrite(f'{WORK}/work/{book}_sheet.png', np.hstack([a, b]))
    print(book, len(maps), 'maps', len(allp), 'pieces')
