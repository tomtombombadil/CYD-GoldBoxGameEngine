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

from keyread import all_lines, section


def main(pdf):
    n, heights, lines = all_lines(pdf, COLS)
    secs = []
    for title, maps, a, b in SECTIONS:
        out = section(lines, a, b, SKIP, READ)
        secs.append({'title': title, 'maps': [[m[:2], m[2:] or None] for m in maps], 'entries': out})
        print(f'{title}: {len(out)} entries', ' '.join(e['n'] + ('x%d' % len(e['boxes']) if len(e['boxes']) > 1 else '') for e in out))
    json.dump({'pages': n, 'heights': heights, 'sections': secs, 'by': 'keys_curse.py'},
              open(os.path.join(HERE, 'keys_CurseOfTheAzureBonds.json'), 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1])
