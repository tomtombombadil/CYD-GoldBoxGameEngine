"""A cluebook's map keys from its PDF's text layer - where each numbered entry's words are (boxes only: the words
stay in the player's PDF; the device reads them inside the boxes). legend.py's successor: the words made into lines,
the lines into columns (a scanned spread is two printed pages, each of columns), read column by column; the words
inside a map's drawn squares (cluebook_tables.cpp's grids) left out; a section is an area's "Map Locations" run, from
its heading to the next area's "Synopsis".

    legend2.py <src/engine/cluebook_tables.cpp> <game id> <pdf> [first page last page]  -> legend_<game id>.json

Each section: {'title': the line before its Synopsis (the area's heading), 'page', 'entries': [{'n': label,
'boxes': [[page, x0, y0, x1, y1] ...] (points, y from the page's top), 'text': the words (scratch only - for the
check, never in a table)}]}."""
import sys, re, json, subprocess
import numpy as np
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from markfind import tables, invert

STOP = {'Key', 'KEY', 'Wall', 'Door', 'Secret', 'Impassable', 'Rubble', 'Archway', 'Stairs', 'Up', 'Down',
        'Teleporter', 'Pit', 'The', 'Blocked', 'Window', 'Clawed', 'Fort', 'Water', 'Deep', 'Beyond', 'Magic',
        'Impenetrable', 'Forest', 'of', 'Trees', 'False', 'One', 'Way', 'One-Way', 'Stepped', 'Portal', 'or', 'Gate',
        'Passage', 'Passageway', 'Walls', 'Doors', 'Inaccessible', 'Wall-', 'Exit', 'Entrance', ''}
LABEL = re.compile(r'^(\d{1,2})([a-z])?$')


def page_words(pdf, p):
    out = subprocess.run(['pdftotext', '-bbox', '-f', str(p), '-l', str(p), pdf, '-'], capture_output=True,
                         text=True).stdout
    m = re.search(r'<page width="([\d.]+)" height="([\d.]+)"', out)
    if not m: return 0, 0, []
    pw, ph = float(m.group(1)), float(m.group(2))
    ws = [(float(a), float(b), float(c), float(d), t.replace('&apos;', "'").replace('&quot;', '"').replace('&amp;', '&'))
          for a, b, c, d, t in re.findall(
              r'<word xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">([^<]*)</word>', out)]
    return pw, ph, ws


def gutters(ws, x0, x1):
    """the column ranges between x0 and x1: split where (almost) no word covers 6 pt or more - a stray word across a
    gutter (the OCR's) doesn't join two columns"""
    cov = np.zeros(int(x1 - x0) + 2, int)
    for w in ws:
        cov[max(0, int(w[0] - x0)):max(0, int(w[2] - x0)) + 1] += 1
    low = max(2, int(0.10 * cov.max()))
    empty = cov <= low
    cols, start, i = [], None, 0
    while i < len(cov):
        if not empty[i]:
            if start is None: start = i
            i += 1
            continue
        j = i
        while j < len(cov) and empty[j]: j += 1
        if start is not None and (j - i >= 6 or j == len(cov)):
            cols.append((x0 + start, x0 + i))
            start = None
        elif start is None:
            pass
        i = j
    if start is not None: cols.append((x0 + start, x1))
    return [c for c in cols if c[1] - c[0] >= 30]


def lines_of(ws):
    """words into lines: the same baseline (words given one column's at a time)"""
    lines = []
    for w in sorted(ws, key=lambda w: ((w[1] + w[3]) / 2, w[0])):
        h = w[3] - w[1]
        for ln in lines[-3:]:
            if abs((ln['y0'] + ln['y1']) / 2 - (w[1] + w[3]) / 2) < 0.45 * h:
                ln['w'].append(w)
                ln['x0'] = min(ln['x0'], w[0])
                ln['x1'] = max(ln['x1'], w[2])
                ln['y0'] = min(ln['y0'], w[1])
                ln['y1'] = max(ln['y1'], w[3])
                break
        else:
            lines.append({'x0': w[0], 'x1': w[2], 'y0': w[1], 'y1': w[3], 'w': [w]})
    for ln in lines: ln['w'].sort(key=lambda w: w[0])
    return lines


def columns(ws, pw):
    """the page's lines in reading order: each half of the spread, its columns (split at the gutters no word
    crosses) left to right, top to bottom"""
    out = []
    for half in (0, 1):
        W = [w for w in ws if ((w[0] + w[2]) / 2 < pw / 2) == (half == 0)]
        if not W: continue
        for c0, c1 in gutters(W, half * pw / 2, (half + 1) * pw / 2):
            out += lines_of([w for w in W if c0 <= (w[0] + w[2]) / 2 <= c1])
    return out


def in_map(rows, page, pw, ph, l):
    for r in rows:
        if r['page'] != page: continue
        if invert(r, (l['x0'] + l['x1']) / 2 / pw, (l['y0'] + l['y1']) / 2 / ph) is not None: return True
        x0, y0, x1, y1 = r['rect']
        from markfind import basis
        B = basis([x0 - 0.6, x1 + 0.6], [y0 - 0.6, y1 + 0.6])
        X, Y = B @ np.array(r['cx']) * pw, B @ np.array(r['cy']) * ph
        if X[0] <= (l['x0'] + l['x1']) / 2 <= X[1] and Y[0] <= (l['y0'] + l['y1']) / 2 <= Y[1]: return True
    return False


def text(l):
    return ' '.join(w[4] for w in sorted(l['w'], key=lambda w: w[0]))


