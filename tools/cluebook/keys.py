"""The cluebooks' map keys (Tom, 2026-11-29: each map's numbered entries in the Enhanced Map/Party Display): legend2.py's sections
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
    'ChampionsOfKrynn': {'K. Neraka Prison': [[2, 66]], 'L. Sanction Docks': [[3, 80]],
                         # (the Flying Citadel's map holds both: the Citadel's hall and towers, the Second Citadel the rest)
                         'P Citadel': [[3, 96, 0, 12, 14, 15], [3, 96, 2, 15, 12, 16], [3, 96, 5, 8, 13, 12]],
                         'Q. Second Citadel': [[3, 96, 0, 0, 13, 8], [3, 96, 0, 8, 5, 12], [3, 96, 13, 0, 16, 12], [3, 96, 11, 8, 13, 10], [3, 96, 14, 12, 16, 15], [3, 96, 12, 15, 16, 16]]},
    # (Death Knights: the maps the table names none for; the Fun House a piece of map 83 - its heading the OCR read
    # as the key's words over it)
    # (Secret: its headings' OCR and running headings too poor to name by - each section by its page and first entry,
    # "p<page>#<label>"; the Drider Base's 13 - 27 read after the Crevasses' heading; no map yet in the table for the
    # mines, the Ruins of Old Verdigris and the Crevasses)
    'SecretOfTheSilverBlades': {'p5#1': [[1, 16]], 'p6#1': [[1, 33]], 'p7#1': [[1, 34]], 'p9#1': [[2, 50]],
                                'p14#1': [[2, 64]], 'p15#7': [[2, 64]], 'p19#47': [[2, 66]],
                                'p18#27': [[2, 65]], 'p19#45': [[2, 66]], 'p20#1': [[2, 68]],
                                'p21#13': [[2, 68]], 'p23#1': [[3, 81]], 'p25#1': [[3, 96]], 'p25#24': [[3, 96]],
                                'p26#1': [[3, 97]], 'p27#1': [[3, 98]]},
    # (Curse: read as runs of numbers, its headings too loosely placed - each section by its page, first entry and
    # count, "p<page>#<label>#<entries>"; a map holding several places, each place's squares)
    'CurseOfTheAzureBonds': {
        'p6#1': [[2, 1, 0, 0, 8, 16]], 'p7#1#4': [[2, 1, 8, 0, 16, 16]], 'p7#1#12': [[2, 3]], 'p8#1': [[2, 4]],
        'p9#1#6': [[5, 50, 0, 0, 6, 16]], 'p9#1#9': [[5, 50, 6, 0, 16, 16]], 'p11#1': [[5, 51]],
        'p13#1#10': [[3, 16]], 'p13#1#6': [[3, 17, 0, 0, 8, 16]], 'p14#1#8': [[3, 17, 8, 0, 16, 16]],
        'p14#1#11': [[4, 32, 0, 0, 16, 8], [4, 32, 10, 8, 16, 16]], 'p15#1': [[4, 32, 0, 8, 10, 16]],
        'p16#1': [[4, 33]], 'p17#1': [[6, 64]], 'p18#1': [[6, 66]], 'p19#1': [[6, 67]],
        'p21#1#5': [[4, 37, 0, 0, 6, 3], [4, 37, 2, 3, 4, 6]], 'p21#1#4': [[4, 37, 6, 0, 11, 3], [4, 37, 11, 0, 13, 3]],
        'p22#1#9': [[4, 37, 0, 3, 2, 9], [4, 37, 4, 3, 13, 4], [4, 37, 4, 4, 16, 9], [4, 37, 2, 6, 4, 9],
                    [4, 37, 0, 9, 11, 10], [4, 37, 0, 10, 3, 12]],
        'p22#1#11': [[4, 37, 11, 9, 16, 10], [4, 37, 3, 10, 16, 12], [4, 37, 0, 12, 16, 16]]},
    'DeathKnightsOfKrynn': {'E. Throtl Keep': [[2, 51]], 'G. Turef': [[2, 67]], 'L. Dragon Pit': [[2, 50]],
                            'S. Dargaard Keep -Third Floor': [[3, 98]], '10 KEY M [I]': [[3, 83, 0, 8, 8, 16]]},
}

# (Curse's file is made by keys_curse.py since 2026-12-08 - `join` would put the first, faulty reading back)
# Books joined by MAPS alone (no name matching)
MAPSONLY = {'SecretOfTheSilverBlades', 'CurseOfTheAzureBonds'}

# Books whose sections' headings don't name their maps: a section's maps are those drawn on its page
PAGEJOIN = {'PoolOfRadiance', 'TreasuresOfTheSavageFrontier'}

# Entries the text layer misleads (checked by eye on the pages): (section heading, label) -> its boxes
FIX = {
    'PoolOfRadiance': {
        # (Yarash's Office: two lines the OCR made one, round a symbol - taken for another size of type)
        ('The fast way through the maze: Move', '4'): [[19, 591.0, 256.9, 755.8, 344.1]],
    },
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


def s_fixed(game, o):
    """the section's maps given by MAPS with a rectangle: kept, the rest of the map other places'"""
    return any(len(k) > 2 for k in MAPS.get(game, {}).get(o['title'], []))


def join(tables_cpp, game, pdf):
    book = tables(tables_cpp)[game]
    nm = names(tables_cpp, game, pdf)
    secs = json.load(open(f'legend_{game}.json'))
    pages = int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout)[1])
    maps = sorted({(r['geo'], r['block']) for r in book['rows'] if r['page']})
    maps_in_order, pages_of = [], {}
    for r in book['rows']:
        if not r['page']: continue
        k = (r['geo'], r['block'])
        if k not in maps_in_order: maps_in_order.append(k)
        pages_of.setdefault(k, set()).add(r['page'])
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
        if game in PAGEJOIN:
            # (no name to go by - Pool of Radiance's headings: the maps drawn on the section's page, else the page
            # before; two sections and two maps on a page, in order)
            on = [k for k in maps_in_order if s['page'] in pages_of[k]] or \
                [k for k in maps_in_order if s['page'] - 1 in pages_of[k]]
            sib = [x for x in secs if x['page'] == s['page']]
            if len(sib) == len(on) and len(on) > 1: on = [on[sib.index(s)]]
            got = [(k, [r for rs in nm.get(k, {}).values() for r in rs] if len(nm.get(k, {})) > 1 else []) for k in on]
        hit = []
        for k, rects in got:
            for r in (rects or [None]):
                if [list(k), r] not in hit: hit.append([list(k), r])
        key = f"p{s['page']}#{s['entries'][0]['n']}" if s['entries'] else ''
        fixed = False
        if game in MAPSONLY: hit = []
        for kk in (s['title'], key, f"{key}#{len(s['entries'])}"):
            if kk in MAPS.get(game, {}):
                hit = [[k[:2], k[2:] or None] for k in MAPS[game][kk]]
                fixed = True
        fix = FIX.get(game, {})
        out.append({'title': s['title'], 'maps': hit, 'fixed': fixed,
                    'entries': [dict({'n': e['n'], 'boxes': fix.get((s['title'], e['n']), e['boxes'])},
                                     **({'alias': e['alias']} if e.get('alias') else {})) for e in s['entries']]})
    # (a map keyed by one section only: all of it - its pieces' blank squares between too)
    count = {}
    for o in out:
        for k in {tuple(h[0]) for h in o['maps']}: count[k] = count.get(k, 0) + 1
    for o in out:
        m = []
        for k, r in o['maps']:
            r = r if count[tuple(k)] > 1 or (o['fixed'] and r) else None
            if [k, r] not in m: m.append([k, r])
        o['maps'] = m
        o.pop('fixed')
    # (the MediaBox's height: pdftotext -bbox measures from its top, the engine from its foot - a page cropped
    # inside it, Secret's 26, isn't the "size" pdfinfo gives)
    info = subprocess.run(['pdfinfo', '-box', '-f', '1', '-l', str(pages), pdf], capture_output=True, text=True).stdout
    heights = {int(a): float(b) for a, b in re.findall(r'Page\s+(\d+) MediaBox:\s+[\d.]+\s+[\d.]+\s+[\d.]+\s+([\d.]+)', info)}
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
