#include "cluebook.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>

#include "inflate.h"
#include "jpeg.h"
#include "pdf.h"
#include "pdf_text.h"
#include "font.h"
#include <cstdio>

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
// One bit a pixel (GOG Gateway's cluebook - Tom, 2026-12-04): 0 black unless /Decode [1 0] turns it round; each row
// a whole number of bytes
struct BitOut : inflate::Output {
    Page* p;
    size_t i = 0, n;
    int x = 0;
    uint8_t zero = 0, one = 255;
    bool put(uint8_t b) override
    {
        for (int k = 7; k >= 0 && x < p->w; --k, ++x) {
            if (i >= n) return false;
            uint8_t* d = p->rgb + i++ * 3;
            d[0] = d[1] = d[2] = (b >> k & 1) ? one : zero;
        }
        if (x >= p->w) x = 0;
        return i < n;
    }
};
bool decode_grey(dax::ByteSource& src, const pdf::Image& img, Page& pg)
{
    uint8_t* window = static_cast<uint8_t*>(malloc(inflate::kWindow));
    if (!window) return false;
    In in(src, img.data_at + 2, img.data_at + img.data_len);       // (past the zlib header)
    const size_t n = static_cast<size_t>(pg.w) * pg.h;
    if (img.bpc == 1) {
        BitOut out;
        out.p = &pg;
        out.n = n;
        if (img.invert) {
            out.zero = 255;
            out.one = 0;
        }
        inflate::raw(in, out, window);
        free(window);
        return out.i == out.n;
    }
    if (img.bpc != 8) {
        free(window);
        return false;
    }
    Out out;
    out.p = &pg;
    out.n = n;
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

const Layout* layout(games::Game game, uint8_t geo, uint8_t block)
{
    for (int i = 0; i < kLayoutCount; ++i)
        if (kLayouts[i].game == game && kLayouts[i].geo == geo && kLayouts[i].block == block) return &kLayouts[i];
    return nullptr;
}

bool laid(const Layout& l, int x, int y, int* u, int* v)
{
    if (x < 0 || y < 0 || x >= 16 || y >= 16 || l.at[y * 16 + x] == kNowhere) return false;
    *u = l.at[y * 16 + x] & 0xFF;
    *v = l.at[y * 16 + x] >> 8;
    return true;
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

void box_text(const pdf::TextLine* lines, int n, const float box[4], const char* label, char* out, size_t cap)
{
    if (!cap) return;
    out[0] = 0;
    // (the lines inside: their middles)
    int idx[256];
    int k = 0;
    for (int i = 0; i < n && k < 256; ++i) {
        const pdf::TextLine& l = lines[i];
        const float mx = (l.x + l.x_end) / 2, my = l.y + l.size * 0.35f;
        if (mx >= box[0] && mx <= box[2] && my >= box[1] && my <= box[3] && l.len > 0) idx[k++] = i;
    }
    // (top to bottom - a line a size's half apart is the same line - then left to right)
    for (int a = 1; a < k; ++a)
        for (int b = a; b > 0; --b) {
            const pdf::TextLine &p = lines[idx[b - 1]], &q = lines[idx[b]];
            const float tol = 0.5f * (p.size > q.size ? p.size : q.size);
            const bool before = q.y > p.y + tol || (std::fabs(q.y - p.y) <= tol && q.x < p.x);
            if (!before) break;
            std::swap(idx[b - 1], idx[b]);
        }
    size_t o = 0;
    for (int a = 0; a < k; ++a) {
        const pdf::TextLine& l = lines[idx[a]];
        const char* t = l.text;
        int len = l.len;
        while (len && *t == ' ') ++t, --len;
        while (len && t[len - 1] == ' ') --len;
        if (!len) continue;
        // (a hyphen at a line's end and a word going on in small letters: one word)
        const bool join = o > 1 && out[o - 1] == '-' && out[o - 2] != ' ' && islower(static_cast<unsigned char>(*t));
        if (join) --o;
        else if (o && o + 1 < cap) out[o++] = ' ';
        for (int c = 0; c < len && o + 1 < cap; ++c) out[o++] = t[c];
    }
    out[o] = 0;
    // (the entry's own number first: gone - and the OCR's ways with it: "1 0", "14 & 15", "16,17", Death Knights'
    // "8." / "10 ." / "1," / "6-8.")
    if (isalpha(static_cast<unsigned char>(label[0])) && out[0] == label[0] && (out[1] == '.' || out[1] == ' ')) {
        // (a letter's entry - Death Knights' Kalaman "X.")
        size_t p = 1;
        while (out[p] == '.' || out[p] == ' ') ++p;
        memmove(out, out + p, strlen(out + p) + 1);
    } else if (label[0] == '1' && isdigit(static_cast<unsigned char>(label[1])) && !label[2] && out[0] == label[1] &&
               out[1] == ' ') {
        memmove(out, out + 2, strlen(out + 2) + 1);     // (the tens' 1 cut off by the scan's edge - Treasures)
    } else if (label[0] == '1' && !label[1] && (out[0] == 'I' || out[0] == 'l') && out[1] == ' ') {
        memmove(out, out + 2, strlen(out + 2) + 1);     // (the OCR's "I" for 1 - Treasures)
    } else if (label[0] && out[0] == label[0]) {
        size_t p = 0;
        for (;;) {
            size_t q = p;
            while (out[q] && (isdigit(static_cast<unsigned char>(out[q])) || out[q] == ',' || out[q] == '&' ||
                              out[q] == '.' || (out[q] == '-' && q > p) ||
                              // (the OCR's "4E." for "4.")
                              (isupper(static_cast<unsigned char>(out[q])) && q > p &&
                               isdigit(static_cast<unsigned char>(out[q - 1])) && out[q + 1] == '.') ||
                              (q == p && islower(static_cast<unsigned char>(out[q])) && q > 0 && isdigit(static_cast<unsigned char>(out[q - 1])))))
                ++q;
            if (q == p || (out[q] != ' ' && out[q] != 0)) break;
            p = out[q] ? q + 1 : q;
        }
        if (p) memmove(out, out + p, strlen(out + p) + 1);
    } else if (isdigit(static_cast<unsigned char>(label[0])) && isdigit(static_cast<unsigned char>(out[0]))) {
        // (a number the OCR misread - Treasures' "1" for 7, "11" for 17: the entry placed by its order)
        size_t p = 1;
        if (isdigit(static_cast<unsigned char>(out[1]))) p = 2;
        if (out[p] == ' ' && isupper(static_cast<unsigned char>(out[p + 1]))) memmove(out, out + p + 1, strlen(out + p + 1) + 1);
    }
    // (spaces before stops and commas, doubled spaces)
    size_t w = 0;
    for (size_t r = 0; out[r]; ++r) {
        const char c = out[r];
        if (c == ' ' && (out[r + 1] == ' ' || out[r + 1] == '.' || out[r + 1] == ',' || out[r + 1] == ';' ||
                         out[r + 1] == ':' || out[r + 1] == 0 || w == 0))
            continue;
        out[w++] = c;
    }
    out[w] = 0;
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

// A page's lines, kept (their words copied: a TextLine's text lives only while the reader calls)
struct PageLines : pdf::TextSink {
    pdf::TextLine* l = nullptr;
    int            n = 0, cap = 0;
    char*          buf = nullptr;
    size_t         used = 0, room = 0;
    bool           fail = false;
    ~PageLines()
    {
        free(l);
        free(buf);
    }
    void clear()
    {
        n = 0;
        used = 0;
        fail = false;
    }
    bool line(const pdf::TextLine& t) override
    {
        if (n == cap) {
            const int c = cap ? cap * 2 : 256;
            pdf::TextLine* m = static_cast<pdf::TextLine*>(realloc(l, sizeof(pdf::TextLine) * c));
            if (!m) return !(fail = true);
            l = m;
            cap = c;
        }
        if (used + t.len + 1 > room) {
            const size_t r = room ? room * 2 + t.len : 16384 + t.len;
            char* b = static_cast<char*>(realloc(buf, r));
            if (!b) return !(fail = true);
            buf = b;
            room = r;
        }
        memcpy(buf + used, t.text, t.len);
        buf[used + t.len] = 0;
        l[n] = t;
        l[n].text = reinterpret_cast<const char*>(used);     // (an offset until done(): buf may move)
        used += t.len + 1;
        ++n;
        return true;
    }
    void done()
    {
        for (int i = 0; i < n; ++i) l[i].text = buf + reinterpret_cast<size_t>(l[i].text);
    }
};

// The keys' words the books' OCR misread (as the journals' fixes, journal_fixes.cpp): a whole word or phrase,
// put right. Our own corrections - the printed book reads so.
struct KeyFix {
    games::Game game;
    const char* from;
    const char* to;
};
const KeyFix kKeyFixes[] = {
    {games::Game::Unknown, "lhe", "the"},       // (Unknown: every game's)
    {games::Game::Unknown, "draconlans", "draconians"},
    {games::Game::Unknown, "draconfans", "draconians"},
    {games::Game::Unknown, "andjewelry", "and jewelry"},
    {games::Game::Unknown, "theirjobs", "their jobs"},
    {games::Game::Unknown, "reactjust", "react just"},
    {games::Game::Unknown, "lettheir", "let their"},
    {games::Game::Unknown, "hewill", "he will"},
    {games::Game::Unknown, "andan", "and an"},
    {games::Game::Unknown, "floorto", "floor to"},
    {games::Game::Unknown, "thebottom", "the bottom"},
    {games::Game::Unknown, "coffinsare", "coffins are"},
    {games::Game::Unknown, "guarddestroy", "guard destroy"},
    {games::Game::Unknown, "magicusers", "magic-users"},
    {games::Game::Unknown, "I fthe", "If the"},
    {games::Game::Unknown, "I f", "If"},
    {games::Game::Unknown, "offwith", "off with"},
    {games::Game::Unknown, "opensthe", "opens the"},
    {games::Game::TreasuresOfTheSavageFrontier, "anives", "arrives"},
    {games::Game::TreasuresOfTheSavageFrontier, "baning", "barring"},
    {games::Game::TreasuresOfTheSavageFrontier, "party's chann", "party's charm"},
    {games::Game::TreasuresOfTheSavageFrontier, "(hann", "(harm"},
    {games::Game::TreasuresOfTheSavageFrontier, "declpher", "decipher"},
    {games::Game::TreasuresOfTheSavageFrontier, "efreed", "efreet"},
    {games::Game::TreasuresOfTheSavageFrontier, "emple of Tymora", "temple of Tymora"},
    {games::Game::TreasuresOfTheSavageFrontier, "etdns", "ettins"},
    {games::Game::TreasuresOfTheSavageFrontier, "ffer useful", "offer useful"},
    {games::Game::TreasuresOfTheSavageFrontier, "flankblack-robed", "flank black-robed"},
    {games::Game::TreasuresOfTheSavageFrontier, "golern", "golem"},
    {games::Game::TreasuresOfTheSavageFrontier, "helpl", "help!"},
    {games::Game::TreasuresOfTheSavageFrontier, "kamfults", "karnfults"},
    {games::Game::TreasuresOfTheSavageFrontier, "keyevents", "key events"},
    {games::Game::TreasuresOfTheSavageFrontier, "neootyughs", "neo-otyughs"},
    {games::Game::TreasuresOfTheSavageFrontier, "priorlocations", "prior locations"},
    {games::Game::TreasuresOfTheSavageFrontier, "T riboar", "Triboar"},
    {games::Game::TreasuresOfTheSavageFrontier, "slayliving", "slay living"},
    {games::Game::TreasuresOfTheSavageFrontier, "tavem", "tavern"},
    {games::Game::TreasuresOfTheSavageFrontier, "cavems", "caverns"},
    {games::Game::TreasuresOfTheSavageFrontier, "yed and ice", "yeti and ice"},
    {games::Game::TreasuresOfTheSavageFrontier, "undeadcontrolled", "undead-controlled"},
    {games::Game::TreasuresOfTheSavageFrontier, "monsterspells", "monster spells"},
    {games::Game::TreasuresOfTheSavageFrontier, "attackthe", "attack the"},
    {games::Game::TreasuresOfTheSavageFrontier, "neubalizepoison", "neutralize poison"},
    {games::Game::TreasuresOfTheSavageFrontier, "Hosdower", "Hosttower"},
    {games::Game::TreasuresOfTheSavageFrontier, "himjoin", "him join"},
    {games::Game::TreasuresOfTheSavageFrontier, "willjoin", "will join"},
    {games::Game::TreasuresOfTheSavageFrontier, "tojoin", "to join"},
    {games::Game::TreasuresOfTheSavageFrontier, "orJarbarkas", "or Jarbarkas"},
    {games::Game::TreasuresOfTheSavageFrontier, "dustfilled", "dust-filled"},
    {games::Game::TreasuresOfTheSavageFrontier, "blackrobers", "black-robed"},
    {games::Game::TreasuresOfTheSavageFrontier, "hillgiants", "hill giants"},
    {games::Game::TreasuresOfTheSavageFrontier, "greenhags", "green hags"},
    {games::Game::TreasuresOfTheSavageFrontier, "greenhag", "green hag"},
    {games::Game::TreasuresOfTheSavageFrontier, "IfSiulajia", "If Siulajia"},
    {games::Game::TreasuresOfTheSavageFrontier, "FYeezefire", "Freezefire"},
    {games::Game::TreasuresOfTheSavageFrontier, "Mremine", "Firemine"},
    {games::Game::TreasuresOfTheSavageFrontier, "Geildan's", "Geildarr's"},
    {games::Game::TreasuresOfTheSavageFrontier, "Uorkh", "Llorkh"},
    {games::Game::TreasuresOfTheSavageFrontier, "Mintam", "Mintarn"},
    {games::Game::TreasuresOfTheSavageFrontier, "1of the", "of the"},
    {games::Game::TreasuresOfTheSavageFrontier, "T1to check", "to check"},
    {games::Game::TreasuresOfTheSavageFrontier, "1ho ere", "here"},
    {games::Game::TreasuresOfTheSavageFrontier, "ot attack him", "not attack him"},
    {games::Game::TreasuresOfTheSavageFrontier, "This Is", "This is"},
    {games::Game::TreasuresOfTheSavageFrontier, "Inside.", "inside."},
    {games::Game::TreasuresOfTheSavageFrontier, "Ifthe", "If the"},
    {games::Game::TreasuresOfTheSavageFrontier, "ofthe", "of the"},
    {games::Game::TreasuresOfTheSavageFrontier, "byAmanitas", "by Amanitas"},
    {games::Game::TreasuresOfTheSavageFrontier, "forces ofZhentil", "forces of Zhentil"},
    {games::Game::TreasuresOfTheSavageFrontier, "number ofyell", "number of yeti"},
    {games::Game::SecretOfTheSilverBlades, "Ciiants", "Giants"},
    {games::Game::SecretOfTheSilverBlades, "Ciiant's", "Giant's"},
    {games::Game::SecretOfTheSilverBlades, "Ciiant", "Giant"},
    {games::Game::SecretOfTheSilverBlades, "Qiants", "Giants"},
    {games::Game::SecretOfTheSilverBlades, "Qiant", "Giant"},
    {games::Game::SecretOfTheSilverBlades, "(/iants'", "Giants'"},
    {games::Game::SecretOfTheSilverBlades, "(/iants", "Giants"},
    {games::Game::SecretOfTheSilverBlades, "(iiants", "Giants"},
    {games::Game::SecretOfTheSilverBlades, "Qolems", "Golems"},
    {games::Game::SecretOfTheSilverBlades, "Qolem", "Golem"},
    {games::Game::SecretOfTheSilverBlades, "Ciolems", "Golems"},
    {games::Game::SecretOfTheSilverBlades, "(iolems", "Golems"},
    {games::Game::SecretOfTheSilverBlades, "Vmber", "Umber"},
    {games::Game::SecretOfTheSilverBlades, "Ciuards", "Guards"},
    {games::Game::SecretOfTheSilverBlades, "Ciuard", "Guard"},
    {games::Game::SecretOfTheSilverBlades, "(/uards", "Guards"},
    {games::Game::SecretOfTheSilverBlades, "(iuard", "Guard"},
    {games::Game::SecretOfTheSilverBlades, "Quards", "Guards"},
    {games::Game::SecretOfTheSilverBlades, "Wuards", "Wizards"},
    {games::Game::SecretOfTheSilverBlades, "Wuard", "Wizard"},
    {games::Game::SecretOfTheSilverBlades, "Wtzard", "Wizard"},
    {games::Game::SecretOfTheSilverBlades, "W11ards", "Wizards"},
    {games::Game::SecretOfTheSilverBlades, "Cjyno-sphinx", "Gyno-sphinx"},
    {games::Game::SecretOfTheSilverBlades, "Ciyno-sphinx", "Gyno-sphinx"},
    {games::Game::SecretOfTheSilverBlades, "Cjynosphinxes", "Gyno-sphinxes"},
    {games::Game::SecretOfTheSilverBlades, "Cjirdle", "Girdle"},
    {games::Game::SecretOfTheSilverBlades, "Qirdle", "Girdle"},
    {games::Game::SecretOfTheSilverBlades, "Qlobe", "Globe"},
    {games::Game::SecretOfTheSilverBlades, "Med.usae", "Medusae"},
    {games::Game::SecretOfTheSilverBlades, "tv1ayor", "Mayor"},
    {games::Game::SecretOfTheSilverBlades, "derent", "decent"},
    {games::Game::SecretOfTheSilverBlades, "earries", "carries"},
    {games::Game::SecretOfTheSilverBlades, "rells", "cells"},
    {games::Game::SecretOfTheSilverBlades, "fighl", "fight"},
    {games::Game::SecretOfTheSilverBlades, "fiame", "flame"},
    {games::Game::SecretOfTheSilverBlades, "c.aptured", "captured"},
    {games::Game::SecretOfTheSilverBlades, "sec.ond", "second"},
    {games::Game::SecretOfTheSilverBlades, "disarmed. by", "disarmed by"},
    {games::Game::SecretOfTheSilverBlades, "the.corridor", "the corridor"},
    {games::Game::SecretOfTheSilverBlades, "Ifthe", "If the"},
    {games::Game::SecretOfTheSilverBlades, "ofthe", "of the"},
    {games::Game::SecretOfTheSilverBlades, "Frost.Qiants", "Frost Giants"},
    {games::Game::SecretOfTheSilverBlades, "Frost.Giants", "Frost Giants"},
    {games::Game::SecretOfTheSilverBlades, "Legion \\.\\lizards", "Legion Wizards"},
    {games::Game::CurseOfTheAzureBonds, "Zhentll", "Zhentil"},
    {games::Game::CurseOfTheAzureBonds, "Zhentrlm", "Zhentarim"},
    {games::Game::CurseOfTheAzureBonds, "Zhentrim", "Zhentarim"},
    {games::Game::CurseOfTheAzureBonds, "Ori/Tons", "Griffons"},
    {games::Game::CurseOfTheAzureBonds, "Qriffons", "Griffons"},
    {games::Game::CurseOfTheAzureBonds, "Oas Spore", "Gas Spore"},
    {games::Game::CurseOfTheAzureBonds, "Gharri", "Gharrl"},
    {games::Game::CurseOfTheAzureBonds, "Mcglon's", "Mogion's"},
    {games::Game::CurseOfTheAzureBonds, "Mcglon", "Mogion"},
    {games::Game::CurseOfTheAzureBonds, "Moglon", "Mogion"},
    {games::Game::CurseOfTheAzureBonds, "Offlce", "Office"},
    {games::Game::CurseOfTheAzureBonds, "Dlmswart", "Dimswart"},
    {games::Game::CurseOfTheAzureBonds, "Mlnotaurs", "Minotaurs"},
    {games::Game::CurseOfTheAzureBonds, "Mu/master", "Mulmaster"},
    {games::Game::CurseOfTheAzureBonds, "enby", "entry"},
    {games::Game::CurseOfTheAzureBonds, "s!gll", "sigil"},
    {games::Game::CurseOfTheAzureBonds, "slgils", "sigils"},
    {games::Game::CurseOfTheAzureBonds, "Annor", "Armor"},
    {games::Game::CurseOfTheAzureBonds, "Annored", "Armored"},
    {games::Game::CurseOfTheAzureBonds, "Annory", "Armory"},
    {games::Game::CurseOfTheAzureBonds, "ffidden", "Hidden"},
    {games::Game::CurseOfTheAzureBonds, "lfidden", "Hidden"},
    {games::Game::CurseOfTheAzureBonds, "Ouard", "Guard"},
    {games::Game::CurseOfTheAzureBonds, "cac", "each"},
    {games::Game::CurseOfTheAzureBonds, "derics", "clerics"},
    {games::Game::CurseOfTheAzureBonds, "deric's", "cleric's"},
    {games::Game::CurseOfTheAzureBonds, "Polson", "Poison"},
    {games::Game::CurseOfTheAzureBonds, "polsoned", "poisoned"},
    {games::Game::CurseOfTheAzureBonds, "flghting", "fighting"},
    {games::Game::CurseOfTheAzureBonds, "Tuvem", "Tavern"},
    {games::Game::CurseOfTheAzureBonds, "cany", "carry"},
    {games::Game::CurseOfTheAzureBonds, "angty", "angry"},
    {games::Game::CurseOfTheAzureBonds, "anive", "arrive"},
    {games::Game::CurseOfTheAzureBonds, "anives", "arrives"},
    {games::Game::CurseOfTheAzureBonds, "rnACO", "THAC0"},
    {games::Game::CurseOfTheAzureBonds, "TiiACO", "THAC0"},
    {games::Game::CurseOfTheAzureBonds, "Quardlan", "Guardian"},
    {games::Game::CurseOfTheAzureBonds, "SplriL", "Spirit."},
    {games::Game::CurseOfTheAzureBonds, "SpiriL", "Spirit."},
    {games::Game::CurseOfTheAzureBonds, "spiritiJUardlan", "spirit guardian"},
    {games::Game::CurseOfTheAzureBonds, "f'inal", "final"},
    {games::Game::CurseOfTheAzureBonds, "Qond", "Gond"},
    {games::Game::CurseOfTheAzureBonds, "fxits", "Exits"},
    {games::Game::CurseOfTheAzureBonds, "ewem", "cavern"},
    {games::Game::CurseOfTheAzureBonds, "l'fightmare", "Nightmare"},
    {games::Game::CurseOfTheAzureBonds, "outfallon", "outfall on"},
    {games::Game::CurseOfTheAzureBonds, "Ouildmaster", "Guildmaster"},
    {games::Game::CurseOfTheAzureBonds, "SeweIS", "Sewers"},
    {games::Game::CurseOfTheAzureBonds, "halfllng", "halfling"},
    {games::Game::CurseOfTheAzureBonds, "Oold", "Gold"},
    {games::Game::CurseOfTheAzureBonds, "partymember", "party member"},
    {games::Game::CurseOfTheAzureBonds, "Remnanl", "Remnant"},
    {games::Game::CurseOfTheAzureBonds, "asSas", "assas"},
    {games::Game::CurseOfTheAzureBonds, "Ubrmy", "Library"},
    {games::Game::CurseOfTheAzureBonds, "librruy", "library"},
    {games::Game::CurseOfTheAzureBonds, "onfrontatlon", "confrontation"},
    {games::Game::CurseOfTheAzureBonds, "pennanently", "permanently"},
    {games::Game::CurseOfTheAzureBonds, "GoodLuckl", "Good Luck!"},
    {games::Game::CurseOfTheAzureBonds, "Oate", "Gate"},
    {games::Game::CurseOfTheAzureBonds, "Oates", "Gates"},
    {games::Game::CurseOfTheAzureBonds, "Crlmdrac's", "Crimdrac's"},
    {games::Game::CurseOfTheAzureBonds, "ExiL", "Exit."},
    {games::Game::CurseOfTheAzureBonds, "figllter", "fighter"},
    {games::Game::CurseOfTheAzureBonds, "ftreball", "fireball"},
    {games::Game::CurseOfTheAzureBonds, "lst", "1st"},
    {games::Game::CurseOfTheAzureBonds, "flre", "fire"},
    {games::Game::CurseOfTheAzureBonds, "Artlfacts", "Artifacts"},
    {games::Game::CurseOfTheAzureBonds, "artlfact", "artifact"},
    {games::Game::CurseOfTheAzureBonds, "Laborat ory", "Laboratory"},
    {games::Game::CurseOfTheAzureBonds, "Wyvem", "Wyvern"},
    {games::Game::CurseOfTheAzureBonds, "Wyvems", "Wyverns"},
    {games::Game::CurseOfTheAzureBonds, "Ow/bear", "Owlbear"},
    {games::Game::CurseOfTheAzureBonds, "spedalty", "specialty"},
    {games::Game::CurseOfTheAzureBonds, "halfdamage", "half damage"},
    {games::Game::CurseOfTheAzureBonds, "f'alling", "falling"},
    {games::Game::CurseOfTheAzureBonds, "Dragonbalt", "Dragonbait"},
    {games::Game::CurseOfTheAzureBonds, "Vegepygmles", "Vegepygmies"},
    {games::Game::CurseOfTheAzureBonds, "Slrength", "Strength"},
    {games::Game::CurseOfTheAzureBonds, "f'est", "fest"},
    {games::Game::CurseOfTheAzureBonds, "Banlte", "Banite"},
    {games::Game::CurseOfTheAzureBonds, "Treasure/frap", "Treasure/Trap"},
    {games::Game::CurseOfTheAzureBonds, "PolnL", "Point."},
    {games::Game::CurseOfTheAzureBonds, "dutches", "clutches"},
    {games::Game::CurseOfTheAzureBonds, "f'zoul's", "Fzoul's"},
    {games::Game::CurseOfTheAzureBonds, "flighUess", "flightless"},
    {games::Game::CurseOfTheAzureBonds, "ManUcores", "Manticores"},
    {games::Game::CurseOfTheAzureBonds, "wlll", "will"},
    {games::Game::CurseOfTheAzureBonds, "strenfjh", "strength"},
    {games::Game::CurseOfTheAzureBonds, "Olowlng", "Glowing"},
    {games::Game::CurseOfTheAzureBonds, "Daemlr's", "Daemir's"},
    {games::Game::CurseOfTheAzureBonds, "Daemlr", "Daemir"},
    {games::Game::CurseOfTheAzureBonds, "choooe", "choose"},
    {games::Game::CurseOfTheAzureBonds, "InvltaUon", "Invitation"},
    {games::Game::CurseOfTheAzureBonds, "suooests", "suggests"},
    {games::Game::CurseOfTheAzureBonds, "Thrl-lrreen", "Thri-kreen"},
    {games::Game::CurseOfTheAzureBonds, "Thrl-kreen", "Thri-kreen"},
    {games::Game::CurseOfTheAzureBonds, "Thrl-Kreen", "Thri-kreen"},
    {games::Game::CurseOfTheAzureBonds, "paraiyzlng", "paralyzing"},
    {games::Game::CurseOfTheAzureBonds, "hlm", "him"},
    {games::Game::CurseOfTheAzureBonds, "Malil", "Main"},
    {games::Game::CurseOfTheAzureBonds, "l'tote", "Note"},
    {games::Game::CurseOfTheAzureBonds, "theman", "the man"},
    {games::Game::CurseOfTheAzureBonds, "dimactlc", "climactic"},
    {games::Game::CurseOfTheAzureBonds, "lfead", "Head"},
    {games::Game::CurseOfTheAzureBonds, "Barrac;ks", "Barracks"},
    {games::Game::CurseOfTheAzureBonds, "f'ood", "food"},
    {games::Game::CurseOfTheAzureBonds, "Annor.", "Armor."},
    {games::Game::CurseOfTheAzureBonds, "Loot.ers", "Looters"},
    {games::Game::CurseOfTheAzureBonds, "Margoyle .Barrac;ks", "Margoyle Barracks"},
    {games::Game::CurseOfTheAzureBonds, "Secret .Door", "Secret Door"},
    {games::Game::CurseOfTheAzureBonds, "Entry flail", "Entry Hall"},
    {games::Game::CurseOfTheAzureBonds, "Main flail", "Main Hall"},
    {games::Game::CurseOfTheAzureBonds, "fire Knife", "Fire Knife"},
    {games::Game::CurseOfTheAzureBonds, "fixed Patrol", "Fixed Patrol"},
    {games::Game::CurseOfTheAzureBonds, "false Elf1n", "False Elfin"},
    {games::Game::CurseOfTheAzureBonds, "Elf1n", "Elfin"},
    {games::Game::CurseOfTheAzureBonds, "Unkempt. Rakshasa", "Unkempt Rakshasa"},
    {games::Game::CurseOfTheAzureBonds, "Storehouse Ouard", "Storehouse Guard"},
    {games::Game::CurseOfTheAzureBonds, "Jn Doorway", "in Doorway"},
    {games::Game::CurseOfTheAzureBonds, "WIZard's", "Wizard's"},
    {games::Game::CurseOfTheAzureBonds, "stalrw'il'j", "stairway"},
    {games::Game::CurseOfTheAzureBonds, "Parl'il'j", "Party"},
    {games::Game::CurseOfTheAzureBonds, "Wrt", "Wit"},
    {games::Game::CurseOfTheAzureBonds, "aush", "rush"},
    {games::Game::CurseOfTheAzureBonds, "cMt", "cult"},
    {games::Game::CurseOfTheAzureBonds, "Is", "is"},
    {games::Game::CurseOfTheAzureBonds, "Into", "into"},
    {games::Game::CurseOfTheAzureBonds, "ls", "is"},
    {games::Game::CurseOfTheAzureBonds, "WM", "was"},
    {games::Game::CurseOfTheAzureBonds, "Jn", "In"},
    {games::Game::CurseOfTheAzureBonds, "pa<>sage", "passage"},
    {games::Game::CurseOfTheAzureBonds, "Rak.shasa's", "Rakshasa's"},
    {games::Game::CurseOfTheAzureBonds, "Cull.Sii Of' THI! AzuRll Bonoo", "Curse of the Azure Bonds"},
    {games::Game::CurseOfTheAzureBonds, "~es*", "Yes"},
    {games::Game::CurseOfTheAzureBonds, "Insufficient", "insufficient"},
    {games::Game::CurseOfTheAzureBonds, "It ls", "It is"},
    {games::Game::CurseOfTheAzureBonds, "Oxam 's", "Oxam's"},
    {games::Game::CurseOfTheAzureBonds, "Olive 's", "Olive's"},
    {games::Game::CurseOfTheAzureBonds, "Dexam 's", "Dexam's"},
    {games::Game::CurseOfTheAzureBonds, "stairs up.", "Stairs up."},
    {games::Game::CurseOfTheAzureBonds, "Tower(#", "Tower (#"},
    {games::Game::CurseOfTheAzureBonds, "snap to, attention", "snap to attention"},
    {games::Game::PoolOfRadiance, "causetrouble", "cause trouble"},
    {games::Game::PoolOfRadiance, "himI", "him!"},
    {games::Game::PoolOfRadiance, "southem", "southern"},
    {games::Game::PoolOfRadiance, "Dueling 6e", "Dueling &"},
    {games::Game::PoolOfRadiance, "healing services are available hare", "healing services are available here"},
    {games::Game::PoolOfRadiance, "available hare", "available here"},
    {games::Game::PoolOfRadiance, "Ohio", "Ohlo"},
    {games::Game::PoolOfRadiance, "coming-0fage", "coming-of-age"},
    {games::Game::PoolOfRadiance, "Fen-an", "Ferran"},
    {games::Game::PoolOfRadiance, "a(Ijacent", "adjacent"},
    {games::Game::PoolOfRadiance, "basillsk", "basilisk"},
    {games::Game::PoolOfRadiance, "Saving 'Ihmws", "Saving Throws"},
    {games::Game::PoolOfRadiance, "Cadoma", "Cadorna"},
    {games::Game::PoolOfRadiance, "thetreasure", "the treasure"},
    {games::Game::PoolOfRadiance, "11-Mater", "Ilmater"},
    {games::Game::PoolOfRadiance, "II-Mater", "Ilmater"},
    {games::Game::PoolOfRadiance, "Dry WI-11", "Dry Well"},
    {games::Game::PoolOfRadiance, "Treasure Is", "Treasure is"},
    {games::Game::PoolOfRadiance, "In the slums", "in the slums"},
    {games::Game::PoolOfRadiance, "important due", "important clue"},
    {games::Game::PoolOfRadiance, "A due", "A clue"},
    {games::Game::PoolOfRadiance, "Ifyou", "If you"},
    {games::Game::PoolOfRadiance, "Entrance:.A", "Entrance: A"},
    {games::Game::PoolOfRadiance, "entrance.'He", "entrance. He"},
    {games::Game::PoolOfRadiance, "halfthe", "half the"},
    {games::Game::PoolOfRadiance, "In the guild", "in the guild"},
    {games::Game::PoolOfRadiance, "A Fair of'Ibieves", "A Pair of Thieves"},
    {games::Game::PoolOfRadiance, "tojoin", "to join"},
    {games::Game::PoolOfRadiance, "fair caskets", "four caskets"},
    {games::Game::PoolOfRadiance, "ofthieves'", "of thieves'"},
    {games::Game::PoolOfRadiance, "denheer!s'", "Denheeris'"},
    {games::Game::PoolOfRadiance, "denheeris", "Denheeris"},
    {games::Game::PoolOfRadiance, "the but you", "the hut you"},
    {games::Game::PoolOfRadiance, "wyvem", "wyvern"},
    {games::Game::PoolOfRadiance, "Frincess", "Princess"},
    {games::Game::PoolOfRadiance, "efreeti bot tie. lie", "efreeti bottle. Lie"},
    {games::Game::PoolOfRadiance, "lizard Men", "Lizard Men"},
    {games::Game::PoolOfRadiance, "Aju-ju", "A ju-ju"},
    {games::Game::PoolOfRadiance, "lbrow", "Throw"},
    {games::Game::PoolOfRadiance, "both tows", "both towers"},
    {games::Game::PoolOfRadiance, "Ibis area", "This area"},
    {games::Game::PoolOfRadiance, "into wing you", "into giving you"},
    {games::Game::PoolOfRadiance, "Al. Cell", "Cell"},
    {games::Game::PoolOfRadiance, "Banacks", "Barracks"},
    {games::Game::PoolOfRadiance, "Merchant In Wagon", "Merchant in Wagon"},
    {games::Game::PoolOfRadiance, "sleeping Inside", "sleeping inside"},
    {games::Game::PoolOfRadiance, "wander !n", "wander in"},
    {games::Game::DeathKnightsOfKrynn, "nighta", "night a"},
    {games::Game::DeathKnightsOfKrynn, "CGarren", "Garren"},
    {games::Game::DeathKnightsOfKrynn, "C/arren", "Garren"},
    {games::Game::DeathKnightsOfKrynn, "some toot", "some loot"},
    {games::Game::DeathKnightsOfKrynn, "aban-, doned", "abandoned"},
    {games::Game::DeathKnightsOfKrynn, "leverraises", "lever raises"},
    {games::Game::DeathKnightsOfKrynn, "a peas", "a geas"},
    {games::Game::DeathKnightsOfKrynn, "Vndead", "Undead"},
    {games::Game::DeathKnightsOfKrynn, "location 14J", "location 14.)"},
    {games::Game::DeathKnightsOfKrynn, "location b", "location 6"},
    {games::Game::DeathKnightsOfKrynn, "Wghts", "Wights"},
    {games::Game::DeathKnightsOfKrynn, "cant", "can't"},
    {games::Game::DeathKnightsOfKrynn, "wont", "won't"},
    {games::Game::DeathKnightsOfKrynn, "Resh golems", "Flesh golems"},
    {games::Game::DeathKnightsOfKrynn, "Strum", "Sturm"},
    {games::Game::DeathKnightsOfKrynn, "CONCGRATVLATIONS", "CONGRATULATIONS"},
    {games::Game::DeathKnightsOfKrynn, "11 th", "11th"},
    {games::Game::DeathKnightsOfKrynn, "Clerist'sTower", "Clerist's Tower"},
    {games::Game::DeathKnightsOfKrynn, "Clerists Tower", "Clerist's Tower"},
    {games::Game::DeathKnightsOfKrynn, "Sebas ASIMOOT", "Sebas Astmoor"},
    {games::Game::DarkQueenOfKrynn, "drag ons", "dragons"},
    {games::Game::DarkQueenOfKrynn, "Bali+4", "flail +4"},
    {games::Game::DarkQueenOfKrynn, "Ajunior priest of Kith", "A junior priest of Hith"},
    {games::Game::DarkQueenOfKrynn, "Ajunior", "A junior"},
    {games::Game::DarkQueenOfKrynn, "ser. vants", "servants"},
    {games::Game::DarkQueenOfKrynn, "morn sters", "monsters"},
    {games::Game::DarkQueenOfKrynn, "Takh!sis", "Takhisis"},
    {games::Game::DarkQueenOfKrynn, "retum", "return"},
    {games::Game::DarkQueenOfKrynn, "wams", "warns"},
    {games::Game::DarkQueenOfKrynn, "gnome lungs", "gnome kings"},
    {games::Game::DarkQueenOfKrynn, "1LNG", "KING"},
    {games::Game::DarkQueenOfKrynn, "oneway", "one-way"},
    {games::Game::DarkQueenOfKrynn, "of petrlricatton", "of petrification"},
    {games::Game::DarkQueenOfKrynn, "ofpetrification", "of petrification"},
    {games::Game::DarkQueenOfKrynn, "THENoL", "THENOL"},
    {games::Game::DarkQueenOfKrynn, "altematives", "alternatives"},
    {games::Game::DarkQueenOfKrynn, "draaconians", "draconians"},
    {games::Game::DarkQueenOfKrynn, "draconlans", "draconians"},
    {games::Game::DarkQueenOfKrynn, "sclmitar", "scimitar"},
    {games::Game::DarkQueenOfKrynn, "ajail", "a jail"},
    {games::Game::DarkQueenOfKrynn, "tojoin", "to join"},
    {games::Game::DarkQueenOfKrynn, "tojump", "to jump"},
    {games::Game::DarkQueenOfKrynn, "staffof", "staff of"},
    {games::Game::DarkQueenOfKrynn, "partyends", "party ends"},
    {games::Game::DarkQueenOfKrynn, "offire", "of fire"},
    {games::Game::DarkQueenOfKrynn, "offree", "of free"},
    {games::Game::DarkQueenOfKrynn, "ofgiant", "of giant"},
    {games::Game::DarkQueenOfKrynn, "ofjewelry", "of jewelry"},
    {games::Game::DarkQueenOfKrynn, "ofjewels", "of jewels"},
    {games::Game::DarkQueenOfKrynn, "ofmissiles", "of missiles"},
    {games::Game::DarkQueenOfKrynn, "ofprotection", "of protection"},
    {games::Game::DarkQueenOfKrynn, "ofthe", "of the"},
    {games::Game::DarkQueenOfKrynn, "ofyouth", "of youth"},
    {games::Game::DarkQueenOfKrynn, "TENQVR", "TENGUR"},
    {games::Game::DarkQueenOfKrynn, "TENC4M", "TENGUR"},
    {games::Game::DarkQueenOfKrynn, "Rv5TED", "RUSTED"},
    {games::Game::DarkQueenOfKrynn, "RVSrED", "RUSTED"},
    {games::Game::DarkQueenOfKrynn, "VNIFORMs", "UNIFORMS"},
    {games::Game::DarkQueenOfKrynn, "Anny", "Army"},
    {games::Game::DarkQueenOfKrynn, "DRAC,oN", "DRAGON"},
    {games::Game::DarkQueenOfKrynn, "tums", "turns"},
    {games::Game::DarkQueenOfKrynn, "tum", "turn"},
    {games::Game::DarkQueenOfKrynn, "comers", "corners"},
};

bool word_char(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '\''; }

// Every book's OCR joins a short word to the next ("ofthe", "ifyou", "ofTyr"): split where the rest is one of these
// small words, or a capital follows "of" (no English word goes on so)
bool glued(const char* w, size_t n, size_t* cut)
{
    static const char* const heads[] = {"of", "if", "to", "and", "in", "at", "on"};
    static const char* const tails[] = {"the", "a", "an", "his", "her", "their", "them", "you", "your", "it", "its",
                                        "this", "that", "these", "those", "which", "necessary", "any", "all"};
    for (const char* h : heads) {
        const size_t hl = strlen(h);
        if (n <= hl + 1 || strncmp(w, h, hl) != 0) continue;
        // ("ofcold", "oflightning": no English word but "off..." / "oft..." begins "of" and goes on 4 letters more)
        if (!strcmp(h, "of") && n >= hl + 4 && w[hl] != 'f' && w[hl] != 't' && islower(static_cast<unsigned char>(w[hl]))) {
            *cut = hl;
            return true;
        }
        if (!strcmp(h, "of") && isupper(static_cast<unsigned char>(w[hl])) && islower(static_cast<unsigned char>(w[hl + 1]))) {
            *cut = hl;
            return true;
        }
        for (const char* t : tails)
            if (n - hl == strlen(t) && strncmp(w + hl, t, n - hl) == 0) {
                *cut = hl;
                return true;
            }
    }
    return false;
}

// The game's fixes put into s (cap bytes) - each where it stands as a whole word / phrase
void fix_key(games::Game game, char* s, size_t cap)
{
    // (the glued small words: a space put in)
    for (size_t i = 0; s[i];) {
        if (!isalpha(static_cast<unsigned char>(s[i])) || (i && word_char(s[i - 1]))) {
            ++i;
            continue;
        }
        size_t n = 0;
        while (isalpha(static_cast<unsigned char>(s[i + n]))) ++n;
        size_t cut;
        if (glued(s + i, n, &cut) && strlen(s) + 2 < cap) {
            memmove(s + i + cut + 1, s + i + cut, strlen(s + i + cut) + 1);
            s[i + cut] = ' ';
            n += 1;
        }
        i += n;
    }
    for (const KeyFix& f : kKeyFixes) {
        if (f.game != game && f.game != games::Game::Unknown) continue;
        const size_t fl = strlen(f.from), tl = strlen(f.to);
        for (char* p = strstr(s, f.from); p; p = strstr(p, f.from)) {
            const bool start = p == s || !word_char(p[-1]), end = !word_char(p[fl]);
            if (!start || !end) {
                ++p;
                continue;
            }
            const size_t rest = strlen(p + fl);
            if (static_cast<size_t>(p - s) + tl + rest + 1 > cap) break;
            memmove(p + tl, p + fl, rest + 1);
            memcpy(p, f.to, tl);
            p += tl;
        }
    }
    // (a run of dashes - a page's rule line - gone)
    char* d = s;
    for (char* r = s; *r;) {
        if (r[0] == '-' && r[1] == '-' && r[2] == '-') {
            while (*r == '-' || *r == ' ') ++r;
            continue;
        }
        *d++ = *r++;
    }
    *d = 0;
    // (a page's ornament read as marks - Secret's "i=.:::L'=J= c __ *,::::..;c~~-jijji;;;- 36": a run of words
    // mostly marks, the short words between them and the page number after it, gone)
    {
        auto junk = [](const char* w, size_t n) {
            size_t k = 0;
            for (size_t i = 0; i < n; ++i)
                if (strchr(":;~=_*,.'-|", w[i])) ++k;
            return k >= 4 && k * 2 >= n;
        };
        char* o = s;
        for (char* r = s; *r;) {
            char* w = r;
            while (*r && *r != ' ') ++r;
            size_t n = static_cast<size_t>(r - w);
            if (junk(w, n)) {
                // (the run: junk words, with words of up to 2 letters between)
                char* end = r;
                for (char* q = r;;) {
                    while (*q == ' ') ++q;
                    char* w2 = q;
                    while (*q && *q != ' ') ++q;
                    const size_t n2 = static_cast<size_t>(q - w2);
                    if (!n2) break;
                    if (junk(w2, n2)) end = q;
                    else if (n2 > 2) break;
                }
                // (and a page number after it)
                char* q = end;
                while (*q == ' ') ++q;
                char* w3 = q;
                while (isdigit(static_cast<unsigned char>(*q))) ++q;
                if (q > w3 && q - w3 <= 3 && (*q == ' ' || !*q)) end = q;
                r = end;
                while (*r == ' ') ++r;
                continue;
            }
            if (o != s && o[-1] != ' ') *o++ = ' ';
            memmove(o, w, n);
            o += n;
            while (*r == ' ') ++r;
        }
        *o = 0;
        d = o;
    }
    while (d > s && d[-1] == ' ') *--d = 0;
}

// The keys of the edition (pages) of the game: each entry's words read from its boxes, handed out for each map of
// its section
void read_keys(games::Game game, int n_pages, dax::ByteSource& src, pdf::Doc& doc, const int* pages,
               pdf::TextReader& text, Sink& out)
{
    const KeyBook* kb = nullptr;
    for (int i = 0; i < kKeyBookCount; ++i)
        if (kKeyBooks[i].game == game && kKeyBooks[i].pages == n_pages) kb = &kKeyBooks[i];
    if (!kb) return;
    PageLines* pl = new (std::nothrow) PageLines;
    const size_t kWords = 4096, kPart = 3072;      // (Treasures' longest entries pass 1,000 letters a box)
    char* words = static_cast<char*>(malloc(kWords));
    char* part = static_cast<char*>(malloc(kPart));
    if (!pl || !words || !part) {
        delete pl;
        free(words);
        free(part);
        return;
    }
    int cur = 0;
    text.set_space_gap(0.1f);
    text.set_column_gap(3.0f);
    for (int i = 0; i < kb->nkeys;) {
        const Key& k = kb->keys[i];
        words[0] = 0;
        int j = i;
        for (; j < kb->nkeys && kb->keys[j].section == k.section && strcmp(kb->keys[j].label, k.label) == 0; ++j) {
            const Key& b = kb->keys[j];
            if (b.page < 1 || b.page > n_pages) continue;
            if (b.page != cur) {
                pl->clear();
                cur = b.page;
                text.page(src, doc, pages[b.page - 1], *pl);
                pl->done();
            }
            const float box[4] = {b.box[0] / 8.0f - 1, b.box[1] / 8.0f - 1, b.box[2] / 8.0f + 1, b.box[3] / 8.0f + 1};
            box_text(pl->l, pl->n, box, j == i ? k.label : "", part, kPart);
            if (!part[0]) continue;
            const size_t a = strlen(words);
            const bool join = a > 1 && words[a - 1] == '-' && islower(static_cast<unsigned char>(part[0]));
            snprintf(words + a - (join ? 1 : 0), kWords - a + (join ? 1 : 0), "%s%s", a && !join ? " " : "", part);
        }
        fix_key(game, words, kWords);
        if (words[0])
            for (int m = 0; m < kb->nmaps; ++m)
                if (kb->maps[m].section == k.section)
                    out.key(kb->maps[m].geo, kb->maps[m].block, kb->maps[m].rect, k.label, words);
        i = j;
    }
    text.set_space_gap(0.2f);
    text.set_column_gap(0);
    delete pl;
    free(words);
    free(part);
}

// A book with no text: each key section's first page, as the edition it shares its places with prints it, moved to
// this book's pages
void key_pages(const Book& book, int n_pages, Sink& out)
{
    const KeyBook* kb = nullptr;
    for (int i = 0; i < kKeyBookCount; ++i)
        if (kKeyBooks[i].game == book.game && kKeyBooks[i].pages == book.keys_from) kb = &kKeyBooks[i];
    if (!kb) return;
    for (int m = 0; m < kb->nmaps; ++m) {
        int page = 0;
        for (int k = 0; k < kb->nkeys && !page; ++k)
            if (kb->keys[k].section == kb->maps[m].section) page = kb->keys[k].page + book.key_shift;
        if (page >= 1 && page <= n_pages) out.key_page(kb->maps[m].geo, kb->maps[m].block, kb->maps[m].rect, page);
    }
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
                    // (Secret's big areas - 250 squares across, a few pixels each in the book: as the book drew them)
                    if (sq < (m.w > 64 || m.h > 64 ? 4 : 12)) sq = m.w > 64 || m.h > 64 ? 4 : 12;
                    if ((m.w > 64 || m.h > 64) && sq > 16) sq = 16;      // (the Ruins - 87 x 63: a picture of 4 MB, not 22)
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
        if (made > 0) {
            if (book->text) read_keys(game, n_pages, src, *doc, pages, *text, out);
            else key_pages(*book, n_pages, out);
        }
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
