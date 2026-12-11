#include "pdf.h"

#include "inflate.h"
#include "pdf_internal.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace pdf {

namespace detail {

constexpr uint32_t kStreamMask = 0x7FFFF;      // (an object stream's number: bits 12-30)

uint32_t* slot_ptr(Doc& doc, int num)
{
    if (num < 0) return nullptr;
    if (num < kMaxObjects) return &doc.offset[num];
    if (doc.more && num - kMaxObjects < doc.more_n) return &doc.more[num - kMaxObjects];
    return nullptr;
}

bool is_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == 0; }
bool is_delim(char c)
{
    return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '/' ||
           c == '%';
}

struct Parser {
    Obj& o;
    size_t p = 0;

    void skip()
    {
        while (p < o.len) {
            if (is_ws(o.buf[p])) {
                ++p;
            } else if (o.buf[p] == '%') {
                while (p < o.len && o.buf[p] != '\n' && o.buf[p] != '\r') ++p;
            } else {
                break;
            }
        }
    }
    int add(T t)
    {
        if (o.nn >= kNodes) return -1;
        o.node[o.nn] = Node{};
        o.node[o.nn].t = t;
        return o.nn++;
    }
    bool number_at(size_t q, int32_t* v, size_t* end) const
    {
        size_t i = q;
        bool neg = false;
        if (i < o.len && (o.buf[i] == '+' || o.buf[i] == '-')) neg = o.buf[i++] == '-';
        const size_t d0 = i;
        int64_t x = 0;
        while (i < o.len && o.buf[i] >= '0' && o.buf[i] <= '9') x = x * 10 + (o.buf[i++] - '0');
        bool frac = false;
        if (i < o.len && o.buf[i] == '.') {
            frac = true;
            ++i;
            while (i < o.len && o.buf[i] >= '0' && o.buf[i] <= '9') ++i;
        }
        if (i == d0 && !frac) return false;
        if (i < o.len && !is_ws(o.buf[i]) && !is_delim(o.buf[i])) return false;
        *v = static_cast<int32_t>(neg ? -x : x);
        *end = i;
        return true;
    }
    int value(int depth = 0)
    {
        skip();
        if (p >= o.len || depth > 16) return -1;
        const char c = o.buf[p];
        if (c == '<' && p + 1 < o.len && o.buf[p + 1] == '<') {
            p += 2;
            const int d = add(T::Dict);
            if (d < 0) return -1;
            int last = -1;
            for (;;) {
                skip();
                if (p + 1 < o.len && o.buf[p] == '>' && o.buf[p + 1] == '>') {
                    p += 2;
                    return d;
                }
                const int k = value(depth + 1);
                if (k < 0) return -1;
                const int v = value(depth + 1);
                if (v < 0) return -1;
                if (last < 0) o.node[d].first = static_cast<int16_t>(k);
                else o.node[last].next = static_cast<int16_t>(k);
                o.node[k].next = static_cast<int16_t>(v);
                last = v;
            }
        }
        if (c == '[') {
            const size_t s0 = p++;
            const int a = add(T::Array);
            if (a < 0) return -1;
            o.node[a].s = static_cast<uint16_t>(s0);
            int last = -1, count = 0;
            for (;;) {
                skip();
                if (p < o.len && o.buf[p] == ']') {
                    ++p;
                    o.node[a].v = count;
                    o.node[a].n = static_cast<uint16_t>(p - s0);
                    return a;
                }
                // (a long list of numbers - a font's /Widths, /W - past
                // what the node table holds: counted, its text in the span)
                int32_t num = 0;
                size_t end = 0;
                if (o.nn > kNodes - 48 && number_at(p, &num, &end)) {
                    size_t q = end;
                    while (q < o.len && is_ws(o.buf[q])) ++q;
                    int32_t g2 = 0;
                    size_t e2 = 0;
                    const bool ref = number_at(q, &g2, &e2) && [&] {
                        size_t r = e2;
                        while (r < o.len && is_ws(o.buf[r])) ++r;
                        return r < o.len && o.buf[r] == 'R';
                    }();
                    if (!ref) {
                        p = end;
                        ++count;
                        continue;
                    }
                }
                const int v = value(depth + 1);
                if (v < 0) return -1;
                if (last < 0) o.node[a].first = static_cast<int16_t>(v);
                else o.node[last].next = static_cast<int16_t>(v);
                last = v;
                ++count;
            }
        }
        if (c == '/') {
            const int nm = add(T::Name);
            if (nm < 0) return -1;
            const size_t s = ++p;
            while (p < o.len && !is_ws(o.buf[p]) && !is_delim(o.buf[p])) ++p;
            o.node[nm].s = static_cast<uint16_t>(s);
            o.node[nm].n = static_cast<uint16_t>(p - s);
            return nm;
        }
        if (c == '(') {
            const int st = add(T::Str);
            if (st < 0) return -1;
            const size_t s = ++p;
            int nest = 1;
            while (p < o.len && nest > 0) {
                if (o.buf[p] == '\\') ++p;
                else if (o.buf[p] == '(') ++nest;
                else if (o.buf[p] == ')') --nest;
                ++p;
            }
            o.node[st].s = static_cast<uint16_t>(s);
            o.node[st].n = static_cast<uint16_t>(p - 1 - s);
            return st;
        }
        if (c == '<') {
            const int st = add(T::Str);
            if (st < 0) return -1;
            const size_t s = ++p;
            while (p < o.len && o.buf[p] != '>') ++p;
            o.node[st].s = static_cast<uint16_t>(s);
            o.node[st].n = static_cast<uint16_t>(p - s);
            o.node[st].v = 1;                       // hex
            if (p < o.len) ++p;
            return st;
        }
        int32_t num = 0;
        size_t end = 0;
        if (number_at(p, &num, &end)) {
            // "12 0 R" is a reference
            size_t q = end;
            while (q < o.len && is_ws(o.buf[q])) ++q;
            int32_t gen = 0;
            size_t end2 = 0;
            if (number_at(q, &gen, &end2)) {
                size_t r = end2;
                while (r < o.len && is_ws(o.buf[r])) ++r;
                if (r < o.len && o.buf[r] == 'R' && (r + 1 >= o.len || is_ws(o.buf[r + 1]) || is_delim(o.buf[r + 1]))) {
                    const int rf = add(T::Ref);
                    if (rf < 0) return -1;
                    o.node[rf].v = num;
                    p = r + 1;
                    return rf;
                }
            }
            const int n = add(T::Num);
            if (n < 0) return -1;
            o.node[n].v = num;
            p = end;
            return n;
        }
        // A keyword: true, false, null, ...
        const int k = add(T::Keyword);
        if (k < 0) return -1;
        const size_t s = p;
        while (p < o.len && !is_ws(o.buf[p]) && !is_delim(o.buf[p])) ++p;
        if (p == s) return -1;
        o.node[k].s = static_cast<uint16_t>(s);
        o.node[k].n = static_cast<uint16_t>(p - s);
        return k;
    }
    bool keyword(const char* w)
    {
        skip();
        const size_t n = strlen(w);
        if (p + n > o.len || memcmp(o.buf + p, w, n) != 0) return false;
        p += n;
        return true;
    }
};

