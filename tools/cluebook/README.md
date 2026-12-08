# The cluebook checker (a developer's tool - nothing of it is built into the engine)

Tom, 2026-11-27: "the Cluebooks contain maps! Accurate maps with legends and markers ... I would like to see our
maps improved". This reads the player's own cluebook PDFs (never in this repo) and compares their maps with the
engine's own reading of the game's GEO files - to put the engine's wall / door rules right.

- `geotxt.cpp` - the engine's maps as text (each square's sides: wall type, door code, passage) and each map's
  plain wall types. Build: `g++ -std=c++17 -O1 -Isrc -o geotxt tools/cluebook/geotxt.cpp src/engine/*.cpp`;
  run: `geotxt <the game's GEO*.DAX> > geo_<game>.txt`.
- `scalefind.py <cluebook.pdf> <geo.txt>` - the book's square size (pixels at 100 dpi): each of the game's maps
  drawn at sizes 15 - 30 and slid over the busiest pages.
- `findmaps.py <cluebook.pdf> <geo.txt> <sizes at 150 dpi> "" <out.json>` - every map's best place in the book:
  its walls correlated with the page's straight lines (FFT); score = the share of its walls on a drawn line less
  the share of its open sides on one. `summary.py <game>` lists them.
- `crops.py`, `kind2.py`, `exemplar.py`, `rulecheck.py` - reading each side (wall, door, secret door ...) at a
  found map; not reliable yet (see docs/TODO.md).

Needs Python 3 with numpy, scipy, Pillow, and poppler's pdftoppm / pdftotext / pdfinfo.

