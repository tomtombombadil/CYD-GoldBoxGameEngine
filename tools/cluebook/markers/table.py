"""src/engine/cluebook_markers.cpp from classify.py's work/<book>_found.json (run from the repo's root)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from find import WORK

BOOKS = [('poolrad', 'PoolOfRadiance'), ('curse', 'CurseOfTheAzureBonds'), ('secret', 'SecretOfTheSilverBlades'),
         ('pools', 'PoolsOfDarkness'), ('champions', 'ChampionsOfKrynn'), ('knights', 'DeathKnightsOfKrynn'),
         ('queen', 'DarkQueenOfKrynn'), ('gateway', 'GatewayToTheSavageFrontier'),
         ('treasures', 'TreasuresOfTheSavageFrontier')]
HEAD = '''// The cluebooks' numbered markers: which square of each map carries which number (Tom, 2026-11-28: "a matrix of our
// own ... game, map, square, marker number"; 2026-12-07: the app's Map Markers view - a tap on a marker finds its
// entry, an entry lights its squares). Made by tools/cluebook/markers/ (find.py, classify.py, table.py) from the Steam
// books' map pictures: the printed digits read, each number kept only where its map's key has it. Positions only.
// x, y: the square on the book's grid (the map picture's - the game's own square but on a map laid out as the book
// draws it).
#include "engine/cluebook.h"

namespace cluebook {
namespace {'''
TAIL = '''int markers(games::Game game, uint8_t geo, uint8_t block, const Marker** first)
{
    for (int b = 0; b < kMarkerBookCount; ++b) {
        if (kMarkerBooks[b].game != game) continue;
        const Marker* m = kMarkerBooks[b].at;
        int i = 0, n = 0;
        while (i < kMarkerBooks[b].n && !(m[i].geo == geo && m[i].block == block)) ++i;
        while (i + n < kMarkerBooks[b].n && m[i + n].geo == geo && m[i + n].block == block) ++n;
        if (first) *first = n ? m + i : nullptr;
        return n;
    }
    if (first) *first = nullptr;
    return 0;
}

}  // namespace cluebook
'''
NEAR = 0.2


def grids(book):
    """each map's size in squares, from makemaps' list (<book>.txt: "GEO2.DAX:20 square 30, 546 x 546")"""
    import re
    from find import MARGIN
    out = {}
    for line in open(f'{WORK}/{book}.txt'):
        m = re.match(r'GEO(\d+)\.\w+:(\d+) square (\d+), (\d+) x (\d+)', line)
        if m: out[f'GEO{m.group(1)}_{m.group(2)}'] = (int(round(int(m.group(4)) / int(m.group(3)) - 2 * MARGIN)), int(round(int(m.group(5)) / int(m.group(3)) - 2 * MARGIN)))
    return out


OVR = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'overrides.json')))
out = [HEAD]
tabs = []
for b, g in BOOKS:
    found = json.load(open(f'{WORK}/work/{b}_found.json'))
    rows = set()
    size = grids(b)
    for nm, ms in found.items():
        geo, block = (int(v) for v in nm[3:].split('_'))
        gone = {tuple(v) for v in OVR.get(b, {}).get(nm, {}).get('del', [])}
        gw, gh = size.get(nm, (256, 256))
        for x, y, n, cx, cy in ms:
            if (x, y, n) in gone or not (0 <= x <= 255 and 0 <= y <= 255): continue
            # (Tom, 2026-12-08: "For mid-room numbers, highlight all the touched squares ... in the intersection of a
            # 2x2 square room, highlight all four" - a number printed on a line between squares, within a fifth of a
            # square of it, is on the squares both sides)
            xs, ys = {x}, {y}
            fx, fy = cx - int(cx), cy - int(cy)
            if fx < NEAR: xs.add(int(cx) - 1)
            if fx > 1 - NEAR: xs.add(int(cx) + 1)
            if fy < NEAR: ys.add(int(cy) - 1)
            if fy > 1 - NEAR: ys.add(int(cy) + 1)
            xs.add(int(cx)); ys.add(int(cy))
            for u in xs:
                for v in ys:
                    if 0 <= u < gw and 0 <= v < gh: rows.add((geo, block, v, u, n))
    # (overrides.json: the maps looked over by eye - a number the reading missed added, a wrong one taken out)
    for nm, e in OVR.get(b, {}).items():
        geo, block = (int(v) for v in nm[3:].split('_'))
        for x, y, n in e['add']: rows.add((geo, block, y, x, n))
    # (a map of the tables' own drawn on another - the Flying Citadel's tower levels, tools/cluebook/citadel.py: "like"
    # takes that map's numbers, less those in its "drop" rectangles [x0, y0, x1, y1])
    for nm, e in OVR.get(b, {}).items():
        if 'like' not in e: continue
        geo, block = (int(v) for v in nm[3:].split('_'))
        lg, lb = (int(v) for v in e['like'][3:].split('_'))
        for g2, b2, y, x, n in list(rows):
            if (g2, b2) != (lg, lb): continue
            if any(x0 <= x < x1 and y0 <= y < y1 for x0, y0, x1, y1 in e.get('drop', [])): continue
            rows.add((geo, block, y, x, n))
    out.append(f'const Marker kMarkers{g}[] = {{')
    line = '   '
    for geo, block, y, x, n in sorted(rows):
        cell = f' {{{geo}, {block}, {x}, {y}, {n}}},'
        if len(line) + len(cell) > 118:
            out.append(line); line = '   '
        line += cell
    out += [line, '};']
    tabs.append((g, len(rows)))
out += ['}  // namespace', '', 'const MarkerBook kMarkerBooks[] = {']
out += [f'    {{games::Game::{g}, kMarkers{g}, {n}}},' for g, n in tabs]
out += ['};', f'const int kMarkerBookCount = {len(tabs)};', '', TAIL]
open('src/engine/cluebook_markers.cpp', 'w').write('\n'.join(out))
print(sum(n for _, n in tabs), 'markers', tabs)