bool name_is(const Obj& o, int node, const char* s)
{
    if (node < 0 || (o.node[node].t != T::Name && o.node[node].t != T::Keyword)) return false;
    const size_t n = strlen(s);
    return o.node[node].n == n && memcmp(o.buf + o.node[node].s, s, n) == 0;
}

int get(const Obj& o, int dict, const char* key)
{
    if (dict < 0 || o.node[dict].t != T::Dict) return -1;
    for (int k = o.node[dict].first; k >= 0;) {
        const int v = o.node[k].next;
        if (v < 0) return -1;
        if (name_is(o, k, key)) return v;
        k = o.node[v].next;
    }
    return -1;
}

bool fill(dax::ByteSource& src, uint32_t at, Obj& o)
{
    o.file_at = at;
    o.len = src.read_at(at, reinterpret_cast<uint8_t*>(o.buf), kObjBuf);
    o.nn = 0;
    o.root = -1;
    o.stream_at = 0;
    return o.len > 0;
}

// A stream's bytes one at a time (inflate's input)
struct StreamIn : inflate::Input {
    dax::ByteSource& src;
    uint32_t at, end;
    uint8_t buf[256];
    uint32_t buf_at = 0, buf_n = 0;
    StreamIn(dax::ByteSource& s, uint32_t a, uint32_t e) : src(s), at(a), end(e) {}
    int byte() override
    {
        if (at >= end) return -1;
        if (at < buf_at || at >= buf_at + buf_n) {
            buf_at = at;
            buf_n = static_cast<uint32_t>(src.read_at(at, buf, sizeof buf));
            if (!buf_n) return -1;
        }
        return buf[at++ - buf_at];
    }
};
struct BufOut : inflate::Output {
    char* p;
    size_t cap, n = 0;
    BufOut(char* b, size_t c) : p(b), cap(c) {}
    bool put(uint8_t b) override
    {
        if (n >= cap) return false;
        p[n++] = static_cast<char>(b);
        return true;
    }
};

// The value (and stream) of the object at the file's offset `at`
// ("num gen obj <value> [stream ...]")
bool parse_at(dax::ByteSource& src, uint32_t at, int num, Obj& o)
{
    if (!fill(src, at, o)) return false;
    Parser ps{o};
    int32_t n = 0, g = 0;
    size_t end = 0;
    ps.skip();
    if (!ps.number_at(ps.p, &n, &end) || n != num) return false;
    ps.p = end;
    ps.skip();
    if (!ps.number_at(ps.p, &g, &end)) return false;
    ps.p = end;
    if (!ps.keyword("obj")) return false;
    o.root = ps.value();
    if (o.root < 0) return false;
    if (ps.keyword("stream")) {
        if (ps.p < o.len && o.buf[ps.p] == '\r') ++ps.p;
        if (ps.p < o.len && o.buf[ps.p] == '\n') ++ps.p;
        o.stream_at = o.file_at + static_cast<uint32_t>(ps.p);
    }
    return true;
}

// The index-th object of an object stream (Champions' journal: the pages
// and their resources are kept there): the stream starts with "num offset"
// pairs (offsets from /First); o.buf gets the header, then the object's own
// bytes over it - nothing else of the stream is kept
struct PackedOut : inflate::Output {
    Obj& o;
    uint32_t first;
    int num, index;
    uint32_t pos = 0, start = 0, end = 0xFFFFFFFFu;
    bool found = false;
    size_t n = 0;
    PackedOut(Obj& ob, uint32_t f, int nu, int i) : o(ob), first(f), num(nu), index(i) {}
    bool locate()
    {
        o.len = first;
        Parser ps{o};
        size_t e = 0;
        for (int i = 0; i <= index + 1; ++i) {
            int32_t on = 0, off = 0;
            ps.skip();
            if (!ps.number_at(ps.p, &on, &e)) {
                if (i != index + 1) return false;
                break;                                  // (the stream's last object: to its end)
            }
            ps.p = e;
            ps.skip();
            if (!ps.number_at(ps.p, &off, &e) || off < 0) return false;
            ps.p = e;
            if (i == index) {
                if (on != num) return false;
                start = first + static_cast<uint32_t>(off);
            } else if (i == index + 1) {
                end = first + static_cast<uint32_t>(off);
            }
        }
        found = end > start;
        return found;
    }
    bool put(uint8_t b) override
    {
        const uint32_t at = pos++;
        if (!found) {
            if (at >= kObjBuf) return false;
            o.buf[at] = static_cast<char>(b);
            return at + 1 < first || locate();
        }
        if (at < start) return true;
        if (at >= end || n >= kObjBuf) return false;
        o.buf[n++] = static_cast<char>(b);
        return true;
    }
};

