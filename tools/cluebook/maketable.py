"""src/engine/cluebook_tables.cpp from the checker's results - positions only, nothing of the books' text or pictures:
each edition of a cluebook (its game, page count and page size), each map found in it (its GEO file and block, the
page, the straightened grid's two polynomials as fractions of the page picture, the box the area's name is printed
in, in points from the page's foot). The device reads the name's words and cuts the picture from the player's own PDF.

    maketable.py <out.cpp> <game id>:<geo name>:<pdf>[:min score] ...
    e.g. maketable.py src/engine/cluebook_tables.cpp ChampionsOfKrynn:Champions_of_Krynn:/tmp/cb/steam/Champions/Cluebook.pdf

Needs warp_<geo name>.json and read_<geo name>.json in the current folder, poppler's pdfinfo / pdftotext."""
import sys, json, re, subprocess
import numpy as np
from warp import ev

DPI = 200

# The names whose text layer the books' OCR misread (Tom, 2026-11-26: the journals' misreadings are put right by a
# table - the same here): the name as the book prints it. "" - none shown (the line read isn't the name).
NAME_FIX = {
    'POOLRAD': {'GEO3.DAX:0': 'Civilized Area, New Phlan', 'GEO2.DAX:9': 'Stojanow Gate', 'GEO3.DAX:14': 'Kovel Mansion',
                'GEO4.DAX:2': 'Cadorna Textile House', 'GEO4.DAX:21': 'Sokal Keep', 'GEO6.DAX:1': "Buccaneers' Base",
                'GEO6.DAX:28': 'Outpost of Zhentil Keep', 'GEO8.DAX:29': "Kuto's Well",
                'GEO8.DAX:32': "Kuto's Well Catacombs", 'GEO1.DAX:31': 'Wealthy Area',
                'GEO4.DAX:10': 'Valhingen Graveyard', 'GEO8.DAX:16': 'Lizard Men Keep'},
    'CURSE': {'GEO2.DAX:4': 'The Fire Knife Hideout', 'GEO3.DAX:16': '', 'GEO4.DAX:32': 'Zhentil Keep',
              'GEO6.DAX:64': 'The Burial Glen', 'GEO6.DAX:66': 'The Ruins of Myth Drannor',
              'GEO6.DAX:67': 'The Grand Ruined Temple'},
    'SECRET': {'GEO2.DAX:50': 'Temple of Tyr', 'GEO1.DAX:16': 'New Verdigris', 'GEO1.DAX:33': 'Well of Knowledge', 'GEO2.DAX:68': 'Drider Base',
               'GEO3.DAX:81': 'Frost Giant Village', 'GEO3.DAX:96': 'Castle Entrance',
               'GEO3.DAX:98': "Dreadlord's Sanctum"},
    'Champions_of_Krynn': {'GEO2.DAX:50': 'Jelek', 'GEO2.DAX:48': 'Gargath', 'GEO2.DAX:67': 'Tomb of Sir Dargaard', 'GEO3.DAX:99': 'Ogre Base'},
    'Death_Knights_of_Krynn': {'GEO2.DAX:49': 'Tunnels Beneath Tower', 'GEO2.DAX:65': 'Kuo-Toa Slave Ship',
                               'GEO2.DAX:66': 'Gnome Village (Quazle)', 'GEO2.DAX:67': '',
                               'GEO3.DAX:97': 'Dargaard Keep Second Floor', 'GEO3.DAX:98': ''},
    'Gateway_to_the_Savage_Frontier': {'GEO2.DAX:3': 'Nesme', 'GEO4.DAX:11': 'Gundarlun', 'GEO5.DAX:16': 'Llorkh',
                                       'GEO3.DAX:7': 'Port Llast & Gallant Prince',
                                       'GEO3.DAX:9': 'Host Tower of the Arcane'},
    'Treasures_of_the_Savage_Frontier': {'GEO1.DAX:19': 'Secomber', 'GEO1.DAX:21': "Smuggler's Dock (Near Waterdeep)",
                                         'GEO1.DAX:26': '', 'GEO1.DAX:27': 'Orlumbor', 'GEO1.DAX:28': 'Neverwinter',
                                         'GEO1.DAX:29': 'Port Llast', 'GEO1.DAX:31': 'Luskan',
                                         'GEO1.DAX:33': 'Fireshear', 'GEO1.DAX:34': '',
                                         'GEO1.DAX:35': 'Ice Peak: Stage 1 - Aurilssbaarg',
                                         'GEO1.DAX:36': "Ice Peak: Stage 2 - Bjorn's Hold"},
    'Pools_of_Darkness': {'GEO1.DAX:83': 'Ruined City', 'GEO1.DAX:16': 'Phlan (East)', 'GEO1.DAX:64': 'Phlan (East)',
                          'GEO1.DAX:17': 'Phlan (West)', 'GEO1.DAX:22': 'Sasha and the Lands of Thar',
                          'GEO1.DAX:37': 'Vala vs. Vaasa', 'GEO1.DAX:21': 'Hill Giant Steading',
                          'GEO1.DAX:82': "Kalistes' Parlor (Upper Level)", 'GEO1.DAX:48': "Manshoon's Tower",
                          'GEO1.DAX:69': "Kalistes' Temple", 'GEO1.DAX:66': 'Nacacia and Myth Drannor',
                          'GEO1.DAX:65': 'The Palace of Gothmenes'},
}


