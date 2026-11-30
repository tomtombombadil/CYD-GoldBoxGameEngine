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
# The last page of a book's areas (the pages after: hints, tables - never a key)
LAST = {'DeathKnightsOfKrynn': 22, 'PoolOfRadiance': 28, 'GatewayToTheSavageFrontier': 29}
# Books whose areas' sections open at their headings ("E. Mine Level 1")
HEADED = {'SecretOfTheSilverBlades': True}
# Books read as runs of numbers: an entry 1 starts a new section (Curse - its headings' order on the page too loose)
SEQ = {'CurseOfTheAzureBonds': True}
GAME = ''
# Books whose entries' numbers the text layer lost stand in the gutter before the line (Curse's italic numbers)
LOSTGAP = {'CurseOfTheAzureBonds': True}
# Lines checked by eye: entries whose numbers were lost though no ink was found, and paragraphs that only look so
LOSTFIX = {'CurseOfTheAzureBonds': {'lost': ['The Tilverton Gene'], 'not': ['fxits to Tilverton']}}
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
    # (a "column" wider than most of the half: two whose gutter a few words cross - split at the thinnest place of
    # its middle)
    out = []
    for a, b in cols:
        if b - a > 0.6 * (x1 - x0):
            seg = cov[int(a - x0):int(b - x0)]
            lo, hi = int(len(seg) * 0.3), int(len(seg) * 0.7)
            k = lo + int(np.argmin(seg[lo:hi]))
            if seg[k] <= 0.3 * np.median(seg[seg > 0]):
                out += [(a, a + k), (a + k, b)]
                continue
        out.append((a, b))
    return [c for c in out if c[1] - c[0] >= 30]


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
            ls = lines_of([w for w in W if c0 <= (w[0] + w[2]) / 2 <= c1])
            for l in ls: l['c0'] = c0
            out += ls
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


def page_ink(pdf, p):
    """the page at 72 dpi (a pixel a point): True where inked"""
    from cluemap import render, ink
    return ink(render(pdf, p, 72))


def lost_number(inkmap, l):
    """the line stands in from its column's edge with ink there: a number the text layer lost (Champions: its
    entries' numbers in bold, missing from the OCR)"""
    c0 = l.get('c0', l['x0'])
    if GAME in LOSTGAP:
        c0 = l['x0'] - 11       # (Curse: the italic number out in the gutter, left of the column's words)
    elif l['x0'] - c0 < 7: return False
    x0, x1 = int(c0) - 1, int(l['x0']) - 2
    y0, y1 = int(l['y0'] + 2), int(l['y1'] - 2)
    if x1 <= x0 or y1 <= y0: return False
    return inkmap[max(0, y0):y1, max(0, x0):x1].sum() >= 12


