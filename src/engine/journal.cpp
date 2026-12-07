#include "journal.h"
#include "journal_fixes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "jpeg.h"
#include "pdf.h"

namespace journal {

namespace {

uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }


bool upper_eq(const char* s, const char* word)
{
    for (; *word; ++s, ++word) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        if (c != *word) return false;
    }
    return true;
}

bool is_space(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

// After a keyword at s: spaces / '#', then digits that end before the
// text does or at a non-digit. Returns the number, or -1.
int number_after(const char* s)
{
    while (is_space(*s) || *s == '#') ++s;
    if (*s < '0' || *s > '9') return -1;
    int n = 0, k = 0;
    while (*s >= '0' && *s <= '9' && k < 4) {
        n = n * 10 + (*s - '0');
        ++s;
        ++k;
    }
    if (*s >= '0' && *s <= '9') return -1;
    return n;
}

} // namespace

// ---- palette ----------------------------------------------------------------
// 216 colours of a 6 x 6 x 6 cube (levels 0, 51 ... 255), then 40 greys

void palette_rgb(int i, uint8_t* r, uint8_t* g, uint8_t* b)
{
    if (i < 216) {
        *r = static_cast<uint8_t>((i / 36) * 51);
        *g = static_cast<uint8_t>((i / 6 % 6) * 51);
        *b = static_cast<uint8_t>((i % 6) * 51);
    } else {
        const int v = (i - 216) * 255 / 39;
        *r = *g = *b = static_cast<uint8_t>(v);
    }
}

uint8_t index_of(int r, int g, int b)
{
    const int lum = (r + g + b) / 3;
    const bool blue = b - r > 30;
    // Paper (and the faint print from the other side of the page): white.
    // From 232 up (185 until v0.150.0, which turned the light grey of the
    // Treasures maps' shading into specks and thinned the print's edges)
    if ((!blue && lum > 231) || (blue && lum > 225)) return kPaper;
    const int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    const int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    if (mx - mn < 14) return static_cast<uint8_t>(216 + (lum * 39 + 127) / 255);
    return static_cast<uint8_t>(((r + 25) / 51) * 36 + ((g + 25) / 51) * 6 + (b + 25) / 51);
}

const Table* find_table(uint32_t pdf_size, const char* pdf_id)
{
    for (int i = 0; i < kTableCount; ++i)
        if (kTables[i]->pdf_size == pdf_size && strcmp(kTables[i]->pdf_id, pdf_id) == 0) return kTables[i];
    return nullptr;
}

const Table* recognise(dax::ByteSource& src, const char* title, int* page_at, char* why, size_t cap)
{
    if (why && cap) why[0] = 0;
    for (int p = 0; p < 256; ++p) page_at[p] = 0;
    pdf::Doc* doc = new (std::nothrow) pdf::Doc;
    int* pages = new (std::nothrow) int[pdf::kMaxPages];
    uint32_t* more = nullptr;
    const Table* found = nullptr;
    const size_t tl = title ? strlen(title) : 0;
    int n_pages = 0, tried = 0;
    if (!doc || !pages || !pdf::open_large(src, *doc, &more)) {
        if (why && cap) snprintf(why, cap, "it can't be read as a PDF");
        goto done;
    }
    n_pages = pdf::pages(src, *doc, pages, pdf::kMaxPages);
    for (int s = 0; s < kSigCount && !found; ++s) {
        const Table* t = find_table(kSigs[s].pdf_id);
        if (!t || !tl || strncmp(t->name, title, tl) != 0) continue;
        ++tried;
        // (each picture the table uses, found on a page here - the same size and bytes - in the table's order)
        int at[256] = {};
        int last = 0, have = 0, want = 0;
        for (int k = 0; k < kSigs[s].n; ++k) {
            const PageSig& g = kSigs[s].sig[k];
            ++want;
            if (at[g.page]) {
                pdf::Image im;
                if (pdf::page_image(src, *doc, pages[at[g.page] - 1], im, g.image) && im.width == g.w &&
                    im.height == g.h && im.data_len == g.len)
                    ++have;
                continue;
            }
            for (int c = last + 1; c <= n_pages; ++c) {
                pdf::Image im;
                if (pdf::page_image(src, *doc, pages[c - 1], im, g.image) && im.width == g.w && im.height == g.h &&
                    im.data_len == g.len) {
                    at[g.page] = c;
                    last = c;
                    ++have;
                    break;
                }
            }
        }
        if (have == want) {
            found = t;
            for (int p = 0; p < 256; ++p) page_at[p] = at[p];
        } else if (why && cap) {
            const size_t l = strlen(why);
            snprintf(why + l, cap - l, "%s%s: %d of its %d page pictures found", l ? "; " : "", t->name, have, want);
        }
    }
    if (!found && why && cap && !tried) snprintf(why, cap, "the engine knows no scanned journal of this game");
done:
    free(more);
    delete[] pages;
    delete doc;
    return found;
}

const Table* find_table(const char* pdf_id)
{
    for (int i = 0; i < kTableCount; ++i)
        if (strcmp(kTables[i]->pdf_id, pdf_id) == 0) return kTables[i];
    return nullptr;
}

bool is_map(const Table& t, char kind, int number)
{
    for (int e = 0; e < t.n_entries; ++e)
        if (t.entries[e].kind == kind && t.entries[e].number == number) return (t.entries[e].flags & kMap) != 0;
    return false;
}

// ---- levels -----------------------------------------------------------------

namespace {
int lum_of(int index)
{
    uint8_t r, g, b;
    palette_rgb(index, &r, &g, &b);
    return (r + g + b) / 3;
}
} // namespace

int black_point(const uint32_t hist[256])
{
    // The darkest 2% of what isn't paper
    uint32_t by_lum[256] = {};
    uint64_t ink = 0, colour = 0;
    for (int i = 0; i < 256; ++i) {
        if (i == kPaper || !hist[i]) continue;
        by_lum[lum_of(i)] += hist[i];
        ink += hist[i];
        if (i < 216) {
            uint8_t r, g, b;
            palette_rgb(i, &r, &g, &b);
            if (r != g || g != b) colour += hist[i];
        }
    }
    // (grey print only: a coloured picture keeps its colours)
    if (ink < 50 || colour * 10 > ink) return 0;
    const uint64_t want = ink / 50;
    uint64_t seen = 0;
    int black = 0;
    for (int v = 0; v < 256; ++v) {
        seen += by_lum[v];
        if (seen > want) {
            black = v;
            break;
        }
    }
    // Only for grey print: real black needs nothing, and a picture with
    // little dark in it isn't made darker than its own look
    if (black < 24) return 0;
    return black > 112 ? 112 : black;
}

void level_rgb(int index, int black, uint8_t* r, uint8_t* g, uint8_t* b)
{
    palette_rgb(index, r, g, b);
    if (black <= 0 || index == kPaper) return;
    constexpr int kWhite = 248;
    auto st = [&](uint8_t v) {
        const int o = (v - black) * 255 / (kWhite - black);
        return static_cast<uint8_t>(o < 0 ? 0 : o > 255 ? 255 : o);
    };
    *r = st(*r);
    *g = st(*g);
    *b = st(*b);
}

// ---- the book's columns -------------------------------------------------------

void clear_strips(const uint16_t* ink, int stride, int n, int bands, int band_h, uint8_t* clear)
{
    // Per column: the strips with print near it (within d), and of those
    // the ones where the column itself is clear. A strip blank there (the
    // end of a short column, a page's foot) says nothing either way.
    const int d = n / 40 > 2 ? n / 40 : 2;
    uint8_t* near = clear;                       // (counts in clear[], then the ratio)
    uint8_t own[512];
    if (n > 512) n = 512;
    for (int x = 0; x < n; ++x) near[x] = own[x] = 0;
    for (int b = 0; b < bands; ++b) {
        const uint16_t* row = ink + static_cast<size_t>(b) * stride;
        // the 80th percentile, by counting (64 steps of the largest)
        int top = 0;
        for (int x = 0; x < n; ++x) top = row[x] > top ? row[x] : top;
        int level = 0;
        if (top > 0) {
            int count[64] = {};
            for (int x = 0; x < n; ++x) ++count[row[x] * 63 / top];
            int seen = 0, k = 0;
            for (; k < 64; ++k) {
                seen += count[k];
                if (seen * 5 >= n * 4) break;
            }
            level = top * (k + 1) / 64;
        }
        int limit = level / 8;
        if (limit < band_h) limit = band_h;
        // print within d: a running count over the window
        int in_window = 0;
        for (int x = 0; x < d && x < n; ++x) in_window += row[x] > limit;
        for (int x = 0; x < n; ++x) {
            if (x + d < n) in_window += row[x + d] > limit;
            if (x - d - 1 >= 0) in_window -= row[x - d - 1] > limit;
            if (in_window > 0) {
                ++near[x];
                own[x] = static_cast<uint8_t>(own[x] + (row[x] <= limit ? 1 : 0));
            }
        }
    }
    for (int x = 0; x < n; ++x)
        clear[x] = static_cast<uint8_t>(near[x] < 2 ? bands : (own[x] * bands + near[x] / 2) / near[x]);
}

