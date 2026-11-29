#include "cluebook.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>

#include "inflate.h"
#include "jpeg.h"
#include "pdf.h"
#include "pdf_text.h"
#include "font.h"

namespace cluebook {

const Book* find(games::Game game, int pages, float aspect)
{
    for (int i = 0; i < kBookCount; ++i)
        if (kBooks[i].game == game && kBooks[i].pages == pages &&
            (aspect < 0 || std::fabs(kBooks[i].aspect - aspect) < 0.012f * kBooks[i].aspect))
            return &kBooks[i];
    return nullptr;
}

namespace {

float poly(const float* c, float u, float v)
{
    u /= 16.0f;
    v /= 16.0f;
    const float v2 = v * v, u2 = u * u;
    return c[0] + c[1] * v + c[2] * v2 + c[3] * v2 * v + c[4] * u + c[5] * u * v + c[6] * u * v2 + c[7] * u2 +
           c[8] * u2 * v + c[9] * u2 * u;
}

// The page picture, whole, RGB888
struct Page {
    uint8_t* rgb = nullptr;
    int      w = 0, h = 0;
};

bool page_block(int x, int y, int w, int h, const uint8_t* rgb, void* ctx)
{
    Page& p = *static_cast<Page*>(ctx);
    for (int j = 0; j < h; ++j) {
        if (y + j >= p.h) break;
        const int n = x + w > p.w ? p.w - x : w;
        if (n > 0) memcpy(p.rgb + (static_cast<size_t>(y + j) * p.w + x) * 3, rgb + static_cast<size_t>(j) * w * 3, n * 3);
    }
    return true;
}

// A name's line: the text lines whose middle is inside the box, left to right
struct NameSink : pdf::TextSink {
    const float* box;
    char text[96] = "";
    float at[8] = {};
    int n = 0;
    bool line(const pdf::TextLine& l) override
    {
        const float y = l.y + l.size * 0.35f;      // (the line's middle, from the page's foot)
        const float mid = (l.x + l.x_end) / 2;
        if (y < box[2] || y > box[3] || mid < box[0] || mid > box[1]) return true;
        // (in the order across the page)
        size_t len = strlen(text);
        if (len + l.len + 2 >= sizeof text) return true;
        if (len) text[len++] = ' ';
        memcpy(text + len, l.text, l.len);
        text[len + l.len] = 0;
        ++n;
        return true;
    }
};

// The picture the book's maps are in on that page: its whole picture, or (picture 1) its largest
bool map_picture(dax::ByteSource& src, const pdf::Doc& doc, int page_obj, int which, pdf::Image& img, int rank = 0)
{
    if (which == 0) return pdf::page_image(src, doc, page_obj, img);
    pdf::Picture pics[pdf::kMaxPictures];
    const int n = pdf::page_pictures(src, doc, page_obj, pics, pdf::kMaxPictures);
    // (the rank-th largest; equal sizes in the page's order)
    bool used[pdf::kMaxPictures] = {};
    int best = -1;
    for (int r = 0; r <= rank; ++r) {
        best = -1;
        for (int i = 0; i < n; ++i)
            if (!used[i] && (best < 0 || pics[i].width * pics[i].height > pics[best].width * pics[best].height)) best = i;
        if (best < 0) return false;
        used[best] = true;
    }
    return pdf::page_image(src, doc, page_obj, img, pics[best].index);
}

// A Flate picture of one 8-bit channel (grey) into the page's RGB
struct In : inflate::Input {
    dax::ByteSource& src;
    uint32_t at, end;
    uint8_t buf[512];
    uint32_t b0 = 0, b1 = 0;
    In(dax::ByteSource& s, uint32_t a, uint32_t e) : src(s), at(a), end(e) {}
    int byte() override
    {
        if (b0 == b1) {
            if (at >= end) return -1;
            const uint32_t k = end - at < sizeof buf ? end - at : sizeof buf;
            b1 = static_cast<uint32_t>(src.read_at(at, buf, k));
            b0 = 0;
            at += k;
            if (!b1) return -1;
        }
        return buf[b0++];
    }
};
struct Out : inflate::Output {
    Page* p;
    size_t i = 0, n;
    bool put(uint8_t b) override
    {
        if (i >= n) return false;
        uint8_t* d = p->rgb + i * 3;
        d[0] = d[1] = d[2] = b;
        return ++i < n;
    }
};
bool decode_grey(dax::ByteSource& src, const pdf::Image& img, Page& pg)
{
    uint8_t* window = static_cast<uint8_t*>(malloc(inflate::kWindow));
    if (!window) return false;
    In in(src, img.data_at + 2, img.data_at + img.data_len);       // (past the zlib header)
    Out out;
    out.p = &pg;
    out.n = static_cast<size_t>(pg.w) * pg.h;
    inflate::raw(in, out, window);
    free(window);
    return out.i == out.n;
}

} // namespace

void grid_point(const Map& m, float u, float v, float* x, float* y)
{
    *x = poly(m.cx, u, v);
    *y = poly(m.cy, u, v);
}

void tidy_name(const char* in, char* out, size_t cap)
{
    if (!cap) return;
    while (*in == ' ') ++in;
    // ("J. " / "J." / "12. " - the book's letter or number for the map)
    const char* p = in;
    while (*p && *p != ' ' && *p != '.' && p - in < 3 && isalnum(static_cast<unsigned char>(*p))) ++p;
    const char* q = p;
    while (*q == ' ') ++q;
    if (p > in && *q == '.') {
        p = q;
        in = p + 1;
        while (*in == ' ') ++in;
    }
    size_t o = 0;
    bool start = true;
    char word[24];
    size_t wl = 0;
    auto flush = [&](bool first) {
        word[wl] = 0;
        static const char* small[] = {"of", "the", "and", "to", "in", "at", "on", "a", "an", "for"};
        bool lower = false;
        if (!first)
            for (const char* s : small)
                if (strcasecmp(word, s) == 0) lower = true;
        for (size_t i = 0; i < wl && o + 1 < cap; ++i) {
            const char c = word[i];
            out[o++] = (i == 0 && !lower) ? static_cast<char>(toupper(static_cast<unsigned char>(c)))
                                           : static_cast<char>(tolower(static_cast<unsigned char>(c)));
        }
        wl = 0;
    };
    bool any = false;
    for (; *in; ++in) {
        const char c = *in;
        if (isalnum(static_cast<unsigned char>(c)) || c == '\'') {
            if (wl + 1 < sizeof word) word[wl++] = c;
            continue;
        }
        if (wl) {
            flush(!any);
            any = true;
        }
        if (c == ' ') {
            if (o && out[o - 1] != ' ' && o + 1 < cap) out[o++] = ' ';
        } else if (o + 1 < cap) {
            out[o++] = c;
        }
        start = false;
    }
    if (wl) flush(!any);
    while (o && (out[o - 1] == ' ' || out[o - 1] == ':' || out[o - 1] == '-')) --o;
    out[o] = 0;
    (void)start;
}

namespace {

// The first row of the map whose row i is (a map in pieces: its rows in a row)
int first_of(const Book& b, int i)
{
    while (i > 0 && b.maps[i - 1].geo == b.maps[i].geo && b.maps[i - 1].block == b.maps[i].block) --i;
    return i;
}

// Row m's squares cut from its page into the picture (nw x nh, sq pixels a square, kMargin squares round the grid),
// straightened by its grid; a whole map with its margin (the book's own row and column numbers), a piece only its
// squares and a hair round them (its border line whole where it meets another piece)
void cut(const Map& m, const Page& pg, uint8_t* pic, int nw, int nh, int sq)
{
    const bool whole = m.whole();
    constexpr float kHair = 0.07f;
    for (int oy = 0; oy < nh; ++oy)
        for (int ox = 0; ox < nw; ++ox) {
            const float u = (ox + 0.5f) / sq - kMargin, v = (oy + 0.5f) / sq - kMargin;
            if (!whole && (u < m.x0 - kHair || u >= m.x1 + kHair || v < m.y0 - kHair || v >= m.y1 + kHair)) continue;
            uint8_t* d = pic + (static_cast<size_t>(oy) * nw + ox) * 3;
            if (!whole && (d[0] != 255 || d[1] != 255 || d[2] != 255)) continue;   // (an earlier piece's line)
            float fx, fy;
            grid_point(m, u, v, &fx, &fy);
            const float px = fx * pg.w - 0.5f, py = fy * pg.h - 0.5f;
            const int ix = static_cast<int>(std::floor(px)), iy = static_cast<int>(std::floor(py));
            const float ax = px - ix, ay = py - iy;
            if (ix < 0 || iy < 0 || ix + 1 >= pg.w || iy + 1 >= pg.h) {
                d[0] = d[1] = d[2] = 255;
                continue;
            }
            const uint8_t* a = pg.rgb + (static_cast<size_t>(iy) * pg.w + ix) * 3;
            const uint8_t* b = a + static_cast<size_t>(pg.w) * 3;
            for (int c = 0; c < 3; ++c) {
                const float t = a[c] * (1 - ax) + a[c + 3] * ax, s = b[c] * (1 - ax) + b[c + 3] * ax;
                d[c] = static_cast<uint8_t>(t * (1 - ay) + s * ay + 0.5f);
            }
        }
}

// The book's ink in a picture (its walls' colour): the mean of its strongly inked pixels; fallback a blue
void ink_of(const uint8_t* pic, int nw, int nh, int sq, uint8_t ink[3])
{
    const int band = static_cast<int>(kMargin * sq);
    ink[0] = 40;
    ink[1] = 64;
    ink[2] = 160;
    uint64_t sum[3] = {0, 0, 0}, count = 0;
    for (int y = band; y < nh - band; y += 2)
        for (int x = band; x < nw - band; x += 2) {
            const uint8_t* p = pic + (static_cast<size_t>(y) * nw + x) * 3;
            const int mx = std::max(p[0], std::max(p[1], p[2])), mn = std::min(p[0], std::min(p[1], p[2]));
            if ((p[0] + p[1] + p[2]) / 3 < 120 || (mx - mn > 90 && mn < 150)) {
                for (int c = 0; c < 3; ++c) sum[c] += p[c];
                ++count;
            }
        }
    if (count > 50)
        for (int c = 0; c < 3; ++c) ink[c] = static_cast<uint8_t>(sum[c] / count);
}

// A map put together from pieces: the book's numbers round each piece are the piece's own (the Sewers' rows run on
// 16 - 47 down its strips), so the margin is cleared and the map's own 0 - 15 (0 - w - 1, 0 - h - 1) drawn there, above the columns and
// left of the rows, in the book's own ink (its walls' colour - Champions' red, Curse's blue; the engine's Clear font's
// digits)
void numbers(uint8_t* pic, int nw, int nh, int sq, int mw, int mh)
{
    const int band = static_cast<int>(kMargin * sq);
    uint8_t ink[3];
    ink_of(pic, nw, nh, sq, ink);
    for (int y = 0; y < nh; ++y)
        for (int x = 0; x < nw; ++x)
            if (x < band - 1 || y < band - 1 || x > nw - band || y > nh - band)
                memset(pic + (static_cast<size_t>(y) * nw + x) * 3, 255, 3);
    const float k = 0.36f * sq / 7.0f;      // (a digit's 7 rows 0.36 of a square high)
    auto put = [&](int num, float cx, float cy) {
        const int digits = num >= 10 ? 2 : 1;
        const float w = digits * 7 * k;
        const int x0 = static_cast<int>(cx - w / 2), y0 = static_cast<int>(cy - 3.5f * k);
        const int pw = static_cast<int>(w + 1), ph = static_cast<int>(7 * k + 1);
        for (int dy = 0; dy < ph; ++dy)
            for (int dx = 0; dx < pw; ++dx) {
                const int gx = static_cast<int>(dx / k), gy = static_cast<int>(dy / k);
                if (gy >= 7) continue;
                const int which = gx / 7, col = gx % 7;
                if (which >= digits) continue;
                const int d = digits == 2 ? (which == 0 ? num / 10 : num % 10) : num;
                if (!(font::kClearText[16 + d][gy] & (0x80 >> col))) continue;
                const int x = x0 + dx, y = y0 + dy;
                if (x < 0 || y < 0 || x >= nw || y >= nh) continue;
                uint8_t* p = pic + (static_cast<size_t>(y) * nw + x) * 3;
                p[0] = ink[0];
                p[1] = ink[1];
                p[2] = ink[2];
            }
    };
    for (int i = 0; i < mw; ++i) put(i, (kMargin + i + 0.5f) * sq, kMargin * sq * 0.5f);
    for (int i = 0; i < mh; ++i) put(i, kMargin * sq * 0.5f, (kMargin + i + 0.5f) * sq);
}

// Rows k0 - k1 of a map: those with page 0 are squares the book leaves blank (a castle's maze) - their walls drawn
// from the game's own map in the book's ink, a door a small box across its wall, as the books draw them
void draw_blanks(const Book& b, int k0, int k1, uint8_t* pic, int nw, int nh, int sq, Sink& out)
{
    bool any = false;
    for (int k = k0; k <= k1; ++k) any = any || b.maps[k].page == 0;
    if (!any) return;
    geo::Map* gm = new (std::nothrow) geo::Map;
    if (!gm) return;
    if (!out.map(b.maps[k0].geo, b.maps[k0].block, *gm)) {
        delete gm;
        return;
    }
    uint8_t ink[3];
    ink_of(pic, nw, nh, sq, ink);
    const int o = static_cast<int>(kMargin * sq + 0.5f);
    const int th = std::max(2, sq / 10);
    auto dot = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= nw || y >= nh) return;
        memcpy(pic + (static_cast<size_t>(y) * nw + x) * 3, ink, 3);
    };
    auto white = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= nw || y >= nh) return;
        memset(pic + (static_cast<size_t>(y) * nw + x) * 3, 255, 3);
    };
    // (first the books' faint dotted grid on those squares, as round the squares they draw)
    uint8_t faint[3];
    for (int c = 0; c < 3; ++c) faint[c] = static_cast<uint8_t>(255 - (255 - ink[c]) * 30 / 100);
    for (int k = k0; k <= k1; ++k) {
        const Map& m = b.maps[k];
        if (m.page != 0) continue;
        for (int y = m.y0; y <= m.y1; ++y)
            for (int px = o + m.x0 * sq; px <= o + m.x1 * sq; px += 3) {
                const int py = o + y * sq;
                if (px >= 0 && py >= 0 && px < nw && py < nh) memcpy(pic + (static_cast<size_t>(py) * nw + px) * 3, faint, 3);
            }
        for (int x = m.x0; x <= m.x1; ++x)
            for (int py = o + m.y0 * sq; py <= o + m.y1 * sq; py += 3) {
                const int px = o + x * sq;
                if (px >= 0 && py >= 0 && px < nw && py < nh) memcpy(pic + (static_cast<size_t>(py) * nw + px) * 3, faint, 3);
            }
    }
    for (int k = k0; k <= k1; ++k) {
        const Map& m = b.maps[k];
        if (m.page != 0) continue;
        for (int y = m.y0; y < m.y1; ++y)
            for (int x = m.x0; x < m.x1; ++x) {
                const int X = o + x * sq, Y = o + y * sq;
                for (int d = 0; d < 8; d += 2) {
                    if (!geo::wall(*gm, x, y, d)) continue;
                    // (the side: from (ax, ay) along (ux, uy) for sq pixels; across it (vx, vy))
                    const int ax = d == 2 ? X + sq : X, ay = d == 4 ? Y + sq : Y;
                    const int ux = (d == 0 || d == 4) ? 1 : 0, uy = 1 - ux;
                    for (int t = -th / 2; t <= th / 2; ++t)
                        for (int s = 0; s <= sq; ++s) dot(ax + ux * s + uy * t, ay + uy * s + ux * t);
                    if (geo::door(*gm, x, y, d)) {
                        // (a door: a small box across the wall, white inside)
                        const int L = sq * 2 / 5, W = std::max(3, sq / 6);
                        const int cx = ax + ux * sq / 2, cy = ay + uy * sq / 2;
                        for (int a = -L / 2; a <= L / 2; ++a)
                            for (int c = -W / 2; c <= W / 2; ++c) {
                                const int px = cx + ux * a + uy * c, py = cy + uy * a + ux * c;
                                const bool edge = a == -L / 2 || a == L / 2 || c == -W / 2 || c == W / 2;
                                if (edge) dot(px, py);
                                else white(px, py);
                            }
                    }
                }
            }
    }
    geo::release(*gm);
    delete gm;
}

