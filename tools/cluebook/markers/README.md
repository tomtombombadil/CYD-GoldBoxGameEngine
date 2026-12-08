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

What it is (2026-12-07): 3,503 markers on 183 maps; five maps looked over by eye after the last rule - Phlan,
Curse's GEO4:32, the Dark Queen's GEO.GLB 22, Secret's GEO2:64, Pools of Darkness's GEO1:21: every kept number
right (152), the rules shaped on the first four of them. What it is not: complete - about one key number in nine is
found on no map (work/<book>_report.txt: each map's missing and dropped numbers; faint grey print, digits run
together, the Dark Queen's lettered numbers) - nor every map checked by eye. Still to do: the flagged maps looked
over and filled in by hand (an overrides file read by table.py), GameBanshee's and other walkthroughs' maps set
beside them (Tom: their extra marks worth adding, in our own words).