int join_margins(int* x0, int* x1, int n)
{
    for (bool joined = true; joined && n > 1;) {
        joined = false;
        int widest = 0;
        for (int i = 0; i < n; ++i) widest = x1[i] - x0[i] > widest ? x1[i] - x0[i] : widest;
        for (int i = 0; i < n; ++i) {
            if ((x1[i] - x0[i]) * 3 >= widest) continue;
            const int j = i == 0       ? 0
                        : i == n - 1   ? n - 2
                        : (x0[i] - x1[i - 1] <= x0[i + 1] - x1[i] ? i - 1 : i);       // (the nearer)
            x0[j] = x0[j] < x0[j + 1] ? x0[j] : x0[j + 1];
            x1[j] = x1[j + 1] > x1[j] ? x1[j + 1] : x1[j];
            for (int k = j + 1; k + 1 < n; ++k) {
                x0[k] = x0[k + 1];
                x1[k] = x1[k + 1];
            }
            --n;
            joined = true;
            break;
        }
    }
    return n;
}

int find_columns(const uint8_t* clear, int n, int bands, int* x0, int* x1, int max)
{
    if (n <= 0 || max <= 0) return 0;
    // A gutter: clear of print in most of the bands (a picture or a
    // heading across it in a few doesn't close it)
    auto gutter = [&](int x) { return clear[x] * 2 >= bands; };
    // Runs of print
    int nr = 0;
    int rs[64], re[64];
    for (int x = 0; x < n;) {
        while (x < n && gutter(x)) ++x;
        if (x >= n) break;
        const int s = x;
        while (x < n && !gutter(x)) ++x;
        if (nr < 64) {
            rs[nr] = s;
            re[nr] = x;
            ++nr;
        } else {
            re[nr - 1] = x;
        }
    }
    if (nr == 0) {
        x0[0] = 0;
        x1[0] = n;
        return 1;
    }
    // Join runs split by a narrow gap (a picture's white, a short line)
    // and narrow runs (a page number, a rule, specks) to their neighbour
    const int min_gap = n / 80 > 1 ? n / 80 : 1;
    const int min_w = n / 14 > 2 ? n / 14 : 2;
    for (bool changed = true; changed && nr > 1;) {
        changed = false;
        int best = -1, best_cost = 1 << 30;
        for (int i = 0; i + 1 < nr; ++i) {
            const int g = rs[i + 1] - re[i];
            const int narrow = (re[i] - rs[i] < min_w) || (re[i + 1] - rs[i + 1] < min_w);
            if (g < min_gap || narrow) {
                const int cost = g - (narrow ? n : 0);
                if (cost < best_cost) {
                    best_cost = cost;
                    best = i;
                }
            }
        }
        if (best >= 0) {
            re[best] = re[best + 1];
            for (int i = best + 1; i + 1 < nr; ++i) {
                rs[i] = rs[i + 1];
                re[i] = re[i + 1];
            }
            --nr;
            changed = true;
        }
    }
    // A run under half the usual column's width (a map's key box beside
    // it, a picture's margin) joins the neighbour nearer to it
    for (bool changed = true; changed && nr > 1;) {
        changed = false;
        int widths[64];
        for (int i = 0; i < nr; ++i) widths[i] = re[i] - rs[i];
        for (int i = 1; i < nr; ++i)
            for (int k = i; k > 0 && widths[k - 1] > widths[k]; --k) {
                const int t = widths[k];
                widths[k] = widths[k - 1];
                widths[k - 1] = t;
            }
        const int median = widths[nr / 2];
        int narrowest = -1;
        for (int i = 0; i < nr; ++i)
            if ((re[i] - rs[i]) * 2 < median && (narrowest < 0 || re[i] - rs[i] < re[narrowest] - rs[narrowest]))
                narrowest = i;
        if (narrowest < 0) break;
        const int gl = narrowest > 0 ? rs[narrowest] - re[narrowest - 1] : 1 << 30;
        const int gr = narrowest + 1 < nr ? rs[narrowest + 1] - re[narrowest] : 1 << 30;
        const int a = gl <= gr ? narrowest - 1 : narrowest;   // join a and a + 1
        re[a] = re[a + 1];
        for (int i = a + 1; i + 1 < nr; ++i) {
            rs[i] = rs[i + 1];
            re[i] = re[i + 1];
        }
        --nr;
        changed = true;
    }
    // Too many: join across the narrowest gaps
    while (nr > max) {
        int best = 0;
        for (int i = 1; i + 1 < nr; ++i)
            if (rs[i + 1] - re[i] < rs[best + 1] - re[best]) best = i;
        re[best] = re[best + 1];
        for (int i = best + 1; i + 1 < nr; ++i) {
            rs[i] = rs[i + 1];
            re[i] = re[i + 1];
        }
        --nr;
    }
    // A little of each gutter with each column (so no letter is cut)
    for (int i = 0; i < nr; ++i) {
        const int left = i == 0 ? rs[i] : (rs[i] - re[i - 1]) / 2;
        const int right = i + 1 == nr ? n - re[i] : (rs[i + 1] - re[i]) / 2;
        const int pad = n / 100 + 1;
        x0[i] = rs[i] - (left < pad ? left : pad);
        x1[i] = re[i] + (right < pad ? right : pad);
    }
    return nr;
}

// ---- making JOURNAL.DAT -----------------------------------------------------

