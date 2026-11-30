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

Teshwave (GEO6:69 on the Steam / GOG book's page 25): `teshwave_partial.json` - the regions placed so far (region ->
the offset added to its squares). Checked by eye: g19 (the rubbled room, its Exit at book 2,14 W = game 6,10 W, as Tom
said), g16 (the long corridor and its south leg), g17, g15, g21, g7, g10, g4, g3, g8. Not yet: the headstone yards.
