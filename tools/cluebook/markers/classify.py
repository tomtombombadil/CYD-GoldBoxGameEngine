"""Marker finding, stage 2: each piece named by a classifier taught on printed digits (the machine's fonts), junk
left out by cluster; digits joined into numbers, a number given its square; set against the map's key labels."""
import sys, os, json, pickle, glob, re, subprocess
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont
from sklearn.neighbors import KNeighborsClassifier
from sklearn.cluster import KMeans
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from find import WORK, S, MARGIN, feat, load, pieces

def synth():
    cache = WORK + '/work/synth.pk'
    if os.path.exists(cache): return pickle.load(open(cache, 'rb'))
    files = subprocess.run(['fc-list', ':', 'file', 'style'], capture_output=True, text=True).stdout.split('\n')
    X, y = [], []
    seen = 0
    for line in files:
        if ':' not in line: continue
        f, st = line.split(':', 1)
        if re.search(r'Italic|Oblique|Mono|Symbol|Emoji|Math|Dingbat|Icon|Script|Hand|Comic|Noto Sans [A-Z][a-z]+ ', line): continue
        if not f.lower().endswith(('.ttf', '.otf')): continue
        try: font = ImageFont.truetype(f, 44)
        except Exception: continue
        seen += 1
        for d in '0123456789':
            im = Image.new('L', (80, 80), 0)
            ImageDraw.Draw(im).text((16, 10), d, fill=255, font=font)
            a = np.asarray(im)
            for k in (0, 1, 2):         # (as printed, heavier, heavier still - ink spreads in a scan)
                b = a if k == 0 else cv2.dilate(a, np.ones((1 + 2 * k, 1 + 2 * k), np.uint8))
                b = cv2.GaussianBlur(b, (0, 0), 1.2)
                m = (b > 110).astype(np.uint8) * 255
                rows = np.where(m.max(1) > 0)[0]; cols = np.where(m.max(0) > 0)[0]
                if len(rows) < 8 or len(cols) < 2: continue
                g = m[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1]
                X.append(feat((0, 0, g.shape[1], g.shape[0], g))); y.append(int(d))
    X, y = np.array(X), np.array(y)
    print('synthetic digits:', seen, 'fonts', len(X), 'samples')
    pickle.dump((X, y), open(cache, 'wb'))
    return X, y

def has_hole(g):
    a = np.pad((g > 0).astype(np.uint8), 2)
    cs, hier = cv2.findContours(a, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_SIMPLE)
    if hier is None: return False
    for c, hr in zip(cs, hier[0]):
        if hr[3] >= 0 and cv2.contourArea(c) >= 0.012 * a.size: return True
    return False

def expected(book):
    """map name -> the key's sections: [(rect, {numbers}, id)] (rect all 0: the whole map)"""
    out = {}
    for line in open(f'{WORK}/{book}.txt'):
        m = re.match(r'  key GEO(\d+):(\d+) \[(\d+) (\d+) (\d+) (\d+)\] ([^:]*):(.*)', line)
        if not m: continue
        nm = f'GEO{m.group(1)}_{m.group(2)}'
        rect = tuple(int(m.group(i)) for i in (3, 4, 5, 6))
        lab = m.group(7)
        nums = []
        for part in lab.split(','):
            r = re.match(r'^(\d+)-(\d+)$', part)
            if r: nums += list(range(int(r.group(1)), int(r.group(2)) + 1))
            elif re.match(r'^\d+', part): nums.append(int(re.match(r'^\d+', part).group(0)))
        secs = out.setdefault(nm, {})
        s_ = secs.setdefault(rect, [set(), ''])
        s_[0].update(nums)
        s_[1] += lab + m.group(8)[:24] + '|'
    return {nm: [(r, v[0], hash(v[1])) for r, v in secs.items()] for nm, secs in out.items()}

def section(secs, x, y):
    """the section a square belongs to: its index in secs, or -1"""
    whole = -1
    for i, (r, st, _) in enumerate(secs):
        if not any(r): whole = i
        elif r[0] <= x < r[2] and r[1] <= y < r[3]: return i
    return whole