namespace {

constexpr uint32_t kHeader = 12 + 32 + 768;

void put16(uint8_t* p, unsigned v)
{
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
}
void put32(uint8_t* p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

// One page: its pieces, decoded a band of MCU rows at a time
struct PageWork {
    const Table* t;
    const uint32_t* base;          // each piece's data offset
    Output* out;
    int list[64];                  // pieces on this page
    int n = 0;
    int x0 = 0, x1 = 0;            // the columns the pieces cover
    int bottom = 0;
    int band_y = -1, band_h = 16;
    uint8_t* band = nullptr;       // band_h rows of x1 - x0 indexes
    uint8_t* tmp = nullptr;        // one piece's rows of a band
    uint8_t paper = 0;             // a cut corner's colour (Piece::cut_y)
    uint8_t* whole[64] = {};       // a kClean piece's rows, kept for clean_map
    bool ok = true;
};

void flush(PageWork& w)
{
    if (w.band_y < 0) return;
    const int bw = w.x1 - w.x0;
    for (int k = 0; k < w.n && w.ok; ++k) {
        const Piece& p = w.t->pieces[w.list[k]];
        const int r0 = p.y > w.band_y ? p.y : w.band_y;
        const int r1 = p.y + p.h < w.band_y + w.band_h ? p.y + p.h : w.band_y + w.band_h;
        if (r1 <= r0) continue;
        for (int r = r0; r < r1; ++r) {
            uint8_t* row = w.tmp + static_cast<size_t>(r - r0) * p.w;
            memcpy(row, w.band + static_cast<size_t>(r - w.band_y) * bw + (p.x - w.x0), p.w);
            if (!p.cut_y || p.cut_x >= p.w) continue;
            if (r - p.y == p.cut_y - 1) {
                // (the paper: the commonest colour of the row above the corner)
                uint16_t n[256] = {};
                for (int x = p.cut_x; x < p.w; ++x) ++n[row[x]];
                int best = 0;
                for (int v = 1; v < 256; ++v)
                    if (n[v] > n[best]) best = v;
                w.paper = static_cast<uint8_t>(best);
            } else if (r - p.y >= p.cut_y) {
                memset(row + p.cut_x, w.paper, static_cast<size_t>(p.w - p.cut_x));
            }
        }
        if (w.whole[k])
            memcpy(w.whole[k] + static_cast<size_t>(r0 - p.y) * p.w, w.tmp, static_cast<size_t>(r1 - r0) * p.w);
        else
            w.ok = w.out->write_at(w.base[w.list[k]] + static_cast<uint32_t>(r0 - p.y) * p.w, w.tmp,
                                   static_cast<size_t>(r1 - r0) * p.w);
    }
}

int want_mcu(int x, int y, int mw, int mh, void* ctx)
{
    PageWork& w = *static_cast<PageWork*>(ctx);
    if (y >= w.bottom) return -1;
    for (int k = 0; k < w.n; ++k) {
        const Piece& p = w.t->pieces[w.list[k]];
        if (x < p.x + p.w && x + mw > p.x && y < p.y + p.h && y + mh > p.y) return 1;
    }
    return 0;
}

bool got_block(int x, int y, int bw_, int bh, const uint8_t* rgb, void* ctx)
{
    PageWork& w = *static_cast<PageWork*>(ctx);
    if (y != w.band_y) {
        flush(w);
        w.band_y = y;
    }
    const int bw = w.x1 - w.x0;
    for (int r = 0; r < bh && r < w.band_h; ++r) {
        const uint8_t* s = rgb + static_cast<size_t>(r) * bw_ * 3;
        for (int c = 0; c < bw_; ++c, s += 3) {
            const int px = x + c;
            if (px < w.x0 || px >= w.x1) continue;
            w.band[static_cast<size_t>(r) * bw + (px - w.x0)] = index_of(s[0], s[1], s[2]);
        }
    }
    return w.ok;
}

} // namespace

namespace {
// A whole JPEG (a Companion picture) as a piece at `at`; its size in *w, *h
bool write_whole(dax::ByteSource& js, void* pool, Output& out, uint32_t at, int* w, int* h);
// Whether a Companion picture for map entry e opens as a JPEG this can take
bool gbc_picture_ok(GbcPictures& pics, int number, void* pool, int* w, int* h);
} // namespace

namespace {
// What stands for each entry in place of the table's pieces: 1 - the Companion's picture (a map it has one of),
// 2 - the Companion's text (Game.dat has the entry as plain text, no "(map)" / "(this is a long text ...)" note;
// gi: which of its entries). Returns how many.
int plan_subs(const Table& t, GbcPictures* maps, dax::ByteSource* dat, const GbcEntry* ges, int gn, char* gtext,
              void* pool, uint8_t* kind, uint8_t* gi)
{
    int n = 0;
    for (int e = 0; e < t.n_entries; ++e) {
        const EntryDef& d = t.entries[e];
        kind[e] = 0;
        if (d.kind != 'J') continue;
        int w = 0, h = 0;
        if (d.flags & kMap) {
            if (maps && gbc_picture_ok(*maps, d.number, pool, &w, &h)) {
                kind[e] = 1;
                ++n;
            }
            continue;
        }
        for (int k = 0; dat && k < gn; ++k) {
            if (ges[k].number != d.number) continue;
            const size_t len = gbc_text(*dat, ges[k], gtext, 16384);
            size_t a = 0, b = 0;
            if (len > 0 && !gbc_marker(gtext, len, &a, &b)) {
                kind[e] = 2;
                gi[e] = static_cast<uint8_t>(k);
                ++n;
            }
            break;
        }
    }
    if (maps) maps->close();
    return n;
}
} // namespace

int subs(const Table& t, GbcPictures* maps, dax::ByteSource* dat)
{
    GbcEntry* ges = dat ? new (std::nothrow) GbcEntry[kMaxGbcEntries] : nullptr;
    char* gtext = dat ? static_cast<char*>(malloc(16384)) : nullptr;
    uint8_t* pool = static_cast<uint8_t*>(malloc(jpeg::kPoolSize));
    uint8_t* kind = static_cast<uint8_t*>(calloc(static_cast<size_t>(t.n_entries) + 1, 2));
    int n = -1;
    if (pool && kind && (!dat || (ges && gtext))) {
        const int gn = dat && dat->size() ? gbc_entries(*dat, ges, kMaxGbcEntries) : 0;
        n = plan_subs(t, maps, gn ? dat : nullptr, ges, gn, gtext, pool, kind, kind + t.n_entries);
    }
    free(kind);
    free(pool);
    free(gtext);
    delete[] ges;
    return n;
}

bool make(dax::ByteSource& src, const Table& t, Output& out, Progress progress, void* ctx, GbcPictures* maps,
          const int* page_at, dax::ByteSource* gbc_dat)
{
    pdf::Doc* doc = new (std::nothrow) pdf::Doc;
    int* pages = new (std::nothrow) int[pdf::kMaxPages];
    uint32_t* base = new (std::nothrow) uint32_t[t.n_pieces];
    uint8_t* pool = static_cast<uint8_t*>(malloc(jpeg::kPoolSize));
    bool ok = doc && pages && base && pool && pdf::open(src, *doc);
    int n_pages = ok ? pdf::pages(src, *doc, pages, pdf::kMaxPages) : 0;

    // Entries the Companion stands for (a piece each after the table's): a map it has a picture of, an entry
    // Game.dat has as text (Tom, 2026-12-07: the best source for each thing, from all there are)
    GbcEntry* ges = gbc_dat ? new (std::nothrow) GbcEntry[kMaxGbcEntries] : nullptr;
    char* gtext = gbc_dat ? static_cast<char*>(malloc(16384)) : nullptr;
    uint8_t* sub_kind = static_cast<uint8_t*>(calloc(static_cast<size_t>(t.n_entries) + 1, 2));
    uint8_t* sub_gi = sub_kind ? sub_kind + t.n_entries : nullptr;
    ok = ok && sub_kind && (!gbc_dat || (ges && gtext));
    const int gn = ok && gbc_dat && gbc_dat->size() ? gbc_entries(*gbc_dat, ges, kMaxGbcEntries) : 0;
    if (!gn) gbc_dat = nullptr;
    const uint32_t gfix = gbc_dat ? fix_key(*gbc_dat) : 0;
    auto sub_text = [&](int e) {       // the entry's text into gtext; its length
        const GbcEntry& g = ges[sub_gi[e]];
        return fix_text(gfix, 'J', g.number, gtext, gbc_text(*gbc_dat, g, gtext, 16384), 16383);
    };
    int n_sub = 0;
    uint32_t sub_bytes = 0;
    if (ok && (maps || gbc_dat)) {
        n_sub = plan_subs(t, maps, gbc_dat, ges, gn, gtext, pool, sub_kind, sub_gi);
        for (int e = 0; e < t.n_entries; ++e) {
            int w = 0, h = 0;
            if (sub_kind[e] == 1 && gbc_picture_ok(*maps, t.entries[e].number, pool, &w, &h))
                sub_bytes += static_cast<uint32_t>(w) * h;
            else if (sub_kind[e] == 2)
                sub_bytes += static_cast<uint32_t>(sub_text(e));
        }
    }
    const int n_pieces = t.n_pieces + n_sub;
    // A kClean entry's piece is made kCleanScale times bigger - unless the Companion's picture is the entry
    uint8_t* scale = ok ? new (std::nothrow) uint8_t[t.n_pieces] : nullptr;
    ok = ok && scale;
    for (int i = 0; ok && i < t.n_pieces; ++i) scale[i] = 1;
    for (int e = 0; ok && e < t.n_entries; ++e) {
        const EntryDef& d = t.entries[e];
        int w = 0, h = 0;
        if (!(d.flags & kClean) || d.count != 1 || d.first >= t.n_pieces) continue;
        (void)w;
        (void)h;
        if (sub_kind[e]) continue;
        scale[d.first] = kCleanScale;
    }
    auto piece_bytes = [&](int i) {
        return static_cast<uint32_t>(t.pieces[i].w) * t.pieces[i].h * scale[i] * scale[i];
    };

    // The header (without its "GBJ2") and the tables
    uint32_t at = kHeader + 8u * static_cast<uint32_t>(t.n_entries) + 8u * static_cast<uint32_t>(n_pieces);
    uint32_t sub_at = 0;
    if (ok) {
        uint8_t h[kHeader] = {};
        h[4] = 1;
        h[5] = kRevision;
        put16(h + 6, static_cast<unsigned>(t.n_entries));
        put16(h + 8, static_cast<unsigned>(n_pieces));
        put16(h + 10, static_cast<unsigned>(n_sub));
        memcpy(h + 12, t.pdf_id, strlen(t.pdf_id) < 32 ? strlen(t.pdf_id) : 32);
        for (int i = 0; i < 256; ++i) palette_rgb(i, h + 44 + 3 * i, h + 45 + 3 * i, h + 46 + 3 * i);
        ok = out.write_at(0, h, sizeof h);
        for (int i = 0; i < t.n_pieces; ++i) sub_at += piece_bytes(i);
        sub_at += at;
        // The Companion's pictures first (written now: the PDF's pages after)
        int k = 0;
        uint32_t pos = sub_at;
        for (int e = 0; ok && e < t.n_entries; ++e) {
            uint8_t r[8] = {static_cast<uint8_t>(t.entries[e].kind), 0};
            put16(r + 2, t.entries[e].number);
            put16(r + 4, t.entries[e].first);
            put16(r + 6, t.entries[e].count);
            int w = 0, hh = 0;
            if (k < n_sub && sub_kind[e] == 1 && gbc_picture_ok(*maps, t.entries[e].number, pool, &w, &hh)) {
                dax::ByteSource* js = maps->open(t.entries[e].number);
                int ww = 0, wh = 0;
                ok = js && write_whole(*js, pool, out, pos, &ww, &wh) && ww == w && wh == hh;
                uint8_t pr[8];
                put16(pr, static_cast<unsigned>(w));
                put16(pr + 2, static_cast<unsigned>(hh));
                put32(pr + 4, pos);
                ok = ok && out.write_at(kHeader + 8u * static_cast<uint32_t>(t.n_entries) +
                                            8u * static_cast<uint32_t>(t.n_pieces + k), pr, 8);
                put16(r + 4, static_cast<unsigned>(t.n_pieces + k));
                put16(r + 6, 1);
                pos += static_cast<uint32_t>(w) * hh;
                ++k;
            } else if (k < n_sub && sub_kind[e] == 2) {
                const size_t len = sub_text(e);
                ok = out.write_at(pos, reinterpret_cast<const uint8_t*>(gtext), len);
                uint8_t pr[8];
                put16(pr, 0);
                put16(pr + 2, static_cast<unsigned>(len));
                put32(pr + 4, pos);
                ok = ok && out.write_at(kHeader + 8u * static_cast<uint32_t>(t.n_entries) +
                                            8u * static_cast<uint32_t>(t.n_pieces + k), pr, 8);
                put16(r + 4, static_cast<unsigned>(t.n_pieces + k));
                put16(r + 6, 1);
                pos += static_cast<uint32_t>(len);
                ++k;
            }
            ok = ok && out.write_at(kHeader + 8u * static_cast<uint32_t>(e), r, 8);
        }
        ok = ok && k == n_sub && pos == sub_at + sub_bytes;
        for (int i = 0; ok && i < t.n_pieces; ++i) {
            base[i] = at;
            uint8_t r[8];
            put16(r, static_cast<unsigned>(t.pieces[i].w * scale[i]));
            put16(r + 2, static_cast<unsigned>(t.pieces[i].h * scale[i]));
            put32(r + 4, at);
            ok = out.write_at(kHeader + 8u * static_cast<uint32_t>(t.n_entries) + 8u * static_cast<uint32_t>(i), r, 8);
            at += piece_bytes(i);
        }
    }

    // The page pictures the table uses (page x 16 + the picture's index), in order
    int used[pdf::kMaxPages * 2] = {};
    int n_used = 0;
    for (int i = 0; i < t.n_pieces; ++i) {
        const int p = t.pieces[i].page * 16 + (t.pieces[i].image & 15);
        bool seen = false;
        for (int k = 0; k < n_used; ++k) seen = seen || used[k] == p;
        if (!seen && n_used < pdf::kMaxPages * 2) used[n_used++] = p;
    }
    for (int i = 1; i < n_used; ++i)
        for (int k = i; k > 0 && used[k - 1] > used[k]; --k) {
            const int tmp = used[k - 1];
            used[k - 1] = used[k];
            used[k] = tmp;
        }

    for (int u = 0; ok && u < n_used; ++u) {
        const int page = used[u] >> 4, image = used[u] & 15;
        const int at = page_at ? (page >= 1 && page <= 255 ? page_at[page] : 0) : page;
        pdf::Image img;
        ok = at >= 1 && at <= n_pages && pdf::page_image(src, *doc, pages[at - 1], img, image) && img.jpeg;
        if (!ok) break;
        PageWork* w = new (std::nothrow) PageWork;
        ok = w != nullptr;
        if (!ok) break;
        w->t = &t;
        w->base = base;
        w->out = &out;
        w->x0 = 1 << 30;
        int maxw = 0;
        for (int i = 0; i < t.n_pieces && w->n < 64; ++i) {
            const Piece& p = t.pieces[i];
            if (p.page != page || (p.image & 15) != image) continue;
            if (scale[i] > 1) {
                w->whole[w->n] = static_cast<uint8_t*>(malloc(static_cast<size_t>(p.w) * p.h));
                if (!w->whole[w->n]) ok = false;
            }
            w->list[w->n++] = i;
            if (p.x < w->x0) w->x0 = p.x;
            if (p.x + p.w > w->x1) w->x1 = p.x + p.w;
            if (p.y + p.h > w->bottom) w->bottom = p.y + p.h;
            if (p.w > maxw) maxw = p.w;
        }
        jpeg::Info ji;
        ok = ok && jpeg::probe(src, img.data_at, img.data_len, pool, ji) && w->x1 <= ji.width && w->bottom <= ji.height;
        if (ok) {
            w->band_h = ji.mcu_h;
            w->band = static_cast<uint8_t*>(malloc(static_cast<size_t>(w->x1 - w->x0) * w->band_h));
            w->tmp = static_cast<uint8_t*>(malloc(static_cast<size_t>(maxw) * w->band_h));
            ok = w->band && w->tmp &&
                 jpeg::decode(src, img.data_at, img.data_len, pool, want_mcu, got_block, w) && w->ok;
            if (ok) {
                flush(*w);
                ok = w->ok;
            }
        }
        free(w->band);
        free(w->tmp);
        w->band = w->tmp = nullptr;
        for (int k = 0; k < w->n; ++k) {
            if (!w->whole[k]) continue;
            const Piece& p = t.pieces[w->list[k]];
            ok = ok && clean_map(w->whole[k], p.w, p.h, out, base[w->list[k]]);
            free(w->whole[k]);
        }
        delete w;
        if (progress) progress(u + 1, n_used, ctx);
    }
    if (ok) ok = out.write_at(0, reinterpret_cast<const uint8_t*>("GBJ2"), 4);
    free(pool);
    free(sub_kind);
    free(gtext);
    delete[] ges;
    delete[] scale;
    delete[] base;
    delete[] pages;
    delete doc;
    return ok;
}

// ---- a coarse map cleaned up (kClean) -------------------------------------------

bool clean_map(uint8_t* idx, int w, int h, Output& out, uint32_t at)
{
    constexpr int S = kCleanScale;
    if (w <= 0 || h <= 0) return false;
    const int ow = w * S;
    const size_t n = static_cast<size_t>(w) * h;
    uint8_t* flat = static_cast<uint8_t*>(calloc((n + 7) / 8, 1));
    uint8_t* row = static_cast<uint8_t*>(malloc(static_cast<size_t>(ow)));
    if (!flat || !row) {
        free(flat);
        free(row);
        return false;
    }
    // the greys (paper 255)
    for (size_t i = 0; i < n; ++i) idx[i] = idx[i] == kPaper ? 255 : static_cast<uint8_t>(lum_of(idx[i]));
    auto at_ = [&](int x, int y) {
        x = x < 0 ? 0 : x >= w ? w - 1 : x;
        y = y < 0 ? 0 : y >= h ? h - 1 : y;
        return static_cast<int>(idx[static_cast<size_t>(y) * w + x]);
    };
    // the shaded areas: each 5 x 5's median in 150..225, nothing under 135 (print) or over 231 (paper)
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t v[25];
            int k = 0;
            bool out_of = false;
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    const int c = at_(x + dx, y + dy);
                    out_of = out_of || c < 135 || c > 231;
                    v[k++] = static_cast<uint8_t>(c);
                }
            if (out_of) continue;
            for (int i = 1; i <= 12; ++i)             // (the median: the 13th smallest)
                for (int j = i; j < 25; ++j)
                    if (v[j] < v[i - 1]) {
                        const uint8_t s = v[j];
                        v[j] = v[i - 1];
                        v[i - 1] = s;
                    }
            const size_t i = static_cast<size_t>(y) * w + x;
            if (v[12] >= 150 && v[12] <= 225) flat[i >> 3] |= static_cast<uint8_t>(1u << (i & 7));
        }
    // Catmull-Rom weights (x 1024) of the S phases: output pixel X samples (X + 0.5) / S - 0.5
    int wt[S][4], off[S];
    for (int ph = 0; ph < S; ++ph) {
        const float sx = (ph + 0.5f) / S - 0.5f;
        const int x0 = sx < 0 ? -1 : 0;
        const float f = sx - static_cast<float>(x0);
        off[ph] = x0;
        const float t[4] = {f + 1, f, 1 - f, 2 - f};
        for (int i = 0; i < 4; ++i) {
            const float a = -0.5f, d = t[i];
            const float c = d < 1 ? (a + 2) * d * d * d - (a + 3) * d * d + 1 : a * d * d * d - 5 * a * d * d + 8 * a * d - 4 * a;
            wt[ph][i] = static_cast<int>(c * 1024 + (c < 0 ? -0.5f : 0.5f));
        }
    }
    constexpr uint8_t kShade = 200;
    auto index_grey = [](int v) {
        return v >= 255 ? kPaper : static_cast<uint8_t>(216 + (v * 39 + 127) / 255);
    };
    bool ok = true;
    for (int Y = 0; ok && Y < h * S; ++Y) {
        const int ys = Y / S + off[Y % S];
        const int* wy = wt[Y % S];
        const int ny = Y / S;                                // (the nearest source pixel: round((Y + 0.5) / S - 0.5))
        for (int X = 0; X < ow; ++X) {
            const int nx = X / S;
            int v;
            const size_t ni = static_cast<size_t>(ny) * w + nx;
            if (flat[ni >> 3] & (1u << (ni & 7))) {
                v = kShade;
            } else {
                const int xs = X / S + off[X % S];
                const int* wx = wt[X % S];
                long acc = 0;
                for (int j = 0; j < 4; ++j) {
                    long r = 0;
                    for (int i = 0; i < 4; ++i) r += static_cast<long>(wx[i]) * at_(xs - 1 + i, ys - 1 + j);
                    acc += r * wy[j];
                }
                v = static_cast<int>(acc / (1024L * 1024L));
                v = v < 0 ? 0 : v > 255 ? 255 : v;
                // the levels: 90 and under black, 215 and over paper
                v = v >= 215 ? 255 : v <= 90 ? 0 : (v - 90) * 255 / 125;
            }
            row[X] = index_grey(v);
        }
        ok = out.write_at(at + static_cast<uint32_t>(Y) * ow, row, static_cast<size_t>(ow));
    }
    free(flat);
    free(row);
    return ok;
}