// The row's name: its fix, or the words in its name box on its page
void say_name(const Map& m, dax::ByteSource& src, pdf::Doc& doc, const int* pages, pdf::TextReader& text, Sink& out)
{
    if (m.fix) {
        if (m.fix[0]) out.name(m, m.fix);
    } else if (m.name[1] > m.name[0]) {
        NameSink ns;
        ns.box = m.name;
        text.page(src, doc, pages[m.page - 1], ns);
        if (ns.text[0]) {
            char tidy[96];
            tidy_name(ns.text, tidy, sizeof tidy);
            if (tidy[0]) out.name(m, tidy);
        }
    }
}

} // namespace

int make(dax::ByteSource& src, games::Game game, Sink& out)
{
    pdf::Doc* doc = new (std::nothrow) pdf::Doc;
    int* pages = new (std::nothrow) int[pdf::kMaxPages];
    uint8_t* pool = static_cast<uint8_t*>(malloc(jpeg::kPoolSize));
    pdf::TextReader* text = new (std::nothrow) pdf::TextReader;
    int made = -2;
    const Book* book = nullptr;
    int n_pages = 0;
    uint32_t* more = nullptr;
    if (!doc || !pages || !pool || !text || !text->ok()) goto done;
    made = -1;
    doc->window = text->window();       // (object streams inflate in the reader's window)
    if (!pdf::open_large(src, *doc, &more)) goto done;      // (Steam Gateway's book has 6,370 objects)
    n_pages = pdf::pages(src, *doc, pages, pdf::kMaxPages);
    // (the edition: its page count, then the shape of the page its first map is on)
    for (int i = 0; i < kBookCount && !book; ++i) {
        const Book& b = kBooks[i];
        if (b.game != game || b.pages != n_pages || b.n == 0 || b.maps[0].page > n_pages) continue;
        pdf::Image im;
        if (map_picture(src, *doc, pages[b.maps[0].page - 1], b.picture, im) && im.height > 0)
            book = find(game, n_pages, static_cast<float>(im.width) / im.height);
    }
    if (!book) goto done;
    made = 0;
    {
        int cur = 0, cur_pic = 0;      // (the page and picture in hand)
        Page pg;
        uint8_t* pic = nullptr;     // (the map's picture in hand - a map in pieces put together row by row)
        int sq = 0, nw = 0, nh = 0;
        for (int i = 0; i < book->n; ++i) {
            const Map& m = book->maps[i];
            const bool first = i == 0 || book->maps[i - 1].geo != m.geo || book->maps[i - 1].block != m.block;
            const bool last = i + 1 == book->n || book->maps[i + 1].geo != m.geo || book->maps[i + 1].block != m.block;
            out.progress(i, book->n);
            if (first) {
                free(pic);
                pic = nullptr;
            }
            if (m.page >= 1 && m.page <= n_pages && (m.page != cur || m.pic != cur_pic)) {
                free(pg.rgb);
                pg = Page();
                cur = m.page;
                cur_pic = m.pic;
                pdf::Image img;
                if (map_picture(src, *doc, pages[m.page - 1], book->picture, img, m.pic)) {
                    pg.rgb = static_cast<uint8_t*>(malloc(static_cast<size_t>(img.width) * img.height * 3));
                    if (!pg.rgb) {
                        made = -2;
                        break;
                    }
                    pg.w = img.width;
                    pg.h = img.height;
                    memset(pg.rgb, 255, static_cast<size_t>(pg.w) * pg.h * 3);
                    if (img.jpeg ? !jpeg::decode(src, img.data_at, img.data_len, pool, nullptr, page_block, &pg)
                                 : !decode_grey(src, img, pg)) {
                        free(pg.rgb);
                        pg = Page();
                    }
                }
            }
            if (m.page == 0 || m.page > n_pages || !pg.rgb || m.page != cur || m.pic != cur_pic) {
                if (!last || !pic) continue;    // (a piece missing: the rest still made; a blank's squares last)
            } else {
                if (!pic) {
                    // The square's size in the picture: as the page drew it (a whole number of pixels), across the
                    // squares this row draws
                    float ax, ay, bx, by;
                    const float mid = (m.y0 + m.y1) * 0.5f;
                    grid_point(m, m.x0, mid, &ax, &ay);
                    grid_point(m, m.x1, mid, &bx, &by);
                    sq = static_cast<int>(std::lround((bx - ax) * pg.w / (m.x1 - m.x0)));
                    if (sq < 12) sq = 12;
                    if (sq > 64) sq = 64;
                    nw = static_cast<int>((m.w + 2 * kMargin) * sq);
                    nh = static_cast<int>((m.h + 2 * kMargin) * sq);
                    pic = static_cast<uint8_t*>(malloc(static_cast<size_t>(nw) * nh * 3));
                    if (!pic) {
                        made = -2;
                        break;
                    }
                    memset(pic, 255, static_cast<size_t>(nw) * nh * 3);
                }
                cut(m, pg, pic, nw, nh, sq);
            }
            if (last) {
                draw_blanks(*book, first_of(*book, i), i, pic, nw, nh, sq, out);
                bool pieced = false;    // (the book's own numbers kept round a whole map - its blanks drawn or not)
                for (int k = first_of(*book, i); k <= i; ++k)
                    pieced = pieced || (book->maps[k].page != 0 && !book->maps[k].whole());
                if (pieced) numbers(pic, nw, nh, sq, m.w, m.h);
                const bool go = out.picture(book->maps[first_of(*book, i)], sq, nw, nh, pic);
                free(pic);
                pic = nullptr;
                ++made;
                for (int k = first_of(*book, i); k <= i; ++k)
                    if (book->maps[k].page >= 1 && book->maps[k].page <= n_pages)
                        say_name(book->maps[k], src, *doc, pages, *text, out);
                if (!go) break;
            }
        }
        free(pic);
        free(pg.rgb);
        out.progress(book->n, book->n);
    }
done:
    free(more);
    delete text;
    free(pool);
    delete[] pages;
    delete doc;
    return made;
}

} // namespace cluebook
