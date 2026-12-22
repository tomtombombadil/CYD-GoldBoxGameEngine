"""Champions of Krynn's Flying Citadel tower levels, a map of their own each (Tom, 2026-12-21: "complete all those map
functions"). Prints the cluebook_tables.cpp rows for GEO3 blocks 202 - 219 (paste after GEO3:96's rows in kMaps4) and
the overrides.json entries for their markers. Positions only.

The game plays the seventeen tower levels in two 2 x 2 boxes of GEO3:96 - box A at 9 - 10, 8 - 9, box B at 9 - 10,
10 - 11 (the Wind Captain's Chamber at 11 - 12, 10 - 11 is its own) - its script 96 moving the party between them by
the stairs: the level in 0x4C05 (the book's own level number: the ground 1), the tower in 0x4C06 (0 west, 1 east,
2 the main tower); the stairs of box A lead to box B and back (events 9 / 10 in A, 11 / 12 in B; GEO3:96's tables 9C13
/ 9C2B). Up from the ground the west and main towers' level 2 is in A, the east tower's in B - so the west's and main's
even levels are in A, the east's odd levels. The cluebook (Steam, page 25) draws each level as its own box, numbered:
the west tower's levels 2 - 6 are 2 - 6, the east's 8 - 12, the main tower's 2 - 7 are 14 - 19 (20 the Wind Captain's).
play::map_source gives block 200 + that number while the party is in a box, so the front ends show that level's own
drawing (its stairs, its number) and its marker; the other box is drawn from the game's map (page 0).

Box places on page 25 (150 dpi, the 1650 x 1273 picture; their top left corners found by matching the west tower's
level 2 box - the table's own GEO3:96 row - over the page):
"""
W, H = 1650, 1273
ROW = {'W': [(927, 387), (1011, 386), (1096, 385), (1181, 385), (1265, 386)],
       'E': [(927, 502), (1011, 501), (1096, 501), (1181, 501), (1265, 502)],
       'M': [(926, 623), (1011, 624), (1096, 624), (1181, 625), (1265, 625), (1350, 632)]}
# The table's GEO3:96 tower rows: box A drawn from the west tower's level 2 (its corner 927, 387), box B from level 3
# (1011, 386) - their grids, moved to another box's corner, give that box's
A = ([0.411456, -0.00332352, 0, 0, 0.27054, 0, 0, 0, 0, 0], [0.128638, 0.354667, 0, 0, -0.00296282, 0, 0, 0, 0, 0], (927, 387))
B = ([0.462597, -0.00332352, 0, 0, 0.27054, 0, 0, 0, 0, 0], [0.0837494, 0.354667, 0, 0, -0.00296282, 0, 0, 0, 0, 0], (1011, 386))
TOWER = {'W': ('Western Tower', 0), 'E': ('Eastern Tower', 6), 'M': ('Main Tower', 12)}
BOX = {'A': (9, 8, 11, 10), 'B': (9, 10, 11, 12)}


def box(t, level):
    """the box a level is played in: the west's and main's even levels in A, the east's odd ones"""
    even = level % 2 == 0
    return 'A' if (even if t != 'E' else not even) else 'B'


def f(v):
    s = f'{v:.6g}'
    return s + ('f' if ('.' in s or 'e' in s) else '.0f')


def levels():
    for t, corners in ROW.items():
        name, base = TOWER[t]
        for i, (x, y) in enumerate(corners):
            level = i + 2
            yield t, name, level, base + level, (x, y)


def rows(base_rows):
    """base_rows: GEO3:96's rows as text (the table's), the two Tower Levels rows left out"""
    out = []
    for t, name, level, n, (x, y) in levels():
        b = box(t, level)
        cx, cy, (rx, ry) = A if b == 'A' else B
        cx = list(cx)
        cy = list(cy)
        cx[0] += (x - rx) / W
        cy[0] += (y - ry) / H
        x0, y0, x1, y1 = BOX[b]
        o0, p0, o1, p1 = BOX['B' if b == 'A' else 'A']
        block = 200 + n
        for r in base_rows:
            out.append(r.replace('{3, 96, ', f'{{3, {block}, ', 1).replace('// GEO3.DAX:96', f'// GEO3.DAX:{block}'))
        out.append(f'    {{3, {block}, 25, {{{", ".join(f(v) for v in cx)}}}, {{{", ".join(f(v) for v in cy)}}}, {{0, 0, 0, 0}}, '
                   f'"Flying Citadel, {name}, Level {level}", {x0}, {y0}, {x1}, {y1}}},   // GEO3.DAX:{block} '
                   f'({name} level {level}: play::map_source)')
        out.append(f'    {{3, {block}, 0, {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}}, '
                   f'{{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}}, {{0, 0, 0, 0}}, '
                   f'"Flying Citadel, Tower Levels", {o0}, {p0}, {o1}, {p1}}},   // GEO3.DAX:{block}')
    return out


def markers():
    """overrides.json's champions entries: each level's block like GEO3:96, the boxes' numbers out, its own in"""
    out = {}
    for t, name, level, n, _ in levels():
        x0, y0, x1, y1 = BOX[box(t, level)]
        out[f'GEO3_{200 + n}'] = {'like': 'GEO3_96', 'drop': [[9, 8, 11, 12]],
                                  'add': [[x, y, n] for y in range(y0, y1) for x in range(x0, x1)], 'del': []}
    return out


if __name__ == '__main__':
    import json, re, sys
    src = open('src/engine/cluebook_tables.cpp').read().split('\n')
    i = src.index('const Map kMaps4[] = {')
    j = src.index('};', i)
    base = [l for l in src[i:j] if l.startswith('    {3, 96, ') and 'Tower Levels' not in l]
    if sys.argv[1:] == ['markers']:
        print(json.dumps(markers(), indent=1))
    else:
        print('\n'.join(rows(base)))