// (depth: an object stream's /Length may be a reference, and a damaged
// file can make that a loop - an object stream whose length is an object
// inside itself; the chain stops after a few steps)
constexpr int kMaxLoadDepth = 4;
bool load_at_depth(dax::ByteSource& src, const Doc& doc, int num, Obj& o, int depth);

bool load_packed(dax::ByteSource& src, const Doc& doc, int num, Obj& o, int depth)
{
    const uint32_t e = slot(doc, num);
    const int stm = static_cast<int>((e >> 12) & kStreamMask), index = static_cast<int>(e & 0xFFF);
    const uint32_t se = slot(doc, stm);
    if (stm <= 0 || !se || (se & kInStream) || !parse_at(src, se, stm, o) || !o.stream_at)
        return false;
    const int fi = get(o, o.root, "First"), ln = get(o, o.root, "Length");
    if (!name_is(o, get(o, o.root, "Type"), "ObjStm") || !name_is(o, get(o, o.root, "Filter"), "FlateDecode") || fi < 0 ||
        o.node[fi].t != T::Num)
        return false;
    const int32_t first = o.node[fi].v;
    const uint32_t from = o.stream_at;
    int32_t length = -1;
    if (ln >= 0 && o.node[ln].t == T::Num) length = o.node[ln].v;
    else if (ln >= 0 && o.node[ln].t == T::Ref && load_at_depth(src, doc, o.node[ln].v, o, depth + 1) &&
             o.node[o.root].t == T::Num)
        length = o.node[o.root].v;
    if (first <= 0 || static_cast<size_t>(first) >= kObjBuf || length <= 2 || from + static_cast<uint32_t>(length) > src.size())
        return false;
    uint8_t* window = doc.window ? doc.window : static_cast<uint8_t*>(malloc(inflate::kWindow));   // (the caller's, lent)
    if (!window) return false;
    StreamIn in(src, from + 2, from + static_cast<uint32_t>(length));      // (past the zlib header)
    PackedOut out(o, static_cast<uint32_t>(first), num, index);
    inflate::raw(in, out, window);
    if (window != doc.window) free(window);
    if (!out.found || !out.n) return false;
    o.len = out.n;
    o.file_at = 0;
    o.nn = 0;
    o.stream_at = 0;                          // (an object stream holds no streams)
    Parser ps{o};
    o.root = ps.value();
    return o.root >= 0;
}

bool load_at_depth(dax::ByteSource& src, const Doc& doc, int num, Obj& o, int depth)
{
    const uint32_t e = slot(doc, num);
    if (num <= 0 || !e || depth > kMaxLoadDepth) return false;
    if (e & kInStream) return load_packed(src, doc, num, o, depth);
    return parse_at(src, e, num, o);
}

// Object `num`
bool load(dax::ByteSource& src, const Doc& doc, int num, Obj& o)
{
    return load_at_depth(src, doc, num, o, 0);
}

// A value that may be a reference: the object it points to, loaded into
// `tmp`; returns (obj, node) to use
bool deref(dax::ByteSource& src, const Doc& doc, const Obj& o, int node, Obj& tmp, const Obj** ro, int* rn)
{
    if (node < 0) return false;
    if (o.node[node].t == T::Ref) {
        if (!load(src, doc, o.node[node].v, tmp)) return false;
        *ro = &tmp;
        *rn = tmp.root;
        return true;
    }
    *ro = &o;
    *rn = node;
    return true;
}

// A small buffered reader for the xref table
struct Reader {
    dax::ByteSource& src;
    uint32_t pos;
    uint8_t buf[256];
    uint32_t at = 0, n = 0;
    int peek()
    {
        if (pos < at || pos >= at + n) {
            at = pos;
            n = static_cast<uint32_t>(src.read_at(pos, buf, sizeof buf));
            if (n == 0) return -1;
        }
        return buf[pos - at];
    }
    void ws()
    {
        for (int c = peek(); c >= 0 && is_ws(static_cast<char>(c)); c = peek()) ++pos;
    }
    bool word(char* out, size_t cap)
    {
        ws();
        size_t k = 0;
        for (int c = peek(); c >= 0 && !is_ws(static_cast<char>(c)) && k + 1 < cap; c = peek()) {
            out[k++] = static_cast<char>(c);
            ++pos;
        }
        out[k] = 0;
        return k > 0;
    }
};

