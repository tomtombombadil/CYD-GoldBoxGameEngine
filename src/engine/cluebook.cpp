#include "cluebook.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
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
    bool flip = false;      // (a one-ink picture: the sample is ink)
    bool put(uint8_t b) override
    {
        if (i >= n) return false;
        if (flip) b = static_cast<uint8_t>(255 - b);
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
        if (img.invert != img.ink) {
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
    out.flip = img.ink;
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
                              out[q] == '.' ||
                              // ("6-8."; the OCR's "21 -23" for 21-23)
                              (out[q] == '-' && (q > p || (p > 0 && isdigit(static_cast<unsigned char>(out[q + 1]))))) ||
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

uint8_t game_block(games::Game game, uint8_t geo, uint8_t block)
{
    // (the Flying Citadel's tower levels: 200 + the book's number - the west tower's 2 - 6, the east's 8 - 12, the main
    // tower's 14 - 19; tools/cluebook/citadel.py)
    if (game == games::Game::ChampionsOfKrynn && geo == 3 && block >= 202 && block <= 219) return 96;
    // (the Dark Queen's Tower of Flame before the Abyss: map 62 with Level 0's drawing for Level 4's - play::map_source)
    if (game == games::Game::DarkQueenOfKrynn && geo == kGlb && block == 162) return 62;
    // (Death Knights' Dulcimer: Cerberus's map with Dulcimer's drawing - play::map_source)
    if (game == games::Game::DeathKnightsOfKrynn && geo == 3 && block == 181) return 80;
    return block;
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
    if (!out.map(b.maps[k0].geo, game_block(b.game, b.maps[k0].geo, b.maps[k0].block), *gm)) {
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
    {games::Game::SecretOfTheSilverBlades, "12* 17 Each room", "Each room"},   // (Mine Level 1's 12-17: its number misread)
    {games::Game::SecretOfTheSilverBlades, "patrol of 1 4 Phase", "patrol of 14 Phase"},   // (Mine Level 10's 105)
    {games::Game::SecretOfTheSilverBlades, "Basilisks here. *", "Basilisks here."},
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


// ---------------------------------------------------------------------------
// The book's files and pages (Tom, 2026-12-05: "we need to be smart about selecting the best PDF ... get smarter
// about reading / processing PDFs that are not recognized immediately"): a cluebook may come in parts (GOG Secret's two
// files) - read as one book, its pages in order across them.
// ---------------------------------------------------------------------------

struct Files {
    struct Vol {
        dax::ByteSource* src = nullptr;
        pdf::Doc*        doc = nullptr;
        uint32_t*        more = nullptr;
        int              first = 0, n = 0;     // (its pages in the book: first .. first + n - 1, from 0)
    };
    Vol vol[kMaxParts];
    int nv = 0;
    struct Pg {
        uint8_t vol;
        int     obj;
    };
    Pg  pg[pdf::kMaxPages];
    int n = 0;
    ~Files()
    {
        for (int i = 0; i < nv; ++i) {
            free(vol[i].more);
            delete vol[i].doc;
        }
    }
    // page k (from 0)
    dax::ByteSource& src(int k) const { return *vol[pg[k].vol].src; }
    pdf::Doc&        doc(int k) const { return *vol[pg[k].vol].doc; }
    int              obj(int k) const { return pg[k].obj; }
};

// The keys of the edition (kb) of the game: each entry's words read from its boxes, handed out for each map of its
// section; at(page) - the edition's page in the player's book (0: not there)
template <typename At>
void read_keys(games::Game game, const KeyBook* kb, const Files& f, pdf::TextReader& text, Sink& out, At at)
{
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
            const int p = at(b.page);
            if (p < 1 || p > f.n) continue;
            if (p != cur) {
                pl->clear();
                cur = p;
                text.page(f.src(p - 1), f.doc(p - 1), f.obj(p - 1), *pl);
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
        // (an entry begins with a capital: the scans' bold F, S and T are often read small - "final Battle", "storage
        // Room")
        if (islower(static_cast<unsigned char>(words[0]))) words[0] = static_cast<char>(toupper(static_cast<unsigned char>(words[0])));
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

const KeyBook* key_book(games::Game game, int pages)
{
    const KeyBook* kb = nullptr;
    for (int i = 0; i < kKeyBookCount; ++i)
        if (kKeyBooks[i].game == game && kKeyBooks[i].pages == pages) kb = &kKeyBooks[i];
    return kb;
}

// A book with no text: each key section's first page, as the edition it shares its places with prints it, moved to
// this book's pages (at: this edition's page in the player's book)
template <typename At>
void key_pages(const Book& book, int n_pages, Sink& out, At at)
{
    const KeyBook* kb = key_book(book.game, book.keys_from);
    if (!kb) return;
    for (int m = 0; m < kb->nmaps; ++m) {
        int page = 0;
        for (int k = 0; k < kb->nkeys && !page; ++k)
            if (kb->keys[k].section == kb->maps[m].section) page = at(kb->keys[k].page + book.key_shift);
        if (page >= 1 && page <= n_pages) out.key_page(kb->maps[m].geo, kb->maps[m].block, kb->maps[m].rect, page);
    }
}

// The row's name: its fix, or the words in its name box on its page (p: the player's page, from 1)
void say_name(const Map& m, const Files& f, int p, pdf::TextReader& text, Sink& out)
{
    if (m.fix) {
        if (m.fix[0]) out.name(m, m.fix);
    } else if (m.name[1] > m.name[0] && p >= 1 && p <= f.n) {
        NameSink ns;
        ns.box = m.name;
        text.page(f.src(p - 1), f.doc(p - 1), f.obj(p - 1), ns);
        if (ns.text[0]) {
            char tidy[96];
            tidy_name(ns.text, tidy, sizeof tidy);
            if (tidy[0]) out.name(m, tidy);
        }
    }
}

// A page's picture (the edition's kind: whole, or the rank-th largest), whole, RGB. False: not read (*why says)
bool load_page(const Files& f, int p, int which, int rank, uint8_t* pool, Page& pg, const char** why)
{
    pg = Page();
    pdf::Image img;
    if (!map_picture(f.src(p - 1), f.doc(p - 1), f.obj(p - 1), which, img, rank)) {
        *why = img.no_memory ? "no memory to read it" : "no picture on it";
        return false;
    }
    if (img.width <= 0 || img.height <= 0 || static_cast<uint64_t>(img.width) * img.height > 60000000u) {
        *why = "its picture's size can't be used";
        return false;
    }
    pg.rgb = static_cast<uint8_t*>(malloc(static_cast<size_t>(img.width) * img.height * 3));
    if (!pg.rgb) {
        *why = "no memory to read it";
        return false;
    }
    pg.w = img.width;
    pg.h = img.height;
    memset(pg.rgb, 255, static_cast<size_t>(pg.w) * pg.h * 3);
    pdf::JpegData jd;
    if (img.jpeg ? !pdf::jpeg_data(f.src(p - 1), img, jd) || !jpeg::decode(*jd.src, jd.at, jd.len, pool, nullptr, page_block, &pg)
                 : !decode_grey(f.src(p - 1), img, pg)) {
        free(pg.rgb);
        pg = Page();
        *why = img.jpeg ? "its picture (a JPEG) couldn't be decoded" : "its picture couldn't be decoded";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Checking a book against the game's own maps (the same Tom, 2026-12-05): a map row is on a page when the game's
// walls lie on the page's drawn lines there - the ink under its walls' sides against the ink under its open sides.
// ---------------------------------------------------------------------------

// A page picture made small for the check: grey, each pixel the darkest of the s x s it stands for (a thin line kept)
struct Grey {
    uint8_t* px = nullptr;
    int      w = 0, h = 0;
    bool     tried = false, ok = false;
    const char* why = "";
    void make(const Page& pg)
    {
        const int s = std::max(1, std::max(pg.w, pg.h) / 900);
        w = pg.w / s;
        h = pg.h / s;
        px = static_cast<uint8_t*>(malloc(static_cast<size_t>(w) * h));
        if (!px) return;
        // (the paper's side: a page mostly dark is drawn light on dark - its ink the light)
        uint64_t sum = 0, cnt = 0;
        for (int y = 0; y < pg.h; y += 7)
            for (int x = 0; x < pg.w; x += 7) {
                const uint8_t* r = pg.rgb + (static_cast<size_t>(y) * pg.w + x) * 3;
                sum += (r[0] * 3 + r[1] * 6 + r[2]) / 10;
                ++cnt;
            }
        const bool light_ink = cnt && sum / cnt < 100;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int sum2 = 0;
                for (int j = 0; j < s; ++j) {
                    const uint8_t* r = pg.rgb + (static_cast<size_t>(y * s + j) * pg.w + x * s) * 3;
                    for (int i = 0; i < s; ++i, r += 3) {
                        int g = (r[0] * 3 + r[1] * 6 + r[2]) / 10;
                        if (light_ink) g = 255 - g;
                        sum2 += g;
                    }
                }
                px[static_cast<size_t>(y) * w + x] = static_cast<uint8_t>(sum2 / (s * s));
            }
        ok = true;
    }
    // how dark the page is at (fx, fy) - fractions of its width / height: the darkest of the 3 x 3 there, 0 - 1
    float dark(float fx, float fy) const
    {
        const int x = static_cast<int>(fx * w), y = static_cast<int>(fy * h);
        int m = 255;
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) {
                const int X = x + i, Y = y + j;
                if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
                const int g = px[static_cast<size_t>(Y) * w + X];
                if (g < m) m = g;
            }
        return (255 - m) / 255.0f;
    }
    ~Grey() { free(px); }
};

// The game's maps the check reads (each loaded once)
struct GameMaps {
    struct E {
        uint8_t   geo, block;
        geo::Map* m;
    };
    E   e[160];
    int n = 0;
    Sink* out = nullptr;
    const geo::Map* get(uint8_t g, uint8_t b)
    {
        for (int i = 0; i < n; ++i)
            if (e[i].geo == g && e[i].block == b) return e[i].m;
        if (n >= 160) return nullptr;
        geo::Map* m = new (std::nothrow) geo::Map;
        if (m && !out->map(g, b, *m)) {
            delete m;
            m = nullptr;
        }
        e[n++] = {g, b, m};
        return m;
    }
    ~GameMaps()
    {
        for (int i = 0; i < n; ++i)
            if (e[i].m) {
                geo::release(*e[i].m);
                delete e[i].m;
            }
    }
};

// How well row m's walls lie on the page's lines: the mean ink under its walls less that under its open sides (0 - 1;
// a map on its page ~0.3 - 0.7, elsewhere ~0); -2: nothing to check it by
float row_score(games::Game game, const Map& m, const geo::Map& gm, const Grey& g)
{
    const Layout* lay = layout(game, m.geo, m.block);
    // (a drawing on a grid of its own - Secret's big areas, the book's 99 x 63: the game's map no guide to it)
    if (!lay && (m.w != gm.w || m.h != gm.h)) return -2;
    float sw = 0, so = 0;
    int nw = 0, no = 0;
    for (int y = 0; y < gm.h; ++y)
        for (int x = 0; x < gm.w; ++x) {
            int u = x, v = y;
            if (lay && !laid(*lay, x, y, &u, &v)) continue;
            if (u < m.x0 || u >= m.x1 || v < m.y0 || v >= m.y1) continue;
            for (int d = 0; d < 8; d += 2) {
                // (the side's ends on the book's grid)
                const float ax = d == 2 ? u + 1.0f : static_cast<float>(u), ay = d == 4 ? v + 1.0f : static_cast<float>(v);
                const float bx = d == 6 ? static_cast<float>(u) : u + 1.0f, by = d == 0 ? static_cast<float>(v) : v + 1.0f;
                const bool wall = geo::wall(gm, x, y, d) != 0;
                for (int t = 1; t <= 3; ++t) {
                    const float k = 0.1f + 0.2f * t;     // (0.3, 0.5, 0.7 along it)
                    float fx, fy;
                    grid_point(m, ax + (bx - ax) * k, ay + (by - ay) * k, &fx, &fy);
                    if (fx < 0 || fy < 0 || fx > 1 || fy > 1) continue;
                    const float dk = g.dark(fx, fy);
                    if (wall) {
                        sw += dk;
                        ++nw;
                    } else {
                        so += dk;
                        ++no;
                    }
                }
            }
        }
    if (nw < 12 || no < 12) return -2;
    return sw / nw - so / no;
}

// A page holds its maps when their score there is at least kOnPage, kClear more than on the next best page near it
// and half as much again (Tom's books, 2026-12-05: a map's own page 0.09 - 0.55, the pages round it under 0.05 -
// PoolRad's book the faintest)
constexpr float kOnPage = 0.06f;
constexpr float kClear = 0.04f;
bool clear_win(float best, float second)
{
    const float s = std::max(second, 0.0f);
    return best >= kOnPage && best - s >= kClear && best >= 1.5f * s;
}

// What the search found: each of the edition's pages in the player's book (0: not found)
struct Found {
    const Book* book = nullptr;
    int  at[256] = {};
    int  pages = 0, found = 0;
    int  scored = 0;        // (found by their own walls - what the edition is judged by; found counts the placed too)
    int  checkable = 0;     // (its map pages with walls to check - Secret's big areas have none)
    float mean = 0;
    int  at_page(int p) const
    {
        // (a page the search didn't place - a key's - moved as the nearest placed page before it)
        if (p < 1 || p > 255) return 0;
        if (at[p]) return at[p];
        for (int q = p - 1; q >= 1; --q)
            if (at[q]) return p + at[q] - q;
        for (int q = p + 1; q <= 255; ++q)
            if (at[q]) return p + at[q] - q;
        return 0;
    }
};

// The pictures the check reads, each made once: [page][rank] (rank: Map::pic - a book of pictures' second largest)
struct Greys {
    Grey  g[pdf::kMaxPages][2];
    Grey* get(const Files& f, int p, int which, int rank, uint8_t* pool)
    {
        if (p < 1 || p > f.n || rank > 1) return nullptr;
        Grey& r = g[p - 1][rank];
        if (!r.tried) {
            r.tried = true;
            Page pg;
            if (load_page(f, p, which, rank, pool, pg, &r.why)) {
                r.make(pg);
                free(pg.rgb);
            }
        }
        return r.ok ? &r : nullptr;
    }
};

// The mean score of edition b's rows printed on its page p, read on the player's page c; -9: nothing to score them by
// (*unread: the page's picture couldn't be read - why)
float page_score(const Book& b, int p, int c, const Files& f, Greys& greys, GameMaps& gms, uint8_t* pool,
                 const char** unread)
{
    float s = 0;
    int k = 0;
    for (int r = 0; r < b.n; ++r) {
        const Map& m = b.maps[r];
        if (m.page != p) continue;
        const geo::Map* gm = gms.get(m.geo, m.block);
        if (!gm) continue;
        const Grey* g = greys.get(f, c, b.picture, m.pic, pool);
        if (!g) {
            if (unread && c >= 1 && c <= f.n) *unread = greys.g[c - 1][m.pic].why;
            continue;
        }
        const float rs = row_score(b.game, m, *gm, *g);
        if (rs < -1) continue;
        s += rs;
        ++k;
    }
    return k ? s / k : -9;
}

// Edition b's map pages looked for in the player's book: each page against the pages near where the edition has it
// (as far off as the two books' page counts differ, and 3 more), by its rows' walls (page_score), in the book's order
void search(const Book& b, const Files& f, Greys& greys, GameMaps& gms, uint8_t* pool, Found& out, char* why,
            size_t cap)
{
    out = Found();
    out.book = &b;
    const int diff = f.n - b.pages;
    const int lo = std::min(0, diff) - 3, hi = std::max(0, diff) + 3;
    float sum = 0;
    int last = 0, nomap = 0;
    const char* unread = nullptr;
    for (int i = 0; i < b.n; ++i) {
        const int p = b.maps[i].page;
        if (p == 0 || out.at[p]) continue;
        bool seen = false;
        for (int k = 0; k < i; ++k) seen = seen || b.maps[k].page == p;
        if (seen) continue;
        ++out.pages;
        float best = -9, second = -9;
        int best_c = 0;
        for (int c = std::max(1, p + lo); c <= std::min(f.n, p + hi); ++c) {
            const float sc = page_score(b, p, c, f, greys, gms, pool, &unread);
            if (sc < -5) continue;
            if (sc > best) {
                second = best;
                best = sc;
                best_c = c;
            } else if (sc > second) {
                second = sc;
            }
        }
        if (best < -5) {
            ++nomap;
            continue;
        }
        ++out.checkable;
        if (clear_win(best, second) && best_c > last) {
            out.at[p] = best_c;
            last = best_c;
            ++out.found;
            sum += best;
        }
    }
    // A page found off the move of the found pages either side of it, which agree (Curse's GEO3:17, its walls faint,
    // found a page off in a copy without page 6): its place by their move when its walls lean to its lines there, else
    // not found
    const int top = std::min(255, static_cast<int>(b.pages));
    for (int p = 1; p <= top; ++p) {
        if (!out.at[p]) continue;
        int a = p - 1, z = p + 1;
        while (a >= 1 && !out.at[a]) --a;
        while (z <= top && !out.at[z]) ++z;
        if (a < 1 || z > top || out.at[a] - a != out.at[z] - z || out.at[p] - p == out.at[a] - a) continue;
        const int c = p + out.at[a] - a;
        bool taken = false;
        for (int q = 1; q <= top && !taken; ++q) taken = q != p && out.at[q] == c;
        const float sc = taken || c < 1 || c > f.n ? -9 : page_score(b, p, c, f, greys, gms, pool, nullptr);
        if (sc >= kOnPage / 3) {
            out.at[p] = c;
        } else {
            out.at[p] = 0;
            --out.found;
        }
    }
    out.scored = out.found;
    // A page between two found with the same move (a book of pictures can draw a map so small its walls barely show -
    // Champions' Flying Citadel; GOG Secret's carried grids score near nothing on their own pages): taken there too,
    // when that page isn't another's and its walls don't lean away from its lines (a page taken out instead moves the
    // pages after it - the two sides' moves then differ)
    for (int p = 1; p <= top; ++p) {
        if (out.at[p]) continue;
        bool has = false;
        for (int r = 0; r < b.n && !has; ++r) has = b.maps[r].page == p;
        if (!has) continue;
        int a = p - 1, z = p + 1;
        while (a >= 1 && !out.at[a]) --a;
        while (z <= top && !out.at[z]) ++z;
        // (at the book's end - nothing found after it: the two found before it agreeing; at its start the same)
        if (z > top && a >= 1) {
            z = a - 1;
            while (z >= 1 && !out.at[z]) --z;
        } else if (a < 1 && z <= top) {
            a = z + 1;
            while (a <= top && !out.at[a]) ++a;
        }
        if (a < 1 || z < 1 || a > top || z > top || out.at[a] - a != out.at[z] - z) continue;
        const int c = p + out.at[a] - a;
        bool taken = false;
        for (int q = 1; q <= 255 && !taken; ++q) taken = out.at[q] == c;
        if (taken || c < 1 || c > f.n) continue;
        const float sc = page_score(b, p, c, f, greys, gms, pool, nullptr);
        if (sc < -5 || sc >= 0) {
            out.at[p] = c;
            ++out.found;
        }
    }
    out.mean = out.scored ? sum / out.scored : 0;
    if (why && cap) {
        if (out.pages == 0) snprintf(why, cap, "it has no map pages");
        else if (nomap == out.pages)
            snprintf(why, cap, "its pages couldn't be checked (%s)",
                     unread ? unread : "the game's own maps couldn't be read");
        else snprintf(why, cap, "its maps found on %d of its %d map pages (%d of %d by their walls)", out.found,
                      out.pages, out.scored, out.checkable);
    }
}

void note(Sink& out, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void note(Sink& out, const char* fmt, ...)
{
    char line[320];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    out.note(line);
}

// The edition's name for the log: the GOG scans without a text layer (Secret's, Gateway's) are GOG's; a book
// whose game has one of those is Steam's; the rest are the same files in both
const char* label(const Book& b)
{
    if (!b.text) return "GOG";
    for (int i = 0; i < kBookCount; ++i)
        if (kBooks[i].game == b.game && !kBooks[i].text) return "Steam";
    return "Steam / GOG";
}

} // namespace

// The no-text editions' key columns (keycols.py's rows: section, pages on, left, right, top)
namespace {
const KeyCol kColsGogSecret[] = {
    {0, 0, 534, 747, 425},
    {1, 0, 531, 747, 454},
    {2, 0, 533, 749, 644},
    {3, 0, 19, 237, 261},
    {14, 0, 773, 986, 234},
    {15, 0, 13, 227, 674},
    {17, 0, 19, 230, 697},
    {18, 0, 261, 469, 502},
    {19, 0, 536, 748, 703},
    {20, 0, 22, 227, 376},
    {22, 0, 26, 236, 104},
    {24, 0, 32, 241, 374},
    {25, 0, 529, 738, 668},
    {26, 0, 35, 241, 109},
    {27, 0, 531, 741, 185},
};
const KeyCol kColsGogGateway[] = {
    {0, 0, 262, 476, 118},
    {1, 0, 528, 733, 856},
    {2, 0, 27, 239, 852},
    {3, 0, 266, 473, 703},
    {4, 0, 766, 956, 876},
    {5, 0, 25, 244, 162},
    {6, 0, 33, 243, 505},
    {7, 0, 34, 249, 497},
    {8, 0, 274, 489, 105},
    {9, 0, 772, 983, 670},
    {10, 0, 768, 971, 795},
    {11, 0, 771, 972, 693},
    {12, 0, 264, 478, 138},
    {13, 0, 271, 465, 717},
    {14, 0, 15, 237, 336},
    {15, 0, 29, 245, 567},
    {16, 0, 32, 241, 409},
    {17, 0, 261, 473, 698},
    {18, 0, 28, 235, 581},
    {19, 0, 265, 482, 198},
};
}  // namespace

bool key_col(games::Game game, uint8_t geo, uint8_t block, int x, int y, KeyCol* out)
{
    const KeyCol* cols = nullptr;
    int n = 0;
    if (game == games::Game::SecretOfTheSilverBlades) {
        cols = kColsGogSecret;
        n = int(sizeof kColsGogSecret / sizeof kColsGogSecret[0]);
    } else if (game == games::Game::GatewayToTheSavageFrontier) {
        cols = kColsGogGateway;
        n = int(sizeof kColsGogGateway / sizeof kColsGogGateway[0]);
    }
    const Book* book = nullptr;
    for (int i = 0; i < kBookCount; ++i)
        if (kBooks[i].game == game && !kBooks[i].text && kBooks[i].keys_from) book = &kBooks[i];
    const KeyBook* kb = (cols && book) ? key_book(game, book->keys_from) : nullptr;
    if (!kb) return false;
    for (int m = 0; m < kb->nmaps; ++m) {
        const KeyMap& km = kb->maps[m];
        if (km.geo != geo || km.block != block) continue;
        const uint8_t* r = km.rect;
        if ((r[0] || r[1] || r[2] || r[3]) && !(x >= r[0] && x < r[2] && y >= r[1] && y < r[3])) continue;
        for (int c = 0; c < n; ++c)
            if (cols[c].section == km.section) {
                if (out) *out = cols[c];
                return true;
            }
    }
    return false;
}

int make(dax::ByteSource& src, games::Game game, Sink& out)
{
    dax::ByteSource* one[1] = {&src};
    return make(one, 1, game, out);
}

int make(dax::ByteSource* const* parts, int n_parts, games::Game game, Sink& out)
{
    Files* f = new (std::nothrow) Files;
    uint8_t* pool = static_cast<uint8_t*>(malloc(jpeg::kPoolSize));
    pdf::TextReader* text = new (std::nothrow) pdf::TextReader;
    Greys* greys = nullptr;
    GameMaps* gms = nullptr;
    Found* found = nullptr;
    int made = -2;
    const Book* book = nullptr;
    int* objs = nullptr;
    if (!f || !pool || !text || !text->ok() || n_parts < 1 || n_parts > kMaxParts) goto done;
    made = -1;
    objs = new (std::nothrow) int[pdf::kMaxPages];
    if (!objs) {
        made = -2;
        goto done;
    }
    // (the files' pages in order, one book)
    for (int i = 0; i < n_parts; ++i) {
        Files::Vol& v = f->vol[f->nv];
        v.src = parts[i];
        v.doc = new (std::nothrow) pdf::Doc;
        if (!v.doc) {
            made = -2;
            goto done;
        }
        ++f->nv;
        v.doc->window = text->window();       // (object streams inflate in the reader's window)
        if (!pdf::open_large(*v.src, *v.doc, &v.more)) {     // (Steam Gateway's book has 6,370 objects)
            if (n_parts > 1) note(out, "part %d of the book can't be read as a PDF", i + 1);
            else note(out, "it can't be read as a PDF");
            goto done;
        }
        const int n = pdf::pages(*v.src, *v.doc, objs, pdf::kMaxPages - f->n);
        v.first = f->n;
        v.n = n;
        for (int k = 0; k < n; ++k) f->pg[f->n++] = {static_cast<uint8_t>(f->nv - 1), objs[k]};
    }
    {
        // What the game's editions are, for the log
        char known[200] = "";
        for (int i = 0; i < kBookCount; ++i)
            if (kBooks[i].game == game && kBooks[i].n) {
                const size_t l = strlen(known);
                snprintf(known + l, sizeof known - l, "%s%s %d pages", l ? ", " : "", label(kBooks[i]), kBooks[i].pages);
            }
        if (!known[0]) {
            note(out, "%d pages; the engine knows no cluebook of this game", f->n);
            goto done;
        }
        note(out, "%d pages%s; the editions the engine knows: %s", f->n, n_parts > 1 ? " in its parts" : "", known);
    }
    found = new (std::nothrow) Found;
    greys = new (std::nothrow) Greys;
    gms = new (std::nothrow) GameMaps;
    if (!found || !greys || !gms) {
        made = -2;
        goto done;
    }
    gms->out = &out;
    // (1) The edition by its page count and the shape of its first map's page - then checked: its first map pages'
    // walls on their drawn lines (a book of that many pages with other pages in them is no match)
    for (int i = 0; i < kBookCount && !book; ++i) {
        const Book& b = kBooks[i];
        if (b.game != game || b.pages != f->n || b.n == 0 || b.maps[0].page > f->n) continue;
        pdf::Image im;
        const int p0 = b.maps[0].page;
        if (!map_picture(f->src(p0 - 1), f->doc(p0 - 1), f->obj(p0 - 1), b.picture, im) || im.height <= 0) continue;
        const float aspect = static_cast<float>(im.width) / im.height;
        if (find(game, f->n, aspect) != &b) {
            note(out, "%s: the same pages, but page %d's shape %.3f, the edition's %.3f", label(b), p0, aspect, b.aspect);
            continue;
        }
        Found& fd = *found;
        fd = Found();
        fd.book = &b;
        // (two of its map pages checked: their maps' walls on the lines there, clearly more than on the pages
        // beside them; a page with no game map to check it by, or one that can't be read, passes)
        int checked = 0, good = 0;
        float worst = 9;
        for (int r = 0; r < b.n && checked < 2; ++r) {
            const int p = b.maps[r].page;
            if (p == 0 || (r > 0 && b.maps[r - 1].page == p)) continue;
            const char* unread = nullptr;
            const float own = page_score(b, p, p, *f, *greys, *gms, pool, &unread);
            if (own < -5) {
                if (unread) note(out, "%s: page %d can't be read (%s)", label(b), p, unread);
                continue;
            }
            ++checked;
            float near = -9;
            for (int c = p - 1; c <= p + 1; c += 2)
                if (c >= 1 && c <= f->n) near = std::max(near, page_score(b, p, c, *f, *greys, *gms, pool, nullptr));
            if (clear_win(own, near)) ++good;
            worst = std::min(worst, own);
        }
        if (good < checked) {
            note(out, "%s: the same pages and shape, but its maps aren't where that edition has them (%.2f)",
                 label(b), worst);
            continue;
        }
        for (int p = 1; p <= std::min(255, f->n); ++p) fd.at[p] = p;
        book = &b;
        note(out, "the %s edition", label(b));
    }
    // (2) Else each edition's maps looked for in these pages - pages added, missing or in another order of files
    if (!book) {
        Found* best = nullptr;
        Found* cand = new (std::nothrow) Found;
        if (!cand) {
            made = -2;
            goto done;
        }
        *found = Found();
        for (int i = 0; i < kBookCount; ++i) {
            const Book& b = kBooks[i];
            if (b.game != game || b.n == 0) continue;
            char why[160];
            search(b, *f, *greys, *gms, pool, *cand, why, sizeof why);
            note(out, "%s (%d pages): %s", label(b), b.pages, why);
            // (judged by the pages its walls found, the edition's own page shape kept - Steam's Secret table on GOG
            // Secret's pages lines up all but a few pixels: never that)
            if (cand->scored > 0 && cand->found > 0) {
                int p0 = 0;
                for (int p = 1; p <= 255 && !p0; ++p)
                    if (cand->at[p]) p0 = p;
                pdf::Image im;
                const int c0 = cand->at[p0];
                if (map_picture(f->src(c0 - 1), f->doc(c0 - 1), f->obj(c0 - 1), b.picture, im) && im.height > 0) {
                    const float aspect = static_cast<float>(im.width) / im.height;
                    if (std::fabs(aspect - b.aspect) > 0.02f * b.aspect) {
                        note(out, "%s: its pages' shape %.3f, the edition's %.3f - not this edition", label(b), aspect,
                             b.aspect);
                        continue;
                    }
                }
            }
            // (half its checkable map pages found by their walls, three at least - GOG Secret's old printed book
            // scores faintly on half its pages; another game's book finds two at most)
            if (cand->scored * 2 >= cand->checkable && cand->scored >= std::min(3, cand->checkable) &&
                cand->scored > 0 &&
                (!best || cand->scored * best->checkable > best->scored * cand->checkable ||
                 (cand->scored * best->checkable == best->scored * cand->checkable && cand->mean > best->mean))) {
                *found = *cand;
                best = found;
            }
        }
        delete cand;
        if (!best) {
            note(out, "not a cluebook the engine knows - no edition's maps found on its pages");
            goto done;
        }
        book = found->book;
        int shift = 0, first = 0;
        for (int p = 1; p <= 255 && !first; ++p)
            if (found->at[p]) {
                first = p;
                shift = found->at[p] - p;
            }
        note(out, "the %s edition, its pages lined up by their maps (%d of %d map pages; from page %d on %+d)",
             label(*book), found->found, found->pages, first, shift);
        // (where each of its map pages was found: "6>-" none)
        char map[300] = "";
        for (int p = 1; p <= 255; ++p) {
            bool has = false;
            for (int r = 0; r < book->n && !has; ++r) has = book->maps[r].page == p;
            if (!has) continue;
            const size_t l = strlen(map);
            if (found->at[p]) snprintf(map + l, sizeof map - l, "%s%d>%d", l ? " " : "", p, found->at[p]);
            else snprintf(map + l, sizeof map - l, "%s%d>-", l ? " " : "", p);
        }
        note(out, "its map pages here: %s", map);
    }
    delete greys;
    greys = nullptr;
    made = 0;
    {
        const Found& fd = *found;
        int cur = 0, cur_pic = 0;      // (the player's page and picture in hand)
        Page pg;
        uint8_t* pic = nullptr;     // (the map's picture in hand - a map in pieces put together row by row)
        int sq = 0, nw = 0, nh = 0;
        int missing = 0;
        for (int i = 0; i < book->n; ++i) {
            const Map& m = book->maps[i];
            const bool first = i == 0 || book->maps[i - 1].geo != m.geo || book->maps[i - 1].block != m.block;
            const bool last = i + 1 == book->n || book->maps[i + 1].geo != m.geo || book->maps[i + 1].block != m.block;
            out.progress(i, book->n);
            if (first) {
                free(pic);
                pic = nullptr;
            }
            const int p = m.page >= 1 ? fd.at[m.page] : 0;
            if (m.page && !p && first) ++missing;
            if (p >= 1 && p <= f->n && (p != cur || m.pic != cur_pic)) {
                free(pg.rgb);
                pg = Page();
                cur = p;
                cur_pic = m.pic;
                const char* why = "";
                if (!load_page(*f, p, book->picture, m.pic, pool, pg, &why)) {
                    if (pg.rgb == nullptr && strstr(why, "memory")) {
                        made = -2;
                        break;
                    }
                    note(out, "page %d: %s", p, why);
                }
            }
            if (p == 0 || p > f->n || !pg.rgb || p != cur || m.pic != cur_pic) {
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
                for (int k = first_of(*book, i); k <= i; ++k) {
                    const Map& r = book->maps[k];
                    if (r.page >= 1 && fd.at[r.page]) say_name(r, *f, fd.at[r.page], *text, out);
                }
                if (!go) break;
            }
        }
        free(pic);
        free(pg.rgb);
        out.progress(book->n, book->n);
        if (missing) note(out, "%d of its maps not found in this copy (their pages missing)", missing);
        if (made > 0) {
            auto at = [&fd](int page) { return fd.at_page(page); };
            if (book->text) read_keys(game, key_book(game, book->pages), *f, *text, out, at);
            else key_pages(*book, f->n, out, at);
        }
    }
done:
    delete greys;
    delete gms;
    delete found;
    delete[] objs;
    delete text;
    free(pool);
    delete f;
    return made;
}

} // namespace cluebook