GAME_ID = {'POOLRAD': 'PoolOfRadiance', 'CURSE': 'CurseOfTheAzureBonds', 'SECRET': 'SecretOfTheSilverBlades',
           'Pools_of_Darkness': 'PoolsOfDarkness', 'Champions_of_Krynn': 'ChampionsOfKrynn',
           'Death_Knights_of_Krynn': 'DeathKnightsOfKrynn', 'Gateway_to_the_Savage_Frontier': 'GatewayToTheSavageFrontier',
           'Treasures_of_the_Savage_Frontier': 'TreasuresOfTheSavageFrontier'}


def layouts_cpp():
    """kLayouts from layout/rows.json: each laid-out map's squares on the book's grid (y * 16 + x -> v << 8 | u,
    0xFFFF: not drawn there). Two game squares may share a book square (where the book and the game differ)."""
    import os
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'layout')
    lay = os.path.join(here, 'rows.json')
    rows = json.load(open(lay)) if os.path.exists(lay) else {}
    L, T = [], []
    for g, rs in rows.items():
        if g == '_': continue
        for r in rs:
            if r.get('big'): continue      # (Secret's big areas: placed by the counters - play::big_pos - no squares' table)
            f, b = r['map'].split(':')
            num = int(re.search(r'(\d+)', f)[1]) if re.search(r'\d', f) else 0
            regs = json.load(open(os.path.join(here, r['regions'])))
            off = json.load(open(os.path.join(here, r['layout'])))
            at = [0xFFFF] * 256
            for k, (ox, oy) in sorted(off.items(), key=lambda kv: int(kv[0][1:])):
                for x, y in regs[k]:
                    u, v = x + ox, y + oy
                    if 0 <= u < r['w'] and 0 <= v < r['h'] and at[y * 16 + x] == 0xFFFF: at[y * 16 + x] = v << 8 | u
            nm = f'kAt_{num}_{b}'
            L.append(f'const uint16_t {nm}[256] = {{   // {r["map"]}')
            for y in range(16): L.append('    ' + ', '.join(f'0x{a:04X}' for a in at[y * 16:y * 16 + 16]) + ',')
            L.append('};')
            T.append(f'    {{games::Game::{GAME_ID[g]}, {num}, {b}, {r["w"]}, {r["h"]}, {nm}}},')
    return L, T


def page_info(pdf):
    """The page count and each page's size in points (they differ within a book: a cover, then spreads)."""
    t = subprocess.run(['pdfinfo', pdf], capture_output=True, text=True).stdout
    n = int(re.search(r'Pages:\s+(\d+)', t)[1])
    t = subprocess.run(['pdfinfo', '-f', '1', '-l', str(n), pdf], capture_output=True, text=True).stdout
    sizes = {int(a): (float(b), float(c)) for a, b, c in re.findall(r'Page\s+(\d+) size:\s+([\d.]+) x ([\d.]+)', t)}
    return n, sizes


def words(pdf, page):
    t = subprocess.run(['pdftotext', '-f', str(page), '-l', str(page), '-bbox', pdf, '-'], capture_output=True,
                       text=True).stdout
    out = []
    for m in re.finditer(r'xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">([^<]*)</word>', t):
        out.append((float(m[1]), float(m[2]), float(m[3]), float(m[4]), m[5]))
    return out