// The trailer's (or the xref stream's) /Root, /ID and /Prev
void trailer(const Obj& o, int t, Doc& doc, uint32_t* prev)
{
    const int root = get(o, t, "Root");
    if (!doc.root && root >= 0 && o.node[root].t == T::Ref) doc.root = o.node[root].v;
    const int id = get(o, t, "ID");
    if (!doc.id[0] && id >= 0 && o.node[id].t == T::Array && o.node[id].first >= 0) {
        const Node& s = o.node[o.node[id].first];
        if (s.t == T::Str && s.v == 1) {
            size_t k = 0;
            for (size_t i = 0; i < s.n && k + 1 < sizeof doc.id; ++i) {
                char c = o.buf[s.s + i];
                if (c >= 'A' && c <= 'F') c = static_cast<char>(c + 32);
                if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) doc.id[k++] = c;
            }
            doc.id[k] = 0;
        }
    }
    const int sz = get(o, t, "Size");
    if (sz >= 0 && o.node[sz].t == T::Num && o.node[sz].v > doc.size && o.node[sz].v < 1000000) doc.size = o.node[sz].v;
    const int pv = get(o, t, "Prev");
    if (pv >= 0 && o.node[pv].t == T::Num) *prev = static_cast<uint32_t>(o.node[pv].v);
}

// A cross-reference stream's rows (PDF 1.5 on): /W field widths, PNG
// predictors (a filter byte before each row), /Index sections
struct XrefOut : inflate::Output {
    Doc& doc;
    int w[3] = {};
    int cols = 0;                     // a row's bytes (without the filter byte)
    bool png = false;
    uint8_t row[33] = {}, up[32] = {};
    int k = 0;
    // (first, count) pairs. An updated file's last table lists each changed
    // object on its own - the Steam Krynn journals have 27 - 38 pairs, and
    // with room for 8 the table, and so the whole PDF, was refused (Tom,
    // 2026-11-14)
    static constexpr int kSect = 256;
    int32_t sect[kSect] = {};
    int nsect = 0, si = 0;
    int32_t num = 0, left = 0;
    explicit XrefOut(Doc& d) : doc(d) {}
    bool put(uint8_t b) override
    {
        row[k++] = b;
        if (k < cols + (png ? 1 : 0)) return true;
        k = 0;
        uint8_t* x = png ? row + 1 : row;
        if (png) {
            const int f = row[0];
            for (int i = 0; i < cols; ++i) {
                const int a = i ? x[i - 1] : 0, u = up[i], c = i ? up[i - 1] : 0;
                int add = 0;
                if (f == 1) add = a;
                else if (f == 2) add = u;
                else if (f == 3) add = (a + u) / 2;
                else if (f == 4) {
                    const int pp = a + u - c, pa = abs(pp - a), pb = abs(pp - u), pc = abs(pp - c);
                    add = (pa <= pb && pa <= pc) ? a : (pb <= pc ? u : c);
                } else if (f != 0) {
                    return false;
                }
                x[i] = static_cast<uint8_t>(x[i] + add);
            }
            memcpy(up, x, static_cast<size_t>(cols));
        }
        while (left == 0) {
            if (si >= nsect) return false;
            num = sect[si];
            left = sect[si + 1];
            si += 2;
        }
        uint32_t f[3] = {};
        int p = 0;
        for (int j = 0; j < 3; ++j)
            for (int q = 0; q < w[j]; ++q) f[j] = f[j] << 8 | x[p++];
        const uint32_t type = w[0] ? f[0] : 1;
        uint32_t* at = num >= 0 ? slot_ptr(doc, num) : nullptr;
        if (at && *at == 0) {
            if (type == 1 && f[1] > 0 && f[1] < kInStream) *at = f[1];
            else if (type == 2 && f[1] > 0 && f[1] <= kStreamMask && f[2] < 4096) *at = kInStream | f[1] << 12 | f[2];
            if (*at && num + 1 > doc.objects) doc.objects = num + 1;
        }
        ++num;
        --left;
        return true;
    }
};

bool read_xref_stream(dax::ByteSource& src, uint32_t at, Doc& doc, Obj& o, uint32_t* prev)
{
    // ("n 0 obj <<... /Type/XRef ...>> stream": its own number first)
    int32_t n = 0;
    size_t e = 0;
    if (!fill(src, at, o)) return false;
    Parser num{o};
    num.skip();
    if (!num.number_at(num.p, &n, &e)) return false;
    if (!parse_at(src, at, n, o) || !o.stream_at || !name_is(o, get(o, o.root, "Type"), "XRef")) return false;
    // (on the heap: 1 KB of pairs, and the scan's stack is the boards')
    XrefOut* outp = new (std::nothrow) XrefOut(doc);
    if (!outp) return false;
    struct Free {
        XrefOut* p;
        ~Free() { delete p; }
    } freer{outp};
    XrefOut& out = *outp;
    const int wa = get(o, o.root, "W"), ix = get(o, o.root, "Index"), sz = get(o, o.root, "Size");
    const int ln = get(o, o.root, "Length"), dp = get(o, o.root, "DecodeParms");
    if (wa < 0 || o.node[wa].t != T::Array || sz < 0 || o.node[sz].t != T::Num || ln < 0 || o.node[ln].t != T::Num ||
        !name_is(o, get(o, o.root, "Filter"), "FlateDecode"))
        return false;
    int j = 0;
    for (int k = o.node[wa].first; k >= 0 && j < 3; k = o.node[k].next) out.w[j++] = o.node[k].v;
    out.cols = out.w[0] + out.w[1] + out.w[2];
    if (j != 3 || out.w[0] < 0 || out.w[1] < 0 || out.w[2] < 0 || out.w[0] > 4 || out.w[1] > 4 || out.w[2] > 4 ||
        out.cols <= 0)
        return false;
    if (ix >= 0 && o.node[ix].t == T::Array) {
        for (int k = o.node[ix].first; k >= 0 && out.nsect < XrefOut::kSect; k = o.node[k].next) {
            const int32_t v = o.node[k].v;
            if (o.node[k].t != T::Num || v < 0 || v >= kMaxObjects * 64) return false;     // (damaged /Index)
            out.sect[out.nsect++] = v;
        }
        out.nsect &= ~1;
    } else {
        out.sect[0] = 0;
        if (o.node[sz].v < 0) return false;
        out.sect[1] = o.node[sz].v;
        out.nsect = 2;
    }
    if (dp >= 0 && o.node[dp].t == T::Dict) {
        const int pr = get(o, dp, "Predictor"), co = get(o, dp, "Columns");
        if (pr >= 0 && o.node[pr].v >= 10) {
            out.png = true;
            if (co >= 0 && o.node[co].v != out.cols) return false;
        } else if (pr >= 0 && o.node[pr].v > 1) {
            return false;                          // (TIFF predictor: not in the journals)
        }
    }
    const uint32_t from = o.stream_at, length = static_cast<uint32_t>(o.node[ln].v);
    trailer(o, o.root, doc, prev);
    if (length <= 2 || from + length > src.size()) return false;
    uint8_t* window = static_cast<uint8_t*>(malloc(inflate::kWindow));
    if (!window) return false;
    StreamIn in(src, from + 2, from + length);      // (past the zlib header)
    const bool ok = inflate::raw(in, out, window);
    free(window);
    return ok;
}

