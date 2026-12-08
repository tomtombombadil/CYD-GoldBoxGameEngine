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
OVR = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'overrides.json')))
out = [HEAD]
tabs = []
for b, g in BOOKS:
    found = json.load(open(f'{WORK}/work/{b}_found.json'))
    rows = set()
    for nm, ms in found.items():
        geo, block = (int(v) for v in nm[3:].split('_'))
        for x, y, n, _, _ in ms:
            if 0 <= x <= 255 and 0 <= y <= 255: rows.add((geo, block, y, x, n))
    # (overrides.json: the maps looked over by eye - a number the reading missed added, a wrong one taken out)
    for nm, e in OVR.get(b, {}).items():
        geo, block = (int(v) for v in nm[3:].split('_'))
        for x, y, n in e['del']: rows.discard((geo, block, y, x, n))
        for x, y, n in e['add']: rows.add((geo, block, y, x, n))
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
