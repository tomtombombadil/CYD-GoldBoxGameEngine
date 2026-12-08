"""keycheck.py <game id> <cluebook.pdf>  - a key file set against the book's text layer, for a look at the pages it
names (keyview pictures): an entry's box that holds the start of another entry (a line beginning with a number at
the box's left, or - Champions' layout, its red numbers often lost by the text layer - a first-line indent), running
text between a section's boxes that no box covers, a box with no words in it, numbers skipped. Nothing is changed."""
import sys, os, re, json, html, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))


def page_lines(pdf, p):
    t = subprocess.run(['pdftotext', '-bbox-layout', '-f', str(p), '-l', str(p), pdf, '-'], capture_output=True, text=True).stdout
    out = []
    for lm in re.finditer(r'<line xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">(.*?)</line>', t, re.S):
        ws = re.findall(r'<word[^>]*>([^<]*)</word>', lm.group(5))
        if not ws: continue
        x0, y0, x1, y1 = (float(lm.group(i)) for i in (1, 2, 3, 4))
        out.append(dict(x0=x0, y0=y0, x1=x1, y1=y1, text=' '.join(html.unescape(w) for w in ws)))
    return out


def main(game, pdf):
    d = json.load(open(os.path.join(HERE, f'keys_{game}.json')))
    pages = {}
    flags = []
    boxes = []      # (page, x0, y0, x1, y1, section, label, first box of its entry)
    for si, s in enumerate(d['sections']):
        prev = 0
        for e in s['entries']:
            m = re.match(r'(\d+)', e['n'])
            if m:
                n = int(m.group(1))
                if s['maps'] and n not in (prev, prev + 1): flags.append((e['boxes'][0][0] if e['boxes'] else 0, f"{si}:{e['n']} comes after {prev}"))
                m2 = re.match(r'\d+[-,](\d+)$', e['n'])
                prev = int(m2.group(1)) if m2 else n
            for k, b in enumerate(e['boxes']):
                boxes.append((b[0], b[1], b[2], b[3], b[4], si, e['n'], k == 0, bool(s['maps'])))
    for b in boxes:
        if b[0] not in pages: pages[b[0]] = page_lines(pdf, b[0])
    # (a line is the box's that covers most of its height - the boxes of entries one under the other overlap a little)
    owner = {}
    for p, ls in pages.items():
        for i, l in enumerate(ls):
            best, bo = None, 0.45
            for b in boxes:
                if b[0] != p or not (b[1] - 3 <= (l['x0'] + l['x1']) / 2 <= b[3] + 3): continue
                o = (min(l['y1'], b[4]) - max(l['y0'], b[2])) / max(1e-6, l['y1'] - l['y0'])
                if o > bo: best, bo = b, o
            owner[(p, i)] = best
    def inside(l, b):
        return owner.get((b[0], pages[b[0]].index(l))) is b
    hs = sorted(l['y1'] - l['y0'] for b in boxes for l in pages[b[0]] if inside(l, b))
    med = hs[len(hs) // 2] if hs else 9
    for b in boxes:
        if not b[8]: continue
        ls = sorted((l for l in pages[b[0]] if inside(l, b)), key=lambda l: l['y0'])
        tag = f'{b[5]}:{b[6]}'
        if not ls:
            flags.append((b[0], f'{tag} box with no words at y {b[2]:.0f}'))
            continue
        left = min(l['x0'] for l in ls)
        own = re.match(r'(\d+)', b[6])
        for k, l in enumerate(ls):
            if k == 0 and b[7]: continue
            m = re.match(r'^(\d{1,2})[a-z]?[ .,]+[A-Z"\'(]', l['text'])
            if m and l['x0'] < left + 6 and (not own or int(m.group(1)) != int(own.group(1))):
                flags.append((b[0], f'{tag} holds a line starting "{l["text"][:28]}" at y {l["y0"]:.0f}'))
        # (a first-line indent after a flush line: the layout whose entries start indented beside a number)
        ls = [l for l in ls if len(l['text']) > 3]         # (the entry's own number is often a line by itself)
        if len(ls) >= 3:
            left = min(l['x0'] for l in ls[1:])
            flush = sum(1 for l in ls if l['x0'] < left + 4)
            for k, l in enumerate(ls[1:], 1):
                if l['y0'] < ls[k - 1]['y0'] + 5: continue
                if flush >= len(ls) * 0.6 and left + 9 < l['x0'] < left + 40 and ls[k - 1]['x1'] < b[3] - 25 and l['x1'] - l['x0'] > 60:
                    flags.append((b[0], f'{tag} an indented line "{l["text"][:28]}" at y {l["y0"]:.0f} after a short one'))
    # an entry's boxes one right under the other in a column: why two? (an entry whose number was lost)
    for si, sec in enumerate(d['sections']):
        if not sec['maps']: continue
        for e in sec['entries']:
            bs = e['boxes']
            for i in range(1, len(bs)):
                a, c = bs[i - 1], bs[i]
                if a[0] == c[0] and abs(a[1] - c[1]) < 25 and -8 < c[2] - a[4] < 14:
                    flags.append((c[0], f"{si}:{e['n']} a second box right under its first at y {c[2]:.0f}"))
    # running text no box covers, between two boxes of one section in one column
    for p, ls in pages.items():
        pb = [b for b in boxes if b[0] == p and b[8]]
        for l in ls:
            h = l['y1'] - l['y0']
            t = l['text']
            if not (0.8 * med <= h <= 1.25 * med) or len(t) < 12 or sum(c.isalpha() for c in t) < 0.6 * len(t.replace(' ', '')): continue
            if owner.get((p, ls.index(l))) is not None: continue
            cx, cy = (l['x0'] + l['x1']) / 2, (l['y0'] + l['y1']) / 2
            above = [b for b in pb if b[1] - 5 <= cx <= b[3] + 5 and b[4] <= cy]
            below = [b for b in pb if b[1] - 5 <= cx <= b[3] + 5 and b[2] >= cy]
            if above and below:
                a, c = max(above, key=lambda b: b[4]), min(below, key=lambda b: b[2])
                if a[5] == c[5] and c[2] - a[4] < 120: flags.append((p, f'uncovered "{t[:34]}" at y {l["y0"]:.0f} between {a[5]}:{a[6]} and {c[6]}'))
    for p, f in sorted(set(flags)): print(f'p{p}: {f}')
    print(game, len(set(flags)), 'flags on pages', sorted({p for p, _ in flags}))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
