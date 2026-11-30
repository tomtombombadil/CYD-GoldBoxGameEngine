"""The cluebooks' map keys (Tom, 2026-11-29: each map's numbered entries in the Crystal Ball): legend2.py's sections
joined to the maps they key, and src/engine/cluebook_keys.cpp written from them - positions only (the pages and the
boxes each entry's words are in); the device reads the words inside the boxes from the player's own PDF.

    keys.py join <src/engine/cluebook_tables.cpp> <game id> <pdf>   -> keys_<game id>.json from legend_<game id>.json
        (each section's maps: the table's maps whose names begin with the section's heading, near enough - the
        books' OCR misreads; a map without a name in the table: its name box's words read here)
    keys.py table <src/engine/cluebook_keys.cpp>                    (every keys_*.json in this folder)

keys_<game>.json: {'pages': the edition's page count, 'sections': [{'title', 'maps': [[geo, block] ...],
'entries': [{'n': label, 'boxes': [[page, x0, y0, x1, y1] ...]}]}], 'heights': each page's height} - points, y from the page's top; checked by eye
and put right by hand where the text layer misled (a 'fix' note says what)."""
import sys, os, re, json, glob, difflib, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from markfind import tables

HERE = os.path.dirname(os.path.abspath(__file__))

# Sections whose heading the OCR or the table names too differently to join by name (checked by eye): their maps
MAPS = {
    'DarkQueenOfKrynn': {'Naulidis': [[255, 14]]},      # (Naulidis and Celanost Ruin are one map, its Celanost piece drawn)
    'PoolsOfDarkness': {'Fire Giant Cave': [[1, 32]], "Kalistes' Parlor": [[1, 82], [1, 84]]},
    'ChampionsOfKrynn': {'K. Neraka Prison': [[2, 66]], 'L. Sanction Docks': [[3, 80]]},
}

# Entries the text layer misleads (checked by eye on the pages): (section heading, label) -> its boxes
FIX = {
    'DarkQueenOfKrynn': {
        # (the Taladas Overland's heading and text run on under it in the same column, the same size of type)
        ('Naulidis', '26'): [[8, 23.0, 221.9, 187.0, 311.0]],
    },
}


def norm(t):
    t = re.sub(r'^[A-Z0-9]{1,2}\s?\.\s*', '', t.strip())       # ("A. Throtl" - the book's letter)
    return re.sub(r'[^a-z0-9]', '', t.lower())


def names(tables_cpp, game, pdf=None):
    """{(geo, block): {name: [rects]}} - the table's fixed names, and (pdf given) the words in the name boxes of the
    rows whose name the device reads from the book; each name's rows' rectangles ([] - the whole map)"""
    src = open(tables_cpp).read()
    arr = re.search(r'\{games::Game::%s, \d+, [\d.]+f, (\w+),' % game, src)
    body = re.search(r'const Map %s\[\] = \{\n(.*?)\n\};' % arr.group(1), src, re.S).group(1) if arr else ''
    out = {}
    pages = {}
    for line in body.split('\n'):
        m = re.match(r'\s*\{(cluebook::kGlb|kGlb|\d+), (\d+), (\d+), \{[^}]*\}, \{[^}]*\}, \{([^}]*)\}, '
                     r'("(?:[^"\\]|\\.)*"|nullptr)(.*)\},', line)
        if not m: continue
        geo = 255 if 'kGlb' in m.group(1) else int(m.group(1))
        key = (geo, int(m.group(2)))
        rest = [int(v) for v in re.findall(r'-?\d+', m.group(6))]
        rect = rest[:4] if len(rest) >= 4 else None
        if rect and len(rest) >= 7 and rect == [0, 0, rest[5], rest[6]]: rect = None
        if rect == [0, 0, 16, 16]: rect = None

        def put(name):
            d = out.setdefault(key, {})
            d.setdefault(name, [])
            if rect: d[name].append(rect)
        if m.group(5) != 'nullptr':
            if m.group(5) != '""': put(m.group(5)[1:-1])
            continue
        box = [float(v.rstrip('f')) for v in m.group(4).split(',')]
        if not pdf or box[1] <= box[0]: continue
        pg = int(m.group(3))
        if pg not in pages:
            t = subprocess.run(['pdftotext', '-bbox', '-f', str(pg), '-l', str(pg), pdf, '-'], capture_output=True,
                               text=True).stdout
            ph = float(re.search(r'<page width="[\d.]+" height="([\d.]+)"', t).group(1))
            pages[pg] = (ph, re.findall(r'<word xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">([^<]*)</word>', t))
        ph, ws = pages[pg]
        words = [w[4] for w in ws if box[0] <= (float(w[0]) + float(w[2])) / 2 <= box[1] and
                 box[2] <= ph - (float(w[1]) + float(w[3])) / 2 <= box[3]]
        if words: put(' '.join(words).replace('&apos;', "'").replace('&amp;', '&'))
    return out