def name_box(pdf, page, cx, cy):
    """The line just above the map's column numbers, starting near its left edge: (x0, x1, y0, y1) in points from
    the page's top - or None. The column numbers' row is the first line above the grid."""
    pts = 72.0 / DPI
    gx0, gy0 = float(ev(cx, 0, 0)) * pts, float(ev(cy, 0, 0)) * pts
    gx1 = float(ev(cx, 16, 0)) * pts
    sq = (gx1 - gx0) / 16
    cand = [w for w in words(pdf, page) if gy0 - 5 * sq < w[3] < gy0 - 0.2 * sq and gx0 - 1.5 * sq < w[0] < gx1]
    if not cand: return None
    rows = {}
    for w in cand: rows.setdefault(round((w[1] + w[3]) / 2 / (sq * 0.4)), []).append(w)
    lines = sorted(rows.values(), key=lambda r: -max(w[3] for w in r))
    for ln in lines:
        text = ' '.join(w[4] for w in sorted(ln))
        if re.fullmatch(r'[\d ]+', text): continue          # (the column numbers)
        if not re.search(r'[A-Za-z]{3}', text): continue
        return (min(w[0] for w in ln) - 2, max(w[2] for w in ln) + 2, min(w[1] for w in ln) - 2,
                max(w[3] for w in ln) + 2, text)
    return None


