// The cluebooks' maps (Tom, 2026-11-27: "the Cluebooks contain maps! Accurate maps with legends and markers"; the
// Companion shows a map's own picture with the party's arrow on it - an Enhancement of the PortMaster port and the
// Android app, whose screens can show it). Each edition of a cluebook the engine knows has a table of where each of
// its maps is (cluebook_tables.cpp, made by tools/cluebook from the checker's results): positions only. From the
// player's own PDF the scan cuts each map's picture, straightened (the scans curve near the binding - Tom), and
// reads the area's name printed above it.
//
// Plain C++, host-tested in tools/host_tests/test_dax.cpp.
#pragma once

#include <cstddef>
#include <cstdint>

#include "dax.h"
#include "games.h"
#include "geo.h"
#include "pdf_text.h"

namespace cluebook {

// A map in a book
struct Map {
    uint8_t geo;            // its GEO file's number (GEO3.DAX: 3; 0: GEO.DAX; kGlb: the Dark Queen's GEO.GLB)
    uint8_t block;          // its block there (GEO.GLB: the map's id)
    uint8_t page;           // the PDF's page, from 1
    // The grid as drawn: the page picture's x / y as fractions of its width / height, a polynomial of degree 3 in
    // (u / 16, v / 16) - u, v the grid's own coordinates, 0 - 16 (the Dark Queen's maps: to their w, h), a square a
    // unit. Terms u^i v^j, i + j <= 3, i
    // the outer: 1, v, v^2, v^3, u, uv, uv^2, u^2, u^2v, u^3
    float   cx[10], cy[10];
    float   name[4];        // the box its name is printed in: x0, x1, y0, y1 in points from the page's foot, left
    // The name as printed, where the book's text layer misreads it (its OCR - as the journals' fixes); "": none
    // shown; nullptr: read from the book
    const char* fix;
    // The squares this row's drawing gives (x0 <= u < x1, y0 <= v < y1): the whole map; or a piece of one drawn in
    // pieces (Tom, 2026-11-28: Curse's Tilverton City and Thieves' Guild are the halves of one map, its Sewers three
    // strips) - a map's pieces are rows in a row, each with its own page and grid (u, v still the map's own), and
    // make() puts them together into one picture; a piece of several rectangles is a row for each
    uint8_t x0 = 0, y0 = 0, x1 = 16, y1 = 16;
    // A book of pictures among the type (Book::picture 1): which of the page's pictures, by size - 0 the largest, 1
    // the next (Steam Gateway's spreads: a map a half, each its own picture)
    uint8_t pic = 0;
    // The map's size in squares (the Dark Queen's maps are 10 x 10 to 39 x 20; every other game's 16 x 16)
    uint8_t w = 16, h = 16;
    bool whole() const { return x0 == 0 && y0 == 0 && x1 == w && y1 == h; }
};

// Map::geo for the Dark Queen's GEO.GLB
constexpr uint8_t kGlb = 0xFF;

struct Book {
    games::Game game;
    uint16_t    pages;              // the edition's page count
    float       aspect;             // its first map page's width / height (editions of a page count told apart)
    const Map*  maps;
    int         n;
    // 0: the map is in the page's whole picture (a scanned page), its grid in fractions of that picture; 1: in the
    // page's largest picture among its type and strips (Steam Gateway), the grid in fractions of that picture
    uint8_t     picture;
    // The book has a text layer: names (nullptr fix) and keys read from it. False: a scan without one (GOG Secret's
    // and GOG Gateway's books - Tom, 2026-12-04): each row's own name, no keys
    bool        text = true;
    // A book with no text: the edition whose key places it shares (its page count - the Steam book's) and how far
    // its pages are from that one's (GOG Gateway's: one less) - each map's key page (Sink::key_page), for the
    // player's own book to open there (Tom, 2026-12-04: "open the cluebook to the right page")
    uint16_t    keys_from = 0;
    int8_t      key_shift = 0;
};

extern const Book kBooks[];
extern const int kBookCount;

// A map the book draws as the place really is (Tom, 2026-11-30: "lay out the maps the way the cluebook has them"):
// the games pack a place's parts into one 16 x 16 map, joined by doors and stairs that move the party (play::
// map_portal); the book draws the parts where they lie - Curse's Teshwave ruins 24 x 15. Its Map row is the book's
// grid (w x h); this puts each game square on it (made by tools/cluebook/maketable.py from tools/cluebook/layout/ -
// positions only)
struct Layout {
    games::Game     game;
    uint8_t         geo, block;     // the map (as Map's)
    uint8_t         w, h;           // the book's grid
    const uint16_t* at;             // [y * 16 + x]: the game square's place, v << 8 | u; kNowhere: not drawn there
};
constexpr uint16_t kNowhere = 0xFFFF;
extern const Layout kLayouts[];
extern const int kLayoutCount;
// That map's layout; nullptr: drawn square for square
const Layout* layout(games::Game game, uint8_t geo, uint8_t block);
// The game square (x, y)'s place on the book's grid; false: not drawn there
bool laid(const Layout& l, int x, int y, int* u, int* v);

// The maps' keys (Tom, 2026-11-29: the cluebook's numbered entries in the Enhanced Map/Party Display): for an edition, which maps
// each key section is for, and where each entry's words are printed (cluebook_keys.cpp, made by tools/cluebook/
// keys.py - positions only; the words are read from the player's PDF at the scan)
struct KeyMap {
    uint8_t geo, block;     // a map (as Map's)
    uint8_t section;        // the key section that is its
    uint8_t rect[4];        // its squares that section keys (x0, y0, x1, y1 - a map of several places: Pools of
                            // Darkness's minis); all 0: the whole map
};
struct Key {
    uint8_t  section;       // its section
    uint8_t  page;          // the PDF's page, from 1
    char     label[6];      // the entry's number as printed ("12", "49a"; one entry for two: "14,15")
    uint16_t box[4];        // where its words are: x0, y0, x1, y1 in eighths of a point, y from the page's foot -
                            // an entry printed in several pieces (over a column's foot) has a row for each, in a row
};
struct KeyBook {
    games::Game game;
    uint16_t    pages;
    const KeyMap* maps;
    int         nmaps;
    const Key*  keys;
    int         nkeys;
};
extern const KeyBook kKeyBooks[];
extern const int kKeyBookCount;

// A book with no text: where a key section starts on its page (Tom, 2026-12-07: the app's Map Markers view shows
// that page beside the map, opened "at 1 column width at the beginning of where it starts the marker descriptions").
// The Steam edition's first entry carried onto this scan's page (tools/cluebook/keycols.py - positions only)
struct KeyCol {
    uint8_t  section;       // KeyMap::section of the edition it shares its places with
    int8_t   dpage;         // pages on from the page Sink::key_page gave (the first entry's own page: 0)
    uint16_t x0, x1, y;     // the column's left and right edges and the entry's top, thousandths of the PDF page
};
// The key column for the square (x, y) of that game's map in its no-text edition; false: none known
bool key_col(games::Game game, uint8_t geo, uint8_t block, int x, int y, KeyCol* out);

// The numbered markers on the maps (cluebook_markers.cpp; tools/cluebook/markers/): a number and the square of the
// book's grid it stands in - the map picture's square (the game's own, but on a map laid out as the book draws it).
// Only numbers the map's key has; a number may stand on several squares, a square may carry several
struct Marker {
    uint8_t  geo, block;    // the map (as Map's)
    uint8_t  x, y;          // the square
    uint16_t number;        // the key's number - or a letter's: 1000 + its capital ("B": 1066 - Secret's Mines'
                            // B, C, J, M, U, every level's own key letters; the front ends match a one-letter label)
};
constexpr uint16_t kLetterMark = 1000;
struct MarkerBook {
    games::Game   game;
    const Marker* at;       // sorted by geo, block
    int           n;
};
extern const MarkerBook kMarkerBooks[];
extern const int kMarkerBookCount;
// That map's markers: how many, *first the first of them
int markers(games::Game game, uint8_t geo, uint8_t block, const Marker** first);

// The game's own map block a table's block stands for: a block of the tables' own (the Flying Citadel's tower levels,
// GEO3 202 - 219, each its own drawing of GEO3:96; the Dark Queen's map 162 - its Tower of Flame's map 62 before the
// Abyss, Level 0 drawn; Death Knights' 181 - Dulcimer, Cerberus's map 80 with its own drawing - play::map_source gives
// them) is the map it is drawn on; any other block itself
uint8_t game_block(games::Game game, uint8_t geo, uint8_t block);

// The edition of that game's cluebook with that many pages whose first map page is that shape (aspect < 0: the
// first with that many pages); nullptr: none known
const Book* find(games::Game game, int pages, float aspect = -1);

// A point of the grid on the page picture (fractions of its width / height)
void grid_point(const Map& m, float u, float v, float* x, float* y);

// The straightened picture: its square pixels a square, kMargin squares round the grid
constexpr float kMargin = 1.1f;     // (the row and column numbers round the map kept - Tom, 2026-11-28)

// What the scan makes, handed out as it goes
struct Sink {
    virtual ~Sink() = default;
    // A map's picture: w x h RGB888 ((m.w + 2 kMargin) x (m.h + 2 kMargin) squares), square pixels a square,
    // kMargin squares round the grid (m: its first row - a
    // map drawn in pieces comes once, put together, its margin's row and column numbers the map's own). False: stop.
    virtual bool picture(const Map& m, int square, int w, int h, const uint8_t* rgb) = 0;
    // The area's name as the book prints it, tidied (its letter "J. " gone, title case) - after the picture; for a
    // map in pieces each piece's (m.x0 ... its squares)
    virtual void name(const Map& m, const char* text) = 0;
    // n of total maps done
    virtual void progress(int n, int total) { (void)n; (void)total; }
    // A key entry of the map (geo, block), its words as the book prints them (tidied: a line's hyphen joined, its
    // number gone) - after the maps, each map's entries in the book's order
    // rect: the squares it is for (KeyMap::rect - all 0: the whole map)
    virtual void key(uint8_t geo, uint8_t block, const uint8_t rect[4], const char* label, const char* text)
    {
        (void)geo;
        (void)block;
        (void)rect;
        (void)label;
        (void)text;
    }
    // A book with no text layer (Book::text false): the page its key for these squares of the map starts on (from 1)
    virtual void key_page(uint8_t geo, uint8_t block, const uint8_t rect[4], int page)
    {
        (void)geo;
        (void)block;
        (void)rect;
        (void)page;
    }
    // The game's own map (GEO<geo>.DAX block; kGlb: GEO.GLB's map of that id - the squares a book leaves blank drawn
    // from it, and a book checked by it: its walls on the page's lines); false: not to be had
    virtual bool map(uint8_t geo, uint8_t block, geo::Map& out) { (void)geo; (void)block; (void)out; return false; }
    // A line for the scan's log: what the book was taken for, what was tried and why it failed (Tom, 2026-12-05: a
    // player's cluebook "not a known edition" - the log said no more)
    virtual void note(const char* line) { (void)line; }
};

// The words of the lines inside a box (x0, y0, x1, y1 points, y from the foot), top to bottom, left to right, a
// line's end hyphen joined to the next line's word; a leading label dropped. Into out (cap bytes); public for the tests
void box_text(const pdf::TextLine* lines, int n, const float box[4], const char* label, char* out, size_t cap);

// The maps of the book in src (a PDF). The maps made; -1: not a known edition of that game's cluebook (or not a
// PDF this reads), -2: no memory.
// The edition: by its page count and its first map page's shape, checked by the game's own walls on two of its map
// pages (Sink::map); else (pages added, missing, a copy saved again - Tom, 2026-12-05: "smarter about ... PDFs that
// are not recognized immediately") each edition's map pages looked for near where it has them, a page taken only
// when the game's walls lie on its lines there, the edition when half its map pages with walls to check (three at
// least) are found and its pages are its shape; the pages between found ones placed by their move. Never a guess.
int make(dax::ByteSource& src, games::Game game, Sink& out);
// A book in parts (GOG Secret's cluebook comes as two files): parts[0 .. n - 1] read as one, their pages in that
// order; a key page (Sink::key_page) counts across them
constexpr int kMaxParts = 4;
int make(dax::ByteSource* const* parts, int n_parts, games::Game game, Sink& out);

// A name as the Companion shows it: "J. NERAKA CITY & BASE" -> "Neraka City & Base" (into out, cap bytes)
void tidy_name(const char* in, char* out, size_t cap);

} // namespace cluebook
