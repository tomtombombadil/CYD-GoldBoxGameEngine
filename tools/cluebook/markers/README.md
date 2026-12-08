# The cluebooks' numbered markers (cluebook_markers.cpp)

Which square of each map carries which number - positions only; the words are read from the player's own PDF.
A developer's tools (numpy, opencv, scikit-learn, Pillow); the map pictures are the books' - scratch only, never
in the repo.

    export MARKERS_WORK=/some/scratch            (holds <book>.txt, <book>/ and work/)
    makemaps <cluebook.pdf> <game number> $MARKERS_WORK/<book> > $MARKERS_WORK/<book>.txt     (tools/cluebook/makemaps.cpp)
    python3 find.py <book>                       the digit-sized pieces of ink of every map, a sheet of them by look
    python3 classify.py <book> ...               each piece named, numbers joined, set against each map's key
    python3 overlay.py <book> GEO2_1             a map with what was read on it, to look over
    python3 table.py                             src/engine/cluebook_markers.cpp from work/<book>_found.json

How a number is read (Tom, 2026-12-07: "view the maps at the highest resolution you can ... also sharpen the maps"):
the map picture - the scan's own resolution, 150 dpi in most books; no edition in hand is finer - enlarged to 64
pixels a square and sharpened; ink by a global and a local threshold (fainter print); the walls' long lines taken
out; pieces of a digit's size inside the grid; doors (the hollow boxes on the walls) and what lies on them left out;
a piece named by its likeness to printed digits (the machine's fonts), junk left out by cluster, then named again
by the book's own hand; touching digits cut where both halves read better; a thin 1 beside a digit kept; digits on
a line joined. Left out whole: a number with a letter against it ("15A", "Level 3") and one crowded by other ink
(a stair's sign over a digit) - a number half read is worse than none. Then the key: a number its map's (its
part's) key lacks is dropped, and a look-alike (a 5 the scan closed into a 6) is read as the number the key still
misses.

What it is (2026-12-08): 3,760 markers on 183 maps. **Looked over by eye** (overrides.json - rev.py's picture: the
map with its squares numbered and the reading on it): every map of the eight DAX games that had a key number found
nowhere - 79 maps - and three of the Dark Queen's; 262 numbers added by hand, 5 wrong ones taken out (a 10 read 13, a
door's stroke read 7, the Dark Queen's "E3" / "E4" read 13 / 14 and a corner of the frame read 1). A lettered number
("17A" ... "17L", "7b") is its number. What it is not: the 104 maps the reading found complete were not looked
over (one of the five checked before had a wrong number: precision is high, not perfect); **the Dark Queen is the
weak book** - its big composite pages and letter-and-digit signs (A1, D2, F3 are stairs' names, not markers): ten
of its maps still have key numbers unplaced and none of its unflagged maps was checked. Not started: GameBanshee's
and other walkthroughs' maps set beside ours (Tom: their extra marks worth adding, in our own words).

**2026-12-08 (Tom's answers)**: the keys were part of the trouble - a number the key wrongly listed was "missing",
one it wrongly lacked was dropped; Curse's keys were made anew (../keys_curse.py) and its maps read again. For the
other books `classify.py` was NOT run again (its reading shifts a little run to run, and the hand review was made
against the first run): their new numbers are in overrides.json. table.py now writes every square a number touches
(its place within a fifth of a square of a line: the squares both sides) - 5,319 rows for the same numbers.

    python3 rev.py <book> GEO2_1 [size] [x0,y0,x1,y1]     the review picture (a part of a big map, its squares named)
    python3 ovr.py <book> GEO2_1 +x,y,n ... -x,y,n ...    notes a correction into overrides.json
