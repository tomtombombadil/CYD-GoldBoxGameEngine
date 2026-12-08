"""Reading a key section from a cluebook's text layer by its place in the reading order (keys_curse.py's way, shared):
between a start and an end (page, column, y in points from the page's top) an entry starts at a line whose first word
is the next number - "7", "16, 17" (one entry for two), the scans' "I" / "l" for 1, "1 O" for 10, and a 1 where 7
is due - at the column's left. Positions only come out (boxes); the words stay in the player's PDF."""
import re, html, subprocess

HEAD = re.compile(r"^(Synopsis|Map Loc|Level ?\d|Level ?[lI]\b|Where You Can Rest|[A-Z0]\. ?[A-Z'][A-Za-z'1 ]{3,}$)")


def page_lines(pdf, p, COLS):
    t = subprocess.run(['pdftotext', '-bbox-layout', '-f', str(p), '-l', str(p), pdf, '-'], capture_output=True, text=True).stdout
    ph = float(re.search(r'<page width="[\d.]+" height="([\d.]+)"', t).group(1))
    out = []
    for lm in re.finditer(r'<line xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">(.*?)</line>', t, re.S):
        ws = re.findall(r'<word xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">([^<]*)</word>', lm.group(5))
        if not ws: continue
        x0, y0, x1, y1 = (float(lm.group(i)) for i in (1, 2, 3, 4))
        text = ' '.join(html.unescape(w[4]) for w in ws)
        col = next(i for i, (a, b) in enumerate(COLS) if a <= x0 < b)
        out.append(dict(p=p, col=col, x0=x0, y0=y0, x1=x1, y1=y1, text=text))
    return ph, out


def body(l):
    """a line of the running text: not a map's letters, numbers or labels"""
    h = l['y1'] - l['y0']
    t = l['text']
    letters = sum(c.isalpha() for c in t)
    return 7.2 <= h <= 10.6 and letters >= 0.6 * len(t.replace(' ', '')) and l['x1'] - l['x0'] < 200


def number(t):
    m = re.match(r'^([1Il] ?[O0]|\d{1,2}|[Il])[ .,]+(?=\S)', t)
    if not m: return None
    s = m.group(1).replace(' ', '').replace('I', '1').replace('l', '1').replace('O', '0')
    return int(s)




def all_lines(pdf, COLS, pages=None):
    n = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    heights, lines = {}, []
    for p in (pages or range(1, n + 1)):
        heights[str(p)], ls = page_lines(pdf, p, COLS)
        lines += ls
    lines.sort(key=lambda l: (l['p'], l['col'], l['y0']))
    return n, heights, lines


def section(lines, a, b, SKIP=(), READ=None, first=1, hr=None, heads=True, start=None):
    """the entries between a and b: [{'n', 'alias'?, 'boxes': [[page, x0, y0, x1, y1] ...]}]"""
    READ = READ or {}
    pos = lambda l: (l['p'], l['col'], l['y0'])
    # (hr: the running text's line heights in this book's text layer - Curse's by default)
    ok = body if hr is None else (lambda l: hr[0] <= l['y1'] - l['y0'] <= hr[1] and
                                  (sum(c.isalpha() for c in l['text']) >= 0.6 * len(l['text'].replace(' ', '')) or
                                   bool(start is not None and start.search(l['text']))))
    run = [l for l in lines if pos(l) >= a and (b is None or pos(l) < b) and ok(l) and
           not any(l['p'] == k[0] and l['col'] == k[1] and k[2] <= l['y0'] <= k[3] for k in SKIP)]
    entries, cur, want = [], None, first
    for i, l in enumerate(run):
        # (a heading the scan's text garbles - "D. 1iIB FnIB Kl'ilm Hmoour" - is still a letter, a stop and tall type)
        head = heads and (HEAD.match(l['text']) or (re.match(r'^[A-Z0o]\. ?\S', l['text']) and l['y1'] - l['y0'] >= 9.0))
        if i and head and not re.match(r'Map Loc', l['text']) and b is None and entries: break
        k = READ.get((l['p'], l['col'], round(l['y0'])), number(l['text']))
        # (start: a pattern every entry of this key begins with - Secret's Crevasses' "12 [133,42] ..." - so an entry
        # whose number the text layer lost or misread is still an entry, the next one)
        if start is not None and start.search(l['text']): k = want
        # (the next number, at the column's left: an entry; the scan's 7 often read 1)
        left = min(x['x0'] for x in run if x['p'] == l['p'] and x['col'] == l['col'])
        if k is not None and l['x0'] < left + 14 and (k == want or (k == 1 and want == 7)):
            cur = dict(n=str(want), lines=[l])
            entries.append(cur)
            want += 1
            # (one entry for two numbers: "16, 17 Pincer.", "7 & 8")
            two = re.match(r'^\d{1,2}\s*[,&]\s*(\d{1,2})[ .]', l['text'])
            if two and int(two.group(1)) == want:
                cur['alias'] = str(want)
                want += 1
        elif cur and not head:
            # (over a map or into the next column the text goes on with a full line - a map's caption, its
            # "Key:", a row of its numbers are short)
            q = cur['lines'][-1]
            near = q['p'] == l['p'] and q['col'] == l['col'] and l['y0'] - q['y1'] < 9
            if near or l['x1'] - l['x0'] > 100: cur['lines'].append(l)
    out = []
    for e in entries:
        boxes = []
        for l in e['lines']:
            if boxes and boxes[-1][0] == l['p'] and boxes[-1][5] == l['col'] and l['y0'] - boxes[-1][4] < 30:
                q = boxes[-1]
                q[1], q[3], q[4] = min(q[1], l['x0']), max(q[3], l['x1']), max(q[4], l['y1'])
            else:
                boxes.append([l['p'], l['x0'], l['y0'], l['x1'], l['y1'], l['col']])
        out.append({'n': e['n'], 'boxes': [[q[0], round(q[1] - 2, 1), round(q[2] - 1, 1), round(q[3] + 2, 1), round(q[4] + 1, 1)]
                                          for q in boxes]})
        if e.get('alias'): out[-1]['alias'] = e['alias']
    return out