// ---- the Gold Box Companion's journal (Steam / SNEG) ---------------------------

namespace {

// Game.dat a byte at a time, through a small buffer
struct Reader {
    dax::ByteSource& src;
    uint32_t pos = 0, buf_at = 0;
    size_t buf_n = 0;
    uint8_t buf[512];
    explicit Reader(dax::ByteSource& s, uint32_t at = 0) : src(s), pos(at) {}
    int get()
    {
        if (pos < buf_at || pos >= buf_at + buf_n) {
            buf_at = pos;
            buf_n = src.read_at(pos, buf, sizeof buf);
            if (buf_n == 0) return -1;
        }
        return buf[pos++ - buf_at];
    }
    // Whether `word` comes next (moves past it if so)
    bool next_is(const char* word)
    {
        const uint32_t save = pos;
        for (; *word; ++word)
            if (get() != static_cast<uint8_t>(*word)) {
                pos = save;
                return false;
            }
        return true;
    }
};

bool is_blank(int c) { return c == ' ' || c == '\t' || c == '\r'; }

} // namespace

int gbc_entries(dax::ByteSource& dat, GbcEntry* out, int max)
{
    Reader r(dat);
    int n = 0;
    for (int c = r.get(); c >= 0 && n < max; c = r.get()) {
        if (c != '<' || !r.next_is("journal ")) continue;
        int num = 0, digits = 0;
        for (c = r.get(); c >= '0' && c <= '9' && digits < 4; c = r.get(), ++digits) num = num * 10 + (c - '0');
        if (c != '>' || digits == 0) continue;
        GbcEntry& e = out[n];
        e = GbcEntry{};
        e.number = num;
        e.at = r.pos;
        // To "</journal>"
        bool closed = false;
        for (c = r.get(); c >= 0; c = r.get()) {
            if (c == '<' && r.next_is("/journal>")) {
                closed = true;
                break;
            }
        }
        if (!closed) break;
        e.len = r.pos - 10 - e.at;
        // A short "( ... )" note: a picture entry
        char t[160];
        const size_t tl = gbc_text(dat, e, t, sizeof t);
        e.picture = tl > 1 && tl < 120 && t[0] == '(' && t[tl - 1] == ')';
        ++n;
    }
    return n;
}