bool read_xref(dax::ByteSource& src, uint32_t at, Doc& doc, Obj& o, uint32_t* prev)
{
    *prev = 0;
    Reader r{src, at};
    char w[24];
    if (!r.word(w, sizeof w)) return false;
    if (strcmp(w, "xref") != 0) return read_xref_stream(src, at, doc, o, prev);
    for (;;) {
        const uint32_t mark = r.pos;
        if (!r.word(w, sizeof w)) return false;
        if (strncmp(w, "trailer", 7) == 0) {          // ("trailer<<" with no space: Steam Treasures' Quick Reference Card)
            r.pos = mark;
            break;
        }
        const long start = strtol(w, nullptr, 10);
        if (!r.word(w, sizeof w)) return false;
        const long count = strtol(w, nullptr, 10);
        if (start < 0 || count < 0 || count > 100000) return false;
        for (long i = 0; i < count; ++i) {
            char off[24], gen[24], kind[8];
            if (!r.word(off, sizeof off) || !r.word(gen, sizeof gen) || !r.word(kind, sizeof kind)) return false;
            const long num = start + i;
            uint32_t* at = slot_ptr(doc, static_cast<int>(num));
            if (at && kind[0] == 'n' && *at == 0) {
                *at = static_cast<uint32_t>(strtoul(off, nullptr, 10));
                if (num + 1 > doc.objects) doc.objects = static_cast<int>(num + 1);
            }
        }
    }
    // The trailer dictionary
    if (!fill(src, r.pos, o)) return false;
    Parser ps{o};
    if (!ps.keyword("trailer")) return false;
    const int t = ps.value();
    if (t < 0 || o.node[t].t != T::Dict) return false;
    trailer(o, t, doc, prev);
    return true;
}

// A stream's bytes through out (FlateDecode or none)
bool stream(dax::ByteSource& src, const Doc& doc, const Obj& o, Obj& tmp, inflate::Output& out, uint8_t* window)
{
    if (!o.stream_at || o.root < 0) return false;
    const int ln = get(o, o.root, "Length"), f = get(o, o.root, "Filter");
    int32_t length = -1;
    if (ln >= 0 && o.node[ln].t == T::Num) length = o.node[ln].v;
    const uint32_t from = o.stream_at;
    bool flate = name_is(o, f, "FlateDecode");
    if (f >= 0 && o.node[f].t == T::Array) {
        if (o.node[f].v != 1) return false;             // (a chain of filters: not in the journals)
        flate = name_is(o, o.node[f].first, "FlateDecode");
    }
    const bool none = f < 0;
    if (!flate && !none) return false;
    const bool parms = get(o, o.root, "DecodeParms") >= 0;    // (predictors: not for content)
    if (ln >= 0 && o.node[ln].t == T::Ref && load(src, doc, o.node[ln].v, tmp) && tmp.node[tmp.root].t == T::Num)
        length = tmp.node[tmp.root].v;
    if (length <= 0 || from + static_cast<uint32_t>(length) > src.size() || parms) return false;
    if (flate) {
        if (length <= 2 || !window) return false;
        StreamIn in(src, from + 2, from + static_cast<uint32_t>(length));      // (past the zlib header)
        return inflate::raw(in, out, window);
    }
    uint8_t buf[64];
    for (uint32_t at = 0; at < static_cast<uint32_t>(length);) {
        const size_t want = static_cast<uint32_t>(length) - at < sizeof buf ? static_cast<uint32_t>(length) - at : sizeof buf;
        const size_t got = src.read_at(from + at, buf, want);
        if (got != want) return false;
        for (size_t i = 0; i < got; ++i)
            if (!out.put(buf[i])) return false;
        at += static_cast<uint32_t>(got);
    }
    return true;
}

} // namespace detail

using namespace detail;

uint32_t slot(const Doc& doc, int num)
{
    uint32_t* p = slot_ptr(const_cast<Doc&>(doc), num);
    return p ? *p : 0;
}

namespace {
bool open_doc(dax::ByteSource& src, Doc& doc);
}

bool open(dax::ByteSource& src, Doc& doc)
{
    doc = Doc{};
    return open_doc(src, doc);
}