def largest_picture(pdf, page, rank=0):
    """A page whose map is a picture of its own on a page of type and strips (Steam Gateway): that picture's place
    on the page render at DPI - (x, y, scale: render pixels a picture pixel, w, h) - found by matching the picture
    against the render."""
    import tempfile, os
    from PIL import Image
    from scipy.signal import fftconvolve
    t = subprocess.run(['pdfimages', '-list', '-f', str(page), '-l', str(page), pdf], capture_output=True, text=True).stdout
    rows = [l.split() for l in t.splitlines()[2:] if l.strip()]
    # (the rank-th largest - equal sizes in the page's order, as the engine's map_picture)
    order = sorted(range(len(rows)), key=lambda i: (-int(rows[i][3]) * int(rows[i][4]), i))
    if rank >= len(order): return None
    best = rows[order[rank]]
    num, w, h, ppi = int(best[1]), int(best[3]), int(best[4]), float(best[12])
    with tempfile.TemporaryDirectory() as td:
        subprocess.run(['pdfimages', '-f', str(page), '-l', str(page), '-png', pdf, td + '/i'])
        subprocess.run(['pdftoppm', '-f', str(page), '-l', str(page), '-r', str(DPI), '-gray', '-png', pdf, td + '/r'])
        f = sorted(os.listdir(td))
        pic = [q for q in f if q.startswith('i-')]
        img = Image.open(os.path.join(td, sorted(pic)[num - min(int(q[2:5]) for q in pic)])).convert('L')
        ren = Image.open(os.path.join(td, [q for q in f if q.startswith('r-')][0])).convert('L')
    sc = DPI / ppi
    k = 4
    a = np.asarray(img.resize((max(1, int(w * sc / k)), max(1, int(h * sc / k))))).astype(float)
    b = np.asarray(ren.resize((ren.width // k, ren.height // k))).astype(float)
    a = 255 - a; b = 255 - b
    a -= a.mean(); b -= b.mean()
    c = fftconvolve(b, a[::-1, ::-1], mode='valid')
    oy, ox = np.unravel_index(np.argmax(c), c.shape)
    return ox * k, oy * k, sc, w, h


def flt(v):
    """a C float literal ("0.0f", never "0f")"""
    t = f'{v:.6g}'
    return t + ('f' if any(c in t for c in '.e') else '.0f')


def to_picture(pdf, page, cx, cy, x0=0, y0=0, x1=16, y1=16):
    """A grid (render pixels at DPI) as fractions of the page's picture its squares x0..x1, y0..y1 are in - a
    spread may hold two, a map a half; a grid a square or two past its picture's edge is the book's blank border.
    (fx, fy, rank) or None."""
    for rank in range(4):
        lp = largest_picture(pdf, page, rank)
        if lp is None: break
        ox, oy, sc, iw, ih = lp
        fx = cx / (sc * iw); fx[0] = (cx[0] - ox) / (sc * iw)
        fy = cy / (sc * ih); fy[0] = (cy[0] - oy) / (sc * ih)
        mx, my = ev(fx, (x0 + x1) / 2, (y0 + y1) / 2), ev(fy, (x0 + x1) / 2, (y0 + y1) / 2)
        gx0, gy0, gx1, gy1 = ev(fx, x0, y0), ev(fy, x0, y0), ev(fx, x1, y1), ev(fy, x1, y1)
        tol = 2.5 / 16 * (ev(fx, 16, 0) - ev(fx, 0, 0))
        if 0 < mx < 1 and 0 < my < 1 and gx0 > -tol and gy0 > -tol and gx1 < 1 + tol and gy1 < 1 + tol:
            return fx, fy, rank
    return None


def main():
    out = sys.argv[1]
    books = []
    for spec in sys.argv[2:]:
        parts = spec.split(':')
        game, g, pdf = parts[0], parts[1], parts[2]
        lo = float(parts[3]) if len(parts) > 3 and parts[3] != 'largest' else 0.6
        largest = 'largest' in parts[3:]
        n, sizes = page_info(pdf)
        rd = json.load(open(f'read_{g}.json'))
        wp = json.load(open(f'warp_{g}.json'))
        import os
        pieces = json.load(open(f'pwarp_{g}.json')) if os.path.exists(f'pwarp_{g}.json') else {}
        maps = []
        for name, w in sorted(wp.items(), key=lambda kv: (kv[1]['page'], kv[0])):
            if rd[name]['score'] < lo: continue
            f, b = name.split(':')
            num = int(re.search(r'(\d+)', f)[1]) if re.search(r'\d', f) else 0
            cx, cy = np.array(w['cx']), np.array(w['cy'])
            # (fractions of the page picture: the render was DPI dots an inch over the page's points)
            pw, ph = sizes[w['page']]
            rank = 0
            if largest:
                found = to_picture(pdf, w['page'], cx, cy)
                if not found:
                    print('  left out', name, 'grid outside its pictures'); continue
                fx, fy, rank = found
            else:
                fx = cx / (pw * DPI / 72.0)
                fy = cy / (ph * DPI / 72.0)
            nb = name_box(pdf, w['page'], cx, cy)
            if nb: nb = (nb[0], nb[1], ph - nb[3], ph - nb[2], nb[4])      # (y from the page's foot, as PDFs count)
            fix = NAME_FIX.get(g, {}).get(name)
            if name in pieces and any(pc['page'] for pc in pieces[name]): continue  # (drawn in pieces: below)
            maps.append((num, int(b), w['page'], fx, fy, nb, name, fix, None, rank))
        # The maps drawn in pieces (piecewarp.py's pwarp_<game>.json): a row a rectangle of each piece, its name ours
        for name, pcs in pieces.items():
            f, b = name.split(':')
            num = int(re.search(r'(\d+)', f)[1]) if re.search(r'\d', f) else 0
            for pc in sorted(pcs, key=lambda q: q['page'] == 0):    # (the squares the engine draws: last)
                for r in pc['rects']:
                    rank = 0
                    if pc['page'] == 0:
                        fx = fy = np.zeros(10)
                    elif largest:
                        found = to_picture(pdf, pc['page'], np.array(pc['cx']), np.array(pc['cy']), *r)
                        if not found:
                            print('  left out', name, r, 'outside its pictures'); continue
                        fx, fy, rank = found
                    else:
                        pw, ph = sizes[pc['page']]
                        fx = np.array(pc['cx']) / (pw * DPI / 72.0)
                        fy = np.array(pc['cy']) / (ph * DPI / 72.0)
                    maps.append((num, int(b), pc['page'], fx, fy, None, name, pc['name'] or None, tuple(r), rank))
        # The maps laid out as the book draws them (layout/rows.json: larger than 16 x 16, the game's squares placed
        # on the book's grid by src/engine/cluebook_layouts.cpp): a row each, its own grid's size
        lay = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'layout', 'rows.json')
        for r in (json.load(open(lay)).get(g, []) if os.path.exists(lay) else []):
            f, b = r['map'].split(':')
            num = int(re.search(r'(\d+)', f)[1]) if re.search(r'\d', f) else 0
            maps = [m for m in maps if m[6] != r['map']]
            maps.append((num, int(b), r['page'], np.array(r['cx']), np.array(r['cy']), tuple(r['name_box']) + ('',),
                         r['map'], r['name'], (0, 0, r['w'], r['h']), 0, (r['w'], r['h'])))
        maps = [m if len(m) == 11 else m + (None,) for m in maps]
        # (a map's rows in a row - its pieces put together - the maps in the order of their first page)
        firsts = {}
        for m in maps:
            if m[2]: firsts[m[6]] = min(firsts.get(m[6], 999), m[2])
        maps.sort(key=lambda m: (firsts[m[6]], m[6], m[2] == 0))
        p0 = min((m[2] for m in maps if m[2]), default=1)
        if largest:
            _, _, _, iw, ih = largest_picture(pdf, p0)
            books.append((game, n, iw / ih, maps, pdf, 1))
        else:
            books.append((game, n, sizes[p0][0] / sizes[p0][1], maps, pdf, 0))
    L = ['// Generated by tools/cluebook/maketable.py from the checker\'s results on the cluebooks - positions only:',
         '// the pages, the maps\' grids (fractions of the page picture) and the boxes their names are printed in.',
         '// Nothing of the books\' text or pictures; those are read from the player\'s own PDF. Do not edit.',
         '#include "cluebook.h"', '', 'namespace cluebook {', 'namespace {']
    for bi, (game, n, asp, maps, pdf, lg) in enumerate(books):
        L.append(f'const Map kMaps{bi}[] = {{')
        for num, b, page, fx, fy, nb, name, fix, rect, rank, size in maps:
            if rank and not rect: rect = (0, 0, 16, 16)
            if rect and not rank and tuple(rect) == (0, 0, 16, 16) and fix is not None and nb is None and page: rect = None
            box = f'{{{nb[0]:.1f}f, {nb[1]:.1f}f, {nb[2]:.1f}f, {nb[3]:.1f}f}}' if nb else '{0, 0, 0, 0}'
            L.append(f'    {{{num}, {b}, {page}, {{' + ', '.join(flt(v) for v in fx) + '}, {' +
                     ', '.join(flt(v) for v in fy) + f'}}, {box}, ' +
                     ('nullptr' if fix is None else '"' + fix.replace('"', '\\"') + '"') +
                     (f', {rect[0]}, {rect[1]}, {rect[2]}, {rect[3]}' if rect else '') + (f', {rank}' if rank and not size else '') + (f', {rank}, {size[0]}, {size[1]}' if size else '') +
                     f'}},   // {name}')
        L.append('};')
    LL, LT = layouts_cpp()
    L += LL
    L.append('}  // namespace')
    L.append('')
    L.append('const Book kBooks[] = {')
    for bi, (game, n, asp, maps, pdf, lg) in enumerate(books):
        L.append(f'    {{games::Game::{game}, {n}, {asp:.4f}f, kMaps{bi}, {len(maps)}, {lg}}},')
    L.append('};')
    L.append(f'const int kBookCount = {len(books)};')
    L.append('')
    L.append('const Layout kLayouts[] = {')
    L += LT
    L.append('};')
    L.append(f'const int kLayoutCount = {len(LT)};')
    L.append('')
    L.append('}  // namespace cluebook')
    # (the Dark Queen's rows are queen.py's, the GOG Secret / Gateway books' gog.py's: kept as they were)
    import os
    old = open(out).read() if os.path.exists(out) else ''
    text = '\n'.join(L) + '\n'
    for name in ['kMapsQueen'] + sorted(set(re.findall(r'const Map (kMapsGog\w+)\[\]', old))):
        q = re.search(r'const Map ' + name + r'\[\] = \{\n.*?\n\};\n', old, flags=re.S)
        qb = re.search(r'    \{games::Game::\w+, \d+, [\d.]+f, ' + name + r',.*\n', old)
        if q and qb:
            text = text.replace('}  // namespace\n\nconst Book kBooks[]', q.group(0) + '}  // namespace\n\nconst Book kBooks[]')
            text = text.replace('};\nconst int kBookCount', qb.group(0) + '};\nconst int kBookCount')
            text = re.sub(r'const int kBookCount = (\d+);', lambda mm: f'const int kBookCount = {int(mm.group(1)) + 1};', text)
    open(out, 'w').write(text)
    for game, n, asp, maps, pdf, lg in books:
        print(game, n, len(maps), 'maps,', sum(1 for m in maps if m[5]), 'names:',
              '; '.join(m[5][4] for m in maps if m[5])[:300], '-', sum(1 for m in maps if m[8]), 'piece rows')


if __name__ == '__main__':
    main()