size_t gbc_text(dax::ByteSource& dat, const GbcEntry& e, char* out, size_t cap)
{
    if (cap == 0) return 0;
    Reader r(dat, e.at);
    size_t n = 0;
    bool line_empty = true;       // nothing yet on this line
    bool blank = false;           // blanks since the last text on this line
    int breaks = 0;               // line ends since the last text
    auto put = [&](char ch) {
        if (n + 1 < cap) out[n++] = ch;
    };
    while (r.pos < e.at + e.len) {
        const int c = r.get();
        if (c < 0) break;
        if (c == '\r') continue;
        if (c == '\n') {
            if (!line_empty) breaks = 1;
            else if (breaks > 0) breaks = 2;          // an empty line: a new paragraph
            line_empty = true;
            blank = false;
            continue;
        }
        if (is_blank(c)) {
            blank = !line_empty;                      // (leading blanks go)
            continue;
        }
        if (line_empty && n > 0) put(breaks >= 2 ? '\n' : ' ');
        else if (blank) put(' ');
        line_empty = false;
        blank = false;
        breaks = 0;
        put(static_cast<char>(c));
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '\r')) --n;
    out[n] = 0;
    return n;
}

bool gbc_marker(const char* t, size_t len, size_t* a, size_t* b)
{
    size_t i = 0;
    while (i < len) {
        size_t e = i;
        while (e < len && t[e] != '\n') ++e;
        if (e - i > 1 && e - i < 120 && t[i] == '(' && t[e - 1] == ')') {
            *a = i;
            *b = e;
            return true;
        }
        i = e + 1;
    }
    return false;
}