bool open_large(dax::ByteSource& src, Doc& doc, uint32_t** more, bool* no_memory)
{
    *more = nullptr;
    if (no_memory) *no_memory = false;
    if (!open(src, doc)) return false;
    if (doc.size <= kMaxObjects) return true;
    const int n = doc.size - kMaxObjects;
    uint32_t* t = static_cast<uint32_t*>(calloc(static_cast<size_t>(n), sizeof(uint32_t)));
    if (!t) {
        if (no_memory) *no_memory = true;
        return false;
    }
    doc = Doc{};
    doc.more = t;
    doc.more_n = n;
    if (!open_doc(src, doc)) {
        free(t);
        doc.more = nullptr;
        doc.more_n = 0;
        return false;
    }
    *more = t;
    return true;
}

namespace {

bool open_doc(dax::ByteSource& src, Doc& doc)
{
    const uint32_t size = src.size();
    uint8_t head[8];
    if (src.read_at(0, head, 5) != 5 || memcmp(head, "%PDF-", 5) != 0) return false;
    // "startxref <n>" near the end
    char tail[1025];
    const uint32_t from = size > sizeof tail - 1 ? size - static_cast<uint32_t>(sizeof tail - 1) : 0;
    const size_t n = src.read_at(from, reinterpret_cast<uint8_t*>(tail), size - from);
    tail[n < sizeof tail ? n : sizeof tail - 1] = 0;                // (strtol stops at the end)
    long xref = -1;
    for (size_t i = n >= 9 ? n - 9 : 0; i-- > 0;) {
        if (memcmp(tail + i, "startxref", 9) == 0) {
            xref = strtol(tail + i + 9, nullptr, 10);
            break;
        }
    }
    if (xref <= 0 || static_cast<uint32_t>(xref) >= size) return false;
    Obj* o = new (std::nothrow) Obj;
    if (!o) return false;
    uint32_t at = static_cast<uint32_t>(xref), prev = 0;
    bool ok = false;
    for (int k = 0; k < 16 && at; ++k) {
        if (!read_xref(src, at, doc, *o, &prev)) break;
        ok = true;
        at = prev;
    }
    delete o;
    return ok && doc.root > 0;
}

// (`budget`: objects that may still be loaded - a damaged tree that refers
// back to itself stops)
void visit(dax::ByteSource& src, const Doc& doc, int num, Obj& o, int* out, int max, int* n, int depth, int* budget)
{
    if (depth > 12 || *n >= max || *budget <= 0) return;
    --*budget;
    if (!load(src, doc, num, o)) return;
    const int type = get(o, o.root, "Type");
    if (name_is(o, type, "Page")) {
        out[(*n)++] = num;
        return;
    }
    const int kids = get(o, o.root, "Kids");
    if (kids < 0 || o.node[kids].t != T::Array) return;
    int list[64];
    int count = 0;
    for (int k = o.node[kids].first; k >= 0 && count < 64; k = o.node[k].next)
        if (o.node[k].t == T::Ref) list[count++] = o.node[k].v;
    for (int i = 0; i < count; ++i) visit(src, doc, list[i], o, out, max, n, depth + 1, budget);
}

} // namespace

int pages(dax::ByteSource& src, const Doc& doc, int* page_obj, int max)
{
    Obj* o = new (std::nothrow) Obj;
    if (!o) return 0;
    int n = 0, budget = max * 2 + 64;
    if (load(src, doc, doc.root, *o)) {
        const int p = get(*o, o->root, "Pages");
        if (p >= 0 && o->node[p].t == T::Ref) visit(src, doc, o->node[p].v, *o, page_obj, max, &n, 0, &budget);
    }
    delete o;
    return n;
}