def legend(rows, pdf, p0, p1):
    stream = []     # (page, line)
    for p in range(p0, p1 + 1):
        pw, ph, ws = page_words(pdf, p)
        if not ws: continue
        im = page_ink(pdf, p)
        ws = [w for w in ws if not in_map(rows, p, pw, ph, {'x0': w[0], 'x1': w[2], 'y0': w[1], 'y1': w[3]})]
        ls = columns(ws, pw)
        body = float(np.median([l['y1'] - l['y0'] for l in ls])) if ls else 0     # (the body text's line height)
        for l in ls:
            l['lost'] = lost_number(im, l)
            l['body'] = body
            stream.append((p, l))
    # (a section's heading: the line before its Synopsis - never an entry's last words)
    heads = {i - 1 for i, (p, l) in enumerate(stream) if re.sub(r'[^a-z]', '', text(l).lower()).startswith('synopsis')}
    titles = {re.sub(r'[^a-z]', '', text(stream[i][1]).lower()) for i in heads if i >= 0}
    sections = []
    cur = None
    last_head = ''
    for i, (p, l) in enumerate(stream):
        t = text(l)
        if i in heads: continue
        ft = re.sub(r'[^a-z]', '', t.lower())
        if re.search(r'continue[sd]?\s*\.', t) or ft in titles or \
                (len(t) < 60 and any(ft.startswith(x[:8]) for x in titles if len(x) >= 6) and not LABEL.match(t.split()[0])):
            continue    # (a page's "... continues" line, an area's heading over its map - "Hawkbluff: Top Level")
        if all(w[4].strip('.:;,') in STOP for w in l['w']): continue      # (a map's key / labels)
        if re.match(r'^\d{1,3} ?-[~&<=-]', t) or re.match(r'^-*[~=]', t) or \
                (re.match(r'^\d{1,3} -', t) and len(re.findall(r'[i~=:.\-]', t)) >= 8):
            continue    # (Secret's page number and its rule, OCR'd as letters: "41 -~---iii!il")
        flat = re.sub(r'[^a-z]', '', t.lower())
        if len(t) <= 48 and re.match(r'^[A-Z][.,] ?[A-Z]', t): last_head = t
        if HEADED.get(GAME) and len(t) <= 48 and re.match(r'^[A-Z][.,] ?[A-Za-z(]', t) and \
                not re.match(r'^[A-Z][.,] ?[a-z]', t) and l['y1'] - l['y0'] >= 0.85 * l['body']:
            # (Secret: an area's heading opens its section - its levels have no Synopsis, their entries follow it)
            cur = None
            sections.append({'title': t, 'page': p, 'entries': [], 'open': True})
            continue
        if HEADED.get(GAME) and flat.startswith('commonev'):
            # (Secret's mines: the events of every level, lettered)
            cur = None
            sections.append({'title': 'COMMON EVENTS', 'page': p, 'entries': [], 'open': True, 'letters': True})
            continue
        if flat.startswith('synopsis'):
            cur = None
            title = text(stream[i - 1][1]) if i else ''
            # (a note between the heading and its Synopsis - Death Knights' "Special Note": the heading a few
            # lines up, in its larger type)
            lp = stream[i - 1][1] if i else None
            for k in (range(i - 2, max(-1, i - 8), -1) if lp and lp['y1'] - lp['y0'] <= 1.12 * lp['body'] else ()):
                lk = stream[k][1]
                if stream[k][0] == p and lk['y1'] - lk['y0'] > 1.12 * lk['body'] and re.match(r'^\w{1,2}\.? ', text(lk)):
                    title = text(lk)
                    break
            sections.append({'title': title, 'page': p, 'entries': [], 'open': bool(HEADED.get(GAME) or SEQ.get(GAME))})
            continue
        if cur is not None and (re.match(r'^(finale|w?hereyoucanrest|thestoryline)', flat) or
                                (GAME == 'PoolOfRadiance' and len(l['w']) >= 2 and len(flat) > 8 and t.upper() == t and
                                 not LABEL.match(t.split()[0]))):
            cur = None      # (Pool of Radiance's "Finale:" / "Where You Can Rest" after the last entry, a page's
            continue        # heading in capitals)
        if (re.match(r'^(level\w{1,2})?[mnl]ap(lo|l0)', flat) and (len(flat) <= 22 or (re.match(r'^(level\w{1,2})?[mnl]ap(lo|l0)c', flat) and len(t) < 40))) \
                or re.match(r'^eve[a-z]{1,4}$', flat):
            # (and the OCR's "Map LOcauons"; Treasures' "Events:")
            if not sections or sections[-1]['open']:
                # (no Synopsis before it - Pool of Radiance's "Storyline", its drop capital garbled: a section of
                # its own, named by its page's heading - the page's first line in a larger type)
                hd = [l2 for (p2, l2) in stream if p2 == p and 2.2 * l2['body'] > l2['y1'] - l2['y0'] > 1.12 * l2['body'] and
                      re.search(r'[A-Za-z]{3}', text(l2)) and l2['y0'] < 80]
                sections.append({'title': text(min(hd, key=lambda l2: (l2['y0'], l2['x0']))) if hd else '',
                                 'page': p, 'entries': [], 'open': False})
            sections[-1]['open'] = True
            cur = None
            continue
        if not sections or not sections[-1]['open']: continue
        es = sections[-1]['entries']
        ws_ = [w[4] for w in l['w']]
        # (the OCR's ways with a number: "1 0" for 10; "14 & 15" one entry for two)
        alias = None
        # (Death Knights' / Pool of Radiance's "8." and "10 ." - the number's full stop, glued or apart)
        if len(ws_) > 2 and re.match(r'^\d{1,2}$', ws_[0]) and ws_[1] == '.':
            ws_ = [ws_[0]] + ws_[2:]
        elif len(ws_) > 2 and re.match(r'^\d{1,2},$', ws_[0]) and LABEL.match(ws_[1].rstrip('.')) and ws_[1].endswith('.'):
            ws_ = [ws_[0], ws_[1].rstrip('.')] + ws_[2:]       # (Pool of Radiance's "2, 8." - the alias below)
        elif len(ws_) > 1 and re.match(r'^\d{1,2}[A-Z]\.$', ws_[0]) and ws_[1][:1].isupper():
            ws_ = [ws_[0][:-2]] + ws_[1:]      # (the OCR's "4E." for "4.")
        elif len(ws_) > 1 and re.match(r'^\d{1,2}[a-z]?\.$', ws_[0]):
            ws_ = [ws_[0][:-1]] + ws_[1:]
        elif len(ws_) > 1 and re.match(r'^\d{1,2},$', ws_[0]) and ws_[1][:1].isupper():
            ws_ = [ws_[0][:-1]] + ws_[1:]      # (the OCR's "1," for "1.")
        if len(ws_) > 2 and re.match(r'^\d{1,2}[·.]$', ws_[0]) and re.match(r'^\d{1,2}$', ws_[1]):
            ws_ = [ws_[0][:-1] + '-' + ws_[1]] + ws_[2:]      # (Secret's "12· 17" for 12-17)
        rng = None
        if len(ws_) > 1 and re.match(r'^\d{1,2}-\d{1,2}\.?$', ws_[0]):
            rng = ws_[0].rstrip('.')            # ("6-8." one entry for three)
            ws_ = [rng.split('-')[0]] + ws_[1:]
        if len(ws_) > 2 and re.match(r'^\d$', ws_[0]) and re.match(r'^\d$', ws_[1]):
            ws_ = [ws_[0] + ws_[1]] + ws_[2:]
        if len(ws_) > 3 and LABEL.match(ws_[0]) and ws_[1] in ('&', 'and', '-') and LABEL.match(ws_[2]):
            alias = ws_[2]
            ws_ = [ws_[0]] + ws_[3:]
        elif len(ws_) > 2 and re.match(r'^\d{1,2},$', ws_[0]) and LABEL.match(ws_[1]):
            alias = ws_[1]
            ws_ = [ws_[0][:-1]] + ws_[2:]
        elif len(ws_) > 1 and re.match(r'^\d{1,2},\d{1,2}$', ws_[0]):
            a, b = ws_[0].split(',')
            alias = b
            ws_ = [a] + ws_[1:]
        nums = [int(re.findall(r'\d+', e['n'])[-1]) for e in es if e['n'] and re.search(r'\d', e['n'])]
        last = nums[-1] if nums else 0
        # (the OCR's doubled digit - Pool of Radiance's "44." after 3)
        if ws_ and re.match(r'^(\d)\1$', ws_[0]) and int(ws_[0][0]) == last + 1 and last >= 1:
            ws_ = [ws_[0][0]] + ws_[1:]
        if len(ws_) > 1 and ws_[0] in ('I', 'l') and (last == 0 or SEQ.get(GAME)) and ws_[1][:1].isupper():
            ws_ = ['1'] + ws_[1:]               # (the OCR's "I" for the first entry's 1 - Treasures)
        if len(ws_) > 2 and ws_[0] in ('A', 'Al') and ws_[1] == '.' and last == 3:
            ws_ = ['4'] + ws_[2:]               # (the OCR's "Al ." for "4.")
        if len(ws_) > 1 and re.match(r'^\d$', ws_[0]) and int(ws_[0]) + 10 == last + 1 and ws_[1][:1].isupper():
            ws_ = [str(int(ws_[0]) + 10)] + ws_[1:]     # (the tens' 1 cut off with the scan's edge - Treasures' 14 - 18)
        first = ws_[0] if ws_ else ''
        m = LABEL.match(first)
        second = ws_[1] if len(ws_) > 1 else ''
        hh = l['y1'] - l['y0']
        prev = cur['boxes'][-1] if cur and cur['boxes'] else None
        para = prev is not None and prev[0] == p and abs(prev[1] - l['x0']) < 14 and \
            0.45 * hh <= l['y0'] - prev[4] < 3 * hh
        if m and second and second.strip('.,:;') not in ('KEY', 'Key') and ((second[0].isupper() and (len(second.strip('.,:;')) >= 2 or second in ('A', 'I'))) or second[0] in '-"(\'\u201c\u2018' or
                       (int(m.group(1)) == last + 1 and re.match(r'^[a-z]{3}', second))) and \
                (last < int(m.group(1)) <= last + 8 or (int(m.group(1)) == last and m.group(2)) or
                 (HEADED.get(GAME) and last == 0 and not es) or (SEQ.get(GAME) and int(m.group(1)) == 1)):    # (Secret's mines: numbered on from level to level)
            if SEQ.get(GAME) and int(m.group(1)) == 1 and es:
                sections.append({'title': last_head, 'page': p, 'entries': [], 'open': True})
                es = sections[-1]['entries']
            cur = {'n': rng or (m.group(1) + (m.group(2) or '')), 'boxes': [], 'text': ''}
            if alias: cur['alias'] = alias
            es.append(cur)
        elif sections[-1].get('letters') and len(ws_) > 1 and re.match(r'^[A-Z]$', ws_[0]) and ws_[1][:1].isupper() and \
                abs(l['x0'] - l.get('c0', l['x0'])) < 8:
            cur = {'n': ws_[0], 'boxes': [], 'text': ''}      # (a lettered common event)
            es.append(cur)
        elif len(ws_) > 1 and ws_[0] == 'X.' and ws_[1][:1].isupper() and not ws_[1].isupper() and es:
            cur = {'n': 'X', 'boxes': [], 'text': ''}      # (Death Knights' Kalaman: an X on the map)
            es.append(cur)
        elif m and second and second[0].isupper() and len(second.strip('.,:;')) >= 2 and int(m.group(1)) <= last and \
                cur is not None and abs(l['x0'] - l.get('c0', l['x0'])) < 8:
            # (a number the OCR misread out of order - Treasures' "11" for 17, "1" for 7: placed by order below)
            cur = {'n': None, 'boxes': [], 'text': '', 'misread': True}
            es.append(cur)
        elif re.match(r'^\d{1,3}$', t.strip()):
            continue    # (a page number)
        elif (para or l.get('lost')) and first[:1].isupper() and cur is not None:
            # (a paragraph after a gap, no number: an entry whose number the text layer lost - or the entry's own
            # next paragraph; told apart when the section is done)
            cur = {'n': None, 'boxes': [], 'text': '', 'misread': bool(l.get('lost') and GAME in LOSTGAP)}
            es.append(cur)
        if cur is None: continue
        cur['h'] = l['body'] or hh
        if (abs(hh - cur['h']) > 0.25 * cur['h'] or (hh > 1.2 * cur['h'] and t.upper() == t and len(flat) > 4)) and \
                not (m and cur['boxes'] == []):
            continue        # (another size of type: a map's key or caption - passed over, the entry may go on)
        prev = cur['boxes'][-1] if cur['boxes'] else None
        if prev and prev[0] == p and abs(prev[1] - l['x0']) < 14 and -0.6 * hh <= l['y0'] - prev[4] < 1.6 * hh:
            prev[1] = min(prev[1], round(l['x0'], 1))
            prev[3] = max(prev[3], round(l['x1'], 1))
            prev[4] = max(prev[4], round(l['y1'], 1))
        else:
            if prev and prev[0] == p and l['y0'] - prev[4] >= 3 * (l['y1'] - l['y0']) and abs(prev[1] - l['x0']) < 14:
                cur = None      # (a wide gap: the entry ended)
                continue
            cur['boxes'].append([p, round(l['x0'], 1), round(l['y0'], 1), round(l['x1'], 1), round(l['y1'], 1)])
            cur.setdefault('starts', []).append(l['w'][0][4] if l['w'] else '')
        cur['text'] += t + ' '
    if SEQ.get(GAME):
        # (a "1" whose next number runs on from the section before: a number misread as 1 - Curse's "1 Paper /
        # Explosive Rune" for 11 - the entries going on there)
        num = lambda e: int(re.findall(r'\d+', e['n'])[-1]) if e['n'] and re.search(r'\d', e['n']) else None
        keep = []
        for s in sections:
            nums = [num(e) for e in s['entries'] if num(e) is not None]
            pn = [num(e) for e in keep[-1]['entries'] if num(e) is not None] if keep else []
            if keep and len(nums) >= 2 and nums[0] == 1 and nums[1] > 2 and pn and pn[-1] < nums[1]:
                s['entries'][0]['n'] = None
                s['entries'][0]['misread'] = True
                keep[-1]['entries'] += s['entries']
                continue
            keep.append(s)
        sections[:] = keep
    for s in sections:
        s.pop('open')
        # (the unnumbered paragraphs: where as many come between two numbers as the numbers leave out, those
        # entries in order; else each the entry before it going on)
        es, out = [e for e in s['entries'] if e['boxes']], []
        i = 0
        while i < len(es):
            e = es[i]
            if e['n'] is not None:
                out.append(e)
                i += 1
                continue
            j = i
            while j < len(es) and es[j]['n'] is None: j += 1
            a = int(re.findall(r'\d+', out[-1]['n'])[-1]) if out and re.search(r'\d', out[-1]['n']) else 0
            b = int(re.match(r'\d+', es[j]['n']).group(0)) if j < len(es) and es[j]['n'][:1].isdigit() else None
            run = es[i:j]
            for r in run:       # (the book's lines checked by eye: an entry whose number was lost, or not)
                if any(r['text'].startswith(x) for x in LOSTFIX.get(GAME, {}).get('lost', [])): r['misread'] = True
                if any(r['text'].startswith(x) for x in LOSTFIX.get(GAME, {}).get('not', [])): r['misread'] = False
            mis = [r for r in run if r.get('misread')]
            if b is not None and a and b - a - 1 != len(run) and b - a - 1 == len(mis):
                # (more paragraphs than numbers left out, as many misread numbers as those: each misread number an
                # entry, the paragraphs after it its going on)
                for r in run:
                    if r.get('misread'):
                        r['n'] = str(a + 1 + mis.index(r))
                        r['guessed'] = True
                        out.append(r)
                    elif out:
                        out[-1]['boxes'] += r['boxes']
                        out[-1].setdefault('starts', []).extend(['x'] * len(r['boxes']))
                        out[-1]['text'] += r['text']
                i = j
                continue
            if b is not None and b - a - 1 == len(run) and a:
                for k, r in enumerate(run):
                    r['n'] = str(a + 1 + k)
                    r['guessed'] = True
                    out.append(r)
            elif out:
                for r in run:
                    out[-1]['boxes'] += r['boxes']
                    out[-1].setdefault('starts', []).extend(['x'] * len(r['boxes']))   # (kept: a paragraph of its own)
                    out[-1]['text'] += r['text']
            i = j
        s['entries'] = out
        for e in s['entries']:
            e.pop('h', None)
            e.pop('misread', None)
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
    out = []
    for s in sections:
        if not s['entries']: continue
        # (a page's running heading mid-section - Secret's "O. Dungeon Levels 10-7" again over its next page: the
        # entries going on from the section before)
        n0 = re.match(r'\d+', s['entries'][0]['n'] or '')
        if out and n0 and int(n0.group(0)) > 1 and not s.get('letters') and \
                (not HEADED.get(GAME) or (s['title'][:1] == out[-1]['title'][:1] and s['title'][1:2] in '.,')):
            prev = [int(re.findall(r'\d+', e['n'])[-1]) for e in out[-1]['entries'] if re.search(r'\d', e['n'] or '')]
            if prev and prev[-1] < int(n0.group(0)) <= prev[-1] + 3:
                out[-1]['entries'] += s['entries']
                continue
        out.append(s)
    return out


if __name__ == '__main__':
    books = tables(sys.argv[1])
    game, pdf = sys.argv[2], sys.argv[3]
    GAME = game
    n = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    p0, p1 = (int(sys.argv[4]), int(sys.argv[5])) if len(sys.argv) > 5 else (1, LAST.get(game, n))
    # (a book whose grids are a picture's - Gateway's: they don't place the page's words; no map's words left out)
    secs = legend(books[game]['rows'] if game in books and not books[game].get('picture') else [], pdf, p0, p1)
    json.dump(secs, open(f'legend_{game}.json', 'w'), indent=0)
    for s in secs:
        print(f"== p{s['page']} {s['title'][:50]!r}: {len(s['entries'])} entries")
        for e in s['entries']:
            print(f"   {e['n']:>3} p{e['boxes'][0][0]} {len(e['boxes'])}b  {e['text'][:90]}")
