// A mutation fuzzer for the decoders that read the player's files (code review, 2026-12-01): a seed file's bytes
// changed a few at a time, each copy run through the decoder under ASan / UBSan. A crash or a sanitizer report is a
// bug (the engine must refuse a damaged file, never run off its buffers); a refused file is fine.
//
//   fuzz_decoders <kind> <seed file> <iterations> [first seed]
//   kinds: pdf (open, pages, pictures), book (the PDF's text - journal::make_book), png (an .ico / .dll's icon),
//          jthumb (a progressive JPEG at a quarter), jpeg (TJpgDec through engine/jpeg), dax (index + every
//          block's picture header and frames), hlib (a .TLB / .GLB: every entry as a part / colours / map),
//          cluebook (cluebook::make as each game's book - its maps' pictures cut, names and keys read)
// Build: tools/devkit/fuzz/build.sh. Seeds are the player's files: scratch only.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "engine/cluebook.h"
#include "engine/dax.h"
#include "engine/geo.h"
#include "engine/hlib.h"
#include "engine/icon.h"
#include "engine/journal.h"
#include "engine/jpeg.h"
#include "engine/jpeg_thumb.h"
#include "engine/pdf.h"
#include "engine/picture.h"
#include "engine/png.h"

namespace {
uint32_t rng_state = 1;
uint32_t rnd()
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
struct Null : journal::Output {
    bool write_at(uint32_t, const uint8_t*, size_t) override { return true; }
};
bool png_row(int, const uint8_t*, void*) { return true; }
void icon_row(int, const uint8_t*, int, void*) {}
bool jt_row(int, const uint8_t*, int, void*) { return true; }
int jp_want(int, int, int, int, void*) { return 1; }
bool jp_block(int, int, int, int, const uint8_t*, void*) { return true; }

void run(const char* kind, std::vector<uint8_t>& d)
{
    dax::MemorySource src(d.data(), static_cast<uint32_t>(d.size()));
    if (!strcmp(kind, "pdf")) {
        static pdf::Doc doc;
        doc = pdf::Doc{};
        uint32_t* more = nullptr;
        if (pdf::open_large(src, doc, &more)) {
            static int pages[pdf::kMaxPages];
            const int n = pdf::pages(src, doc, pages, pdf::kMaxPages);
            for (int i = 0; i < n && i < 12; ++i) {
                pdf::Image img;
                pdf::page_image(src, doc, pages[i], img);
                pdf::Picture pics[pdf::kMaxPictures];
                const int k = pdf::page_pictures(src, doc, pages[i], pics, pdf::kMaxPictures);
                for (int j = 0; j < k; ++j) pdf::page_image(src, doc, pages[i], img, pics[j].index);
            }
        }
        free(more);
    } else if (!strcmp(kind, "book")) {
        Null a, b;
        static journal::Section sec[journal::kMaxSections];
        journal::BookInfo info;
        journal::make_book(src, a, b, sec, journal::kMaxSections, info, nullptr, nullptr);
    } else if (!strcmp(kind, "png")) {
        icon::Found f;
        static uint8_t window[32768];
        if (icon::find(src, f)) icon::render(src, f, 154, 154, window, icon_row, nullptr);
        png::Info pi;
        if (png::probe(src, 0, static_cast<uint32_t>(d.size()), pi))
            png::decode(src, 0, static_cast<uint32_t>(d.size()), window, png_row, nullptr);
    } else if (!strcmp(kind, "jthumb")) {
        jthumb::Info info;
        if (jthumb::probe(src, info)) jthumb::decode(src, jt_row, nullptr, &info);
    } else if (!strcmp(kind, "jpeg")) {
        static uint8_t pool[jpeg::kPoolSize];
        jpeg::Info info;
        if (jpeg::probe(src, 0, static_cast<uint32_t>(d.size()), pool, info))
            jpeg::decode(src, 0, static_cast<uint32_t>(d.size()), pool, jp_want, jp_block, nullptr, &info);
    } else if (!strcmp(kind, "dax")) {
        static dax::Index idx;
        if (dax::read_index(src, idx) != dax::Status::Ok) return;
        static pic::Canvas canvas;
        for (int i = 0; i < idx.count; ++i) {
            const dax::Entry& e = idx.entries[i];
            {
                dax::RleReader r(src, idx, e);
                uint8_t hdr[pic::kHeaderSize];
                pic::Header h;
                if (r.read(hdr, sizeof hdr) == sizeof hdr && pic::parse_header(hdr, e.raw_size, h))
                    for (int f = 0; f < h.frames && f < 4; ++f) {
                        dax::RleReader r2(src, idx, e);
                        r2.skip(pic::kHeaderSize);
                        pic::draw(r2, h, f, canvas, 0, 0);
                    }
            }
            pic::draw_vga_block(src, idx, e, 0, canvas, 0, 0);
            geo::Map m;
            geo::load(src, idx, e.id, m);
            geo::release(m);
        }
    } else if (!strcmp(kind, "cluebook")) {
        struct Quiet : cluebook::Sink {
            bool picture(const cluebook::Map&, int, int, int, const uint8_t*) override { return true; }
            void name(const cluebook::Map&, const char*) override {}
        } sink;
        for (int g = 1; g <= 9; ++g) cluebook::make(src, static_cast<games::Game>(g), sink);
    } else if (!strcmp(kind, "hlib")) {
        hlib::Library lib;
        if (hlib::open(src, 0, static_cast<uint32_t>(d.size()), lib) != hlib::Status::Ok) return;
        static uint8_t px[4 * hlib::kMaxWidth + 64], seen[4 * hlib::kMaxWidth + 64];
        hlib::dir_count(src, lib);
        for (int i = 0; i < lib.count && i < 400; ++i) {
            uint32_t pos, len;
            if (!hlib::entry(src, lib, i, pos, len)) continue;
            hlib::Part p;
            if (hlib::read_part(src, pos, len, p) && p.drawable()) {
                hlib::Pixels pix(src, p);
                for (int r = 0; r < p.height && pix.row(px, seen); ++r) {}
            }
            hlib::Colours c;
            if (hlib::read_colours(src, pos, len, c)) {
                uint8_t ega[256], rgb[3];
                hlib::ega_table(src, c, ega, 256);
                for (int k = 0; k < c.rgb_count(); ++k) hlib::colour_rgb(src, c, k, rgb);
            }
            geo::Map m;
            geo::load_hlib(src, pos, len, m);
            geo::release(m);
        }
    }
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 4) {
        fprintf(stderr, "fuzz_decoders <kind> <seed file> <iterations> [first seed]\n");
        return 2;
    }
    FILE* f = fopen(argv[2], "rb");
    if (!f) return 2;
    std::vector<uint8_t> seed;
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) seed.insert(seed.end(), buf, buf + n);
    fclose(f);
    const int iters = atoi(argv[3]);
    const uint32_t first = argc > 4 ? static_cast<uint32_t>(strtoul(argv[4], nullptr, 0)) : 1;
    std::vector<uint8_t> d = seed;
    run(argv[1], d);                                   // the seed itself must decode without a report
    for (int it = 0; it < iters; ++it) {
        rng_state = (first + static_cast<uint32_t>(it)) * 2654435761u | 1;
        d = seed;
        const int changes = 1 + static_cast<int>(rnd() % 6);
        for (int c = 0; c < changes; ++c) {
            // (headers and trailers hold the structure: half the changes in the first / last 2 KB)
            const uint32_t zone = rnd() % 4;
            const size_t span = d.size() < 2048 ? d.size() : 2048;
            size_t at = zone == 0 ? rnd() % span : zone == 1 ? d.size() - 1 - rnd() % span : rnd() % d.size();
            switch (rnd() % 5) {
            case 0: d[at] = static_cast<uint8_t>(rnd()); break;
            case 1: d[at] ^= static_cast<uint8_t>(1u << (rnd() % 8)); break;
            case 2: d[at] = 0xFF; break;
            case 3: d[at] = 0; break;
            default:                                   // a run of one value
                for (size_t k = 0; k < 4 && at + k < d.size(); ++k) d[at + k] = static_cast<uint8_t>(rnd() % 2 ? 0xFF : 0x80);
                break;
            }
        }
        if (rnd() % 16 == 0 && d.size() > 64) d.resize(d.size() - 1 - rnd() % (d.size() / 2));     // cut short
        fprintf(stderr, "\r%s seed %u", argv[1], first + static_cast<uint32_t>(it));
        run(argv[1], d);
    }
    fprintf(stderr, "\n%s: %d mutated copies decoded without a sanitizer report\n", argv[1], iters);
    return 0;
}