Found so far (the Steam cluebooks, 2026-11-27; a square's size in pixels at 100 dpi in brackets), score >= 0.5 -
most at 0.85 - 0.98, the next best map far lower: Curse 10 of 16 maps (20), Pool of Radiance 19 of 29 (20), Secret
10 of 17 (25 - its compressed 130 dpi copy reads well), Champions 13 of 15 (20), Death Knights 14 of 19 (25.5),
Gateway 20 of 30 (23.5), Treasures (24.5) still to finish, Pools of Darkness 2 of 32 (20 - each map drawn as four
8 x 8 quarters apart: quarters to be tried). The Dark Queen's maps (HLIB, GEO.GLB) not yet. The rest: wilderness
maps, maps drawn in pieces, parts of maps.

Reading the sides (2026-11-27): `readall.py <game> <pdf> 0.6` registers each found map closely (`refine.py`: the
engine's walls on the drawn lines, at 200 dpi) and reads each side (`sides.py`: the line found at the side's ends,
then the middle - a box breaks the line and has long straight edges, a hook or arch leaves it whole); `compare.py`
counts the engine's codes against them. The game's own pictures: `mapload.cpp` (each area script's map and wall
sets - ecl::find_map_load), `looks.cpp` (each map's 15 wall types' pictures, hashed: alike = the same look),
`wallpic.cpp` (a wall block's five pieces drawn head-on, PPM). The last two #include engine/view3d.cpp (its piece()
is file-local) - a developer's tool's licence, never the engine's way.

Straightening and markers (2026-11-27, Tom: the scans curve near the binding): `warp.py <game> <pdf>` fits each
read map's grid as drawn - X(u, v) from the up-and-down walls, Y(u, v) from the across ones, degree-3 polynomials in
the grid's own coordinates - from read_<game>.json (rms under 1 px at 200 dpi; the bend up to 6.5 px, a sixth of a
square, in Champions); `markers.py <game> <pdf> [maps]` reads the numbers in the squares of the straightened
picture (digit-sized ink, tesseract) - not reliable enough yet (about two thirds right on Champions' map 80).

Maps drawn in pieces (2026-11-28, Tom: Curse's Tilverton City / Thieves' Guild halves, its Sewers' strips):
`piecefind.py <pdf> <geo.txt> 20 <pages> <blocks> <out.json> [WxH,...]` - every full-height / full-width strip of each
map (or, with sizes, every place of a piece that size - a tower's levels) against each page; `assign.py <pdf> <geo.txt>
<block> 20 page:ox:oy ...` - which piece draws each square (the square inside the piece's drawing - its sides ringed
with ink - and its walls on the lines), as rectangles; the result checked by eye goes into `pieces_<game>.json`;
`piecewarp.py <game> <pdf>` fits each piece's grid (pwarp_<game>.json), which maketable.py turns into a row a
rectangle. `makemaps.cpp` runs the engine's cluebook::make on the PC (the pictures: scratch only).

The Dark Queen (GEO.GLB's maps, any size, no grid in its book): `glbtxt.cpp` (its maps as text), `queen.py search`
(a map's walls against a page box's lines, any size and place), `pieces_QUEEN.json` (the places found, our names),
`queen.py table` (the grids fitted, the Queen's rows written into cluebook_tables.cpp - maketable.py keeps them),
`queen.py overlay` (each piece's walls over its page, to check by eye).

Pieces inside maps already found (2026-11-28): `missing.py`-style check (a table map's squares whose game walls the
drawing lacks), that region looked for on every page (a rectangle template, FFT); `piecefind.py` with DOWN=2 halves the
pages for the strip search of every map left out (four times quicker). Each find is checked by eye: the page cut at
the place beside the game's walls, then the pieces put together beside the game's map. `pieces_<game>.json` carries
`_c`, the book's square at 100 dpi.

The keys (each map's numbered entries): `legend2.py <tables.cpp> <game> <pdf> [p0 p1]` (legend_<game>.json - each
section's entries and the boxes their words are in, from the text layer's lines in columns), `keys.py join` (the
sections joined to the maps by their names; FIX for what the text layer misleads - keys_<game>.json, committed),
`keys.py table src/engine/cluebook_keys.cpp`. `markfind.py`: the number words the text layers have on the maps (the
markers' squares - a first look).
Each book's way (legend2.py's LAST / HEADED / SEQ / LOSTGAP / LOSTFIX, keys.py's MAPS / MAPSONLY / PAGEJOIN / FIX):
the Dark Queen, Pools of Darkness, Champions, Death Knights - "Synopsis ... Map Locations" (Knights' "8." / "10 ."
numbers); Pool of Radiance - "Map Locations" sections named by their page; Treasures, Gateway - "Events"; Secret - a
section at each heading, the mines' lettered Common Events, joined by "p<page>#<first entry>"; Curse - runs of numbers
(an entry 1 starts a section), its italic numbers lost in the gutter placed by order, joined by
"p<page>#<first>#<count>" with each place's squares. Secret's book: the player's full 30 MB file (the cropped pages'
boxes go by the MediaBox). The GOG books are the Steam scans (the same words, the same places) - but GOG Secret and GOG
Gateway, which have no text layer and no maps yet. keys_<game>.json are the outputs checked by eye: a re-run with
today's tools differs in a few boxes for the books done first (kept as checked).

GOG Secret's and GOG Gateway's books (Tom, 2026-12-04: not recognised on his RG DS - scans of their own, no text
layer): the same book printed in the same places, so `gog.py` carries each checked Steam row onto the GOG page -
`gog_pages.py` the page pictures (scratch), `gog.py rows` the Steam rows, `gog.py carry` (SIFT features near the map,
a homography, the grid's points carried, then the game's walls snapped to the drawn lines and the degree-3 grid
fitted again; Gateway's pages found by themselves - `auto`, Steam page n is GOG page n - 1), `gog.py overlay` (each
map's walls over the GOG page, checked by eye), `gog.py table` (the rows, each with the Steam book's name for it -
there is no text to read one from). Their Book rows have `text` false: no keys (the words would have to come from
somewhere other than the player's book). Results: Secret's 21 rows and Gateway's 20 within a few hundredths of
the Steam fits' wall scores, most above them (the 1-bit / larger scans); the maps the Steam books draw unlike the
game (Secret's GEO2:66 lower half, GEO3:96) no worse than Steam's.


Checking the keys (2026-12-08, Tom: "Note where the headings are in the text. That's where each map's marker text
starts"): `keycheck.py <game id> <pdf>` flags what to look at, `keyread.py` reads a section by its place in the
reading order (`keys_curse.py` - all of Curse; `keys_champions.py` - Champions' indented entries; one-off sections
of other books were read with it and written into their keys_<game>.json with a 'fix' note). keys.py `join` would
put the first readings back for Curse: don't.
