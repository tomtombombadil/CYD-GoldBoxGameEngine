"""Champions' keys, made anew (2026-12-08; as keys_curse.py). This book prints an entry's number in red at the column's
left and starts its words indented beside it; the following lines stand flush. The text layer often loses the red
number, so an entry is known by its indent: a line 12 - 26 points in from the column's left (a number alone on a
line just above it, or at its own start, when the text layer has it - and then it must be the next number). Each
section runs from its place in the reading order (page, column, y) to the next heading.

    keys_champions.py <Champions cluebook, the Steam / GOG 32-page scan>   -> keys_ChampionsOfKrynn.json (then keys.py table)

Positions only go into the file; the words stay in the player's PDF."""
import sys, os, re, json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from keyread import all_lines

HERE = os.path.dirname(os.path.abspath(__file__))
COLS = [(0, 210), (210, 420), (420, 605), (605, 900)]
STOP = re.compile(r'^(Synopsis|Goals?\b|Note\b|Where you can rest|RANDOM ENCOUNTERS|MAP LOCATIONS|SPECIAL|[A-Z]\s?\. [A-Z])')

SECTIONS = None     # filled from the file's own sections the first time (their maps and first boxes), then kept here


def section(lines, a, b, count=None):
    pos = lambda l: (l['p'], l['col'], l['y0'])
    run = [l for l in lines if pos(l) >= a and (b is None or pos(l) < b)]
    entries, cur, notes = [], None, []
    for l in run:
        h = l['y1'] - l['y0']
        t = l['text'].strip()
        same = [x for x in run if x['p'] == l['p'] and x['col'] == l['col'] and 13 <= x['y1'] - x['y0'] <= 16.5 and len(x['text']) > 20]
        if not same: continue
        left = min(x['x0'] for x in same)
        alone = re.fullmatch(r"[\dIlO' .,]{1,5}", t) and l['x0'] < left + 10         # (a number by itself)
        lead = re.match(r'^(\d{1,2}|\d \d|[Il] ?[O0]|[Il])\s+[A-Z"\']', t) if l['x0'] < left + 10 else None
        if lead and h < 20:         # (ordinary type: only the very number that is due)
            d0 = re.sub(r'[^0-9IlO]', '', lead.group(1)).replace('I', '1').replace('l', '1').replace('O', '0')
            if not (d0.isdigit() and int(d0) == len(entries) + 1): lead = None
        if l['x1'] - l['x0'] > 220 or (h < 12.5 and not alone): continue            # (a map's letters)
        if alone:
            cur_num = l
            notes.append(l)
            continue
        if STOP.match(t) and l['x0'] < left + 8 and entries and b is None: break
        indent = left + 11 < l['x0'] < left + 27
        if indent or lead:
            cur = dict(n=str(len(entries) + 1), lines=[l])
            # (the number's own line, just above and beside: in the box, so the device takes it off the words)
            for q in notes:
                if q['p'] == l['p'] and q['col'] == l['col'] and -4 < l['y0'] - q['y0'] < 12: cur['lines'].insert(0, q)
            entries.append(cur)
            printed = None
            src = lead.group(1) if lead else next((q['text'] for q in cur['lines'][:1] if q is not l), None)
            if src:
                d = re.sub(r'[^0-9IlO]', '', src).replace('I', '1').replace('l', '1').replace('O', '0')
                printed = int(d) if d.isdigit() else None
            if printed is not None and printed != len(entries):
                print(f'    ? p{l["p"]} y{l["y0"]:.0f}: the page says {printed}, counted {len(entries)}: {t[:40]}')
        elif cur is not None:
            q = cur['lines'][-1]
            if q['p'] == l['p'] and q['col'] == l['col'] and l['y0'] - q['y1'] < 8 or l['x1'] - l['x0'] > 110:
                cur['lines'].append(l)
    out = []
    for e in entries:
        boxes = []
        for l in e['lines']:
            if boxes and boxes[-1][0] == l['p'] and boxes[-1][5] == l['col'] and l['y0'] - boxes[-1][4] < 30:
                q = boxes[-1]
                q[1], q[2], q[3], q[4] = min(q[1], l['x0']), min(q[2], l['y0']), max(q[3], l['x1']), max(q[4], l['y1'])
            else:
                boxes.append([l['p'], l['x0'], l['y0'], l['x1'], l['y1'], l['col']])
        # (this layer's line boxes stand taller than the print: trimmed, so one entry's box stops short of the next)
        out.append({'n': e['n'], 'boxes': [[q[0], round(q[1] - 2, 1), round(q[2] + 1, 1), round(q[3] + 2, 1), round(q[4] - 2.5, 1)]
                                          for q in boxes]})
    return out