def run(book, k=90):
    maps = {}
    for line in open(f'{WORK}/{book}.txt'):
        if line.startswith('GEO'):
            nm = line.split(' ')[0]; sq = int(line.split('square ')[1].split(',')[0])
            g_, b_ = nm.replace('.DAX', '').split(':')
            maps[f'{g_}_{b_}'] = sq
    SX, Sy = synth()
    knn = KNeighborsClassifier(n_neighbors=5).fit(SX, Sy)
    def dist1(p):
        dd, _ = knn.kneighbors(np.array([feat(p)]), 3)
        return float(dd.mean())
    allp = []
    masks = {}
    for nm, sq in maps.items():
        im = load(f'{WORK}/{book}/{nm}.ppm', sq)
        ps, m, walls = pieces(im)
        # (doors: the small upright or lying boxes drawn on the walls - the hollows of the walls' own ink of a
        # door's size and shape; a piece lying on one's outline is a door's side, never a digit)
        doors = np.zeros_like(m)
        cs, hier = cv2.findContours(m, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_SIMPLE)
        if hier is not None:
            for ci, hr in enumerate(hier[0]):
                if hr[3] < 0: continue
                bx, by, bw, bh = cv2.boundingRect(cs[ci])
                lo, hi = min(bw, bh), max(bw, bh)
                if not (0.06 * S <= lo <= 0.34 * S and 0.22 * S <= hi <= 0.7 * S and hi >= 1.5 * lo): continue
                if cv2.contourArea(cs[ci]) < 0.7 * bw * bh: continue
                pbx, pby, pbw, pbh = cv2.boundingRect(cs[hr[3]])
                if max(pbw, pbh) < 1.5 * S: continue          # (its ink is no wall: a digit's own hollow)
                cv2.rectangle(doors, (bx - 6, by - 6), (bx + bw + 6, by + bh + 6), 1, -1)
        masks[nm] = m & (1 - walls) & (1 - doors)
        for p in ps:
            x, y, w, h, g = p
            if (doors[y:y + h, x:x + w] * (g > 0)).sum() > 0.5 * (g > 0).sum(): continue
            # (a door's box, its wall taken out: strokes with the wall's line right beside them)
            R = int(0.14 * S)
            x0, x1 = max(0, x - R), min(walls.shape[1], x + w + R)
            y0, y1 = max(0, y - R), min(walls.shape[0], y + h + R)
            side = max(walls[y:y + h, x0:x1].max(1).mean() if h else 0, walls[y0:y1, x:x + w].max(0).mean() if w else 0)
            if side > 0.6 and (w < 0.45 * h or h < 0.45 * w): continue
            done = False
            if w > 0.7 * h:
                # (two digits touching: cut at the thinnest column of the middle - kept when both halves read
                # better as printed digits than the whole does)
                col = (g > 0).sum(0)
                a0, a1 = int(w * 0.25), int(w * 0.75)
                c = a0 + int(np.argmin(col[a0:a1 + 1]))
                halves = []
                for xa, xb in ((0, c), (c, w)):
                    gg = g[:, xa:xb]
                    rows = np.where(gg.max(1) > 0)[0]; cols = np.where(gg.max(0) > 0)[0]
                    if len(rows) < 0.2 * S or len(cols) < 2: continue
                    gg = gg[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1]
                    halves.append((x + xa + cols[0], y + rows[0], gg.shape[1], gg.shape[0], gg))
                if len(halves) == 2:
                    dw = dist1(p); dh = max(dist1(halves[0]), dist1(halves[1]))
                    if dh < TH * 1.2 and (dh < dw or w > 0.95 * h):
                        allp += [(nm, halves[0]), (nm, halves[1])]; done = True
                elif w > 0.95 * h:
                    done = True
            if not done and w <= 0.95 * h: allp.append((nm, p))
    X = np.array([feat(p) for _, p in allp])
    dist, _ = knn.kneighbors(X, 3)
    d = dist.mean(1)
    pred = knn.predict(X)
    km = KMeans(n_clusters=min(k, len(X)), n_init=4, random_state=2).fit(X)
    # (a cluster of digits: its pieces near the printed digits, and of one or two names)
    ok = np.zeros(len(X), bool)
    info = []
    for c in range(km.n_clusters):
        idx = np.where(km.labels_ == c)[0]
        md = np.median(d[idx])
        counts = np.bincount(pred[idx], minlength=10)
        top2 = np.sort(counts)[-2:].sum() / len(idx)
        good = md < TH and top2 > 0.85
        info.append((c, len(idx), round(float(md), 2), int(counts.argmax()), round(float(top2), 2), good))
        if good: ok[idx] = d[idx] < TH * 1.2
    # the book's own hand: the kept pieces teach a second classifier, which names every kept piece again
    own = KNeighborsClassifier(n_neighbors=5).fit(X[ok], pred[ok])
    pred2 = own.predict(X)
    # (a piece with a hole in it is no 1, 2, 3, 5 or 7 - a door's box; one without is no 0, 6, 8 or 9)
    holes = np.array([has_hole(p[4]) for _, p in allp])
    ok &= ~(holes & np.isin(pred2, [1, 7]))
    proba = own.predict_proba(X)
    classes = list(own.classes_)
    # (a thin upright stroke the clusters lost: a 1 when it stands close before or after a kept digit)
    hts = np.array([p[3] for _, p in allp]); wds = np.array([p[2] for _, p in allp])
    fill = np.array([(p[4] > 0).mean() for _, p in allp])
    stroke = (~ok) & (~holes) & (wds < 0.5 * hts) & (hts > 0.28 * S) & (hts < 0.6 * S) & (fill > 0.22)
    byname = {}
    for i, (nm, p) in enumerate(allp): byname.setdefault(nm, []).append(i)
    for nm, idx in byname.items():
        for i in idx:
            if not stroke[i]: continue
            x, y, w, h, _ = allp[i][1]
            for j in idx:
                if not ok[j] or j == i: continue
                x2, y2, w2, h2, _ = allp[j][1]
                if abs((y + h / 2) - (y2 + h2 / 2)) < 0.1 * S and abs(h - h2) < 0.08 * S and \
                        (0 <= x2 - (x + w) < 0.14 * S or 0 <= x - (x2 + w2) < 0.14 * S):
                    ok[i] = True; pred2[i] = 1; break
    exp = expected(book)
    res = {}
    drop = {}
    for nm in maps:
        items = [(allp[i][1], int(pred2[i]), i) for i in range(len(allp)) if allp[i][0] == nm and ok[i]]
        items.sort(key=lambda t: t[0][0])
        groups = []
        for p, dg, pi in items:
            x, y, w, h, _ = p
            for g in groups:
                lx, ly, lw, lh, _ = g[-1][0]
                if abs((y + h / 2) - (ly + lh / 2)) < 0.14 * S and -0.04 * S <= x - (lx + lw) < 0.16 * S and len(g) < 3:
                    g.append((p, dg, pi)); break
            else:
                groups.append([(p, dg, pi)])
        out = []
        # (a number with a letter standing against it - "15A", "Level 3": not a plain marker, left out - a piece of
        # the digits' height on their line, close before or after them, that is no digit)
        others = [allp[i][1] for i in range(len(allp)) if allp[i][0] == nm and not ok[i]]
        lettered = []
        kept_groups = []
        for g in groups:
            x0 = min(p[0] for p, _, _ in g); x1 = max(p[0] + p[2] for p, _, _ in g)
            y0 = min(p[1] for p, _, _ in g); y1 = max(p[1] + p[3] for p, _, _ in g)
            hh = y1 - y0
            bad = False
            for (ox, oy, ow, oh, _) in others:
                if abs((oy + oh / 2) - (y0 + y1) / 2) < 0.12 * S and 0.75 * hh <= oh <= 1.3 * hh and \
                        (-0.05 * S <= ox - x1 < 0.2 * S or -0.05 * S <= x0 - (ox + ow) < 0.2 * S):
                    bad = True; break
            if not bad:
                # (crowded: other ink as tall as the digits right against them - a stair's or a pit's sign over the
                # second digit of "19": the number can't be trusted whole)
                mk = masks[nm]
                own = np.zeros_like(mk)
                for pp, _, _ in g: own[pp[1]:pp[1] + pp[3], pp[0]:pp[0] + pp[2]] |= (pp[4] > 0).astype(np.uint8)
                B = int(0.2 * S)
                for xa, xb in ((max(0, x0 - B), x0), (x1, min(mk.shape[1], x1 + B))):
                    band = (mk[y0:y1, xa:xb] & (1 - own[y0:y1, xa:xb]))
                    if band.size and (band.sum(0) >= 0.45 * hh).sum() >= 2: bad = True
            (lettered if bad else kept_groups).append(g)
        groups = kept_groups
        secs = exp.get(nm, [])
        nums = [int(''.join(str(dg) for _, dg, _ in g)) for g in groups]
        sq = []
        for g in groups:
            x0 = min(p[0] for p, _, _ in g); x1 = max(p[0] + p[2] for p, _, _ in g)
            y0 = min(p[1] for p, _, _ in g); y1 = max(p[1] + p[3] for p, _, _ in g)
            cx, cy = (x0 + x1) / 2 / S - MARGIN, (y0 + y1) / 2 / S - MARGIN
            sq.append((int(np.floor(cx)), int(np.floor(cy)), round(cx, 2), round(cy, 2)))
        sec = [section(secs, q[0], q[1]) for q in sq]
        # (the key decides between look-alikes - a 5 whose bowl the scan closed reads 6: a number its section's key
        # lacks, or has once and the map twice, is read again as a number that section still misses, where its
        # digits allow it)
        def alt_prob(g, n):
            sn = str(n)
            if len(sn) != len(g): return 0.0
            pr = 1.0
            for ch, (_, _, pi) in zip(sn, g):
                d_ = int(ch)
                pr *= proba[pi][classes.index(d_)] if d_ in classes else 0.0
            return pr
        for _ in range(12):
            best = None
            for si, (r, st, _) in enumerate(secs):
                have = [nums[i] for i in range(len(groups)) if sec[i] == si]
                for n in sorted(st):
                    if n in have: continue
                    for gi, g in enumerate(groups):
                        if sec[gi] != si: continue
                        cur = nums[gi]
                        if cur in st and have.count(cur) < 2: continue
                        pr = alt_prob(g, n)
                        if pr >= 0.15 and (best is None or pr > best[0]): best = (pr, gi, n)
            if not best: break
            nums[best[1]] = best[2]
        res[nm] = []; drop[nm] = []
        for q, num, si in zip(sq, nums, sec):
            row = [q[0], q[1], num, q[2], q[3]]
            (res[nm] if si >= 0 and num in secs[si][1] else drop[nm]).append(row)
        res[nm].sort(key=lambda r: (r[2], r[1], r[0])); drop[nm].sort(key=lambda r: r[2])
    json.dump(res, open(f'{WORK}/work/{book}_found.json', 'w'))
    json.dump(drop, open(f'{WORK}/work/{book}_drop.json', 'w'))
    tot_e = tot_m = tot_x = 0
    lines = []
    # (a section printed for several maps - Pools of Darkness's paired maps: a number is missing when none has it)
    bysec = {}
    for nm in maps:
        for si, (r, st, hid) in enumerate(exp.get(nm, [])):
            got = set(row[2] for row in res[nm] if section(exp[nm], row[0], row[1]) == si)
            bysec.setdefault(hid, [set(st), set(), []])
            bysec[hid][1] |= got; bysec[hid][2].append(nm)
    flags = {}
    for hid, (st, got, nms) in bysec.items():
        tot_e += len(st); tot_m += len(st - got)
        for nm in nms:
            if st - got: flags.setdefault(nm, [[], []])[0] += sorted(st - got)
    for nm in maps:
        if drop[nm]: flags.setdefault(nm, [[], []])[1] += [r[2] for r in drop[nm]]
        tot_x += len(drop[nm])
    for nm in sorted(maps):
        f = flags.get(nm, [[], []])
        lines.append(f'{nm}: found {len(res[nm])}; missing {f[0]}; not in the key {f[1]}')
    json.dump(flags, open(f'{WORK}/work/{book}_flag.json', 'w'))
    print(book, 'pieces', len(X), 'kept', int(ok.sum()), '| found', sum(len(v) for v in res.values()), '| key numbers', tot_e, 'missing', tot_m, 'dropped', tot_x, '| maps', len(maps), 'to look at', len(flags))
    open(f'{WORK}/work/{book}_report.txt', 'w').write('\n'.join(lines) + '\n' + '\n'.join(map(str, info)))
    return res

TH = 5.0
if __name__ == '__main__':
    for b in sys.argv[1:]: run(b)