bool page_image(dax::ByteSource& src, const Doc& doc, int page_obj, Image& out, int index)
{
    out.images = 0;
    Obj* a = new (std::nothrow) Obj;
    Obj* b = new (std::nothrow) Obj;
    bool ok = false;
    out.no_memory = !a || !b;
    if (a && b && load(src, doc, page_obj, *a)) {
        // /Resources here or inherited from a parent
        int res = get(*a, a->root, "Resources");
        for (int up = 0; res < 0 && up < 8; ++up) {
            const int parent = get(*a, a->root, "Parent");
            if (parent < 0 || a->node[parent].t != T::Ref || !load(src, doc, a->node[parent].v, *a)) break;
            res = get(*a, a->root, "Resources");
        }
        const Obj* ro = nullptr;
        int rn = -1;
        if (res >= 0 && deref(src, doc, *a, res, *b, &ro, &rn)) {
            // b may now hold the resources; copy what's needed before reusing
            int xo = get(*ro, rn, "XObject");
            Obj* holder = (ro == b) ? b : a;
            const Obj* xo_o = nullptr;
            int xo_n = -1;
            Obj* spare = (holder == a) ? b : a;
            if (xo >= 0 && deref(src, doc, *holder, xo, *spare, &xo_o, &xo_n) && xo_n >= 0 &&
                xo_o->node[xo_n].t == T::Dict) {
                // (the index-th of the dictionary's values, in the file's
                // order - the Treasures journal: several pictures a page)
                int img = -1;
                for (int k = xo_o->node[xo_n].first; k >= 0;) {
                    const int v = xo_o->node[k].next;
                    if (v < 0) break;
                    if (xo_o->node[v].t == T::Ref) {
                        if (out.images == index) img = xo_o->node[v].v;
                        ++out.images;
                    }
                    k = xo_o->node[v].next;
                }
                if (img > 0) {
                    if (load(src, doc, img, *a) && a->stream_at) {
                        const int st = get(*a, a->root, "Subtype");
                        const int w = get(*a, a->root, "Width");
                        const int h = get(*a, a->root, "Height");
                        const int f = get(*a, a->root, "Filter");
                        int len = get(*a, a->root, "Length");
                        int32_t length = -1;
                        if (len >= 0 && a->node[len].t == T::Num) length = a->node[len].v;
                        bool dct = name_is(*a, f, "DCTDecode");
                        if (f >= 0 && a->node[f].t == T::Array)
                            for (int k = a->node[f].first; k >= 0; k = a->node[k].next) {
                                if (name_is(*a, k, "FlateDecode") && !dct) out.flate = true;
                                dct = dct || name_is(*a, k, "DCTDecode");
                            }
                        if (!dct) out.flate = false;
                        const int bp = get(*a, a->root, "BitsPerComponent");
                        out.bpc = bp >= 0 && a->node[bp].t == T::Num ? a->node[bp].v : 8;
                        const int dc = get(*a, a->root, "Decode");
                        out.invert = dc >= 0 && a->node[dc].t == T::Array && a->node[dc].first >= 0 &&
                                     a->node[a->node[dc].first].t == T::Num && a->node[a->node[dc].first].v == 1;
                        // (a one-ink colour space - /Separation, /DeviceN [/Black]: a sample is how much ink, 0 the
                        // paper; Steam Gateway's cluebook - its maps came out white on black)
                        const int cs = get(*a, a->root, "ColorSpace");
                        if (cs >= 0) {
                            const Obj* co = a;
                            int cn = cs;
                            if (a->node[cs].t == T::Ref && load(src, doc, a->node[cs].v, *b)) {
                                co = b;
                                cn = b->root;
                            }
                            if (cn >= 0 && co->node[cn].t == T::Array && co->node[cn].first >= 0)
                                out.ink = name_is(*co, co->node[cn].first, "Separation") ||
                                          name_is(*co, co->node[cn].first, "DeviceN");
                        }
                        out.width = w >= 0 ? a->node[w].v : 0;
                        out.height = h >= 0 ? a->node[h].v : 0;
                        out.jpeg = dct;
                        out.data_at = a->stream_at;
                        if (len >= 0 && a->node[len].t == T::Ref && load(src, doc, a->node[len].v, *b) &&
                            b->node[b->root].t == T::Num)
                            length = b->node[b->root].v;
                        ok = name_is(*a, st, "Image") && length > 0 && out.data_at + static_cast<uint32_t>(length) <= src.size();
                        out.data_len = ok ? static_cast<uint32_t>(length) : 0;
                    }
                }
            }
        }
    }
    delete a;
    delete b;
    return ok;
}

namespace {

constexpr size_t kContentCap = 8192;

} // namespace

