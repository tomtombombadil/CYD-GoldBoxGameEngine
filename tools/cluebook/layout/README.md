# Maps laid out as the cluebooks lay them out (Tom, 2026-11-30 - work in progress)

The games pack a place's parts into one 16 x 16 map and join them by portal doors and stairs (each door's step script
sets the party's square: the engine's `play::map_portal`, listed by the playsim's `%` token). The cluebooks draw the
place as it really is (Curse's Teshwave ruins: 24 x 15). These scratch tools find where each part of the game's map
goes in the book's drawing. Paths in them are a scratch session's (/tmp/fc, the Curse book at 150 dpi) - set them.

- `regions.py <geo.txt> <block> <portals.txt> <out.json>` - the map cut into regions at its portal sides (open sides
  and ordinary doors join squares).
- `render_regs.py` - the regions and each portal's target drawn (a PNG).
- `bookgrid.py` - the book's drawn grid read: each cell side's ink (a wall's dark blue; the grid's dots and the
  headstones' ovals are the noise). Its grid: the column numbers' places in the text layer, rows by eye.
- `place.py`, `fill.py` - each region's best place in the book's grid (its walls on the drawn lines, its open sides
  off them); `fill.py` places the rest inside the drawing, never over a placed region.
- `solve.py`, `groups.py`, `unfold.py` - the portals' offsets between regions (they disagree in places: a door may lead
  to a square drawn twice; the book is the judge).
- `overlay.py` - the placed regions' walls drawn in red over the book's page - checked by eye.

- `beam.py` (a beam search over every region's best places and the portals' offsets), `prop.py` (outward from
  trusted regions along the portals, each place checked against the book's ink: `TH`), `rest.py` (the free places
  left for the unplaced), `adj.py` (does a door between regions keep their offset? - in Teshwave almost never: the
  doors are the joins), `brooms.py` (the book's drawn rooms not yet covered), `sc.py` (one place's score).

Teshwave (GEO6:69 on the Steam / GOG book's page 25): `teshwave_regions.json` (the regions, by `regions.py`) and
`teshwave.json` (region -> the offset added to its squares). 15 regions, every one checked by eye on the overlay:
g19 (the rubbled room, its Exit at book 2,14 W = game 6,10 W, as Tom said), g16, g7, g10, g6, g13, g15, g27, g3, g31
by the portals out from g19 / g16; g23 (the headstone yard, book 5 - 8 x 6 - 9: the portal g19 -> g23, its score
low only for the headstones' ink), g17, g21, g8, g2 by the book's lines. Left: g2 and g17 share book 5,2 - 5,3 (the
book's corridor top; g2's 5,1 and 8,0 are off the drawing - the book and the game differ there); the book's 2,7 -
2,8, its east room (21 - 23, 10 - 11) and the low room (9 - 14, 12 - 13) have no region that fits - their squares
stay on our own drawn map. The other regions (g0, g1, g4, g5 ...) are places the book doesn't draw on this page.