def join(tables_cpp, game, pdf):
    book = tables(tables_cpp)[game]
    nm = names(tables_cpp, game, pdf)
    secs = json.load(open(f'legend_{game}.json'))
    pages = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    maps = sorted({(r['geo'], r['block']) for r in book['rows'] if r['page']})
    out = []
    for s in secs:
        t = norm(s['title'])
        # (a name that is the heading: those maps / pieces; none - the names that begin with it, Phlan's East and
        # West, the Tower of Marcus's levels)
        exact, prefix = [], []
        for k in maps:
            for n0, rects in nm.get(k, {}).items():
                n = norm(n0.split(':')[0])
                if len(n) < 3 or len(t) < 3: continue
                if difflib.SequenceMatcher(None, t, n).ratio() >= 0.85: exact.append((k, rects))
                elif difflib.SequenceMatcher(None, t, n[:len(t)]).ratio() > 0.85: prefix.append((k, rects))
        got = exact or prefix
        hit = []
        for k, rects in got:
            for r in (rects or [None]):
                if [list(k), r] not in hit: hit.append([list(k), r])
        if s['title'] in MAPS.get(game, {}): hit = [[k, None] for k in MAPS[game][s['title']]]
        fix = FIX.get(game, {})
        out.append({'title': s['title'], 'maps': hit,
                    'entries': [dict({'n': e['n'], 'boxes': fix.get((s['title'], e['n']), e['boxes'])},
                                     **({'alias': e['alias']} if e.get('alias') else {})) for e in s['entries']]})
    # (a map keyed by one section only: all of it - its pieces' blank squares between too)
    count = {}
    for o in out:
        for k in {tuple(h[0]) for h in o['maps']}: count[k] = count.get(k, 0) + 1
    for o in out:
        m = []
        for k, r in o['maps']:
            r = r if count[tuple(k)] > 1 else None
            if [k, r] not in m: m.append([k, r])
        o['maps'] = m
    info = subprocess.run(['pdfinfo', '-f', '1', '-l', str(pages), pdf], capture_output=True, text=True).stdout
    heights = {int(a): float(b) for a, b in re.findall(r'Page\s+(\d+) size:\s+[\d.]+ x ([\d.]+)', info)}
    for o in out: print(f"{o['title']!r}: {len(o['entries'])} entries -> {o['maps']}")
    json.dump({'pages': pages, 'heights': heights, 'sections': out}, open(f'keys_{game}.json', 'w'), indent=0)


def table(out):
    L = ['// Generated by tools/cluebook/keys.py from keys_<game>.json - positions only: for each map the cluebook keys,',
         "// the boxes its numbered entries' words are printed in. The words are read from the player's own PDF. Do not edit.",
         '#include "cluebook.h"', '', 'namespace cluebook {', 'namespace {']
    books = []
    for path in sorted(glob.glob(os.path.join(HERE, 'keys_*.json'))):
        game = os.path.basename(path)[5:-5]
        d = json.load(open(path))
        secs = [s for s in d['sections'] if s['maps']]
        if not secs: continue
        i = len(books)
        L.append(f'const KeyMap kKeyMaps{i}[] = {{')
        nmaps = 0
        for si, s in enumerate(secs):
            for mp in s['maps']:
                (g, b), r = (mp[0], mp[1]) if isinstance(mp[0], list) else (mp, None)
                r = r or [0, 0, 0, 0]
                L.append(f'    {{{"kGlb" if g == 255 else g}, {b}, {si}, {{{r[0]}, {r[1]}, {r[2]}, {r[3]}}}}},')
                nmaps += 1
        L.append('};')
        L.append(f'const Key kKeys{i}[] = {{')
        nkeys = 0
        for si, s in enumerate(secs):
            for e in s['entries']:
                for (p, x0, y0, x1, y1) in e['boxes']:
                    lab = (e['n'] + (',' + e['alias'] if e.get('alias') else ''))[:5].replace('"', '')
                    ph = d['heights'][str(p)]
                    # (x0, y0, x1, y1 in eighths of a point, y from the page's foot as the PDF counts)
                    L.append(f'    {{{si}, {p}, "{lab}", {{{int(x0 * 8)}, {int((ph - y1) * 8)}, {int(x1 * 8 + 0.999)}, '
                             f'{int((ph - y0) * 8 + 0.999)}}}}},')
                    nkeys += 1
        L.append('};')
        books.append((game, d['pages'], i, nmaps, nkeys))
    L.append('}  // namespace')
    L.append('')
    L.append('const KeyBook kKeyBooks[] = {')
    for game, pages, i, nm, nk in books:
        L.append(f'    {{games::Game::{game}, {pages}, kKeyMaps{i}, {nm}, kKeys{i}, {nk}}},')
    L.append('};')
    L.append(f'const int kKeyBookCount = {len(books)};')
    L.append('')
    L.append('}  // namespace cluebook')
    open(out, 'w').write('\n'.join(L) + '\n')
    for b in books: print(b)


if __name__ == '__main__':
    if sys.argv[1] == 'join': join(sys.argv[2], sys.argv[3], sys.argv[4])
    elif sys.argv[1] == 'table': table(sys.argv[2])
