"""A map with what classify.py read on it (red: kept; magenta: left out - not in the key), to look over.
    overlay.py <book> <map, GEO2_1> [out.png] [size]"""
import os
import sys, json, pickle, numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from find import WORK, S, MARGIN, load, pieces
book, nm = sys.argv[1], sys.argv[2]
maps, allp, _, _ = pickle.load(open(f'{WORK}/work/{book}.pk', 'rb'))
drop = json.load(open(f'{WORK}/work/{book}_drop.json'))[nm]
found = json.load(open(f'{WORK}/work/{book}_found.json'))[nm]
im = load(f'{WORK}/{book}/{nm}.ppm', maps[nm])
vis = cv2.cvtColor(im, cv2.COLOR_GRAY2BGR)
for sx, sy, num, cx, cy in found:
    px, py = int((cx + MARGIN) * S), int((cy + MARGIN) * S)
    cv2.putText(vis, str(num), (px - 14, py - 15), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 0, 255), 2)
for sx, sy, num, cx, cy in drop:
    px, py = int((cx + MARGIN) * S), int((cy + MARGIN) * S)
    cv2.putText(vis, str(num), (px - 14, py - 15), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (255, 0, 200), 2)
out = sys.argv[3] if len(sys.argv) > 3 else f'{WORK}/work/ov_{book}_{nm}.png'
h, w = vis.shape[:2]
M = int(sys.argv[4]) if len(sys.argv) > 4 else 1250
if max(h, w) > M: vis = cv2.resize(vis, None, fx=M / max(h, w), fy=M / max(h, w), interpolation=cv2.INTER_AREA)
cv2.imwrite(out, vis)
