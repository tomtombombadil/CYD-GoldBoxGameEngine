import sys, json, os, numpy as np, cv2
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from find import WORK, S, MARGIN, load
book, nm = sys.argv[1], sys.argv[2]
M = int(sys.argv[3]) if len(sys.argv) > 3 else 1150
sq = None
for line in open(f'{WORK}/{book}.txt'):
    if line.startswith(nm.replace('_', ':').replace('GEO', 'GEO', 1).split(':')[0] + '.DAX:' + nm.split('_')[1] + ' ') or line.startswith(nm.split('_')[0] + ':' + nm.split('_')[1] + ' '):
        sq = int(line.split('square ')[1].split(',')[0])
found = json.load(open(f'{WORK}/work/{book}_found.json'))[nm]
drop = json.load(open(f'{WORK}/work/{book}_drop.json'))[nm]
flag = json.load(open(f'{WORK}/work/{book}_flag.json')).get(nm, [[], []])
im = load(f'{WORK}/{book}/{nm}.ppm', sq)
vis = cv2.cvtColor(im, cv2.COLOR_GRAY2BGR)
if vis.mean() < 110: vis = 255 - vis
h, w = vis.shape[:2]
gw, gh = int(round(w / S - 2 * MARGIN)), int(round(h / S - 2 * MARGIN))
o = int(MARGIN * S)
for i in range(gw + 1): cv2.line(vis, (o + i * S, o), (o + i * S, o + gh * S), (255, 190, 120), 1)
for j in range(gh + 1): cv2.line(vis, (o, o + j * S), (o + gw * S, o + j * S), (255, 190, 120), 1)
for i in range(gw): cv2.putText(vis, str(i), (o + i * S + 14, 22), cv2.FONT_HERSHEY_SIMPLEX, 0.75, (200, 0, 0), 2)
for j in range(gh): cv2.putText(vis, str(j), (2, o + j * S + 42), cv2.FONT_HERSHEY_SIMPLEX, 0.75, (200, 0, 0), 2)
for sx, sy, num, cx, cy in found:
    cv2.putText(vis, str(num), (int((cx + MARGIN) * S) - 12, int((cy + MARGIN) * S) - 15), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 0, 255), 2)
for sx, sy, num, cx, cy in drop:
    cv2.putText(vis, str(num), (int((cx + MARGIN) * S) - 12, int((cy + MARGIN) * S) - 15), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (255, 0, 200), 2)
if len(sys.argv) > 4:
    x0, y0, x1, y1 = [int(v) for v in sys.argv[4].split(',')]
    for i in range(x0, x1):
        for j in range(y0, y1):
            if (i + j) % 2 == 0: cv2.putText(vis, f'{i},{j}', (o + i * S + 2, o + j * S + 62), cv2.FONT_HERSHEY_SIMPLEX, 0.33, (0, 140, 0), 1)
    vis = vis[max(0, int((y0 + MARGIN) * S) - 40):int((y1 + MARGIN) * S) + 10, max(0, int((x0 + MARGIN) * S) - 60):int((x1 + MARGIN) * S) + 10]
    h, w = vis.shape[:2]
if max(h, w) > M: vis = cv2.resize(vis, None, fx=M / max(h, w), fy=M / max(h, w), interpolation=cv2.INTER_AREA)
cv2.imwrite(WORK + '/work/rev.png', vis)
print(book, nm, f'{gw}x{gh}', 'missing', sorted(set(flag[0])), 'dropped', sorted(set(flag[1])))