namespace {

// A whole JPEG into a picture piece, a band of MCU rows at a time
struct WholeWork {
    Output* out;
    uint32_t base = 0;
    int w = 0, h = 0;                  // the piece's size (the JPEG's, or the part of it kept)
    int cx = 0, cy = 0;                // where that part starts in the JPEG
    int band_y = -1, band_h = 16;
    uint8_t* band = nullptr;
    bool ok = true;
};

void whole_flush(WholeWork& w)
{
    if (w.band_y < 0 || !w.ok) return;
    // the band's rows inside the part kept (JPEG rows band_y ..)
    int r0 = w.cy > w.band_y ? w.cy - w.band_y : 0;
    int r1 = w.band_h;
    if (w.band_y + r1 > w.cy + w.h) r1 = w.cy + w.h - w.band_y;
    if (r1 <= r0) return;
    w.ok = w.out->write_at(w.base + static_cast<uint32_t>(w.band_y + r0 - w.cy) * w.w,
                           w.band + static_cast<size_t>(r0) * w.w, static_cast<size_t>(r1 - r0) * w.w);
}

bool whole_block(int x, int y, int bw, int bh, const uint8_t* rgb, void* ctx)
{
    WholeWork& w = *static_cast<WholeWork*>(ctx);
    if (y != w.band_y) {
        whole_flush(w);
        w.band_y = y;
        memset(w.band, 215, static_cast<size_t>(w.w) * w.band_h);
    }
    for (int r = 0; r < bh && r < w.band_h; ++r) {
        const uint8_t* s = rgb + static_cast<size_t>(r) * bw * 3;
        for (int c = 0; c < bw; ++c, s += 3) {
            const int px = x + c - w.cx;
            if (px < 0) continue;
            if (px >= w.w) break;
            w.band[static_cast<size_t>(r) * w.w + px] = index_of(s[0], s[1], s[2]);
        }
    }
    return w.ok;
}

// Part of a JPEG (data [at0, at0 + len) of src) - x, y, w, h of its pixels - as a piece at `at`
bool write_part(dax::ByteSource& src, uint32_t at0, uint32_t len, void* pool, Output& out, uint32_t at, int x, int y,
                int w, int h)
{
    jpeg::Info ji;
    if (!jpeg::probe(src, at0, len, pool, ji) || x < 0 || y < 0 || w <= 0 || h <= 0 || w > 1700 ||
        x + w > ji.width || y + h > ji.height)
        return false;
    WholeWork ww;
    ww.out = &out;
    ww.base = at;
    ww.w = w;
    ww.h = h;
    ww.cx = x;
    ww.cy = y;
    ww.band_h = ji.mcu_h;
    ww.band = static_cast<uint8_t*>(malloc(static_cast<size_t>(ww.w) * ww.band_h));
    bool ok = ww.band && jpeg::decode(src, at0, len, pool, nullptr, whole_block, &ww) && ww.ok;
    if (ok) {
        whole_flush(ww);
        ok = ww.ok;
    }
    free(ww.band);
    return ok;
}

bool write_whole(dax::ByteSource& js, void* pool, Output& out, uint32_t at, int* w, int* h)
{
    jpeg::Info ji;
    if (!jpeg::probe(js, 0, js.size(), pool, ji) || ji.width <= 0 || ji.width > 1700 || ji.height <= 0 ||
        ji.height >= 65536)
        return false;
    WholeWork ww;
    ww.out = &out;
    ww.base = at;
    ww.w = ji.width;
    ww.h = ji.height;
    ww.band_h = ji.mcu_h;
    ww.band = static_cast<uint8_t*>(malloc(static_cast<size_t>(ww.w) * ww.band_h));
    bool ok = ww.band && jpeg::decode(js, 0, js.size(), pool, nullptr, whole_block, &ww) && ww.ok;
    if (ok) {
        whole_flush(ww);
        ok = ww.ok;
    }
    free(ww.band);
    *w = ji.width;
    *h = ji.height;
    return ok;
}

bool gbc_picture_ok(GbcPictures& pics, int number, void* pool, int* w, int* h)
{
    dax::ByteSource* js = pics.open(number);
    jpeg::Info ji;
    if (!js || !jpeg::probe(*js, 0, js->size(), pool, ji) || ji.width <= 0 || ji.width > 1700 || ji.height <= 0 ||
        ji.height >= 65536)
        return false;
    *w = ji.width;
    *h = ji.height;
    return true;
}

} // namespace

namespace {

// A text piece [from, to) of the tidied text (blanks and paragraph breaks
// at its ends dropped); false: nothing left
bool gbc_trim(const char* t, size_t* from, size_t* to)
{
    while (*from < *to && (t[*from] == '\n' || t[*from] == ' ')) ++*from;
    while (*to > *from && (t[*to - 1] == '\n' || t[*to - 1] == ' ')) --*to;
    return *to > *from;
}

// A Game.dat entry that stops mid-sentence - the Gold Box Companion's own text cut short (Steam Curse 51 "...
// Fzoul Chembryl has cap-", PoolRad 16, Knights 18; 2026-12-05): the rest from the book's section of the same
// entry, when the entry's last words are in it. len: t's text; cap: t's room. The new length (len: as it was).
size_t gbc_finish(ExtraText* extra, int number, char* t, size_t len, size_t cap)
{
    size_t e = len;
    while (e && (t[e - 1] == '\n' || t[e - 1] == ' ')) --e;
    if (!e || !extra || extra->n <= 0 || strchr(".!?\"')]:", t[e - 1])) return len;
    const Section* x = nullptr;
    for (int i = 0; i < extra->n && !x; ++i)
        if (extra->items[i].kind == 'J' && extra->items[i].number == number && extra->items[i].len > 0) x = &extra->items[i];
    if (!x) return len;
    // (its last words - up to 40 letters, from a word's start; a word broken at its end without the '-': the book
    // has the word whole)
    size_t k = e;
    if (k >= 2 && t[k - 1] == '-' && t[k - 2] >= 'a' && t[k - 2] <= 'z') --k;
    size_t s = k > 40 ? k - 40 : 0;
    while (s < k && s && t[s - 1] != ' ' && t[s - 1] != '\n') ++s;
    if (k - s < 12) return len;
    const size_t bl = x->len < 16383 ? x->len : 16383;
    char* b = static_cast<char*>(malloc(bl + 1));
    dax::ByteSource* xs = b ? extra->open() : nullptr;
    const bool got = xs && xs->read_at(x->at, reinterpret_cast<uint8_t*>(b), bl) == bl;
    extra->close();
    size_t n = len;
    if (got) {
        b[bl] = 0;
        const char c = t[k];
        t[k] = 0;                                   // (the words as a string - their last match in the book's text;
        const char* hit = nullptr;                  // fewer words when the book words them a little differently:
        while (!hit && k - s >= 12) {               // PoolRad 16's "caves, when you showed up")
            for (const char* q = b; (q = strstr(q, t + s)) != nullptr; ++q) hit = q;
            if (!hit) {
                while (s < k && t[s] != ' ') ++s;
                while (s < k && t[s] == ' ') ++s;
            }
        }
        t[k] = c;
        if (hit) {
            const char* tail = hit + (k - s);
            size_t tl = static_cast<size_t>(b + bl - tail);
            while (tl && (tail[tl - 1] == '\n' || tail[tl - 1] == ' ')) --tl;
            if (tl && k + tl <= cap) {
                memcpy(t + k, tail, tl);
                n = k + tl;
            }
        }
    }
    free(b);
    return n;
}

} // namespace

