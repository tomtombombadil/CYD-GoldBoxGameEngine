"""Curse's keys, made anew (Tom, 2026-12-08: "Note where the headings are in the text. That's where each map's marker
text starts" - the first reading had lost whole columns, run entries together and taken stray numbers for entries):
each section is named here by where it starts and ends in the book's reading order (page, column 0 - 3 of the spread,
points from the page's top); inside it an entry starts at a line whose first word is the next number.

    keys_curse.py <Curse cluebook, the Steam / GOG 27-page scan>    -> keys_CurseOfTheAzureBonds.json (then keys.py table)

Positions only go into the file; the words stay in the player's PDF."""
import sys, os, re, json, html, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
COLS = [(0, 192), (192, 400), (400, 584), (584, 800)]       # (a spread's four columns, by a line's left edge)

# title, the maps it keys ([geo, block] or [geo, block, x0, y0, x1, y1]), start and end (page, column, y) - the end
# None: the next heading in the text
SECTIONS = [
    ('A. Tilverton City', [[2, 1, 0, 0, 8, 16]], (6, 1, 390), None),
    ("B. Tilverton Thieves' Guild", [[2, 1, 8, 0, 16, 16]], (7, 1, 510), None),
    ('C. Tilverton Sewers', [[2, 3]], (7, 3, 325), None),
    ('D. The Fire Knife Hideout', [[2, 4]], (8, 1, 300), (9, 1, 48)),
    ('E. The Village of Haptooth', [[5, 50, 0, 0, 6, 16]], (9, 2, 312), None),
    ('F. The Cave of the Dracolich', [[5, 50, 6, 0, 16, 16]], (9, 3, 448), None),
    ("G. The Wizard's Tower", [[5, 51]], (11, 0, 125), (12, 1, 338)),
    ('H. Yulash', [[3, 16]], (13, 0, 208), None),
    ('I. The Pit of Moander, Level 1', [[3, 17, 0, 0, 8, 16]], (13, 3, 342), None),
    ('I. The Pit of Moander, Level 2', [[3, 17, 8, 0, 16, 16]], (14, 0, 218), (14, 1, 495)),
    ('J. Zhentil Keep', [[4, 32, 0, 0, 16, 8], [4, 32, 10, 8, 16, 16]], (14, 3, 119), None),
    ('K. The Shrine of Bane', [[4, 32, 0, 8, 10, 16]], (15, 3, 44), None),
    ('L. The Cave of the Beholder', [[4, 33]], (16, 1, 90), None),
    ('M. The Burial Glen', [[6, 64]], (17, 1, 475), None),
    ('N. The Ruins of Myth Drannor', [[6, 66]], (18, 1, 135), (19, 0, 0)),
    ('O. The Grand Ruined Temple', [[6, 67]], (19, 2, 12), None),
    ("R. Oxam's Tower, Level 1", [[4, 37, 0, 0, 6, 3], [4, 37, 2, 3, 4, 6]], (21, 2, 348), None),
    ("R. Oxam's Tower, Level 2", [[4, 37, 6, 0, 11, 3], [4, 37, 11, 0, 13, 3]], (21, 2, 475), None),
    ("R. Oxam's Tower, Level 3", [[4, 37, 13, 0, 15, 2]], (21, 3, 321), None),
    ("R. Oxam's Tower, Level 4", [[4, 37, 13, 2, 15, 4]], (21, 3, 348), None),
    ("R. Oxam's Tower, Level 5", [[4, 37, 15, 2, 16, 4]], (21, 3, 385), None),
    ("R. Oxam's Tower, Level 6", [[4, 37, 15, 0, 16, 1]], (21, 3, 423), None),
    ("R. Oxam's Tower, Level 7", [[4, 37, 15, 1, 16, 2]], (21, 3, 450), None),
    ('S. Dungeon', [[4, 37, 0, 3, 2, 9], [4, 37, 4, 3, 13, 4], [4, 37, 4, 4, 16, 9], [4, 37, 2, 6, 4, 9],
                    [4, 37, 0, 9, 11, 10], [4, 37, 0, 10, 3, 12]], (22, 0, 240), (22, 0, 390)),
    ('T. Caverns', [[4, 37, 11, 9, 16, 10], [4, 37, 3, 10, 16, 12], [4, 37, 0, 12, 16, 16]], (22, 1, 232), None),
]

# Entry starts the text layer misreads: (page, column, y to the point) -> the number printed (checked on the pages)
READ = {}

# Lines that are a map's caption though as long as a line of text: (page, column, y from, y to)
SKIP = [(15, 0, 185, 215)]

HEAD = re.compile(r"^(Synopsis|Map Loc|Level ?\d|Level ?[lI]\b|Where You Can Rest|[A-Z0]\. ?[A-Z'][A-Za-z'1 ]{3,}$)")


def page_lines(pdf, p):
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


def main(pdf):
    n = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    heights, lines = {}, []
    for p in range(1, n + 1):
        heights[str(p)], ls = page_lines(pdf, p)
        lines += ls
    lines.sort(key=lambda l: (l['p'], l['col'], l['y0']))
    pos = lambda l: (l['p'], l['col'], l['y0'])
    secs = []
    for title, maps, a, b in SECTIONS:
        run = [l for l in lines if pos(l) >= a and (b is None or pos(l) < b) and body(l) and
               not any(l['p'] == k[0] and l['col'] == k[1] and k[2] <= l['y0'] <= k[3] for k in SKIP)]
        entries, cur, want = [], None, 1
        for i, l in enumerate(run):
            # (a heading the scan's text garbles - "D. 1iIB FnIB Kl'ilm Hmoour" - is still a letter, a stop and tall type)
            head = HEAD.match(l['text']) or (re.match(r'^[A-Z0o]\. ?\S', l['text']) and l['y1'] - l['y0'] >= 9.0)
            if i and head and not re.match(r'Map Loc', l['text']) and b is None and entries: break
            k = READ.get((l['p'], l['col'], round(l['y0'])), number(l['text']))
            # (the next number, at the column's left: an entry; the scan's 7 often read 1)
            left = min(x['x0'] for x in run if x['p'] == l['p'] and x['col'] == l['col'])
            if k is not None and l['x0'] < left + 14 and (k == want or (k == 1 and want == 7)):
                cur = dict(n=str(want), lines=[l])
                entries.append(cur)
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
        secs.append({'title': title, 'maps': [[m[:2], m[2:] or None] for m in maps], 'entries': out})
        print(f'{title}: {len(out)} entries', ' '.join(e['n'] + ('x%d' % len(e['boxes']) if len(e['boxes']) > 1 else '') for e in out))
    json.dump({'pages': n, 'heights': heights, 'sections': secs, 'by': 'keys_curse.py'},
              open(os.path.join(HERE, 'keys_CurseOfTheAzureBonds.json'), 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1])
