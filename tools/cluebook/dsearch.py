"""dsearch.py <pdf> <geo> <page> <map> <x0,y0,x1,y1> <c0 c1 step> <k> - as psearch.py, scored by the page's darkness
(a map whose walls are drawn as textures - Hulderfolk Wood's trees - has no straight lines to find): the walls' mean
darkness less the open sides'"""
import sys, os
import numpy as np
from scipy.signal import fftconvolve
from scipy.ndimage import uniform_filter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import queen
from cluemap import render
pdf, geo, p, mid, rect = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
c0, c1, st = (float(v) for v in sys.argv[6:9])
k = int(sys.argv[9])
x0, y0, x1, y1 = (int(v) for v in rect.split(','))
t = queen.transform(queen.blocks(geo)[mid], k)
H = {(x - x0, y - y0) for x, y in t['H'] if x0 <= x < x1 and y0 <= y <= y1}
V = {(x - x0, y - y0) for x, y in t['V'] if x0 <= x <= x1 and y0 <= y < y1}
g = np.asarray(render(pdf, p, 100)).astype(np.float32)
if g.ndim == 3: g = g.mean(2)
D = uniform_filter(255 - g, 5) / 255.0
bx = [int(v) for v in os.environ['BOX'].split(',')] if os.environ.get('BOX') else [0, 0, D.shape[1], D.shape[0]]
D = D[bx[1]:bx[3], bx[0]:bx[2]]
best = []
for c in np.arange(c0, c1 + 1e-6, st):
    Mw, Mo = queen.map_images(H, V, x1 - x0, y1 - y0, c)
    if Mw.shape[0] > D.shape[0] or Mw.shape[1] > D.shape[1]: continue
    A = fftconvolve(D, Mw[::-1, ::-1], 'valid') / max(Mw.sum(), 1)
    B = fftconvolve(D, Mo[::-1, ::-1], 'valid') / max(Mo.sum(), 1)
    sc = A - B
    i = np.unravel_index(np.argmax(sc), sc.shape)
    best.append((round(float(sc[i]), 3), float(c), bx[0] + int(i[1]) + queen.PAD - x0 * c, bx[1] + int(i[0]) + queen.PAD - y0 * c,
                 round(float(A[i]), 2), round(float(B[i]), 2)))
best.sort(reverse=True)
for b in best[:3]: print('score %.3f c %.2f X %.1f Y %.1f walls %.2f open %.2f' % b)