bool make_gbc(dax::ByteSource& dat, GbcPictures& pics, const char* id, Output& out, Progress progress, void* ctx,
              ExtraText* extra)
{
    GbcEntry* es = new (std::nothrow) GbcEntry[kMaxGbcEntries];
    uint8_t* plan = static_cast<uint8_t*>(calloc(kMaxGbcEntries, 1));   // per entry: 1 its picture's there
    uint8_t* table = nullptr;
    char* text = static_cast<char*>(malloc(16384));
    uint8_t* pool = static_cast<uint8_t*>(malloc(jpeg::kPoolSize));
    const int n = es && dat.size() ? gbc_entries(dat, es, kMaxGbcEntries) : 0;
    const uint32_t fix = fix_key(dat);     // (the corrections this Game.dat's journal has - journal_fixes.cpp)
    // The PDF's sections Game.dat doesn't have (its tavern tales,
    // proclamations ...; a journal entry only when Game.dat lacks it)
    uint8_t* use = nullptr;
    int nx = 0;
    if (extra && extra->n > 0) {
        use = static_cast<uint8_t*>(calloc(static_cast<size_t>(extra->n), 1));
        for (int i = 0; use && i < extra->n; ++i) {
            const Section& x = extra->items[i];
            bool have = x.len == 0;
            for (int k = 0; k < n && !have; ++k) have = x.kind == 'J' && es[k].number == x.number;
            for (int k = 0; k < i && !have; ++k)
                have = use[k] && extra->items[k].kind == x.kind && extra->items[k].number == x.number;
            use[i] = have ? 0 : 1;
            nx += use[i];
        }
    }
    const int ne = n + nx;
    bool ok = es && plan && text && pool && ne > 0 && (!extra || !extra->n || use);
    // First the pieces' count: a note whose picture opens splits the entry
    int pieces = 0;
    for (int i = 0; ok && i < n; ++i) {
        const size_t len = gbc_text(dat, es[i], text, 16384);
        size_t ma = 0, mb = 0;
        int np = 1;
        if (gbc_marker(text, len, &ma, &mb)) {
            dax::ByteSource* js = pics.open(es[i].number);
            jpeg::Info ji;
            if (js && jpeg::probe(*js, 0, js->size(), pool, ji) && ji.width > 0 && ji.width <= 1700 && ji.height > 0 &&
                ji.height < 65536) {
                plan[i] = 1;
                size_t f0 = 0, t0 = ma, f1 = mb, t1 = len;
                np = 1 + (gbc_trim(text, &f0, &t0) ? 1 : 0) + (gbc_trim(text, &f1, &t1) ? 1 : 0);
            }
        }
        pieces += np;
    }
    pics.close();
    pieces += nx;
    if (ok) table = static_cast<uint8_t*>(calloc(static_cast<size_t>(ne + pieces), 8));
    ok = ok && table;
    // The data after the header and the tables
    uint32_t at = kHeader + 8u * static_cast<uint32_t>(ne + pieces);
    int pi = 0;
    auto put_text = [&](const char* t, size_t len) {
        if (len == 0) {
            t = " ";
            len = 1;
        }
        uint8_t* pr = table + 8 * ne + 8 * pi++;
        if (!out.write_at(at, reinterpret_cast<const uint8_t*>(t), len)) return false;
        put16(pr, 0);
        put16(pr + 2, static_cast<unsigned>(len));
        put32(pr + 4, at);
        at += static_cast<uint32_t>(len);
        return true;
    };
    // The PDF's sections first (their text file open alone - Game.dat and
    // JOURNAL.DAT beside it: the card's 3 file slots)
    if (ok && nx) {
        dax::ByteSource* xs = extra->open();
        int k = n;
        for (int i = 0; ok && i < extra->n; ++i) {
            if (!use[i]) continue;
            const Section& x = extra->items[i];
            uint8_t* er = table + 8 * k++;
            er[0] = static_cast<uint8_t>(x.kind);
            put16(er + 2, x.number);
            put16(er + 4, static_cast<unsigned>(pi));
            put16(er + 6, 1);
            // A section shown as its page's picture (its text unreadable): the PDF open in the text file's place
            PagePicture pp;
            if (xs && fix_picture(fix, x.kind, x.number, &pp)) {
                extra->close();
                xs = nullptr;
                bool done = false;
                dax::ByteSource* ps = extra->open_pdf();
                pdf::Doc* doc = ps ? new (std::nothrow) pdf::Doc : nullptr;
                int* pages = doc ? new (std::nothrow) int[pdf::kMaxPages] : nullptr;
                pdf::Image img;
                if (pages && pdf::open(*ps, *doc) && pp.page <= pdf::pages(*ps, *doc, pages, pdf::kMaxPages) &&
                    pp.page >= 1 && pdf::page_image(*ps, *doc, pages[pp.page - 1], img, pp.image) && img.jpeg &&
                    write_part(*ps, img.data_at, img.data_len, pool, out, at, pp.x, pp.y, pp.w, pp.h)) {
                    uint8_t* pr = table + 8 * ne + 8 * pi++;
                    put16(pr, static_cast<unsigned>(pp.w));
                    put16(pr + 2, static_cast<unsigned>(pp.h));
                    put32(pr + 4, at);
                    at += static_cast<uint32_t>(pp.w) * pp.h;
                    done = true;
                }
                delete[] pages;
                delete doc;
                extra->close_pdf();
                xs = extra->open();
                if (done) {
                    if (progress) progress(k - n, ne, ctx);
                    continue;
                }
                // (the page's picture couldn't be had: the text, as it is)
            }
            size_t len = x.len < 16383 ? x.len : 16383;
            ok = xs && xs->read_at(x.at, reinterpret_cast<uint8_t*>(text), len) == len;
            if (ok) len = fix_text(fix, x.kind, x.number, text, len, 16383);
            size_t f = 0, t = len;
            if (ok && !gbc_trim(text, &f, &t)) f = t = 0;
            ok = ok && put_text(text + f, t - f);
            if (progress) progress(k - n, ne, ctx);
        }
        extra->close();
    }
    for (int i = 0; ok && i < n; ++i) {
        const GbcEntry& e = es[i];
        uint8_t* er = table + 8 * i;
        er[0] = 'J';
        put16(er + 2, static_cast<unsigned>(e.number));
        put16(er + 4, static_cast<unsigned>(pi));
        const int first = pi;
        size_t len = fix_text(fix, 'J', e.number, text, gbc_text(dat, e, text, 16384), 16383);
        size_t ma = 0, mb = 0;
        if (!plan[i]) len = gbc_finish(extra, e.number, text, len, 16383);
        if (plan[i] && gbc_marker(text, len, &ma, &mb)) {
            size_t f0 = 0, t0 = ma, f1 = mb, t1 = len;
            if (gbc_trim(text, &f0, &t0)) ok = put_text(text + f0, t0 - f0);
            // The picture
            bool done = false;
            dax::ByteSource* js = ok ? pics.open(e.number) : nullptr;
            jpeg::Info ji;
            if (js && jpeg::probe(*js, 0, js->size(), pool, ji) && ji.width > 0 && ji.width <= 1700 && ji.height > 0 &&
                ji.height < 65536) {
                int pw = 0, ph = 0;
                ok = write_whole(*js, pool, out, at, &pw, &ph);
                if (ok) {
                    uint8_t* pr = table + 8 * ne + 8 * pi++;
                    put16(pr, static_cast<unsigned>(pw));
                    put16(pr + 2, static_cast<unsigned>(ph));
                    put32(pr + 4, at);
                    at += static_cast<uint32_t>(pw) * ph;
                    done = true;
                }
            }
            if (ok && !done) ok = put_text(text + ma, mb - ma);       // (the picture wouldn't open after all: its note)
            if (ok && gbc_trim(text, &f1, &t1)) ok = put_text(text + f1, t1 - f1);
        } else if (ok) {
            ok = put_text(text, len);
        }
        put16(er + 6, static_cast<unsigned>(pi - first));
        if (progress) progress(nx + i + 1, ne, ctx);
    }
    if (ok) {
        uint8_t h[kHeader] = {};
        h[4] = 2;
        h[5] = kRevision;
        put16(h + 6, static_cast<unsigned>(ne));
        put16(h + 8, static_cast<unsigned>(pi));
        const size_t il = strlen(id);
        memcpy(h + 12, id, il < 32 ? il : 32);
        for (int i = 0; i < 256; ++i) palette_rgb(i, h + 44 + 3 * i, h + 45 + 3 * i, h + 46 + 3 * i);
        ok = pi == pieces && out.write_at(0, h, sizeof h) && out.write_at(kHeader, table, static_cast<size_t>(ne + pi) * 8);
    }
    if (ok) ok = out.write_at(0, reinterpret_cast<const uint8_t*>("GBJ2"), 4);
    free(use);
    free(table);
    free(pool);
    free(text);
    free(plan);
    delete[] es;
    return ok;
}

// ---- reading it -------------------------------------------------------------

bool read_info(dax::ByteSource& src, Info& out)
{
    uint8_t h[kHeader];
    if (src.read_at(0, h, sizeof h) != sizeof h || memcmp(h, "GBJ2", 4) != 0 || (h[4] != 1 && h[4] != 2)) return false;
    out.version = h[4];
    out.revision = h[5];
    out.entries = u16(h + 6);
    out.pieces = u16(h + 8);
    out.maps = u16(h + 10);
    memcpy(out.pdf_id, h + 12, 32);
    out.pdf_id[32] = 0;
    memcpy(out.palette, h + 44, 768);
    return kHeader + 8u * static_cast<uint32_t>(out.entries + out.pieces) <= src.size();
}

bool find(dax::ByteSource& src, const Info& info, char kind, int number, int* first, int* count)
{
    for (int e = 0; e < info.entries; ++e) {
        uint8_t r[8];
        if (src.read_at(kHeader + 8u * static_cast<uint32_t>(e), r, 8) != 8) return false;
        if (r[0] != static_cast<uint8_t>(kind) || u16(r + 2) != number) continue;
        *first = u16(r + 4);
        *count = u16(r + 6);
        return *first + *count <= info.pieces && *count > 0;
    }
    return false;
}

bool piece(dax::ByteSource& src, const Info& info, int i, PieceInfo& out)
{
    if (i < 0 || i >= info.pieces) return false;
    uint8_t r[8];
    if (src.read_at(kHeader + 8u * static_cast<uint32_t>(info.entries + i), r, 8) != 8) return false;
    out.w = u16(r);
    out.h = u16(r + 2);
    out.offset = u32(r + 4);
    if (out.w == 0) return out.h > 0 && out.offset + static_cast<uint32_t>(out.h) <= src.size();     // text
    return out.h > 0 && out.offset + static_cast<uint32_t>(out.w) * out.h <= src.size();
}

int piece_black(dax::ByteSource& src, const PieceInfo& p, uint8_t* row)
{
    if (p.text() || p.w <= 0 || p.h <= 0) return 0;
    uint32_t hist[256] = {};
    const int n = p.h < 32 ? p.h : 32;
    for (int k = 0; k < n; ++k) {
        const int y = static_cast<int>((static_cast<int64_t>(k) * 2 + 1) * p.h / (2 * n));
        if (src.read_at(p.offset + static_cast<uint32_t>(y) * p.w, row, static_cast<size_t>(p.w)) != static_cast<size_t>(p.w))
            return 0;
        for (int x = 0; x < p.w; ++x) ++hist[row[x]];
    }
    return black_point(hist);
}

