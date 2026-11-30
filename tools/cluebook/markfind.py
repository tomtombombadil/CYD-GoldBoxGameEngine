"""The cluebooks' numbered markers from their PDFs' text layers: each number word the text layer has inside a map's
drawn squares, put on its square through the map's grid in src/engine/cluebook_tables.cpp (the device's own grids).
Positions only - the numbers and squares; the words they stand for stay in the player's PDF.

    markfind.py <src/engine/cluebook_tables.cpp> <game id>:<pdf> ...   -> markfind_<game id>.json, a summary

A marker is a word of 1 - 3 characters: digits with a letter after (49A) or before (A1 - the Dark Queen's), or a
letter alone is left out (the books' keys and exits). Its square: the grid inverted at the word's middle."""
import sys, re, json, subprocess
import numpy as np

TERMS = [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (2, 0), (2, 1), (3, 0)]


def basis(u, v):
    u, v = np.asarray(u, float) / 16.0, np.asarray(v, float) / 16.0
    return np.stack([u ** i * v ** j for i, j in TERMS], -1)


def tables(path):
    """{game id: {'pages', 'picture', 'rows': [row]}} from the generated C++"""
    src = open(path).read()
    arrays = {}
    for name, body in re.findall(r'const Map (\w+)\[\] = \{\n(.*?)\n\};', src, re.S):
        rows = []
        for line in body.split('\n'):
            m = re.match(r'\s*\{([^,]+), (\d+), (\d+), \{([^}]*)\}, \{([^}]*)\}, \{[^}]*\}, ("(?:[^"\\]|\\.)*"|nullptr)(.*)\},',
                         line)
            if not m: continue
            geo = 255 if 'kGlb' in m.group(1) else int(m.group(1))
            f = lambda t: [float(x.rstrip('f')) for x in t.split(',')]
            rest = [int(x) for x in re.findall(r'-?\d+', m.group(7))]
            x0, y0, x1, y1 = (rest + [0, 0, 16, 16])[:4] if len(rest) >= 4 else (0, 0, 16, 16)
            pic = rest[4] if len(rest) > 4 else 0
            w, h = (rest[5], rest[6]) if len(rest) > 6 else (16, 16)
            rows.append({'geo': geo, 'block': int(m.group(2)), 'page': int(m.group(3)), 'cx': f(m.group(4)),
                         'cy': f(m.group(5)), 'rect': (x0, y0, x1, y1), 'pic': pic, 'w': w, 'h': h})
        arrays[name] = rows
    books = {}
    for game, pages, asp, name, n, pic in re.findall(
            r'\{games::Game::(\w+), (\d+), ([\d.]+)f, (\w+), (\d+), (\d)\}', src):
        books[game] = {'pages': int(pages), 'picture': int(pic), 'rows': arrays[name]}
    return books


def words(pdf, page):
    """the page's words: (x middle, y middle as fractions of the page, text)"""
    out = subprocess.run(['pdftotext', '-bbox', '-f', str(page), '-l', str(page), pdf, '-'], capture_output=True,
                         text=True).stdout
    pw, ph = map(float, re.search(r'<page width="([\d.]+)" height="([\d.]+)"', out).groups())
    res = []
    for x0, y0, x1, y1, t in re.findall(
            r'<word xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">([^<]*)</word>', out):
        res.append(((float(x0) + float(x1)) / 2 / pw, (float(y0) + float(y1)) / 2 / ph, t,
                    (float(y1) - float(y0)) / ph))
    return res


MARK = re.compile(r'^(\d{1,2}[A-Z]?|[A-Z]{1,2}\d{1,2})$')


def invert(row, fx, fy):
    """the grid point (u, v) at page fraction (fx, fy), searched over the row's squares; None when outside"""
    x0, y0, x1, y1 = row['rect']
    us, vs = np.meshgrid(np.linspace(x0, x1, 4 * (x1 - x0) + 1), np.linspace(y0, y1, 4 * (y1 - y0) + 1))
    B = basis(us.ravel(), vs.ravel())
    X, Y = B @ np.array(row['cx']), B @ np.array(row['cy'])
    d = (X - fx) ** 2 + (Y - fy) ** 2
    i = int(np.argmin(d))
    u, v = us.ravel()[i], vs.ravel()[i]
    for _ in range(6):     # (Newton from the nearest point)
        e = 1e-3
        b0 = basis([u], [v])[0]
        bx, by = basis([u + e], [v])[0], basis([u], [v + e])[0]
        p = np.array([b0 @ row['cx'], b0 @ row['cy']])
        J = np.array([[(bx - b0) @ row['cx'] / e, (by - b0) @ row['cx'] / e],
                      [(bx - b0) @ row['cy'] / e, (by - b0) @ row['cy'] / e]])
        try:
            du = np.linalg.solve(J, np.array([fx, fy]) - p)
        except np.linalg.LinAlgError:
            break
        u, v = u + du[0], v + du[1]
    if not (x0 <= u < x1 and y0 <= v < y1): return None
    return u, v


def find(book, pdf):
    maps = {}
    cache = {}
    for row in book['rows']:
        if not row['page'] or book['picture']: continue
        if row['page'] not in cache: cache[row['page']] = words(pdf, row['page'])
        key = f"{row['geo']}:{row['block']}"
        for fx, fy, t, hgt in cache[row['page']]:
            t = t.strip('.,:;()')
            if not MARK.match(t): continue
            uv = invert(row, fx, fy)
            if uv is None: continue
            maps.setdefault(key, []).append([t, int(uv[0]), int(uv[1]), round(uv[0] % 1, 2), round(uv[1] % 1, 2)])
    return maps


if __name__ == '__main__':
    books = tables(sys.argv[1])
    for spec in sys.argv[2:]:
        game, pdf = spec.split(':', 1)
        m = find(books[game], pdf)
        json.dump(m, open(f'markfind_{game}.json', 'w'), indent=0)
        print(game, len(m), 'maps,', sum(len(v) for v in m.values()), 'markers')