int page_pictures(dax::ByteSource& src, const Doc& doc, int page_obj, Picture* out, int max)
{
    Obj* a = new (std::nothrow) Obj;
    Obj* b = new (std::nothrow) Obj;
    char* text = static_cast<char*>(malloc(kContentCap));
    uint8_t* window = static_cast<uint8_t*>(malloc(inflate::kWindow));
    // (each picture's name in the /XObject dictionary - a span of b's buffer copied out)
    char names[kMaxPictures][24] = {};
    int refs[kMaxPictures] = {}, n = 0;
    int contents = 0;
    if (a && b && text && window && load(src, doc, page_obj, *a)) {
        const int c = get(*a, a->root, "Contents");
        if (c >= 0 && a->node[c].t == T::Ref) contents = a->node[c].v;
        int res = get(*a, a->root, "Resources");
        for (int up = 0; res < 0 && up < 8; ++up) {
            const int parent = get(*a, a->root, "Parent");
            if (parent < 0 || a->node[parent].t != T::Ref || !load(src, doc, a->node[parent].v, *a)) break;
            res = get(*a, a->root, "Resources");
        }
        const Obj* ro = nullptr;
        int rn = -1;
        if (res >= 0 && deref(src, doc, *a, res, *b, &ro, &rn)) {
            const int xo = get(*ro, rn, "XObject");
            Obj* holder = (ro == b) ? b : a;
            Obj* spare = (holder == a) ? b : a;
            const Obj* xo_o = nullptr;
            int xo_n = -1;
            if (xo >= 0 && deref(src, doc, *holder, xo, *spare, &xo_o, &xo_n) && xo_n >= 0 &&
                xo_o->node[xo_n].t == T::Dict) {
                for (int k = xo_o->node[xo_n].first; k >= 0 && n < kMaxPictures;) {
                    const int v = xo_o->node[k].next;
                    if (v < 0) break;
                    if (xo_o->node[v].t == T::Ref) {
                        const Node& nm = xo_o->node[k];
                        const size_t len = nm.n < sizeof names[0] - 1 ? nm.n : sizeof names[0] - 1;
                        memcpy(names[n], xo_o->buf + nm.s, len);
                        names[n][len] = 0;
                        refs[n++] = xo_o->node[v].v;
                    }
                    k = xo_o->node[v].next;
                }
            }
        }
    }
    int got = 0;
    for (int i = 0; i < n && got < max; ++i) {
        if (!load(src, doc, refs[i], *a)) continue;
        const int st = get(*a, a->root, "Subtype"), w = get(*a, a->root, "Width"), h = get(*a, a->root, "Height");
        if (!name_is(*a, st, "Image") || w < 0 || h < 0) continue;
        Picture& p = out[got++];
        p = Picture{};
        p.index = i;                    // (page_image counts every reference)
        p.width = a->node[w].v;
        p.height = a->node[h].v;
    }
    // Where the content stream puts them: "a b c d e f cm /Name Do"
    size_t len = 0;
    if (got && contents && load(src, doc, contents, *a) && a->stream_at) {
        int32_t length = -1;
        const int ln = get(*a, a->root, "Length");
        if (ln >= 0 && a->node[ln].t == T::Num) length = a->node[ln].v;
        const bool flate = name_is(*a, get(*a, a->root, "Filter"), "FlateDecode");
        const uint32_t from = a->stream_at;
        if (ln >= 0 && a->node[ln].t == T::Ref && load(src, doc, a->node[ln].v, *b) && b->node[b->root].t == T::Num)
            length = b->node[b->root].v;
        if (length > 0 && from + static_cast<uint32_t>(length) <= src.size()) {
            if (flate) {
                StreamIn in(src, from + 2, from + static_cast<uint32_t>(length));     // (past the zlib header)
                BufOut o(text, kContentCap);
                inflate::raw(in, o, window);
                len = o.n;
            } else {
                len = src.read_at(from, reinterpret_cast<uint8_t*>(text), static_cast<size_t>(length) < kContentCap ? static_cast<size_t>(length) : kContentCap);
            }
        }
    }
    double nums[6] = {};
    int nn = 0;
    double e = 0;
    for (size_t i = 0; i < len;) {
        const char ch = text[i];
        if (is_ws(ch)) {
            ++i;
            continue;
        }
        const size_t s = i;
        if (ch == '/') ++i;
        while (i < len && !is_ws(text[i]) && (i == s || !is_delim(text[i]))) ++i;
        if (i == s) ++i;
        const size_t tl = i - s;
        if ((text[s] >= '0' && text[s] <= '9') || text[s] == '-' || text[s] == '.') {
            for (int k = 0; k < 5; ++k) nums[k] = nums[k + 1];
            char num[24];
            const size_t k = tl < sizeof num - 1 ? tl : sizeof num - 1;
            memcpy(num, text + s, k);
            num[k] = 0;
            nums[5] = strtod(num, nullptr);
            ++nn;
        } else if (tl == 2 && text[s] == 'c' && text[s + 1] == 'm' && nn >= 6) {
            e = nums[4];
        } else if (text[s] == '/') {
            // "/Name Do": that picture's place
            size_t j = i;
            while (j < len && is_ws(text[j])) ++j;
            if (j + 1 < len && text[j] == 'D' && text[j + 1] == 'o')
                for (int k = 0; k < got; ++k)
                    if (strlen(names[out[k].index]) == tl - 1 && memcmp(names[out[k].index], text + s + 1, tl - 1) == 0)
                        out[k].x = static_cast<int>(e);
        }
    }
    // Left to right (the dictionary's order for equal places)
    for (int i = 1; i < got; ++i)
        for (int k = i; k > 0 && out[k - 1].x > out[k].x; --k) {
            const Picture t = out[k - 1];
            out[k - 1] = out[k];
            out[k] = t;
        }
    free(window);
    free(text);
    delete a;
    delete b;
    return got;
}


JpegData::~JpegData()
{
    delete mem;
    free(buf);
}

namespace {
struct JIn : inflate::Input {
    dax::ByteSource& src;
    uint32_t at, end;
    uint8_t buf[512];
    uint32_t b0 = 0, b1 = 0;
    JIn(dax::ByteSource& s, uint32_t a, uint32_t e) : src(s), at(a), end(e) {}
    int byte() override
    {
        if (b0 == b1) {
            if (at >= end) return -1;
            const uint32_t k = end - at < sizeof buf ? end - at : static_cast<uint32_t>(sizeof buf);
            b1 = static_cast<uint32_t>(src.read_at(at, buf, k));
            b0 = 0;
            at += k;
            if (!b1) return -1;
        }
        return buf[b0++];
    }
};
struct JOut : inflate::Output {
    uint8_t* p = nullptr;
    uint32_t n = 0, cap = 0;
    bool failed = false;
    bool put(uint8_t b) override
    {
        if (n == cap) {
            const uint32_t nc = cap ? cap * 2 : 256 * 1024;
            if (nc > 64u * 1024 * 1024) {
                failed = true;
                return false;
            }
            uint8_t* q = static_cast<uint8_t*>(realloc(p, nc));
            if (!q) {
                failed = true;
                return false;
            }
            p = q;
            cap = nc;
        }
        p[n++] = b;
        return true;
    }
};
}  // namespace

bool jpeg_data(dax::ByteSource& src, const Image& img, JpegData& out)
{
    if (!img.jpeg) return false;
    if (!img.flate) {
        out.src = &src;
        out.at = img.data_at;
        out.len = img.data_len;
        return true;
    }
    uint8_t* window = static_cast<uint8_t*>(malloc(inflate::kWindow));
    if (!window || img.data_len < 2) {
        free(window);
        return false;
    }
    JIn in(src, img.data_at + 2, img.data_at + img.data_len);      // (past the zlib header)
    JOut o;
    inflate::raw(in, o, window);
    free(window);
    if (o.failed || o.n < 4 || o.p[0] != 0xFF || o.p[1] != 0xD8) {
        free(o.p);
        return false;
    }
    out.buf = o.p;
    out.mem = new (std::nothrow) dax::MemorySource(o.p, o.n);
    if (!out.mem) return false;
    out.src = out.mem;
    out.at = 0;
    out.len = o.n;
    return true;
}

} // namespace pdf