def legend(rows, pdf, p0, p1):
    stream = []     # (page, line)
    for p in range(p0, p1 + 1):
        pw, ph, ws = page_words(pdf, p)
        if not ws: continue
        ws = [w for w in ws if not in_map(rows, p, pw, ph, {'x0': w[0], 'x1': w[2], 'y0': w[1], 'y1': w[3]})]
        for l in columns(ws, pw):
            stream.append((p, l))
    # (a section's heading: the line before its Synopsis - never an entry's last words)
    heads = {i - 1 for i, (p, l) in enumerate(stream) if re.sub(r'[^a-z]', '', text(l).lower()).startswith('synopsis')}
    titles = {re.sub(r'[^a-z]', '', text(stream[i][1]).lower()) for i in heads if i >= 0}
    sections = []
    cur = None
    for i, (p, l) in enumerate(stream):
        t = text(l)
        if i in heads: continue
        ft = re.sub(r'[^a-z]', '', t.lower())
        if re.search(r'continue[sd]?\s*\.', t) or ft in titles or \
                (len(t) < 60 and any(ft.startswith(x[:8]) for x in titles if len(x) >= 6) and not LABEL.match(t.split()[0])):
            continue    # (a page's "... continues" line, an area's heading over its map - "Hawkbluff: Top Level")
        if all(w[4].strip('.:;,') in STOP for w in l['w']): continue      # (a map's key / labels)
        flat = re.sub(r'[^a-z]', '', t.lower())
        if flat.startswith('synopsis'):
            cur = None
            title = text(stream[i - 1][1]) if i else ''
            sections.append({'title': title, 'page': p, 'entries': [], 'open': False})
            continue
        if flat.startswith('maplocations') or flat.startswith('maplocation'):
            if not sections: sections.append({'title': '', 'page': p, 'entries': [], 'open': False})
            sections[-1]['open'] = True
            cur = None
            continue
        if not sections or not sections[-1]['open']: continue
        es = sections[-1]['entries']
        first = l['w'][0][4] if l['w'] else ''
        m = LABEL.match(first)
        last = int(re.match(r'\d+', es[-1]['n']).group(0)) if es else 0
        second = l['w'][1][4] if len(l['w']) > 1 else ''
        if m and second and ((second[0].isupper() and (len(second.strip('.,:;')) >= 2 or second in ('A', 'I'))) or second[0] in '-"(') and \
                (last < int(m.group(1)) <= last + 8 or (int(m.group(1)) == last and m.group(2))):
            cur = {'n': m.group(1) + (m.group(2) or ''), 'boxes': [], 'text': ''}
            es.append(cur)
        elif re.match(r'^\d{1,3}$', t.strip()):
            continue    # (a page number)
        if cur is None: continue
        hh = l['y1'] - l['y0']
        if 'h' not in cur: cur['h'] = hh
        if abs(hh - cur['h']) > 0.25 * cur['h']:
            continue        # (another size of type: a map's key or caption - passed over, the entry may go on)
        prev = cur['boxes'][-1] if cur['boxes'] else None
        if prev and prev[0] == p and abs(prev[1] - l['x0']) < 14 and -0.6 * hh <= l['y0'] - prev[4] < 1.6 * hh:
            prev[1] = min(prev[1], round(l['x0'], 1))
            prev[3] = max(prev[3], round(l['x1'], 1))
            prev[4] = max(prev[4], round(l['y1'], 1))
        else:
            if prev and prev[0] == p and l['y0'] - prev[4] >= 1.6 * (l['y1'] - l['y0']) and abs(prev[1] - l['x0']) < 14:
                cur = None      # (a gap: the entry ended)
                continue
            cur['boxes'].append([p, round(l['x0'], 1), round(l['y0'], 1), round(l['x1'], 1), round(l['y1'], 1)])
            cur.setdefault('starts', []).append(l['w'][0][4] if l['w'] else '')
        cur['text'] += t + ' '
    for s in sections:
        s.pop('open')
        for e in s['entries']:
            e.pop('h', None)
            # (a piece after the first that is one line starting with a capital or a number: a map's label met on
            # the way - an entry going on over a column's foot goes on mid-sentence)
            st = e.pop('starts', [])
            w0 = e['boxes'][0][3] - e['boxes'][0][1] if e['boxes'] else 0
            keep = [b for k, b in enumerate(e['boxes']) if k == 0 or b[3] - b[1] > 0.4 * w0]
            st = [st[k] for k, b in enumerate(e['boxes']) if k == 0 or b[3] - b[1] > 0.4 * w0]
            e['boxes'] = keep
            keep = [b for k, b in enumerate(e['boxes'])
                    if k == 0 or not (b[4] - b[2] < 2.0 * (e['boxes'][0][4] - e['boxes'][0][2]) / max(1, round(
                        (e['boxes'][0][4] - e['boxes'][0][2]) / 12)) and st[k][:1] and not st[k][:1].islower())]
            e['boxes'] = keep
    return [s for s in sections if s['entries']]


if __name__ == '__main__':
    books = tables(sys.argv[1])
    game, pdf = sys.argv[2], sys.argv[3]
    n = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    p0, p1 = (int(sys.argv[4]), int(sys.argv[5])) if len(sys.argv) > 5 else (1, n)
    secs = legend(books[game]['rows'] if game in books else [], pdf, p0, p1)
    json.dump(secs, open(f'legend_{game}.json', 'w'), indent=0)
    for s in secs:
        print(f"== p{s['page']} {s['title'][:50]!r}: {len(s['entries'])} entries")
        for e in s['entries']:
            print(f"   {e['n']:>3} p{e['boxes'][0][0]} {len(e['boxes'])}b  {e['text'][:90]}")