namespace {

bool is_letter(char c) { return (c | 0x20) >= 'a' && (c | 0x20) <= 'z'; }

// The word `w` at s, a whole word (not inside a longer one)
bool word_at(const char* text, const char* s, const char* w)
{
    if (!upper_eq(s, w) || (s > text && is_letter(s[-1]))) return false;
    return !is_letter(s[strlen(w)]);
}

char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; }
bool is_roman(char c)
{
    c = upper(c);
    return c == 'I' || c == 'V' || c == 'X' || c == 'L' || c == 'C' || c == 'D' || c == 'M';
}

// A Roman numeral of n letters at s (written the usual way: "CXIV", never
// "CXIIII"), or -1
int roman_value(const char* s, int n)
{
    static const struct { const char* r; int v; } kR[] = {
        {"M", 1000}, {"CM", 900}, {"D", 500}, {"CD", 400}, {"C", 100}, {"XC", 90}, {"L", 50},
        {"XL", 40},  {"X", 10},   {"IX", 9},  {"V", 5},    {"IV", 4},  {"I", 1}};
    int v = 0, i = 0;
    for (const auto& r : kR) {
        // (M up to 3 times, the others as the usual spelling allows)
        const int len = static_cast<int>(strlen(r.r));
        const int most = (len == 1 && (r.v == 1000 || r.v == 100 || r.v == 10 || r.v == 1)) ? 3 : 1;
        for (int k = 0; k < most && i + len <= n; ++k) {
            bool same = true;
            for (int j = 0; j < len; ++j)
                if (upper(s[i + j]) != r.r[j]) same = false;
            if (!same) break;
            v += r.v;
            i += len;
        }
    }
    return i == n && v > 0 ? v : -1;
}

// One number of a list at p (spaces, '#' first): its value, and *end after
// it; -1 if there's none. Roman: a numeral ending at a non-letter.
int list_item(const char* p, bool roman, const char** end)
{
    while (is_space(*p) || (!roman && *p == '#')) ++p;
    if (roman) {
        int n = 0;
        while (is_roman(p[n])) ++n;
        if (n == 0 || is_letter(p[n])) return -1;
        const int v = roman_value(p, n);
        *end = p + n;
        return v;
    }
    const int v = number_after(p);
    if (v < 0) return -1;
    while (*p >= '0' && *p <= '9') ++p;
    *end = p;
    return v;
}

// A list after a keyword: "23 AND 14", "#5", "LXIV, LXXVIII, CIX, AND LIX"
// - the values into vals (up to max; the count returned), *end after the last
int number_list(const char* p, bool roman, int* vals, int max, const char** end)
{
    int n = 0;
    const char* e = nullptr;
    int v = list_item(p, roman, &e);
    while (v >= 0 && n < max) {
        vals[n++] = v;
        *end = e;
        // ", " / " AND " / ", AND " / " & " - then the next one
        const char* q = e;
        bool sep = false;
        if (*q == ',') {
            ++q;
            sep = true;
        }
        while (is_space(*q)) ++q;
        if (upper_eq(q, "AND") && !is_letter(q[3])) {
            q += 3;
            sep = true;
        } else if (*q == '&') {
            ++q;
            sep = true;
        }
        if (!sep) break;
        v = list_item(q, roman, &e);
    }
    return n;
}

// "JOURNAL" in the same sentence a little before s (no '.', '!', '?' between)
bool journal_before(const char* text, const char* s)
{
    for (int k = 0; k < 40 && s > text; ++k) {
        --s;
        if (*s == '.' || *s == '!' || *s == '?') return false;
        if (upper_eq(s, "JOURNAL")) return true;
    }
    return false;
}

} // namespace

int roman_number(const char* s, int n) { return n > 0 && n < 16 ? roman_value(s, n) : -1; }

int find_mentions(const char* text, Mention* out, int max)
{
    int got = 0;
    auto add = [&](char k, int v) {
        if (got < max) out[got++] = Mention{k, v};
    };
    int vals[8];
    for (const char* s = text; *s; ++s) {
        const bool plural = word_at(text, s, "ENTRIES");
        if (plural || word_at(text, s, "ENTRY")) {
            // A journal entry's number (or a list): with JOURNAL a few words
            // before in the sentence ("JOURNAL ENTRY 31", "JOURNAL AS ENTRY 59",
            // Pool's "INTO YOUR JOURNAL CALLING IT ENTRY 10" / "UNDER ENTRIES 23
            // AND 14"), JOURNAL soon after (Pool's "TALK ENTRY 55 IN YOUR
            // JOURNAL"), or in brackets (Pool's papers listed after "... INTO
            // YOUR JOURNAL:" one a line, each "(ENTRY 33)")
            const char* end = s;
            const int n = number_list(s + (plural ? 7 : 5), false, vals, 8, &end);
            if (n == 0) continue;
            bool ok = (s > text && s[-1] == '(') || journal_before(text, s);
            for (int k = 0; !ok && k < 24 && end[k]; ++k)
                if (upper_eq(end + k, "JOURNAL")) ok = true;
            if (ok)
                for (int i = 0; i < n; ++i) add('J', vals[i]);
            s = end - 1;
        } else if (upper_eq(s, "INTRODUCTION TO YOUR JOURNAL")) {
            // Gateway's start: "... AS THE INTRODUCTION TO YOUR JOURNAL." (Treasures':
            // "YOU RECORD HIS WORDS AS THE INTRODUCTION ...") -
            // the journal's Introduction (kind 'I', number 1)
            add('I', 1);
        } else if (upper_eq(s, "TAVERN TALE") && (s == text || !is_letter(s[-1]))) {
            // "TAVERN TALE 7", "#12", Champions' "TAVERN TALE NUMBER 3"
            const char* p = s + 11;
            if (upper(*p) == 'S') ++p;
            while (is_space(*p)) ++p;
            if (word_at(text, p, "NUMBER")) p += 6;
            const char* end = p;
            const int n = number_list(p, false, vals, 8, &end);
            for (int i = 0; i < n; ++i) add('T', vals[i]);
            if (n) s = end - 1;
        } else if (upper_eq(s, "PROCLAMATION") && (s == text || !is_letter(s[-1]))) {
            // Pool's City Hall: "... IN YOUR JOURNAL YOU NOTE PROCLAMATION CXIV."
            // / "PROCLAMATIONS LXIV, LXXVIII, CIX, AND LIX." - the journal's
            // proclamations by their numerals; the list ends the words (not
            // "PROCLAMATION I HAVE ..."). (Its script prints the word and the
            // numeral as two texts, the numeral without a space before it.)
            const char* p = s + 12;
            if (upper(*p) == 'S' && !is_letter(p[1])) ++p;
            const char* end = p;
            const int n = number_list(p, true, vals, 8, &end);
            const char* q = end;
            while (n && is_space(*q)) ++q;
            if (n == 0 || is_letter(*q)) continue;
            for (int i = 0; i < n; ++i) add('P', vals[i]);
            s = end - 1;
        }
    }
    return got;
}

char find_mention(const char* text, int* number)
{
    Mention m[16];
    const int n = find_mentions(text, m, 16);
    if (n == 0) return 0;
    *number = m[n - 1].number;
    return m[n - 1].kind;
}

void mention_name(char kind, int number, char* out, size_t cap)
{
    if (cap == 0) return;
    if (kind == 'I') {
        snprintf(out, cap, "Introduction");
        return;
    }
    if (kind == 'P') {
        // the Roman numeral, as the journal's heading
        static const struct { const char* r; int v; } kR[] = {
            {"M", 1000}, {"CM", 900}, {"D", 500}, {"CD", 400}, {"C", 100}, {"XC", 90}, {"L", 50},
            {"XL", 40},  {"X", 10},   {"IX", 9},  {"V", 5},    {"IV", 4},  {"I", 1}};
        char r[24];
        size_t o = 0;
        int v = number > 0 && number < 4000 ? number : 0;
        for (const auto& k : kR)
            while (v >= k.v && o + strlen(k.r) < sizeof r) {
                for (const char* c = k.r; *c; ++c) r[o++] = *c;
                v -= k.v;
            }
        r[o] = 0;
        snprintf(out, cap, "Proclamation %s", r);
        return;
    }
    snprintf(out, cap, "%s %d", kind == 'T' ? "Tavern Tale" : "Journal Entry", number);
}

} // namespace journal
