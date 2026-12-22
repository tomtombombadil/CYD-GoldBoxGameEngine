// Host tests for the engine's file-format code (no game files needed: the
// tests build their own DAX files).
// CI builds it with g++ -std=c++17 -Wall -Werror -fsanitize=address,undefined
// -Isrc tools/host_tests/test_dax.cpp src/engine/*.cpp (see build.yml).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <tuple>
#include <vector>

#include "engine/bundle.h"
#include "engine/classes.h"
#include "engine/create.h"
#include "engine/dax.h"
#include "engine/ecl.h"
#include "engine/ecl_vm.h"
#include "engine/exepack.h"
#include "engine/geo.h"
#include "engine/icon.h"
#include "engine/icon_looks.h"
#include "engine/gbc_icons.h"
#include "engine/inflate.h"
#include "engine/journal.h"
#include "engine/journal_fixes.h"
#include "engine/jpeg.h"
#include "engine/pdf.h"
#include "engine/pdf_text.h"
#include "engine/resample.h"
#include "jpeg_vectors.h"
#include "thumb_vectors.h"
#include "engine/jpeg_thumb.h"
#include "engine/png.h"
#include "inflate_vectors.h"
#include "engine/layout.h"
#include "engine/levelbook.h"
#include "engine/log_pack.h"
#include "engine/items.h"
#include "engine/magic.h"
#include "engine/party.h"
#include "engine/rules.h"
#include "engine/savegame.h"
#include "engine/printcalls.h"
#include "engine/profile.h"
#include "engine/text.h"
#include "engine/view3d.h"
#include "engine/font.h"
#include "engine/games.h"
#include "engine/lightning.h"
#include "engine/picture.h"
#include "engine/spells.h"
#include "engine/combat.h"
#include "engine/overland.h"
#include "engine/quickacts.h"
#include "engine/vace.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

using Bytes = std::vector<uint8_t>;

static void put16(Bytes& b, uint32_t v) { b.push_back(v & 0xFF); b.push_back((v >> 8) & 0xFF); }
static void put32(Bytes& b, uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }

// Builds a DAX file holding the given raw blocks (compressed with dax::compress).
static Bytes make_dax(const std::vector<std::pair<uint8_t, Bytes>>& blocks)
{
    Bytes index, data;
    for (const auto& [id, raw] : blocks) {
        Bytes comp(raw.size() + raw.size() / 128 + 2);
        const size_t n = dax::compress(raw.data(), raw.size(), comp.data());
        comp.resize(n);
        index.push_back(id);
        put32(index, static_cast<uint32_t>(data.size()));
        put16(index, static_cast<uint32_t>(raw.size()));
        put16(index, static_cast<uint32_t>(comp.size()));
        data.insert(data.end(), comp.begin(), comp.end());
    }
    Bytes file;
    put16(file, static_cast<uint32_t>(index.size()));
    file.insert(file.end(), index.begin(), index.end());
    file.insert(file.end(), data.begin(), data.end());
    return file;
}

static void test_rle_known_bytes()
{
    // Hand-made stream: literal "AB", run of 4 x 'C', literal "D"
    const uint8_t comp[] = {0x01, 'A', 'B', 0xFC, 'C', 0x00, 'D'};
    Bytes file;
    put16(file, 9);
    file.push_back(7);                 // id
    put32(file, 0);
    put16(file, 7);                    // raw
    put16(file, sizeof comp);          // comp
    file.insert(file.end(), comp, comp + sizeof comp);

    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    CHECK(idx.count == 1);
    const dax::Entry* e = idx.find(7);
    CHECK(e != nullptr);
    if (!e) return;
    uint8_t out[8] = {};
    CHECK(dax::load_block(src, idx, *e, out) == 7);
    CHECK(memcmp(out, "ABCCCCD", 7) == 0);
}

static void test_round_trip()
{
    std::mt19937 rng(1234);
    std::vector<std::pair<uint8_t, Bytes>> blocks;
    for (int b = 0; b < 40; ++b) {
        Bytes raw(rng() % 3000 + 1);
        // Mix of runs and noise, like real picture data
        for (size_t i = 0; i < raw.size();) {
            if (rng() % 2) {
                const size_t run = rng() % 200 + 1;
                const uint8_t v = static_cast<uint8_t>(rng());
                for (size_t k = 0; k < run && i < raw.size(); ++k) raw[i++] = v;
            } else {
                raw[i++] = static_cast<uint8_t>(rng());
            }
        }
        blocks.push_back({static_cast<uint8_t>(b * 3 + 1), raw});
    }
    const Bytes file = make_dax(blocks);
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    CHECK(idx.count == 40);
    for (const auto& [id, raw] : blocks) {
        const dax::Entry* e = idx.find(id);
        CHECK(e != nullptr);
        if (!e) continue;
        CHECK(e->raw_size == raw.size());
        Bytes out(raw.size());
        CHECK(dax::load_block(src, idx, *e, out.data()) == raw.size());
        CHECK(out == raw);
        // Streaming with skips gives the same bytes
        dax::RleReader r(src, idx, *e);
        const size_t half = raw.size() / 2;
        CHECK(r.skip(half) == half);
        for (size_t i = half; i < raw.size(); ++i) CHECK(r.next() == raw[i]);
        CHECK(r.next() == -1);
        CHECK(!r.error());
    }
    CHECK(idx.find(2) == nullptr);
}

static void test_bad_files()
{
    static dax::Index idx;
    const uint8_t tiny[] = {0x05};
    dax::MemorySource s1(tiny, sizeof tiny);
    CHECK(dax::read_index(s1, idx) == dax::Status::ReadError);

    const uint8_t not9[] = {0x05, 0x00, 1, 2, 3, 4, 5};
    dax::MemorySource s2(not9, sizeof not9);
    CHECK(dax::read_index(s2, idx) == dax::Status::BadIndex);

    // Index claims a block past the end of the file
    Bytes f;
    put16(f, 9);
    f.push_back(1);
    put32(f, 0);
    put16(f, 100);
    put16(f, 50);
    f.resize(f.size() + 10);
    dax::MemorySource s3(f.data(), static_cast<uint32_t>(f.size()));
    CHECK(dax::read_index(s3, idx) == dax::Status::BlockOutside);

    // A block whose compressed data ends early: decoding stops, no overrun
    const uint8_t comp[] = {0x7F, 'x'};   // promises 128 literal bytes, has 1
    Bytes g;
    put16(g, 9);
    g.push_back(1);
    put32(g, 0);
    put16(g, 128);
    put16(g, sizeof comp);
    g.insert(g.end(), comp, comp + sizeof comp);
    dax::MemorySource s4(g.data(), static_cast<uint32_t>(g.size()));
    CHECK(dax::read_index(s4, idx) == dax::Status::Ok);
    uint8_t out[128];
    CHECK(dax::load_block(s4, idx, idx.entries[0], out) == 1);

    // Output never goes past raw_size even if the data says more
    const uint8_t comp2[] = {0x83, 'z'};  // run of 125 into a 10-byte block
    Bytes h;
    put16(h, 9);
    h.push_back(1);
    put32(h, 0);
    put16(h, 10);
    put16(h, sizeof comp2);
    h.insert(h.end(), comp2, comp2 + sizeof comp2);
    dax::MemorySource s5(h.data(), static_cast<uint32_t>(h.size()));
    CHECK(dax::read_index(s5, idx) == dax::Status::Ok);
    uint8_t out2[11] = {};
    CHECK(dax::load_block(s5, idx, idx.entries[0], out2) == 10);
    CHECK(out2[10] == 0);
}

static Bytes make_picture(int height, int cols, int frames, int x, int y)
{
    Bytes raw;
    put16(raw, height);
    put16(raw, cols);
    put16(raw, x);
    put16(raw, y);
    raw.push_back(static_cast<uint8_t>(frames));
    for (int i = 0; i < 8; ++i) raw.push_back(0);
    for (int f = 0; f < frames; ++f)
        for (int r = 0; r < height; ++r)
            for (int c = 0; c < cols * 4; ++c) {
                // pixel colour = (frame + row + column) % 16
                const int p0 = (f + r + c * 2) % 16, p1 = (f + r + c * 2 + 1) % 16;
                raw.push_back(static_cast<uint8_t>(p0 << 4 | p1));
            }
    return raw;
}

static void test_picture()
{
    const Bytes raw = make_picture(10, 3, 2, 1, 2);
    const Bytes file = make_dax({{5, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    const dax::Entry& e = idx.entries[0];

    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    for (int frame = 0; frame < 2; ++frame) {
        c.clear(pic::kTransparent);
        dax::RleReader r(src, idx, e);
        uint8_t hdr[pic::kHeaderSize];
        CHECK(r.read(hdr, sizeof hdr) == sizeof hdr);
        pic::Header h;
        uint32_t extra = 99;
        CHECK(pic::parse_header(hdr, e.raw_size, h, &extra));
        CHECK(extra == 0);
        CHECK(h.height == 10 && h.width_px() == 24 && h.frames == 2 && h.x_cell == 1 && h.y_cell == 2);
        CHECK(pic::draw(r, h, frame, c, 100, 50));
        bool ok = true;
        for (int row = 0; row < 10; ++row)
            for (int col = 0; col < 24; ++col)
                if (px[(50 + row) * pic::kScreenW + 100 + col] != (frame + row + col) % 16) ok = false;
        CHECK(ok);
        CHECK(px[49 * pic::kScreenW + 100] == pic::kTransparent);
        CHECK(px[50 * pic::kScreenW + 124] == pic::kTransparent);
    }

    // Clipping at every edge, and a mask colour
    c.clear(pic::kTransparent);
    {
        dax::RleReader r(src, idx, e);
        uint8_t hdr[pic::kHeaderSize];
        r.read(hdr, sizeof hdr);
        pic::Header h;
        CHECK(pic::parse_header(hdr, e.raw_size, h));
        CHECK(pic::draw(r, h, 0, c, -5, -3, 0));
        CHECK(px[0] == (3 + 5) % 16);
        // colour 0 (row 3, col 13 -> (3+13)%16 = 0) masked out: row 0 col 8 here
        CHECK(px[8] == pic::kTransparent);
    }
    c.clear(pic::kTransparent);
    {
        dax::RleReader r(src, idx, e);
        uint8_t hdr[pic::kHeaderSize];
        r.read(hdr, sizeof hdr);
        pic::Header h;
        pic::parse_header(hdr, e.raw_size, h);
        CHECK(pic::draw(r, h, 1, c, 310, 195));
        CHECK(px[199 * pic::kScreenW + 319] == (1 + 4 + 9) % 16);
    }

    // Headers that can't be pictures
    pic::Header h;
    Bytes bad = make_picture(10, 3, 2, 0, 0);
    CHECK(!pic::parse_header(bad.data(), static_cast<uint32_t>(bad.size() - 1), h));  // data short
    bad[8] = 0;
    CHECK(!pic::parse_header(bad.data(), static_cast<uint32_t>(bad.size()), h));      // no frames
    Bytes wide = make_picture(1, 41, 1, 0, 0);
    CHECK(!pic::parse_header(wide.data(), static_cast<uint32_t>(wide.size()), h));    // wider than the screen
}

// Gateway to the Savage Frontier's pictures: five bit planes a row, a
// 32-entry colour map (picture.h)
static int sf_value(int f, int r, int x) { return (f * 5 + r * 3 + x) % 32; }
static uint8_t sf_map_of(int v) { return static_cast<uint8_t>((v * 7 + 3) % 16); }
// (13, the see-through value, is drawn as 13 whatever the map says)
static uint8_t sf_mapped(int v) { return v == 13 ? 13 : sf_map_of(v); }
static void sf_planes(Bytes& raw, int f, int height, int cols, int xor_with = -1)
{
    for (int r = 0; r < height; ++r)
        for (int p = 0; p < 5; ++p)
            for (int c = 0; c < cols; ++c) {
                uint8_t b = 0;
                for (int k = 0; k < 8; ++k) {
                    int v = sf_value(f, r, c * 8 + k);
                    if (xor_with >= 0) v ^= sf_value(xor_with, r, c * 8 + k);
                    if ((v >> p) & 1) b = static_cast<uint8_t>(b | (0x80 >> k));
                }
                raw.push_back(b);
            }
}
static void sf_header(Bytes& raw, int height, int cols, int frames, uint8_t flags)
{
    put16(raw, height);
    put16(raw, cols);
    put16(raw, 0);
    put16(raw, 0);
    raw.push_back(static_cast<uint8_t>(frames));
    raw.push_back(flags);
    if (flags & 1) for (int i = 0; i < 8; ++i) raw.push_back(0xAA);
    if (flags & 2)
        for (int v = 0; v < 32; v += 2) raw.push_back(static_cast<uint8_t>(sf_map_of(v) | sf_map_of(v + 1) << 4));
    if (flags & 8) for (int i = 0; i < 24; ++i) raw.push_back(0x55);
}

static void test_sf_picture()
{
    pic::sf_map_reset();
    Bytes a, b;
    sf_header(a, 3, 2, 2, 0x0F);          // every part, the map
    sf_planes(a, 0, 3, 2);
    sf_planes(a, 1, 3, 2);
    sf_header(b, 3, 2, 1, 0x0C);          // no map: the last one read
    sf_planes(b, 0, 3, 2);
    const Bytes file = make_dax({{1, a}, {2, b}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    for (int blk = 0; blk < 2; ++blk)
        for (int frame = 0; frame < 2 - blk; ++frame) {
            const dax::Entry& e = idx.entries[blk];
            dax::RleReader r(src, idx, e);
            uint8_t hdr[pic::kHeaderSize];
            CHECK(r.read(hdr, sizeof hdr) == sizeof hdr);
            pic::Header h;
            CHECK(pic::parse_header(hdr, e.raw_size, h));
            CHECK(h.sf && h.height == 3 && h.width_px() == 16 && h.frame_bytes() == 24 && h.stored_bytes() == 30);
            c.clear(pic::kTransparent);
            CHECK(pic::draw(r, h, frame, c, 10, 20));
            bool ok = true;
            for (int row = 0; row < 3; ++row)
                for (int x = 0; x < 16; ++x)
                    if (px[(20 + row) * pic::kScreenW + 10 + x] != sf_mapped(sf_value(frame, row, x))) ok = false;
            CHECK(ok);
            // read_frame: the same as packed nibbles
            dax::RleReader r2(src, idx, e);
            r2.skip(pic::kHeaderSize);
            uint8_t buf[24];
            CHECK(pic::read_frame(r2, h, frame, buf));
            CHECK((buf[0] >> 4) == sf_mapped(sf_value(frame, 0, 0)) && (buf[23] & 15) == sf_mapped(sf_value(frame, 2, 15)));
        }
    // A 4-bit picture isn't taken for one, nor the other way round
    pic::Header h;
    Bytes classic = make_picture(3, 2, 1, 0, 0);
    CHECK(pic::parse_header(classic.data(), static_cast<uint32_t>(classic.size()), h) && !h.sf);
    CHECK(!pic::parse_header(a.data(), static_cast<uint32_t>(a.size() - 1), h));
    pic::sf_map_reset();
    CHECK(pic::sf_map()[0] == 0x10 && pic::sf_map()[8] == 0);

    // An animation: 2 frames, the second XORed with the first, no map of its own
    Bytes an;
    an.push_back(2);
    put32(an, 7);
    sf_header(an, 3, 2, 1, 0x0E);
    sf_planes(an, 0, 3, 2);
    put32(an, 9);
    sf_header(an, 3, 2, 1, 0x04);
    sf_planes(an, 1, 3, 2, 0);
    const Bytes af = make_dax({{3, an}});
    dax::MemorySource asrc(af.data(), static_cast<uint32_t>(af.size()));
    static dax::Index aidx;
    CHECK(dax::read_index(asrc, aidx) == dax::Status::Ok);
    static pic::Anim anim;
    {
        dax::RleReader r(asrc, aidx, aidx.entries[0]);
        CHECK(pic::parse_anim(r, aidx.entries[0].raw_size, anim, true));
    }
    CHECK(anim.frames == 2 && anim.delay[1] == 9 && anim.frame[1].sf == 4);
    for (int f = 0; f < 2; ++f) {
        c.clear(pic::kTransparent);
        CHECK(pic::draw_anim(asrc, aidx, aidx.entries[0], anim, f, true, c, 0, 0));
        bool ok = true;
        for (int row = 0; row < 3; ++row)
            for (int x = 0; x < 16; ++x)
                if (px[row * pic::kScreenW + x] != sf_mapped(sf_value(f, row, x))) ok = false;
        CHECK(ok);
    }
}

// Animation block: 3 frames of 8x2 px (1 column, 2 rows = 8 bytes each);
// frames 1-2 stored XORed with frame 0 except the last byte.
static void test_anim()
{
    const uint8_t f0[8] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0};
    const uint8_t f1[8] = {0x11, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0x77};
    const uint8_t f2[8] = {0x12, 0x34, 0x00, 0x78, 0x9A, 0xBC, 0xDE, 0xF0};
    const uint8_t* frames[3] = {f0, f1, f2};
    for (int xor_mode = 0; xor_mode < 2; ++xor_mode) {
        Bytes raw;
        raw.push_back(3);
        for (int f = 0; f < 3; ++f) {
            put32(raw, 10 + f);    // delay
            put16(raw, 2);         // height
            put16(raw, 1);         // width (columns)
            put16(raw, 3);         // x
            put16(raw, 4);         // y
            raw.push_back(0);      // unknown
            for (int i = 0; i < 8; ++i) raw.push_back(0xEE);
            for (int i = 0; i < 8; ++i) {
                uint8_t b = frames[f][i];
                if (xor_mode && f > 0 && i < 7) b ^= f0[i];
                raw.push_back(b);
            }
        }
        const Bytes file = make_dax({{1, raw}});
        dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
        static dax::Index idx;
        CHECK(dax::read_index(src, idx) == dax::Status::Ok);
        const dax::Entry& e = idx.entries[0];
        static pic::Anim a;
        {
            dax::RleReader r(src, idx, e);
            CHECK(pic::parse_anim(r, e.raw_size, a));
        }
        CHECK(a.frames == 3 && a.delay[2] == 12 && a.frame[1].width_px() == 8 && a.frame[1].x_cell == 3);
        // A single-picture header must not accept it, nor an animation parse a picture
        uint8_t hdr[pic::kHeaderSize];
        { dax::RleReader r(src, idx, e); r.read(hdr, sizeof hdr); }
        pic::Header h;
        CHECK(!pic::parse_header(hdr, e.raw_size, h));
        static uint8_t px[pic::kScreenW * pic::kScreenH];
        pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
        for (int f = 0; f < 3; ++f) {
            c.clear(pic::kTransparent);
            CHECK(pic::draw_anim(src, idx, e, a, f, xor_mode == 1, c, 0, 0));
            bool ok = true;
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 4; ++i) {
                    const uint8_t b = frames[f][row * 4 + i];
                    if (px[row * pic::kScreenW + i * 2] != (b >> 4) || px[row * pic::kScreenW + i * 2 + 1] != (b & 15)) ok = false;
                }
            CHECK(ok);
        }
    }
    // A picture block is not an animation
    const Bytes pr = make_picture(4, 2, 1, 0, 0);
    const Bytes file = make_dax({{2, pr}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    dax::read_index(src, idx);
    static pic::Anim a;
    dax::RleReader r(src, idx, idx.entries[0]);
    CHECK(!pic::parse_anim(r, idx.entries[0].raw_size, a));
}

// 256-colour picture (Pools of Darkness layout): 2 frames of 8x3 px,
// palette entries 40..43
static void test_vga()
{
    Bytes raw = {3, 1, 0, 0, 0, 0, 2, 0, 40, 3};
    const uint8_t pal[4][3] = {{63, 0, 0}, {0, 63, 0}, {0, 0, 63}, {21, 42, 63}};
    for (auto& p : pal) raw.insert(raw.end(), p, p + 3);
    raw.push_back(0x12);                     // EGA map, 4 nibbles
    raw.push_back(0x34);
    for (int i = 0; i < 4; ++i) raw.push_back(0);
    for (int f = 0; f < 2; ++f)
        for (int i = 0; i < 24; ++i) raw.push_back(static_cast<uint8_t>(40 + (i + f) % 4));
    const Bytes file = make_dax({{9, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    const dax::Entry& e = idx.entries[0];
    pic::VgaHeader vh;
    CHECK(pic::parse_vga_header(raw.data(), e.raw_size, vh));
    CHECK(vh.height == 3 && vh.width_px() == 8 && vh.frames == 2 && vh.first == 40 && vh.count == 4);
    CHECK(!pic::parse_vga_header(raw.data(), e.raw_size - 1, vh));
    pic::Header h;
    CHECK(!pic::parse_header(raw.data(), e.raw_size, h));      // not an EGA picture
    static pic::Rgb rgb[256];
    {
        dax::RleReader r(src, idx, e);
        r.skip(pic::kVgaHeaderSize);
        CHECK(pic::read_vga_palette(r, vh, rgb));
    }
    CHECK(rgb[40].r == 255 && rgb[40].g == 0 && rgb[43].g == 170 && rgb[43].b == 255);
    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(0);
    dax::RleReader r(src, idx, e);
    CHECK(pic::draw_vga(r, vh, 1, c, 10, 20));
    bool ok = true;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 8; ++col)
            if (px[(20 + row) * pic::kScreenW + 10 + col] != 40 + (row * 8 + col + 1) % 4) ok = false;
    CHECK(ok);
    // On a 4-bit canvas (the classic boards: Darkness's EGA mode) each
    // pixel is its entry's EGA nibble (high nibble first), on an 8-bit one
    // without vga too; on a VGA canvas (the boards with PSRAM) the index,
    // the palette handed back
    {
        static uint8_t px4[pic::kScreenW * pic::kScreenH / 2];
        pic::Canvas c4{px4, pic::kScreenW, pic::kScreenH, 4};
        c4.clear(0);
        CHECK(pic::draw_vga_block(src, idx, e, 0, c4, 16, 8));
        bool ok4 = true;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 8; ++col)
                if (c4.get(16 + col, 8 + row) != 1 + (row * 8 + col) % 4) ok4 = false;
        CHECK(ok4 && c4.get(15, 8) == 0 && c4.get(24, 8) == 0);
        static pic::VgaPalette pal2;
        c.clear(0);
        CHECK(pic::draw_vga_block(src, idx, e, 1, c, 0, 0, -1, &pal2));
        CHECK(px[0] == 1 + 1 && pal2.first == 40 && pal2.count == 4);        // (not vga: the EGA nibble)
        c.vga = true;
        c.clear(0);
        CHECK(pic::draw_vga_block(src, idx, e, 1, c, 0, 0, -1, &pal2));
        CHECK(px[0] == 41 && pal2.rgb[41].g == 255 && pal2.rgb[40].r == 255);
        c.vga = false;
    }
    // The frame count is a u16 (Darkness's wall sets: 256 tiles)
    {
        Bytes big = {1, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0x12, 0, 0, 0, 0};
        big.resize(big.size() + 256 * 8, 0);
        pic::VgaHeader bh;
        CHECK(pic::parse_vga_header(big.data(), static_cast<uint32_t>(big.size()), bh) && bh.frames == 256);
    }
}

// Darkness's animations (PIC1 / SPRIT1; darkness_facts.md): their own
// header, frames packed with 257 - c runs, every frame but the key frame
// XORed with it
static void test_dk_anim()
{
    Bytes raw = {2, 0, 1, 0, 0, 0, 0, 0, 1, 32, 2};   // 2 rows, 1 column, 2 frames, entries 32-33
    for (int i = 0; i < 6; ++i) raw.push_back(9);       // palette (not used on a 4-bit canvas)
    raw.push_back(0x5A);                                // 32 -> EGA 5, 33 -> EGA 10
    for (int i = 0; i < 4; ++i) raw.push_back(0);
    raw.push_back(0);                                   // key frame 0
    raw.push_back(0);                                   // loop back to 0
    const Bytes f0 = [] {
        Bytes f = {15};
        for (int i = 0; i < 16; ++i) f.push_back(static_cast<uint8_t>(32 + (i & 1)));
        return f;
    }();
    const Bytes f1 = {254, 0, 0, 1, 245, 0};            // 3 zeros, a 1 (pixel 3: 33 ^ 1 = 32), 12 zeros
    raw.push_back(static_cast<uint8_t>(f0.size()));
    raw.push_back(0);
    raw.push_back(5);
    raw.push_back(static_cast<uint8_t>(f1.size()));
    raw.push_back(0);
    raw.push_back(99);
    raw.insert(raw.end(), f0.begin(), f0.end());
    raw.insert(raw.end(), f1.begin(), f1.end());
    const Bytes file = make_dax({{148, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    const dax::Entry& e = idx.entries[0];
    static pic::DkAnim a;
    {
        dax::RleReader r(src, idx, e);
        CHECK(pic::parse_dk_anim(r, e.raw_size, a));
    }
    CHECK(a.height == 2 && a.width_px() == 8 && a.frames == 2 && a.key == 0 && a.loop == 0);
    CHECK(a.delay[0] == 5 && a.delay[1] == 99 && a.ega[32] == 5 && a.ega[33] == 10 && a.ega[7] == 7);
    {
        dax::RleReader r(src, idx, e);
        CHECK(!pic::parse_dk_anim(r, e.raw_size + 1, a));  // the sizes must end at the block's end
        dax::RleReader r2(src, idx, e);
        CHECK(pic::parse_dk_anim(r2, e.raw_size, a));
    }
    static uint8_t px4[pic::kScreenW * pic::kScreenH / 2];
    pic::Canvas c4{px4, pic::kScreenW, pic::kScreenH, 4};
    c4.clear(0);
    CHECK(pic::draw_dk_anim(src, idx, e, a, 0, c4, 8, 4));
    CHECK(c4.get(8, 4) == 5 && c4.get(9, 4) == 10 && c4.get(11, 4) == 10 && c4.get(15, 5) == 10 && c4.get(16, 4) == 0);
    CHECK(pic::draw_dk_anim(src, idx, e, a, 1, c4, 8, 4));
    CHECK(c4.get(8, 4) == 5 && c4.get(9, 4) == 10 && c4.get(11, 4) == 5 && c4.get(13, 4) == 10 && c4.get(15, 5) == 10);
    // A VGA canvas (Darkness on the boards with PSRAM): the values, the palette handed back
    {
        static pic::VgaPalette pal;
        dax::RleReader r(src, idx, e);
        CHECK(pic::parse_dk_anim(r, e.raw_size, a, &pal) && pal.first == 32 && pal.count == a.count);
        static uint8_t px8[pic::kScreenW * pic::kScreenH];
        pic::Canvas c8{px8, pic::kScreenW, pic::kScreenH, 8};
        c8.vga = true;
        c8.clear(0);
        CHECK(pic::draw_dk_anim(src, idx, e, a, 0, c8, 8, 4) && c8.get(8, 4) == 32 && c8.get(9, 4) == 33);
    }
    CHECK(!pic::draw_dk_anim(src, idx, e, a, 2, c4, 8, 4));
    // A see-through value leaves the canvas as it was
    c4.clear(3);
    CHECK(pic::draw_dk_anim(src, idx, e, a, 0, c4, 0, 0, false, 33));
    CHECK(c4.get(0, 0) == 5 && c4.get(1, 0) == 3);
}

// Darkness's frame (darkness_facts.md 7.1): a BORDERS-like VGA block of 11
// tiles (piece p filled with entry 16 + p, whose EGA nibble is p + 1) and
// its bar routine's screens
static void test_chain_frame()
{
    Bytes raw = {8, 1, 0, 0, 0, 0, 11, 0, 16, 15};
    for (int i = 0; i < 16; ++i) raw.insert(raw.end(), {0, 0, 0});
    for (int i = 0; i < 16; i += 2) raw.push_back(static_cast<uint8_t>(((i + 1) & 15) << 4 | ((i + 2) & 15)));
    for (int i = 0; i < 4; ++i) raw.push_back(0);
    for (int p = 0; p < 11; ++p)
        for (int i = 0; i < 64; ++i) raw.push_back(static_cast<uint8_t>(i == 0 ? 13 : 16 + p));   // (13: see-through)
    const Bytes file = make_dax({{0, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    static layout::Tiles t;
    CHECK(layout::load_vga_tiles(src, idx, 0, t, 20, 11, true) && t.count == 31 && t.px[25][5] == 6 && t.px[20][0] == 13);
    profile::Profile dp{};
    dp.variant.vga = true;
    static layout::Tables tb;
    const Bytes none(16, 0);
    dax::MemorySource ns(none.data(), 16);
    exepack::Info info{};
    CHECK(layout::load_tables(ns, info, dp, tb) == layout::Status::Ok && tb.chain);
    static uint8_t px[pic::kScreenW * pic::kScreenH / 2];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH, 4};
    auto is = [&](int col, int row, int piece) { return c.get(col * 8 + 3, row * 8 + 3) == piece + 1; };
    c.clear(0);
    layout::explore(c, tb, t);
    CHECK(is(0, 0, 0) && is(39, 0, 1) && is(0, 23, 2) && is(39, 23, 3) && is(10, 0, 4) && is(0, 10, 5) && is(39, 10, 5));
    CHECK(is(0, 16, 9) && is(20, 16, 4) && is(39, 16, 7) && is(16, 0, 6) && is(16, 8, 5) && is(16, 16, 7));
    CHECK(is(2, 2, 0) && is(14, 2, 1) && is(2, 14, 2) && is(14, 14, 3) && is(8, 2, 4) && is(2, 8, 5));
    CHECK(c.get(0, 0) == 0 && c.get(10 * 8, 0) == 0);    // (13 left out)
    c.clear(0);
    layout::combat(c, tb, t);
    CHECK(is(0, 22, 2) && is(39, 22, 3) && is(22, 0, 6) && is(22, 22, 7) && is(22, 10, 5) && c.get(3, 23 * 8 + 3) == 0);
    // A VGA screen: the values, 13 drawn too (only EGA leaves it out), the palette handed back
    static layout::Tiles tv;
    static pic::VgaPalette pal;
    CHECK(layout::load_vga_tiles(src, idx, 0, tv, 20, 11, false, &pal) && tv.vga && tv.px[25][5] == 21 &&
          pal.first == 16 && pal.count == 16);
    static uint8_t px8[pic::kScreenW * pic::kScreenH];
    pic::Canvas c8{px8, pic::kScreenW, pic::kScreenH, 8};
    c8.vga = true;
    c8.clear(0);
    layout::explore(c8, tb, tv);
    CHECK(c8.get(0, 0) == 13 && c8.get(3, 3) == 16 && c8.get(39 * 8 + 3, 3) == 17);
}

// Darkness's wall tiles (darkness_facts.md 7.3): an 8X8D1-like block -
// entries 0x20 on, 0x70 of them (the program skips 32 bytes after the
// nibbles there, not 4), 256 tiles; tile t is the walls' number t (1-45 in
// common, 46-255 in the sets, no moves), in its EGA colours
static void test_dk_walls()
{
    Bytes raw = {8, 1, 0, 0, 0, 0, 0, 1, 0x20, 0x6F};
    for (int i = 0; i < 0x70; ++i) raw.insert(raw.end(), {0, 0, 0});
    for (int i = 0; i < 0x70; i += 2) raw.push_back(static_cast<uint8_t>((i % 15 + 1) << 4 | ((i + 1) % 15 + 1)));
    for (int i = 0; i < 32; ++i) raw.push_back(0xEE);         // (the 32 skipped)
    for (int t = 0; t < 256; ++t)
        for (int i = 0; i < 64; ++i) raw.push_back(static_cast<uint8_t>(0x20 + t % 0x70));
    const Bytes file = make_dax({{1, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    pic::VgaHeader vh;
    CHECK(pic::parse_vga_header(raw.data(), static_cast<uint32_t>(raw.size()), vh) && vh.frames == 256 &&
          vh.pixels_at == raw.size() - 256 * 64);
    static view3d::World w;
    CHECK(view3d::load_vga_tiles(src, idx, 1, w) && w.dk && w.common.count == 45 && w.sets[2].count == 70);
    auto nib = [](int t) { return (t % 0x70) % 15 + 1; };       // tile t's colour
    CHECK((w.common.px[0][0] >> 4) == nib(1) && (w.sets[0].px[0][5] & 15) == nib(46) && (w.sets[2].px[69][0] >> 4) == nib(255));
    // A VGA screen: the tiles a byte a pixel (their values), the palette handed back
    static view3d::World wv;
    wv.vga = true;
    static pic::VgaPalette pal;
    CHECK(view3d::load_vga_tiles(src, idx, 1, wv, &pal) && wv.vga_px && wv.common.count == 45 && wv.sets[2].count == 70 &&
          pal.first == 0x20 && pal.count == 0x70);
    static uint8_t px8[pic::kScreenW * pic::kScreenH];
    pic::Canvas c8{px8, pic::kScreenW, pic::kScreenH, 8};
    c8.vga = true;
    c8.clear(0);
    view3d::draw_tile(c8, wv, 46, 0, 0);
    view3d::draw_tile(c8, wv, 255, 1, 1);
    CHECK(c8.get(24, 24) == 0x20 + 46 % 0x70 && c8.get(32, 32) == 0x20 + 255 % 0x70);
    view3d::vga_free(wv);
}

// Font block: 177 glyphs; glyph g's rows are made-up patterns
static void test_font()
{
    Bytes raw(font::kBlockBytes);
    for (int g = 0; g < font::kGlyphs; ++g)
        for (int r = 0; r < 8; ++r) raw[g * 8 + r] = static_cast<uint8_t>((g * 7 + r * 13) & 0xFF);
    const Bytes file = make_dax({{200, Bytes(16, 1)}, {201, raw}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    static font::Font f;
    CHECK(font::load(src, idx, f) && f.loaded);
    CHECK(font::glyph_of('A') == 1 && font::glyph_of('a') == 1 && font::glyph_of(' ') == 32 &&
          font::glyph_of('0') == 48 && font::glyph_of('?') == 63);
    // The Clear font: in place of the letters / digits / punctuation, real
    // lower case, the game's other glyphs kept; off puts the game's back
    {
        static font::Font g;
        g = f;
        CHECK(font::glyph_of(g, 'a') == 1);
        font::set_clear(g, true);
        CHECK(g.clear && font::glyph_of(g, 'a') == font::kGlyphs && font::glyph_of(g, 'z') == font::kGlyphs + 25 &&
              font::glyph_of(g, 'A') == 1 && font::glyph_of(g, '5') == 53);
        CHECK(memcmp(g.glyph[1], font::kClearUpper[0], 8) == 0 && memcmp(g.glyph[63], font::kClearText[31], 8) == 0);
        CHECK(memcmp(g.glyph[0], f.glyph[0], 8) == 0 && memcmp(g.glyph[27], f.glyph[27], 5 * 8) == 0 &&
              memcmp(g.glyph[64], f.glyph[64], (font::kGlyphs - 64) * 8) == 0);
        static uint8_t gp[pic::kScreenW * pic::kScreenH];
        pic::Canvas gc{gp, pic::kScreenW, pic::kScreenH};
        gc.clear(0);
        font::draw_text(gc, g, "b", 0, 0, 15, 0);
        bool same = true;
        for (int r = 0; r < 8; ++r)
            for (int x = 0; x < 8; ++x)
                same &= (gp[r * pic::kScreenW + x] == 15) == ((font::kClearLower[1][r] & (0x80 >> x)) != 0);
        CHECK(same);
        // Twice the size (the journal's Large text): each ink pixel a 2 x 2
        // square, the paper left as it was
        gc.clear(3);
        font::draw_glyph_scaled(gc, g, font::glyph_of(g, 'b'), 16, 8, 15, 2);
        same = true;
        for (int r = 0; r < 16; ++r)
            for (int x = 0; x < 16; ++x)
                same &= gp[(8 + r) * pic::kScreenW + 16 + x] ==
                        ((font::kClearLower[1][r / 2] & (0x80 >> (x / 2))) ? 15 : 3);
        CHECK(same && gp[8 * pic::kScreenW + 15] == 3 && gp[24 * pic::kScreenW + 16] == 3);
        font::set_clear(g, false);
        CHECK(!g.clear && memcmp(g.glyph, f.glyph, sizeof g.glyph) == 0 && font::glyph_of(g, 'a') == 1);
        // Mid-game: text already on the screen changes font with it (a menu
        // choice's reverse colours too); other pictures stay
        static uint8_t ep[pic::kScreenW * pic::kScreenH];
        pic::Canvas want{ep, pic::kScreenW, pic::kScreenH};
        static font::Font k;
        k = f;
        // (the synthetic font: make glyphs 1-63 distinct, as a real font's are)
        for (int i = 1; i < 64; ++i) for (int r = 0; r < 8; ++r) k.glyph[i][r] = static_cast<uint8_t>(i * 4 + r * 64 + 1);
        gc.clear(0);
        font::draw_text(gc, k, "HP 49", 2, 3, 10, 0);
        font::draw_glyph(gc, k, font::glyph_of('E'), 8 * 8, 24 * 8, 0, 14);      // a menu choice: black on yellow
        gc.fill(100, 100, 8, 8, 4);
        gc.fill(102, 102, 2, 2, 6);                                              // a picture's cell (2 colours, not text)
        font::set_clear(k, true, &gc);
        want.clear(0);
        font::draw_text(want, k, "HP 49", 2, 3, 10, 0);
        font::draw_glyph(want, k, font::glyph_of('E'), 8 * 8, 24 * 8, 0, 14);
        want.fill(100, 100, 8, 8, 4);
        want.fill(102, 102, 2, 2, 6);
        CHECK(memcmp(gp, ep, sizeof gp) == 0);
        font::draw_text(gc, k, "ab", 0, 0, 15, 0);
        font::set_clear(k, false, &gc);                                         // lower case -> the game's capitals
        want.clear(0);
        font::set_clear(k, false);
        font::draw_text(want, k, "AB", 0, 0, 15, 0);
        bool row0 = true;
        for (int y = 0; y < 8; ++y) row0 &= memcmp(gp + y * pic::kScreenW, ep + y * pic::kScreenW, 16) == 0;
        CHECK(row0);
        // Another game's letters (the player's Pools of Darkness font): its
        // glyphs 1-26 / 32-63 only; straight from Clear to it and back
        static font::Font alt;
        alt = k;
        for (int i = 0; i < font::kGlyphs; ++i) for (int r = 0; r < 8; ++r) alt.glyph[i][r] = static_cast<uint8_t>(i * 3 + r * 32 + 2);
        memset(alt.glyph[32], 0, 8);                                             // a real font's space is blank
        static font::Font m;
        m = k;
        font::set_letters(m, font::kClearLetters, nullptr);
        gc.clear(0);
        font::draw_text(gc, m, "HP 49", 2, 3, 10, 0);
        font::set_letters(m, font::kAltLetters, &alt, &gc);
        CHECK(m.letters == font::kAltLetters && !m.clear && memcmp(m.glyph[5], alt.glyph[5], 8) == 0 &&
              memcmp(m.glyph[40], alt.glyph[40], 8) == 0 && memcmp(m.glyph[0], k.glyph[0], 8) == 0 &&
              memcmp(m.glyph[70], k.glyph[70], 8) == 0);
        want.clear(0);
        font::draw_text(want, m, "HP 49", 2, 3, 10, 0);
        CHECK(memcmp(gp, ep, sizeof gp) == 0);
        font::set_letters(m, font::kGameLetters, &alt);
        CHECK(m.letters == font::kGameLetters && memcmp(m.glyph, k.glyph, sizeof m.glyph) == 0);
        font::set_letters(m, font::kAltLetters, nullptr);                         // no alt: stays the game's
        CHECK(m.letters == font::kGameLetters);
        // Clear Caps (v0.84.0): the Clear capitals, lower case printed as them;
        // from Clear, the lower case on screen turns to the Clear capitals
        font::set_letters(m, font::kClearLetters, nullptr);
        gc.clear(0);
        font::draw_text(gc, m, "Ab", 0, 0, 15, 0);
        font::set_letters(m, font::kClearCapsLetters, nullptr, &gc);
        CHECK(m.letters == font::kClearCapsLetters && !m.clear && memcmp(m.glyph[1], font::kClearUpper[0], 8) == 0 &&
              font::glyph_of(m, 'b') == font::glyph_of('B'));
        want.clear(0);
        font::draw_text(want, m, "AB", 0, 0, 15, 0);
        bool caps = true;
        for (int y = 0; y < 8; ++y) caps &= memcmp(gp + y * pic::kScreenW, ep + y * pic::kScreenW, 16) == 0;
        CHECK(caps);
        font::set_letters(m, font::kGameLetters, nullptr);
        CHECK(memcmp(m.glyph, k.glyph, sizeof m.glyph) == 0);
    }
    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(9);
    CHECK(font::draw_text(c, f, "AB", 38, 24, 15, 0) == 40);
    CHECK(font::draw_text(c, f, "XYZ", 39, 0, 15, -1) == 40);    // clipped at the right edge
    bool ok = true;
    for (int g = 0; g < 2; ++g)
        for (int r = 0; r < 8; ++r)
            for (int b = 0; b < 8; ++b) {
                const bool ink = (raw[(1 + g) * 8 + r] >> (7 - b)) & 1;
                if (px[(192 + r) * pic::kScreenW + 304 + g * 8 + b] != (ink ? 15 : 0)) ok = false;
            }
    CHECK(ok);
    // transparent paper keeps what was there
    ok = true;
    for (int r = 0; r < 8; ++r)
        for (int b = 0; b < 8; ++b) {
            const bool ink = (raw[24 * 8 + r] >> (7 - b)) & 1;
            if (px[r * pic::kScreenW + 312 + b] != (ink ? 15 : 9)) ok = false;
        }
    CHECK(ok);
    // a file without a proper block 201
    const Bytes nofont = make_dax({{201, Bytes(100, 0)}});
    dax::MemorySource s2(nofont.data(), static_cast<uint32_t>(nofont.size()));
    CHECK(dax::read_index(s2, idx) == dax::Status::Ok);
    CHECK(!font::load(s2, idx, f));
    // Dark Queen's GAME.FON: 96 glyphs of 12 rows; rows 0 2 3 5 7 8 9 10 drawn
    {
        Bytes fon(font::kFonBytes, 0);
        for (int g = 0; g < 96; ++g)
            for (int r = 0; r < 12; ++r) fon[g * 12 + r] = static_cast<uint8_t>(g + 16 * r);
        dax::MemorySource fs(fon.data(), static_cast<uint32_t>(fon.size()));
        static font::Font ff;
        CHECK(font::load_fon(fs, ff) && ff.loaded);
        const int a = 'A' - 0x20, zero = '0' - 0x20;
        CHECK(ff.glyph[font::glyph_of('A')][0] == a && ff.glyph[font::glyph_of('A')][1] == a + 32 &&
              ff.glyph[font::glyph_of('A')][6] == static_cast<uint8_t>(a + 144) &&
              ff.glyph[font::glyph_of('A')][7] == static_cast<uint8_t>(a + 160));
        CHECK(ff.glyph[font::glyph_of('0')][2] == zero + 48 && ff.glyph[font::glyph_of('@')][0] == '@' - 0x20);
        CHECK(ff.glyph[font::glyph_of('?')][5] == '?' - 0x20 + 128);
        fon.pop_back();
        dax::MemorySource fs2(fon.data(), static_cast<uint32_t>(fon.size()));
        CHECK(!font::load_fon(fs2, ff) && !ff.loaded);
    }
}

static void test_games()
{
    using games::Game;
    CHECK(games::from_folder_name("POOLRAD") == Game::PoolOfRadiance);
    CHECK(games::from_folder_name("Pool of Radiance") == Game::PoolOfRadiance);
    CHECK(games::from_folder_name("Curse of the Azure Bonds") == Game::CurseOfTheAzureBonds);
    CHECK(games::from_folder_name("COAB") == Game::Unknown);
    CHECK(games::from_folder_name("cotab") == Game::CurseOfTheAzureBonds);
    CHECK(games::from_folder_name("SILVER") == Game::SecretOfTheSilverBlades);
    CHECK(games::from_folder_name("SECRET") == Game::SecretOfTheSilverBlades);
    CHECK(games::from_folder_name("CURSE") == Game::CurseOfTheAzureBonds);
    CHECK(games::from_folder_name("DARKNESS") == Game::PoolsOfDarkness);
    CHECK(games::from_folder_name("Secret_of_the_Silver_Blades") == Game::SecretOfTheSilverBlades);
    CHECK(games::from_folder_name("POOLDARK") == Game::PoolsOfDarkness);
    CHECK(games::from_folder_name("Pools of Darkness") == Game::PoolsOfDarkness);
    CHECK(games::from_folder_name("Hillsfar") == Game::Unknown);
    // The other Gold Box games: Tom's SD folder names and GOG's titles
    const struct { const char* name; Game g; } more[] = {
        {"CHAMPIONS", Game::ChampionsOfKrynn},
        {"Champions of Krynn", Game::ChampionsOfKrynn},
        {"DEATH", Game::DeathKnightsOfKrynn},
        {"Death Knights of Krynn", Game::DeathKnightsOfKrynn},
        {"QUEEN", Game::DarkQueenOfKrynn},
        {"The Dark Queen of Krynn", Game::DarkQueenOfKrynn},
        {"GATEWAY", Game::GatewayToTheSavageFrontier},
        {"Gateway to the Savage Frontier", Game::GatewayToTheSavageFrontier},
        {"TREASURE", Game::TreasuresOfTheSavageFrontier},
        {"Treasures of the Savage Frontier", Game::TreasuresOfTheSavageFrontier},
        {"UNLIMIT", Game::UnlimitedAdventures},
        {"Unlimited Adventures", Game::UnlimitedAdventures},
        {"FRUA", Game::UnlimitedAdventures},
    };
    for (const auto& m : more) CHECK(games::from_folder_name(m.name) == m.g);
    CHECK(games::main_series(Game::CurseOfTheAzureBonds));
    CHECK(!games::main_series(Game::DarkQueenOfKrynn));
    CHECK(!games::main_series(Game::Unknown));
    // Every game has its own list place, and the short titles are short
    for (int i = 1; i < games::kGameCount; ++i) {
        const Game g = static_cast<Game>(i);
        CHECK(strlen(games::short_title(g)) <= 18);
        CHECK(games::from_folder_name(games::folder_hint(g)) == g);
        CHECK(games::from_folder_name(games::title(g)) == g);
        for (int j = 1; j < i; ++j) CHECK(games::list_order(static_cast<Game>(j)) != games::list_order(g));
    }
    CHECK(games::list_order(Game::Unknown) > games::list_order(Game::UnlimitedAdventures));
}

// ---- EXEPACK ---------------------------------------------------------------
// A test packer: keeps image[0, prefix) as it is and packs the rest as fill
// runs (4+ equal bytes) and literal copies, the way the unpacker reads them
// (backwards). Header variant: 18 bytes with skip_len, or 16 without.
static Bytes make_exe(const Bytes& image, size_t prefix, bool hdr18, uint16_t skip = 1)
{
    Bytes packed(image.begin(), image.begin() + static_cast<long>(prefix));
    bool first = true;
    size_t i = prefix;
    while (i < image.size()) {
        size_t run = 1;
        while (i + run < image.size() && image[i + run] == image[i] && run < 0xFFFF) ++run;
        const uint8_t last = first ? 1 : 0;
        first = false;
        if (run >= 4) {
            packed.push_back(image[i]);
            put16(packed, static_cast<uint32_t>(run));    // low byte first going forwards
            packed.push_back(static_cast<uint8_t>(0xB0 | last));
            i += run;
        } else {
            size_t n = 0;
            while (i + n < image.size() && n < 0xFFFF) {
                size_t r2 = 1;
                while (i + n + r2 < image.size() && image[i + n + r2] == image[i + n]) ++r2;
                if (r2 >= 4) break;
                n += r2;
            }
            packed.insert(packed.end(), image.begin() + static_cast<long>(i), image.begin() + static_cast<long>(i + n));
            put16(packed, static_cast<uint32_t>(n));
            packed.push_back(static_cast<uint8_t>(0xB2 | last));
            i += n;
        }
    }
    while (packed.size() % 16) packed.push_back(0xFF);
    for (int k = 1; k < skip; ++k) packed.insert(packed.end(), 16, 0);
    const uint16_t cs = static_cast<uint16_t>(packed.size() / 16);

    Bytes exe;
    exe.push_back('M');
    exe.push_back('Z');
    put16(exe, 0);       // bytes in last page (not checked)
    put16(exe, 0);       // pages
    put16(exe, 0);       // relocations
    put16(exe, 2);       // header paragraphs
    put16(exe, 0);
    put16(exe, 0xFFFF);
    put16(exe, 0);       // ss
    put16(exe, 0);       // sp
    put16(exe, 0);       // checksum
    put16(exe, 18);      // ip: the stub after the 18-byte header
    put16(exe, cs);
    while (exe.size() < 32) exe.push_back(0);
    exe.insert(exe.end(), packed.begin(), packed.end());
    put16(exe, 0x2F);    // real ip
    put16(exe, 0);       // real cs
    put16(exe, 0);
    put16(exe, 0x200);
    put16(exe, 0x4000);  // real sp
    put16(exe, 0x1234);  // real ss
    put16(exe, static_cast<uint32_t>(image.size() / 16));
    if (hdr18) put16(exe, skip);
    exe.push_back('R');
    exe.push_back('B');
    for (int k = 0; k < 40; ++k) exe.push_back(0x90);    // "stub"
    return exe;
}

static Bytes test_image()
{
    // An unpacked prefix, then runs and literals; a multiple of 16 bytes
    Bytes img;
    std::mt19937 rng(7);
    for (int k = 0; k < 37; ++k) img.push_back(static_cast<uint8_t>(rng()));
    for (int block = 0; block < 30; ++block) {
        img.insert(img.end(), 40 + block, static_cast<uint8_t>(block * 9));
        for (int k = 0; k < 17; ++k) img.push_back(static_cast<uint8_t>(rng() | 1));
    }
    img.insert(img.end(), 300, 0);
    while (img.size() % 16) img.push_back(0x55);
    return img;
}

// The unpacked copy (exepack::write_copy): made, read back identical,
// stale or damaged copies told apart
struct VecSink : exepack::Sink {
    Bytes b;
    size_t fail_after = SIZE_MAX;
    bool put(const uint8_t* p, size_t n) override
    {
        if (b.size() + n > fail_after) return false;
        b.insert(b.end(), p, p + n);
        return true;
    }
};

static void test_exepack_copy(const Bytes& exe, const Bytes& img)
{
    dax::MemorySource src(exe.data(), static_cast<uint32_t>(exe.size()));
    exepack::Info in;
    CHECK(exepack::parse(src, in) == exepack::Status::Ok);
    const uint32_t sum = exepack::checksum(src);
    VecSink s;
    CHECK(exepack::write_copy(src, in, sum, s) == exepack::Status::Ok);
    CHECK(s.b.size() == exepack::kCopyHeader + img.size());
    dax::MemorySource cs(s.b.data(), static_cast<uint32_t>(s.b.size()));
    CHECK(exepack::copy_matches(cs, static_cast<uint32_t>(exe.size()), sum));
    exepack::Info ci;
    CHECK(exepack::parse(cs, ci) == exepack::Status::Ok);
    CHECK(ci.copy_at == exepack::kCopyHeader && ci.image_size == in.image_size && ci.file_size == exe.size() &&
          ci.ip == in.ip && ci.cs == in.cs && ci.sp == in.sp && ci.ss == in.ss);
    Bytes out(img.size());
    CHECK(exepack::read(cs, ci, 0, out.data(), out.size()) == exepack::Status::Ok && out == img);
    bool ok = true;
    for (uint32_t pos = 0; pos + 50 <= img.size(); pos += 19) {
        uint8_t a[50], b[50];
        for (size_t n : {size_t(1), size_t(2), size_t(7), size_t(50)})
            if (exepack::read(cs, ci, pos, a, n) != exepack::Status::Ok ||
                exepack::read(src, in, pos, b, n) != exepack::Status::Ok || memcmp(a, b, n) != 0 ||
                memcmp(a, img.data() + pos, n) != 0)
                ok = false;
    }
    CHECK(ok);
    uint8_t one;
    CHECK(exepack::read(cs, ci, static_cast<uint32_t>(img.size()), &one, 1) == exepack::Status::BadData);
    CHECK(exepack::write_copy(cs, ci, sum, s) == exepack::Status::BadData);     // (not a copy of a copy)
    // Stale: another program (one byte changed, same size), or another size
    Bytes other = exe;
    other[40] ^= 0x5A;
    dax::MemorySource os(other.data(), static_cast<uint32_t>(other.size()));
    CHECK(exepack::checksum(os) != sum);
    CHECK(!exepack::copy_matches(cs, static_cast<uint32_t>(other.size()), exepack::checksum(os)));
    CHECK(!exepack::copy_matches(cs, static_cast<uint32_t>(exe.size()) + 16, sum));
    // Cut short (a write that stopped): not taken, and parse says so
    dax::MemorySource cut(s.b.data(), static_cast<uint32_t>(s.b.size() - 3));
    CHECK(!exepack::copy_matches(cut, static_cast<uint32_t>(exe.size()), sum));
    CHECK(exepack::parse(cut, ci) == exepack::Status::BadData);
    // The card full: write_copy reports it
    VecSink full;
    full.fail_after = 100;
    CHECK(exepack::write_copy(src, in, sum, full) == exepack::Status::ReadError);
}

static void test_exepack()
{
    const Bytes img = test_image();
    for (int variant = 0; variant < 3; ++variant) {
        const Bytes exe = variant == 0 ? make_exe(img, 37, true) : variant == 1 ? make_exe(img, 37, false)
                                                                               : make_exe(img, 37, true, 3);
        CHECK(exe.size() < img.size());
        dax::MemorySource src(exe.data(), static_cast<uint32_t>(exe.size()));
        exepack::Info in;
        CHECK(exepack::parse(src, in) == exepack::Status::Ok);
        CHECK(in.image_size == img.size() && in.load_start == 32 && in.ip == 0x2F && in.ss == 0x1234 && in.sp == 0x4000);
        Bytes out(img.size());
        CHECK(exepack::read(src, in, 0, out.data(), out.size()) == exepack::Status::Ok);
        CHECK(out == img);
        // Any piece, including ones across the kept prefix and run edges
        bool ok = true;
        for (uint32_t pos = 0; pos + 50 <= img.size(); pos += 23) {
            uint8_t piece[50];
            if (exepack::read(src, in, pos, piece, sizeof piece) != exepack::Status::Ok ||
                memcmp(piece, img.data() + pos, sizeof piece) != 0)
                ok = false;
        }
        CHECK(ok);
        uint8_t one;
        CHECK(exepack::read(src, in, static_cast<uint32_t>(img.size()) - 1, &one, 1) == exepack::Status::Ok && one == img.back());
        CHECK(exepack::read(src, in, static_cast<uint32_t>(img.size()), &one, 1) == exepack::Status::BadData);
        CHECK(in.file_size == exe.size() && in.copy_at == 0);
        test_exepack_copy(exe, img);
    }
    // Damaged: a command byte that isn't one
    Bytes bad = make_exe(img, 37, true);
    {
        dax::MemorySource src(bad.data(), static_cast<uint32_t>(bad.size()));
        exepack::Info in;
        CHECK(exepack::parse(src, in) == exepack::Status::Ok);
        uint32_t p = in.load_start + in.packed_end;
        while (bad[p - 1] == 0xFF) --p;
        bad[p - 1] = 0x42;
        uint8_t b;
        CHECK(exepack::read(src, in, 0, &b, 1) == exepack::Status::BadData);
        VecSink s;
        CHECK(exepack::write_copy(src, in, 0, s) == exepack::Status::BadData);
    }
    // Not packed / not a program
    Bytes plain = make_exe(img, 37, true);
    plain[plain.size() - 41] = 'X';     // the "B" of "RB"
    dax::MemorySource s2(plain.data(), static_cast<uint32_t>(plain.size()));
    exepack::Info in;
    CHECK(exepack::parse(s2, in) == exepack::Status::Ok);
    // (not packed: read as it is, the file's own offsets - Dark Queen's DQK.EXE)
    CHECK(in.plain && !in.copy_at && in.image_size == plain.size() && in.file_size == plain.size());
    uint8_t pb[4];
    CHECK(exepack::read(s2, in, 0, pb, 2) == exepack::Status::Ok && pb[0] == 'M' && pb[1] == 'Z');
    CHECK(exepack::read(s2, in, static_cast<uint32_t>(plain.size()) - 2, pb, 4) == exepack::Status::BadData);
    {
        VecSink ps;
        CHECK(exepack::write_copy(s2, in, 0, ps) == exepack::Status::NotPacked);
    }
    const Bytes junk(100, 7);
    dax::MemorySource s3(junk.data(), static_cast<uint32_t>(junk.size()));
    CHECK(exepack::parse(s3, in) == exepack::Status::NotExe);
}

// ---- Screen frame ----------------------------------------------------------
static void test_layout()
{
    // Tiles: tile n, pixel (row r, column x) = (n + r + x) % 16 (make_picture)
    const Bytes file = make_dax({{201, Bytes(10, 0)}, {202, make_picture(8, 1, 40, 0, 0)}, {203, make_picture(8, 2, 40, 0, 0)}});
    dax::MemorySource dsrc(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(dsrc, idx) == dax::Status::Ok);
    static layout::Tiles t;
    CHECK(!layout::load_tiles(dsrc, idx, 203, t));     // 16 pixels wide
    CHECK(!layout::load_tiles(dsrc, idx, 201, t));
    CHECK(layout::load_tiles(dsrc, idx, 202, t) && t.loaded);
    CHECK(t.px[5][0] == 5 && t.px[5][9] == 7 && t.px[39][63] == (39 + 14) % 16);

    // A program whose data segment holds the tables: value = cell % 10
    // (view tables % 20)
    profile::Profile p{};
    p.data_base = 0x100;
    p.frame = {0x10, 0x40, 0x70, 0xA0, 0xC0, 0xE0, 0x100, 0x110, 0x120, 0x130, 0x140, 0x160, 0x180};
    Bytes img(0x400, 0);
    auto fill = [&](uint16_t at, int n, int mod) {
        for (int i = 0; i < n; ++i) img[p.data_base + at + i] = static_cast<uint8_t>(i % mod);
    };
    fill(0x10, 40, 10); fill(0x40, 40, 10); fill(0x70, 40, 10); fill(0xA0, 24, 10); fill(0xC0, 24, 10);
    fill(0xE0, 17, 10); fill(0x100, 15, 20); fill(0x110, 15, 20); fill(0x120, 15, 20); fill(0x130, 15, 20);
    fill(0x140, 23, 10); fill(0x160, 23, 10); fill(0x180, 23, 10);
    for (int k = 0; k < 0x100; ++k) img[k] = static_cast<uint8_t>(k * 3);     // code before DS
    const Bytes exe = make_exe(img, 0x100, true);     // code kept unpacked
    dax::MemorySource esrc(exe.data(), static_cast<uint32_t>(exe.size()));
    exepack::Info in;
    CHECK(exepack::parse(esrc, in) == exepack::Status::Ok);
    static layout::Tables tb;
    CHECK(layout::load_tables(esrc, in, p, tb) == layout::Status::Ok && tb.loaded);
    CHECK(tb.top[13] == 3 && tb.left[23] == 3 && tb.view_top[14] == 14 && tb.combat_right[22] == 2);

    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    auto at = [&](int x, int y) { return px[y * pic::kScreenW + x]; };
    // Expected pixel of tile n at (x, y) inside it; 13 is masked
    auto tp = [](int n, int x, int y) { return (n + y + x) % 16; };

    c.clear(9);
    layout::outer(c, tb, t);
    // top row, column 7: tile 30 + 7; pixel (2, 1)
    CHECK(at(7 * 8 + 2, 1) == tp(37, 2, 1));
    // left column, row 12 (value 2): tile 32
    CHECK(at(3, 12 * 8 + 4) == tp(32, 3, 4));
    // right column 39, row 5: tile 35
    CHECK(at(39 * 8 + 6, 5 * 8 + 0) == tp(35, 6, 0));
    // bottom row 23, column 21: tile 31
    CHECK(at(21 * 8 + 1, 23 * 8 + 1) == tp(31, 1, 1));
    // inside cleared, row 24 untouched
    CHECK(at(100, 100) == 0 && at(100, 24 * 8 + 3) == 9);
    // Pixels of colour 13 aren't drawn: top col 6 = tile 36, pixel (5, 4)
    // is (36 + 4 + 5) % 16 = 13
    CHECK(at(6 * 8 + 5, 4) == 9 && at(6 * 8 + 4, 4) == tp(36, 4, 4));

    c.clear(9);
    layout::explore(c, tb, t);
    CHECK(at(10 * 8 + 1, 16 * 8 + 1) == tp(30, 1, 1));            // bar row 16, col 10 (value 0)
    CHECK(at(16 * 8 + 2, 5 * 8 + 2) == tp(35, 2, 2));             // split col 16, row 5
    CHECK(at(9 * 8 + 0, 2 * 8 + 1) == tp(29, 0, 1));              // view top, col 9: 20 + 9
    CHECK(at(2 * 8 + 4, 12 * 8 + 0) == tp(32, 4, 0));             // view left, row 12: 20 + 12
    CHECK(at(14 * 8 + 0, 3 * 8 + 0) == tp(23, 0, 0));             // view right, row 3
    CHECK(at(8 * 8 + 4, 8 * 8 + 4) == 0);                         // the 3D view, cleared

    // The portrait box (v0.84.0): the 3D view's frame tiles moved
    c.clear(9);
    layout::picture_frame(c, tb, t, 26, 1);
    CHECK(at(33 * 8 + 0, 1 * 8 + 1) == tp(29, 0, 1));             // top, col 26 + 7: view top 9
    CHECK(at(26 * 8 + 4, 11 * 8 + 0) == tp(32, 4, 0));            // left, row 1 + 10: view left 12
    CHECK(at(38 * 8 + 0, 2 * 8 + 0) == tp(23, 0, 0));             // right, row 2: view right 3
    CHECK(at(32 * 8 + 4, 7 * 8 + 4) == 9);                         // inside: untouched

    c.clear(9);
    layout::combat(c, tb, t);
    CHECK(at(22 * 8 + 1, 7 * 8 + 1) == tp(37, 1, 1));
    CHECK(at(5 * 8 + 1, 22 * 8 + 1) == tp(35, 1, 1));             // bottom bar on row 22
    CHECK(at(5, 23 * 8 + 2) == 0 && at(5, 24 * 8 + 2) == 9);

    // Values that can't be tiles: refused
    img[p.data_base + 0x10 + 4] = 10;
    const Bytes exe2 = make_exe(img, 0x100, true);
    dax::MemorySource e2(exe2.data(), static_cast<uint32_t>(exe2.size()));
    CHECK(exepack::parse(e2, in) == exepack::Status::Ok);
    CHECK(layout::load_tables(e2, in, p, tb) == layout::Status::BadTables && !tb.loaded);

    // Pool of Radiance: boxes drawn with tiles 20 / 21 / 22 (no tables read)
    {
        profile::Profile pp{};
        pp.variant.box[0] = 20; pp.variant.box[1] = 21; pp.variant.box[2] = 22;
        static layout::Tables bt;
        CHECK(layout::load_tables(e2, in, pp, bt) == layout::Status::Ok && bt.loaded && bt.box[1] == 21);
        auto is = [&](int col, int row, int n) { return at(col * 8 + 1, row * 8 + 2) == tp(n, 1, 2); };
        c.clear(9);
        layout::explore(c, bt, t);
        CHECK(is(0, 0, 20) && is(16, 0, 20) && is(39, 0, 20) && is(5, 0, 22) && is(30, 0, 22));
        CHECK(is(0, 5, 21) && is(16, 5, 21) && is(39, 5, 21) && is(16, 16, 20) && is(0, 16, 20) && is(20, 16, 22));
        CHECK(is(0, 20, 21) && is(39, 23, 20) && is(10, 23, 22));
        CHECK(is(2, 2, 20) && is(14, 14, 20) && is(8, 2, 22) && is(2, 8, 21) && is(14, 8, 21));
        CHECK(at(16 * 8 + 1, 20 * 8 + 2) == 0 && at(1 * 8 + 1, 1 * 8 + 2) == 0);   // inside: black
        c.clear(9);
        layout::picture_frame(c, bt, t, 27, 0);
        CHECK(is(27, 0, 20) && is(39, 12, 20) && is(30, 0, 22) && is(27, 5, 21) && is(39, 5, 21) && is(30, 12, 22));
        c.clear(9);
        layout::combat(c, bt, t);
        CHECK(is(22, 0, 20) && is(22, 22, 20) && is(22, 9, 21) && is(10, 22, 22) && at(5, 23 * 8 + 2) == 0);
        c.clear(9);
        const uint8_t bars[2] = {4, 0};
        layout::credits(c, bt, t, bars);
        CHECK(is(0, 24, 20) && is(39, 4, 20) && is(10, 4, 22) && is(10, 24, 22) && is(0, 10, 21));
    }

    // Secret of the Silver Blades: 64 tiles, 0-19 and 40-59 kept; bars
    // drawn with 55 / 52 53 54, the view frame 59 / 56 57 58
    {
        const Bytes f2 = make_dax({{202, make_picture(8, 1, 64, 0, 0)}});
        dax::MemorySource s2(f2.data(), static_cast<uint32_t>(f2.size()));
        static dax::Index i2;
        CHECK(dax::read_index(s2, i2) == dax::Status::Ok);
        static layout::Tiles st;
        CHECK(layout::load_tiles(s2, i2, 202, st, 40) && st.count == 40 && st.first == 40);
        CHECK(st.px[19][0] == 19 % 16 && st.px[20][0] == 40 % 16 && st.px[39][63] == (59 + 14) % 16);
        CHECK(st.slot(5) == 5 && st.slot(25) == -1 && st.slot(52) == 32 && st.slot(60) == -1 && st.tile_of(32) == 52);
        profile::Profile sp{};
        const uint8_t sb[8] = {55, 52, 53, 54, 59, 56, 57, 58};
        memcpy(sp.variant.bars, sb, sizeof sb);
        static layout::Tables bt;
        CHECK(layout::load_tables(e2, in, sp, bt) == layout::Status::Ok && bt.loaded && bt.bars[6] == 57 && !bt.box[0]);
        auto is = [&](int col, int row, int n) { return at(col * 8 + 1, row * 8 + 2) == tp(n, 1, 2); };
        c.clear(9);
        layout::explore(c, bt, st);
        CHECK(is(0, 0, 55) && is(16, 0, 55) && is(39, 0, 55) && is(20, 16, 55) && is(0, 23, 55) && is(16, 16, 55));
        CHECK(is(0, 1, 52) && is(0, 2, 53) && is(0, 15, 54) && is(0, 17, 52) && is(0, 22, 54) && is(39, 15, 54));
        CHECK(is(16, 1, 52) && is(16, 8, 53) && is(16, 15, 54) && is(39, 20, 53));
        CHECK(is(2, 2, 59) && is(14, 14, 59) && is(8, 2, 59) && is(2, 3, 56) && is(14, 8, 57) && at(2 * 8 + 2, 13 * 8 + 2) == tp(58, 2, 2));
        CHECK(at(1 * 8 + 1, 5 * 8 + 2) == 0 && at(8 * 8 + 1, 8 * 8 + 2) == 0);   // the gap and the view: black
        c.clear(9);
        layout::picture_frame(c, bt, st, 26, 1);
        CHECK(is(26, 1, 59) && is(38, 13, 59) && is(26, 2, 56) && is(38, 7, 57) && at(26 * 8 + 2, 12 * 8 + 2) == tp(58, 2, 2));
        c.clear(9);
        const uint8_t rows[2] = {1, 0};
        layout::credits(c, bt, st, rows);
        CHECK(is(10, 1, 55) && is(10, 23, 55) && is(0, 2, 53) && is(39, 22, 53) && at(10 * 8 + 1, 2) == 0);
        c.clear(9);
        layout::combat(c, bt, st);
        CHECK(is(10, 0, 55) && is(10, 22, 55) && is(22, 1, 52) && is(22, 10, 53) && is(39, 21, 54));
        // Its profile: Curse's script opcodes but 0x3C (none) and 0x41 (2);
        // the font in 8X8D5; playable (v0.117.0)
        const profile::Profile* sec = profile::find(games::Game::SecretOfTheSilverBlades, 72097, 79824);
        CHECK(sec && sec->ecl_ops && sec->ecl_ops->sizes[0x41] == 2 && sec->ecl_ops->sizes[0x3C] == 0 &&
              sec->ecl_ops->sizes[0x2E] == 5 && sec->ecl_ops->sizes[0x42] == ecl::kUnknown);
        CHECK(sec && !strcmp(sec->font_file, "8X8D5.DAX") && sec->variant.tile_window == 40 && sec->party.count == 13 &&
              sec->ecl_ops->area_by_block && sec->start_script == 17 && sec->variant.bigpic_from == 0x70);
        CHECK(profile::ready(games::Game::SecretOfTheSilverBlades));
        // Resist Fire / Resist Cold halve their damage (+3 on the save) in
        // every DAX game: each program's effect handler 0x14 / 0x0A (the
        // handler table's entries - Darkness 0xA7E6, Treasures 0x9E30, Death
        // Knights 0xBE7E, Secret 0x87E6, Champions 0x6B94, Curse 0x6FC0).
        // Until v0.216.4 only PoolRad, Curse and Gateway had them (Death
        // Knights' Soth, 2026-11-24: Resist Fire did nothing)
        for (games::Game g : {games::Game::PoolOfRadiance, games::Game::CurseOfTheAzureBonds,
                              games::Game::SecretOfTheSilverBlades, games::Game::PoolsOfDarkness,
                              games::Game::GatewayToTheSavageFrontier, games::Game::TreasuresOfTheSavageFrontier,
                              games::Game::ChampionsOfKrynn, games::Game::DeathKnightsOfKrynn,
                              games::Game::DarkQueenOfKrynn}) {     // (the Queen's: DQK.EXE 0x4E084 / 0x4E1A3)
            const profile::Profile* p = profile::first(g);
            CHECK(p && p->fight.facts.mon.resist_fire == 0x14 && p->fight.facts.mon.resist_cold == 0x0A);
        }
        // Pools of Darkness: playable (v0.141.0); GAME.EXE; its scripts'
        // operand counts (darkness_facts.md 2); VGA pictures
        const profile::Profile* dk = profile::find(games::Game::PoolsOfDarkness, 64203, 72784);
        CHECK(dk && !strcmp(dk->program, "GAME.EXE") && dk->data_base == 0x9E70 && dk->variant.vga &&
              profile::ready(games::Game::PoolsOfDarkness));
        CHECK(dk && dk->ecl_ops->sizes[0x0C] == 4 && dk->ecl_ops->sizes[0x1D] == 0 &&
              dk->ecl_ops->sizes[0x27] == ecl::kCount4 && dk->ecl_ops->sizes[0x31] == ecl::kCount2 &&
              dk->ecl_ops->end_op == 0x23 && dk->ecl_ops->sizes[0x22] == 0 &&
              dk->ecl_ops->sizes[0x21] == 2 && dk->ecl_ops->sizes[0x37] == 2 && dk->ecl_ops->sizes[0x41] == 2 &&
              dk->ecl_ops->sizes[0x2E] == 5);
        // kCount4: 4 operands, then as many as the 4th says (Darkness's
        // TREASURE: 3 coins, 2 items 0xFF and 7)
        if (dk) {
            const uint8_t code[] = {0x27, 0, 5, 0, 6, 0, 7, 0, 2, 0, 0xFF, 0, 7, 0x00};
            ecl::Insn in;
            CHECK(ecl::decode(code, sizeof code, 0, *dk->ecl_ops, in) && in.count == 6 && in.ops[5].low == 7 &&
                  in.next == 13);
        }
    }

    // The known release is found only by both sizes
    CHECK(profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432) != nullptr);
    CHECK(profile::find(games::Game::PoolOfRadiance, 65231, 68592) != nullptr);
    CHECK(profile::ready(games::Game::CurseOfTheAzureBonds) && profile::ready(games::Game::PoolOfRadiance));   // (Pool plays: v0.85.0)
    CHECK(profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62400) == nullptr);
    CHECK(profile::find(games::Game::PoolOfRadiance, 57789, 62432) == nullptr);
    CHECK(profile::program_name(games::Game::CurseOfTheAzureBonds) != nullptr);
}

// ---- Text ------------------------------------------------------------------
// A font whose glyph g is a solid block with g's bits in row 0, so what was
// printed can be read back from the canvas.
static void make_test_font(font::Font& f)
{
    for (int g = 0; g < font::kGlyphs; ++g)
        for (int r = 0; r < 8; ++r) f.glyph[g][r] = r == 0 ? static_cast<uint8_t>(g) : 0xFF;
    f.loaded = true;
}

// The character printed at a cell: '.' if blank (all paper), '?' if unknown
static char cell_char(const pic::Canvas& c, int col, int row)
{
    const uint8_t* p = c.px + row * 8 * c.w + col * 8;
    if (p[c.w * 3] == 0) return '.';   // row 3 of the glyph is ink unless blank
    int g = 0;
    for (int b = 0; b < 8; ++b)
        if (p[b] != 0) g |= 0x80 >> b;
    if (g == 32) return ' ';
    if (g >= 1 && g <= 26) return static_cast<char>('A' + g - 1);
    if (g >= 33 && g < 64) return static_cast<char>(g);
    return '?';
}

static std::string row_text(const pic::Canvas& c, int row, int x0, int x1)
{
    std::string s;
    for (int x = x0; x <= x1; ++x) s += cell_char(c, x, row);
    return s;
}

static void test_text()
{
    static font::Font f;
    make_test_font(f);
    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(7);

    // A 10 x 3 window at columns 2-11, rows 5-7
    const text::Region r{2, 5, 11, 7};
    text::Writer w;
    text::begin(w, c, "ONE TWO THREE, FOUR! FIVE SIX ABCDEFGHIJKLMN END", r, 15, true);
    CHECK(w.state == text::State::Writing);
    CHECK(c.px[5 * 8 * c.w + 2 * 8] == 0 && c.px[4 * 8 * c.w + 2 * 8] == 7);   // area cleared, not outside
    CHECK(text::step(w, c, f, 3) == text::State::Writing);
    CHECK(row_text(c, 5, 2, 11) == "ONE.......");
    CHECK(text::step(w, c, f, -1) == text::State::PageFull);
    CHECK(row_text(c, 5, 2, 11) == "ONE TWO ..");      // "THREE, " doesn't fit with its space
    CHECK(row_text(c, 6, 2, 11) == "THREE, ...");      // punctuation stays with its word
    CHECK(row_text(c, 7, 2, 11) == "FOUR! ....");      // "FIVE " would fit only without its space
    text::next_page(w, c);
    CHECK(row_text(c, 5, 2, 11) == "..........");
    CHECK(text::step(w, c, f, -1) == text::State::Done);
    CHECK(row_text(c, 5, 2, 11) == "FIVE SIX ."); // the leading space was dropped
    CHECK(row_text(c, 6, 2, 11) == "ABCDEFGHIJ");      // too long for a line: broken
    CHECK(row_text(c, 7, 2, 11) == "KLMN END..");
    CHECK(w.col == 10 && w.row == 7);
    // The next text goes on from the cursor
    text::begin(w, c, "XY", r, 15, false);
    CHECK(text::step(w, c, f, -1) == text::State::Done);
    CHECK(row_text(c, 7, 2, 11) == "KLMN ENDXY");
    CHECK(w.col == 2 && w.row == 8);                   // filled the line: cursor wraps
    text::begin(w, c, "", r, 15, false);
    CHECK(w.state == text::State::Done);

    // Pascal strings
    Bytes b = {5, 'H', 'E', 'L', 'L', 'O', 3, 'A', 1, 'B', 0, 9, 'S', 'H'};
    dax::MemorySource src(b.data(), static_cast<uint32_t>(b.size()));
    char out[text::kMaxString];
    CHECK(text::read_pascal(src, 0, out, sizeof out) && strcmp(out, "HELLO") == 0);
    CHECK(!text::read_pascal(src, 6, out, sizeof out));      // a control byte
    CHECK(!text::read_pascal(src, 10, out, sizeof out));     // empty
    CHECK(!text::read_pascal(src, 11, out, sizeof out));     // runs past the end
    CHECK(!text::read_pascal(src, 0, out, 4));               // too long for the buffer
    // ... and from a packed program
    Bytes img(0x200, 0);
    const char* msg = "Press any key";
    img[0x150] = static_cast<uint8_t>(strlen(msg));
    memcpy(&img[0x151], msg, strlen(msg));
    const Bytes exe = make_exe(img, 0x40, true);
    dax::MemorySource es(exe.data(), static_cast<uint32_t>(exe.size()));
    exepack::Info in;
    CHECK(exepack::parse(es, in) == exepack::Status::Ok);
    CHECK(text::read_pascal(es, in, 0x150, out, sizeof out) && strcmp(out, msg) == 0);
    CHECK(!text::read_pascal(es, in, 0x1F0, out, sizeof out));
    // C strings (text::kCString: Dark Queen's words) - from a source and a plain program
    {
        Bytes cb = {'L', 'o', 'a', 'd', ' ', 'G', 'a', 'm', 'e', 0, 0, 'X', 1, 0, 'Y', 'Z'};
        dax::MemorySource cs(cb.data(), static_cast<uint32_t>(cb.size()));
        CHECK(text::read_pascal(cs, text::kCString | 0, out, sizeof out) && strcmp(out, "Load Game") == 0);
        CHECK(text::read_pascal(cs, text::kCString | 5, out, sizeof out) && strcmp(out, "Game") == 0);
        CHECK(!text::read_pascal(cs, text::kCString | 10, out, sizeof out));    // empty
        CHECK(!text::read_pascal(cs, text::kCString | 11, out, sizeof out));    // a control byte
        CHECK(!text::read_pascal(cs, text::kCString | 14, out, sizeof out));    // no NUL before the end
        CHECK(!text::read_pascal(cs, text::kCString | 0, out, 9));              // too long for the buffer
        // a plain MZ program (no EXEPACK header where CS points): offsets are the file's
        Bytes plain(0x200, 0);
        plain[0] = 'M', plain[1] = 'Z', plain[8] = 2;          // a 32-byte header
        plain[0x16] = 0x00, plain[0x17] = 0x10;                // CS far past the file
        memcpy(&plain[0x120], "Begin Adventuring", 18);
        dax::MemorySource ps(plain.data(), static_cast<uint32_t>(plain.size()));
        exepack::Info pi;
        CHECK(exepack::parse(ps, pi) == exepack::Status::Ok && pi.plain);
        CHECK(text::read_pascal(ps, pi, text::kCString | 0x120, out, sizeof out) && strcmp(out, "Begin Adventuring") == 0);
        CHECK(!text::read_pascal(ps, pi, text::kCString | 0x200, out, sizeof out));
    }
}

static void test_menu()
{
    static font::Font f;
    make_test_font(f);
    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(7);
    text::Menu m;
    text::build(m, "DO: ", "Area Cast View 2nd");
    CHECK(m.count == 4);
    CHECK(m.start[0] == 0 && m.end[0] == 3 && m.start[1] == 5 && m.end[1] == 8 && m.start[3] == 15 && m.end[3] == 17);
    CHECK(text::key(m, 2) == 'V' && text::key(m, 3) == '2' && text::key(m, 4) == 0);
    // Hits: the prompt is 4 columns; a choice's trailing space belongs to it
    CHECK(text::hit(m, 3) == -1 && text::hit(m, 4) == 0 && text::hit(m, 8) == 0 && text::hit(m, 9) == 1);
    CHECK(text::hit(m, 21) == 3 && text::hit(m, 22) == -1);
    m.selected = 1;
    text::draw(c, f, m);
    const int y = text::kMenuRow * 8 + 3;      // a solid row of every glyph
    auto at = [&](int col) { return c.px[y * c.w + col * 8]; };
    CHECK(at(0) == 13);                        // prompt colour
    CHECK(at(4) == 15 && at(5) == 10);         // key letter, rest of the word
    CHECK(at(9) == 0 && at(12) == 0);          // the chosen word: reversed (black ink)
    CHECK(c.px[(text::kMenuRow * 8) * c.w + 9 * 8 + 7] == 15 || c.px[(text::kMenuRow * 8) * c.w + 9 * 8] == 15);
    CHECK(at(19) == 15 && at(20) == 10);       // "2" is a key, "n" isn't
    CHECK(at(30) == 0 && c.px[(text::kMenuRow * 8 - 1) * c.w] == 7);   // rest of row 24 cleared, row 23 untouched
}

static void test_lightning()
{
    // Nothing at first; within 4 s a run of 1-3 flashes 9, 11, 15, 11, 9
    lightning::State s;
    CHECK(lightning::colour(s, 1000) == -1);
    uint32_t t = 1000;
    while (t < 6000 && lightning::colour(s, t) < 0) t += 10;
    CHECK(t < 1000 + 4000 + 20 && t >= 2000);
    CHECK(lightning::colour(s, t) == 9 && lightning::colour(s, t + 160) == 11 && lightning::colour(s, t + 260) == 15 &&
          lightning::colour(s, t + 310) == 11 && lightning::colour(s, t + 410) == 9);
    // Then more flashes (up to 3) and a gap of 1-4 s with nothing
    int flashes = 1;
    uint32_t u = t + 560;
    int c = lightning::colour(s, u);
    while (c == 9) {
        ++flashes;
        u += 560;
        c = lightning::colour(s, u);
    }
    CHECK(c == -1 && flashes >= 1 && flashes <= 3);
    CHECK(lightning::colour(s, u + 900) == -1);
}

static void test_printcalls()
{
    // A fake overlay: code segment at 0x40, two strings, then two print calls
    Bytes ovr(0x40, 0x90);
    const uint32_t seg = 0x40;
    auto add_str = [&](const char* s) {
        const uint32_t off = static_cast<uint32_t>(ovr.size()) - seg;
        ovr.push_back(static_cast<uint8_t>(strlen(s)));
        ovr.insert(ovr.end(), s, s + strlen(s));
        return off;
    };
    const uint32_t a = add_str("credits"), b2 = add_str("by: someone");
    const uint32_t calls = static_cast<uint32_t>(ovr.size());
    auto call = [&](int col, int row, int fg, int bg, uint32_t off) {
        const uint8_t blk[printcalls::kBlock] = {
            0xB0, (uint8_t)col, 0x50, 0xB0, (uint8_t)row, 0x50, 0xB0, (uint8_t)fg, 0x50, 0xB0, (uint8_t)bg, 0x50,
            0x8D, 0x7E, 0xDB, 0x16, 0x57, 0xBF, (uint8_t)(off & 0xFF), (uint8_t)(off >> 8), 0x0E, 0x57,
            0x9A, 1, 2, 3, 4, 0x9A, 5, 6, 7, 8};
        ovr.insert(ovr.end(), blk, blk + sizeof blk);
    };
    call(2, 1, 10, 0, a);
    call(9, 2, 11, 0, b2);
    ovr.push_back(0x89);    // mov sp, bp ... the end
    ovr.insert(ovr.end(), 40, 0);
    dax::MemorySource src(ovr.data(), static_cast<uint32_t>(ovr.size()));
    printcalls::Line l[8];
    CHECK(printcalls::read(src, calls, seg, l, 8) == 2);
    CHECK(l[0].row == 1 && l[0].col == 2 && l[0].fg == 10 && strcmp(l[0].s, "credits") == 0);
    CHECK(l[1].row == 2 && l[1].col == 9 && l[1].fg == 11 && strcmp(l[1].s, "by: someone") == 0);
    CHECK(printcalls::read(src, calls, seg, l, 1) == 1);
    CHECK(printcalls::read(src, calls + 1, seg, l, 8) == 0);     // not on a call
    CHECK(printcalls::read(src, calls, seg + 3, l, 8) == 0);     // strings don't read
    // Pool of Radiance's 29-byte calls: no background push
    const uint32_t calls29 = static_cast<uint32_t>(ovr.size());
    auto call29 = [&](int col, int row, int fg, uint32_t off) {
        const uint8_t blk[printcalls::kBlockNoBack] = {
            0xB0, (uint8_t)col, 0x50, 0xB0, (uint8_t)row, 0x50, 0xB0, (uint8_t)fg, 0x50,
            0x8D, 0x7E, 0xDB, 0x16, 0x57, 0xBF, (uint8_t)(off & 0xFF), (uint8_t)(off >> 8), 0x0E, 0x57,
            0x9A, 1, 2, 3, 4, 0x9A, 5, 6, 7, 8};
        ovr.insert(ovr.end(), blk, blk + sizeof blk);
    };
    call29(5, 1, 10, b2);
    call29(26, 3, 14, a);
    ovr.push_back(0x89);
    ovr.insert(ovr.end(), 40, 0);
    dax::MemorySource src2(ovr.data(), static_cast<uint32_t>(ovr.size()));
    CHECK(printcalls::read(src2, calls29, seg, l, 8, printcalls::kBlockNoBack) == 2);
    CHECK(l[0].col == 5 && l[0].row == 1 && l[0].fg == 10 && l[0].bg == 0 && strcmp(l[0].s, "by: someone") == 0);
    CHECK(l[1].col == 26 && l[1].row == 3 && l[1].fg == 14 && strcmp(l[1].s, "credits") == 0);
    CHECK(printcalls::read(src2, calls29, seg, l, 8) == 0);                       // not 32-byte calls
    CHECK(printcalls::read(src2, calls29, seg, l, 8, 30) == 0);                   // no such size
}

// ---- Icons -----------------------------------------------------------------
// A DIB icon image: pixel (x, y) colour from col(x, y) (RGB; for paletted
// images an index), see-through where clear(x, y)
static Bytes make_dib(int w, int bits, uint32_t (*col)(int, int), bool (*clear)(int, int), bool alpha)
{
    Bytes b;
    const int colours = bits <= 8 ? 1 << bits : 0;
    put32(b, 40); put32(b, w); put32(b, w * 2); put16(b, 1); put16(b, bits); put32(b, 0);
    put32(b, 0); put32(b, 0); put32(b, 0); put32(b, colours); put32(b, 0);
    for (int i = 0; i < colours; ++i) {      // palette: index i = grey-ish (i*16, i, 255-i)
        b.push_back(static_cast<uint8_t>(255 - i)); b.push_back(static_cast<uint8_t>(i)); b.push_back(static_cast<uint8_t>(i * 16)); b.push_back(0);
    }
    const int stride = ((w * bits + 31) / 32) * 4, mstride = ((w + 31) / 32) * 4;
    for (int y = w - 1; y >= 0; --y) {       // bottom-up
        Bytes row(stride, 0);
        for (int x = 0; x < w; ++x) {
            const uint32_t c = col(x, y);
            if (bits == 32) { row[x*4] = c & 0xFF; row[x*4+1] = (c >> 8) & 0xFF; row[x*4+2] = (c >> 16) & 0xFF; row[x*4+3] = alpha ? (clear(x, y) ? 0 : 200) : 0; }
            else if (bits == 24) { row[x*3] = c & 0xFF; row[x*3+1] = (c >> 8) & 0xFF; row[x*3+2] = (c >> 16) & 0xFF; }
            else if (bits == 8) row[x] = static_cast<uint8_t>(c);
            else if (bits == 4) row[x / 2] |= static_cast<uint8_t>((c & 15) << ((x & 1) ? 0 : 4));
            else row[x / 8] |= static_cast<uint8_t>((c & 1) << (7 - (x & 7)));
        }
        b.insert(b.end(), row.begin(), row.end());
    }
    for (int y = w - 1; y >= 0; --y) {
        Bytes row(mstride, 0);
        for (int x = 0; x < w; ++x)
            if (clear(x, y)) row[x / 8] |= static_cast<uint8_t>(0x80 >> (x & 7));
        b.insert(b.end(), row.begin(), row.end());
    }
    return b;
}

static uint32_t col_rgb(int x, int y) { return static_cast<uint32_t>(x * 4) << 16 | static_cast<uint32_t>(y * 4) << 8 | 0x33; }
static uint32_t col_idx(int x, int y) { return static_cast<uint32_t>((x + y) & 15); }
static bool clear_corner(int x, int y) { return x < 2 && y < 2; }

static Bytes make_ico(const std::vector<std::pair<int, Bytes>>& imgs)
{
    Bytes b;
    put16(b, 0); put16(b, 1); put16(b, static_cast<uint32_t>(imgs.size()));
    uint32_t off = 6 + 16 * static_cast<uint32_t>(imgs.size());
    for (const auto& im : imgs) {
        b.push_back(static_cast<uint8_t>(im.first)); b.push_back(static_cast<uint8_t>(im.first));
        b.push_back(0); b.push_back(0); put16(b, 1); put16(b, 32);
        put32(b, static_cast<uint32_t>(im.second.size())); put32(b, off);
        off += static_cast<uint32_t>(im.second.size());
    }
    for (const auto& im : imgs) b.insert(b.end(), im.second.begin(), im.second.end());
    return b;
}

// A minimal PE with one resource section: RT_ICON 1, 2 and RT_GROUP_ICON 1
static Bytes make_pe(const Bytes& icon1, const Bytes& icon2)
{
    const uint32_t kVa = 0x2000, kRaw = 0x200;
    Bytes rs;   // the resource section, offsets from its start
    auto dir = [&](const std::vector<std::pair<uint32_t, uint32_t>>& entries) {
        const uint32_t at = static_cast<uint32_t>(rs.size());
        for (int i = 0; i < 12; ++i) rs.push_back(0);
        put16(rs, 0); put16(rs, static_cast<uint32_t>(entries.size()));
        for (const auto& e : entries) { put32(rs, e.first); put32(rs, e.second); }
        return at;
    };
    auto patch32 = [&](uint32_t at, uint32_t v) { for (int i = 0; i < 4; ++i) rs[at + i] = static_cast<uint8_t>(v >> (i * 8)); };
    // root: type 3 -> A, type 14 -> B (patched below)
    const uint32_t root = dir({{3, 0}, {14, 0}});
    const uint32_t a = dir({{1, 0}, {2, 0}});
    const uint32_t a1 = dir({{1033, 0}}), a2 = dir({{1033, 0}});
    const uint32_t b = dir({{1, 0}});
    const uint32_t b1 = dir({{1033, 0}});
    auto data_entry = [&](uint32_t dir_at) {
        const uint32_t de = static_cast<uint32_t>(rs.size());
        for (int i = 0; i < 16; ++i) rs.push_back(0);
        patch32(dir_at + 16 + 4, de);
        return de;
    };
    const uint32_t de1 = data_entry(a1), de2 = data_entry(a2), deg = data_entry(b1);
    patch32(root + 16 + 4, 0x80000000u | a);
    patch32(root + 24 + 4, 0x80000000u | b);
    patch32(a + 16 + 4, 0x80000000u | a1);
    patch32(a + 24 + 4, 0x80000000u | a2);
    patch32(b + 16 + 4, 0x80000000u | b1);
    auto blob = [&](uint32_t de, const Bytes& data) {
        const uint32_t at = static_cast<uint32_t>(rs.size());
        rs.insert(rs.end(), data.begin(), data.end());
        patch32(de, kVa + at);
        patch32(de + 4, static_cast<uint32_t>(data.size()));
    };
    blob(de1, icon1);
    blob(de2, icon2);
    Bytes grp;
    put16(grp, 0); put16(grp, 1); put16(grp, 2);
    for (int i = 0; i < 2; ++i) {
        const Bytes& im = i ? icon2 : icon1;
        grp.push_back(0); grp.push_back(0); grp.push_back(0); grp.push_back(0); put16(grp, 1); put16(grp, 32);
        put32(grp, static_cast<uint32_t>(im.size())); put16(grp, static_cast<uint32_t>(i + 1));
    }
    blob(deg, grp);

    Bytes pe(0x40, 0);
    pe[0] = 'M'; pe[1] = 'Z'; pe[0x3C] = 0x40;
    pe.push_back('P'); pe.push_back('E'); pe.push_back(0); pe.push_back(0);
    put16(pe, 0x14C); put16(pe, 1); put32(pe, 0); put32(pe, 0); put32(pe, 0); put16(pe, 224); put16(pe, 0);
    const size_t opt = pe.size();
    pe.resize(opt + 224, 0);
    pe[opt] = 0x0B; pe[opt + 1] = 0x01;                     // PE32
    const size_t dd = opt + 96 + 2 * 8;                     // resource directory
    for (int i = 0; i < 4; ++i) { pe[dd + i] = static_cast<uint8_t>(kVa >> (i * 8)); pe[dd + 4 + i] = static_cast<uint8_t>(rs.size() >> (i * 8)); }
    const char name[8] = {'.', 'r', 's', 'r', 'c', 0, 0, 0};
    pe.insert(pe.end(), name, name + 8);
    put32(pe, static_cast<uint32_t>(rs.size())); put32(pe, kVa); put32(pe, static_cast<uint32_t>(rs.size())); put32(pe, kRaw);
    for (int i = 0; i < 16; ++i) pe.push_back(0);
    pe.resize(kRaw, 0);
    pe.insert(pe.end(), rs.begin(), rs.end());
    return pe;
}

// ---- inflate / PNG -----------------------------------------------------------
static Bytes inflate_pattern()
{
    Bytes d;
    for (int i = 0; i < 1200; ++i) d.push_back(static_cast<uint8_t>(((i * 7) ^ (i >> 4)) & 0xFF));
    for (int k = 0; k < 40; ++k) for (const char* c = "the gold box "; *c; ++c) d.push_back(static_cast<uint8_t>(*c));
    for (int k = 0; k < 3; ++k) for (int i = 0; i < 256; ++i) d.push_back(static_cast<uint8_t>(i));
    return d;
}

struct MemIn : inflate::Input {
    const uint8_t* p; size_t n, i = 0;
    MemIn(const uint8_t* d, size_t len) : p(d), n(len) {}
    int byte() override { return i < n ? p[i++] : -1; }
};
struct VecOut : inflate::Output {
    Bytes v; size_t limit = 1 << 20;
    bool put(uint8_t b) override { v.push_back(b); return v.size() < limit; }
};

// Send Logs: pack() = format byte + raw DEFLATE, as base43; our own
// inflate and a base43 decoder (as web/l/index.html does it) get it back
static void test_log_pack()
{
    std::string text = "CYD BYOG Gold Box logs\nBoard: 3.2\" ST7789 Resistive\nFirmware: 0.86.0\n";
    std::mt19937 rng(7);
    for (int i = 0; i < 400; ++i) {
        char line[120];
        snprintf(line, sizeof line, "[0:%02d:%02d] area %d script %d: free %u KB, largest block %u KB, lowest %u KB\n",
                 i / 60 % 60, i % 60, int(rng() % 5), int(rng() % 40), unsigned(60 + rng() % 40),
                 unsigned(20 + rng() % 30), unsigned(10 + rng() % 9));
        text += line;
    }
    for (int k = 0; k < 300; ++k) text += char(32 + rng() % 95);     // something that doesn't repeat
    const size_t n = text.size();
    std::vector<uint8_t> work(n + 64);
    std::vector<char> out((n + 64) * 3 / 2 + 4);
    const size_t len = logpack::pack(text.c_str(), n, work.data(), work.size(), out.data(), out.size());
    CHECK(len > 0 && len < n / 2);
    CHECK(strlen(out.data()) == len);
    // only the 43 characters
    bool alnum = true;
    for (size_t k = 0; k < len; ++k) alnum &= strchr(logpack::kAlphabet, out[k]) != nullptr;
    CHECK(alnum);
    // base43 back to bytes
    auto val = [](char c) { return int(strchr(logpack::kAlphabet, c) - logpack::kAlphabet); };
    Bytes bytes;
    size_t k = 0;
    for (; k + 3 <= len; k += 3) {
        const int v = val(out[k]) + 43 * val(out[k + 1]) + 1849 * val(out[k + 2]);
        CHECK(v <= 0xFFFF);
        bytes.push_back(uint8_t(v >> 8));
        bytes.push_back(uint8_t(v));
    }
    if (len - k == 2) bytes.push_back(uint8_t(val(out[k]) + 43 * val(out[k + 1])));
    CHECK(len - k == 0 || len - k == 2);
    CHECK(!bytes.empty() && bytes[0] == logpack::kFormat);
    static uint8_t window[inflate::kWindow];
    MemIn in(bytes.data() + 1, bytes.size() - 1);
    VecOut got;
    CHECK(inflate::raw(in, got, window));
    CHECK(std::string(got.v.begin(), got.v.end()) == text);
    // too little room: 0, never an overrun
    std::vector<uint8_t> small(200);
    CHECK(logpack::pack(text.c_str(), n, small.data(), small.size(), out.data(), out.size()) == 0);
    CHECK(logpack::base43(work.data(), 100, out.data(), 150) == 0);
    CHECK(logpack::base43(work.data(), 100, out.data(), 151) == 150);
    CHECK(logpack::base43(work.data(), 3, out.data(), 6) == 5);
}

// A Battle with storage for the most fighters (the engine's Battle has
// none of its own since v0.86.1: the fight gives it as many as it has)
static combat::Fighter g_test_fighters[2][combat::kMaxFighters];
static void fresh_battle(combat::Battle& b)
{
    static int which = 0;
    b = combat::Battle{};
    combat::Fighter* f = g_test_fighters[which ^= 1];
    for (int i = 0; i < combat::kMaxFighters; ++i) f[i] = combat::Fighter{};
    b.f = f;
    b.cap = combat::kMaxFighters;
}

// The 4-bit canvas (v0.87.0): the same drawing as a byte-a-pixel one
static void test_canvas4()
{
    static uint8_t p8[pic::kScreenW * pic::kScreenH], p4[pic::kScreenW * pic::kScreenH / 2];
    pic::Canvas c8{p8, pic::kScreenW, pic::kScreenH};
    pic::Canvas c4{p4, pic::kScreenW, pic::kScreenH, 4};
    CHECK(c4.bytes() == 32000 && c8.bytes() == 64000);
    std::mt19937 rng(9);
    c8.clear(3);
    c4.clear(3);
    for (int k = 0; k < 300; ++k) {
        const int x = int(rng() % 340) - 10, y = int(rng() % 220) - 10, w = int(rng() % 40), h = int(rng() % 30);
        const uint8_t col = uint8_t(rng() % 16);
        c8.fill(x, y, w, h, col);
        c4.fill(x, y, w, h, col);
        const int px = int(rng() % 320), py = int(rng() % 200);
        c8.set(px, py, uint8_t(k & 15));
        c4.set(px, py, uint8_t(k & 15));
    }
    // a picture (2 x 8 pixels a row, every colour, 5 is see-through)
    std::vector<uint8_t> pix(4 * 8 * 3);
    for (size_t i = 0; i < pix.size(); ++i) pix[i] = uint8_t(i * 37 + 11);
    pic::Header h;
    h.height = 3;
    h.width_cols = 1;
    h.frames = 1;
    for (int at = 0; at < 4; ++at) {
        pic::draw_pixels(pix.data(), h, c8, 33 + at, 17 + at * 5, 5, 7, 2);
        pic::draw_pixels(pix.data(), h, c4, 33 + at, 17 + at * 5, 5, 7, 2);
    }
    uint8_t row[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0};
    c8.put_row(101, 77, 16, row);
    c4.put_row(101, 77, 16, row);
    bool same = true;
    for (int y = 0; y < pic::kScreenH && same; ++y)
        for (int x = 0; x < pic::kScreenW; ++x)
            if (c8.get(x, y) != c4.get(x, y)) {
                same = false;
                printf("  canvas4: %d,%d is %d, 8-bit %d\n", x, y, c4.get(x, y), c8.get(x, y));
                break;
            }
    CHECK(same);
    uint8_t back[16];
    c4.get_row(101, 77, 16, back);
    CHECK(memcmp(back, row, 16) == 0);
}

// Treasures in 256 colours: a background picture behind clears and text
static void test_canvas_bg()
{
    static uint8_t px[pic::kScreenW * pic::kScreenH], bg[pic::kScreenW * 192];
    for (size_t i = 0; i < sizeof bg; ++i) bg[i] = uint8_t(16 + i % 6);
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(7);
    c.bg = bg;
    c.bg_rows = 192;
    c.fill(10, 180, 20, 20, 0);          // rows 180-191 the picture's, 192-199 black
    CHECK(c.get(10, 180) == bg[180 * 320 + 10] && c.get(29, 191) == bg[191 * 320 + 29]);
    CHECK(c.get(10, 192) == 0 && c.get(29, 199) == 0 && c.get(30, 185) == 7);
    c.fill(40, 40, 4, 4, 9);             // other colours as they are
    CHECK(c.get(41, 41) == 9);
    c.fill_black(40, 40, 4, 4);
    CHECK(c.get(41, 41) == 0 && c.bg == bg);
    // A glyph with bg 0: the ink, its shadow (right / under / right-under)
    // black, the picture elsewhere; f.shade's own when given
    static font::Font f;
    f = font::Font{};
    f.glyph[1][2] = 0x10;                // one pixel: column 3, row 2
    c.clear(7);
    font::draw_glyph(c, f, 1, 80, 80, 15, 0);
    CHECK(c.get(83, 82) == 15);
    CHECK(c.get(84, 82) == 0 && c.get(83, 83) == 0 && c.get(84, 83) == 0);
    CHECK(c.get(82, 82) == bg[82 * 320 + 82] && c.get(80, 80) == bg[80 * 320 + 80] && c.get(83, 81) == bg[81 * 320 + 83]);
    static uint8_t shade[64][8];
    shade[1][7] = 0x01;
    f.shade = shade;
    font::draw_glyph(c, f, 1, 80, 80, 15, 0);
    CHECK(c.get(84, 82) == bg[82 * 320 + 84] && c.get(87, 87) == 0);
    font::draw_glyph(c, f, 1, 80, 80, 15, 4);       // another paper: as before
    CHECK(c.get(84, 82) == 4);
    c.bg = nullptr;
    font::draw_glyph(c, f, 1, 80, 80, 15, 0);
    CHECK(c.get(84, 82) == 0 && c.get(80, 80) == 0);
}

// Fighters joining a fight: the spare slots, then none
// Pool's item codes and its files' Strength (v0.89.0; synthetic records)
static void test_pool_items()
{
    items::set_passive(items::kPoolPassive);
    rules::set_worn_facts(12, 0x26);
    // The Flame Tongue fixed (CYD_ITEM_FIXES): the original's record (+2,
    // 0x3D 0x16, no code) becomes +1 with the effect 0x06 (code 0x80); a
    // readied one gets the effect; the files' form is the original's; a
    // record not the sword stays as it is; off: back
    {
        static const items::FlameFix ff{0x24, 0xF1, 2, 0x16, 0x06, 0x80, 0xA3, 0xA2};
        static party::Character k;
        k = party::Character{};
        uint8_t sw[items::kRecordSize] = {};
        sw[0x2E] = 0x24; sw[0x2F] = 0xF1; sw[0x30] = 0xA3; sw[0x31] = 0x24; sw[0x32] = 2; sw[0x3D] = 0x16;
        uint8_t plain[items::kRecordSize];
        memcpy(plain, sw, sizeof plain);
        plain[0x2F] = 0;                                   // (a Long Sword +2 with no such word)
        items::set_flame_fix(&ff, true);
        CHECK(rules::add_item(k, sw) && rules::add_item(k, plain));
        CHECK(k.items[0][0x32] == 1 && k.items[0][0x30] == 0xA2 && k.items[0][0x3D] == 0x06 && k.items[0][0x3E] == 0x80);
        CHECK(k.items[1][0x32] == 2 && k.items[1][0x3D] == 0x16 && k.items[1][0x3E] == 0);
        CHECK(items::passive(k.items[0]) == items::Passive::Effect);
        k.items[0][0x34] = 1;
        rules::worn(k, 0, true);
        CHECK(k.has_affect(0x06));
        CHECK(rules::fix_items(k, true));                  // (the files)
        CHECK(k.items[0][0x32] == 2 && k.items[0][0x30] == 0xA3 && k.items[0][0x3D] == 0x16 && k.items[0][0x3E] == 0 &&
              !k.has_affect(0x06));
        CHECK(rules::fix_items(k) && k.has_affect(0x06) && k.items[0][0x3D] == 0x06);
        CHECK(!rules::fix_items(k));                       // (already so)
        items::set_flame_fix(&ff, false);
        CHECK(rules::fix_items(k) && k.items[0][0x32] == 2 && !k.has_affect(0x06));
        items::set_flame_fix(nullptr, false);
        CHECK(!rules::fix_items(k));
    }
    rules::ItemFacts f{};
    f.giant_fx = 0x26;
    f.enlarge_fx = 0x0C;
    f.friends_fx = 0x0E;
    static party::Character c;
    c = party::Character{};
    for (int i = 0; i < 6; ++i) c.rec[0x10 + i * 2] = c.rec[0x11 + i * 2] = 12;
    auto item = [&](int code, int v) {
        uint8_t* it = c.items[c.n_items++];
        memset(it, 0, items::kRecordSize);
        it[0x3D] = static_cast<uint8_t>(v);
        it[0x3E] = static_cast<uint8_t>(code);
        it[0x34] = 1;
        return c.n_items - 1;
    };
    // 0x81 / 0x86: an effect, not a ring of wizardry / girdle
    CHECK(items::passive(c.items[item(0x81, 0x3D)]) == items::Passive::Effect);
    rules::worn(c, 0, true);
    CHECK(c.n_affects == 1 && c.affects[0][0] == 0x3D && c.affects[0][3] == 12);
    rules::worn(c, 0, false);
    CHECK(c.n_affects == 0);
    // Ogre Power: 18/00 through 0x26
    const int og = item(0x83, 0x26);
    rules::WornSays says;
    rules::worn(c, og, true, &says);
    rules::stats(c, f);
    CHECK(says == rules::WornSays::Stronger && c.rec[0x11] == 18 && c.rec[0x1C] == 100);
    // written Pool's way: the record 18/00, the effect in force holding 12
    uint8_t pool[party::kPoolRecordSize] = {}, fx[party::kMaxAffects * party::kAffectSize] = {};
    party::to_pool(c, pool);
    rules::pool_stats_out(c, f, pool, fx);
    CHECK(pool[0x10] == 18 && pool[0x16] == 100 && fx[0] == 0x26 && fx[3] == 112);
    // read back: own 12, the gift 18/00
    static party::Character r;
    r = party::Character{};
    party::from_pool(pool, r);
    r.n_affects = 1;
    memcpy(r.affects[0], fx, party::kAffectSize);
    rules::pool_stats_in(r, f);
    CHECK(r.rec[0x10] == 12 && r.affects[0][3] == 101);
    rules::worn(c, og, false);
    c.items[og][0x34] = 0;
    rules::stats(c, f);
    CHECK(c.rec[0x11] == 12 && c.n_affects == 0);
    // the boulder
    const int bo = item(0x87, 0);
    CHECK(!rules::worn(c, bo, true, &says) && says == rules::WornSays::NeedGiant && !c.items[bo][0x34]);
    // item spells
    uint8_t it[items::kRecordSize] = {};
    it[0x3D] = 0x55;
    CHECK(magic::item_spell(it, true) == 0x3E && magic::item_spell(it, false) == 0x55);
    items::set_passive(nullptr);
    rules::set_worn_facts(0xFF, 0);
}

static void test_add_fighter()
{
    static combat::Battle b;
    b = combat::Battle{};
    combat::Fighter store[3];
    b.f = store;
    b.cap = 3;
    b.n = 1;
    store[1].x = 9;
    combat::Fighter* a = combat::add_fighter(b);
    CHECK(a == &store[1] && a->x == 0 && b.n == 2);
    CHECK(combat::add_fighter(b) == &store[2] && b.n == 3);
    CHECK(combat::add_fighter(b) == nullptr && b.n == 3);
}

// An indoor field past a map's 16th column / row (the Dark Queen's 28 x 28 maps; v0.217.3): a map with no
// walls gives an open field there - until then every square past 15 was wall but the party's row
static void test_field_big_map()
{
    static uint8_t planes[4 * 28 * 28];
    memset(planes, 0, sizeof planes);
    static geo::Map m;
    m = geo::Map{};
    m.big = planes;
    m.w = m.h = 28;
    m.wraps = false;
    m.loaded = true;
    static combat::Battle b;
    b = combat::Battle{};
    static combat::Tables t;
    t = combat::Tables{};
    create::Dice d(5);
    combat::build_indoors(b, t, m, 24, 21, d, false);
    // the party's block (21 + 0, 10) and the ones north / north-east of it: plain floor through
    int walls = 0;
    for (int y = 2; y < 15; ++y)
        for (int x = 18; x < 32; ++x) walls += b.ground[y][x] != 23;      // (23 = plain floor + 1)
    CHECK(walls == 0);
    // The Dark Queen's doors (DQK.EXE 0x2BD62): a walled side with its low door bit is a door, state 2 a wall
    // - the party square's east side and its neighbour's west side
    m.low_bit_doors = true;
    const int n = 28 * 28, at = 21 * 28 + 24;
    planes[at] = 0x01;                      // (plane 0: N << 4 | E)
    planes[n + at + 1] = 0x01;              // (plane 1: S << 4 | W)
    auto field = [&](uint8_t st, std::vector<uint8_t>& out) {
        planes[3 * n + at] = static_cast<uint8_t>(st << 2);
        planes[3 * n + at + 1] = static_cast<uint8_t>(st << 6);
        b = combat::Battle{};
        create::Dice d2(5);
        combat::build_indoors(b, t, m, 24, 21, d2, false);
        out.assign(&b.ground[0][0], &b.ground[0][0] + sizeof b.ground);
    };
    std::vector<uint8_t> f0, f2, f3;
    field(0, f0);
    field(2, f2);
    field(3, f3);
    CHECK(f2 == f0);                        // (shut: drawn as the plain wall)
    CHECK(f3 != f0);                        // (open: a door)
    m.big = nullptr;
}

// Quick Actions' file lines (engine/quickacts.*; Tom, 2026-11-09)
static void test_quickacts()
{
    using namespace quickacts;
    char out[2048];
    CHECK(find(nullptr, 0, "ANY") == kDefault);
    size_t n = set(nullptr, 0, "ALIAS THE BOLD ", 0x5A, out, sizeof out);
    std::string t(out, n);
    CHECK(t.rfind("#", 0) == 0);
    CHECK(t.find("\n01011010 ALIAS THE BOLD\n") != std::string::npos);
    CHECK(find(t.data(), t.size(), "alias the bold") == 0x5A);
    CHECK(find(t.data(), t.size(), "ALIAS") == kDefault);
    n = set(t.data(), t.size(), "Mary-Jo O'Neil!", 0x00, out, sizeof out);
    t.assign(out, n);
    n = set(t.data(), t.size(), "alias the bold", 0xFF, out, sizeof out);       // (replaced, kept in place)
    t.assign(out, n);
    CHECK(find(t.data(), t.size(), "ALIAS THE BOLD") == 0xFF);
    CHECK(find(t.data(), t.size(), "MARY-JO O'NEIL!") == 0x00);
    int lines = 0;
    for (char c : t) lines += c == '\n';
    CHECK(lines == 3);
    CHECK(t.find("alias the bold") < t.find("Mary-Jo"));      // (in its place, as spelt last)
    CHECK(set(t.data(), t.size(), "X", 1, out, 8) == 0);            // (too small: nothing)
    CHECK(set(t.data(), t.size(), "   ", 1, out, sizeof out) == 0); // (no name)
    char nm[kNameMax + 1];
    clean_name("A\tB\nC   ", nm);
    CHECK(std::string(nm) == "A B C");
    // A bad line (not 8 switches) is passed over, a line without its newline read
    const char* odd = "# Quick Actions 2: c\n1101 SHORT\n11111110 LAST";
    CHECK(find(odd, strlen(odd), "SHORT") == kDefault);
    CHECK(find(odd, strlen(odd), "LAST") == 0x7F);
    // The Quick tab's words (Tom, 2026-11-09): full names, each description
    // starting with its column's name and saying what unticked does; "Move",
    // never "Advance"
    for (int k = 0; k < kCols; ++k) {
        const size_t n = strlen(kName[k]);
        CHECK(n >= 4 && !strncmp(kDesc[k], kName[k], n) && kDesc[k][n] == ':');
        CHECK(strstr(kDesc[k], "Unticked") != nullptr && !strstr(kDesc[k], "Advance") && strlen(kDesc[k]) <= 110);
    }
    CHECK(!strcmp(kName[5], "Move") && !strcmp(kName[4], "Bandage First") && !strcmp(kName[6], "Turn Undead"));
    CHECK(kComputer == (kAll & ~kBandage));
    CHECK(kDefault == (kAll & ~kBandage & ~kSpells));
    // A first version's file (v0.184.0: Spl did nothing): read with Spl
    // unticked, rewritten as this version's at the next set
    const char* v1 = "# Quick Actions: Mel Mis Spl Itm Bnd Mov Trn Grd (1 ticked, 0 not), then the character's name\n"
                     "11101111 ALIAS\n00100000 DRAGONBAIT\n";
    CHECK(find(v1, strlen(v1), "ALIAS") == 0xF3);
    CHECK(find(v1, strlen(v1), "DRAGONBAIT") == 0x00);
    n = set(v1, strlen(v1), "AKABAR", 0x04, out, sizeof out);
    t.assign(out, n);
    CHECK(t.rfind("# Quick Actions 2:", 0) == 0);
    CHECK(t.find("# Quick Actions:") == std::string::npos);
    CHECK(find(t.data(), t.size(), "ALIAS") == 0xF3);
    CHECK(find(t.data(), t.size(), "DRAGONBAIT") == 0x00);
    CHECK(find(t.data(), t.size(), "AKABAR") == 0x04);       // (this version's: Spl as set)
    CHECK(t.find("\n11001111 ALIAS\n") != std::string::npos);
}

static void test_inflate()
{
    static uint8_t window[inflate::kWindow];
    const Bytes want = inflate_pattern();
    for (int k = 0; k < 2; ++k) {
        const uint8_t* z = k ? kDeflateFixed : kDeflateDynamic;
        const size_t n = k ? sizeof kDeflateFixed : sizeof kDeflateDynamic;
        MemIn in(z, n);
        VecOut out;
        CHECK(inflate::raw(in, out, window));
        CHECK(out.v == want);
        // cut short: fails, never reads past the end
        MemIn shorter(z, n / 2);
        VecOut out2;
        CHECK(!inflate::raw(shorter, out2, window));
        // the output side can stop it
        MemIn again(z, n);
        VecOut out3;
        out3.limit = 100;
        CHECK(!inflate::raw(again, out3, window) && out3.v.size() == 100);
    }
    // stored block
    const Bytes stored = {0x01, 5, 0, 0xFA, 0xFF, 'h', 'e', 'l', 'l', 'o'};
    MemIn in(stored.data(), stored.size());
    VecOut out;
    CHECK(inflate::raw(in, out, window) && out.v == Bytes({'h', 'e', 'l', 'l', 'o'}));
    const Bytes bad = {0x01, 5, 0, 0xFB, 0xFF, 'h'};
    MemIn in2(bad.data(), bad.size());
    VecOut out2;
    CHECK(!inflate::raw(in2, out2, window));
}

static void put_be32(Bytes& b, uint32_t v)
{
    for (int i = 3; i >= 0; --i) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
}

static void png_chunk(Bytes& b, const char* type, const Bytes& data)
{
    put_be32(b, static_cast<uint32_t>(data.size()));
    b.insert(b.end(), type, type + 4);
    b.insert(b.end(), data.begin(), data.end());
    put_be32(b, 0);     // CRC (not checked)
}

// A PNG of w x h from raw pixel bytes (bpp bytes a pixel), each row with a
// different filter, IDAT split in two, deflate as stored blocks
static Bytes make_png(int w, int h, int colour, int bpp, const Bytes& raw, const Bytes& plte, const Bytes& trns)
{
    const size_t stride = static_cast<size_t>(w) * bpp;
    Bytes filtered;
    for (int y = 0; y < h; ++y) {
        const int f = y % 5;
        filtered.push_back(static_cast<uint8_t>(f));
        for (size_t i = 0; i < stride; ++i) {
            const int x = raw[y * stride + i];
            const int a = i >= static_cast<size_t>(bpp) ? raw[y * stride + i - bpp] : 0;
            const int b = y > 0 ? raw[(y - 1) * stride + i] : 0;
            const int c = (y > 0 && i >= static_cast<size_t>(bpp)) ? raw[(y - 1) * stride + i - bpp] : 0;
            int pred = 0;
            if (f == 1) pred = a;
            if (f == 2) pred = b;
            if (f == 3) pred = (a + b) / 2;
            if (f == 4) {
                const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
                pred = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
            }
            filtered.push_back(static_cast<uint8_t>(x - pred));
        }
    }
    Bytes z = {0x78, 0x01};
    for (size_t at = 0; at < filtered.size(); at += 1000) {
        const size_t n = filtered.size() - at < 1000 ? filtered.size() - at : 1000;
        z.push_back(at + n >= filtered.size() ? 1 : 0);
        put16(z, static_cast<uint32_t>(n));
        put16(z, static_cast<uint32_t>(~n & 0xFFFF));
        z.insert(z.end(), filtered.begin() + static_cast<long>(at), filtered.begin() + static_cast<long>(at + n));
    }
    put_be32(z, 0);   // adler32 (not checked)
    Bytes pngb = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    Bytes ihdr;
    put_be32(ihdr, static_cast<uint32_t>(w));
    put_be32(ihdr, static_cast<uint32_t>(h));
    ihdr.push_back(8); ihdr.push_back(static_cast<uint8_t>(colour)); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    png_chunk(pngb, "IHDR", ihdr);
    if (!plte.empty()) png_chunk(pngb, "PLTE", plte);
    if (!trns.empty()) png_chunk(pngb, "tRNS", trns);
    const size_t half = z.size() / 2;
    png_chunk(pngb, "IDAT", Bytes(z.begin(), z.begin() + static_cast<long>(half)));
    png_chunk(pngb, "IDAT", Bytes(z.begin() + static_cast<long>(half), z.end()));
    png_chunk(pngb, "IEND", Bytes());
    return pngb;
}

static Bytes rgba_pattern(int w, int h)
{
    Bytes raw;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            raw.push_back(static_cast<uint8_t>(x * 3)); raw.push_back(static_cast<uint8_t>(y * 5));
            raw.push_back(static_cast<uint8_t>(x ^ y)); raw.push_back(static_cast<uint8_t>((x + y) % 3 ? 255 : 0));
        }
    return raw;
}

struct Collect {
    Bytes px;
    int w = 0, rows = 0, last_y = -1;
    bool order = true;
};
static bool collect_png(int y, const uint8_t* rgba, void* ctx)
{
    Collect& c = *static_cast<Collect*>(ctx);
    if (y != c.last_y + 1) c.order = false;
    c.last_y = y;
    c.px.insert(c.px.end(), rgba, rgba + c.w * 4);
    ++c.rows;
    return true;
}

static void test_png()
{
    static uint8_t window[inflate::kWindow];
    const int w = 37, h = 23;
    const Bytes raw = rgba_pattern(w, h);
    const Bytes img = make_png(w, h, 6, 4, raw, Bytes(), Bytes());
    dax::MemorySource s(img.data(), static_cast<uint32_t>(img.size()));
    png::Info info;
    CHECK(png::probe(s, 0, static_cast<uint32_t>(img.size()), info) && info.w == w && info.h == h && info.colour == 6);
    Collect c;
    c.w = w;
    CHECK(png::decode(s, 0, static_cast<uint32_t>(img.size()), window, collect_png, &c));
    CHECK(c.rows == h && c.order && c.px == raw);

    // palette + tRNS
    Bytes idx, plte, trns = {0, 128};
    for (int i = 0; i < 4; ++i) { plte.push_back(static_cast<uint8_t>(i * 60)); plte.push_back(10); plte.push_back(static_cast<uint8_t>(250 - i)); }
    for (int i = 0; i < 6 * 5; ++i) idx.push_back(static_cast<uint8_t>(i % 4));
    const Bytes pimg = make_png(6, 5, 3, 1, idx, plte, trns);
    dax::MemorySource ps(pimg.data(), static_cast<uint32_t>(pimg.size()));
    Collect pc;
    pc.w = 6;
    CHECK(png::decode(ps, 0, static_cast<uint32_t>(pimg.size()), window, collect_png, &pc));
    CHECK(pc.rows == 5 && pc.px[0 * 4 + 3] == 0 && pc.px[1 * 4 + 3] == 128 && pc.px[2 * 4 + 3] == 255);
    CHECK(pc.px[3 * 4] == 180 && pc.px[3 * 4 + 2] == 247);

    // damaged: a bad filter type
    Bytes bad = img;
    const size_t idat = 8 + 25;                          // first IDAT chunk
    bad[idat + 8 + 2 + 5] = 9;                           // first row's filter byte (after zlib + stored header)
    dax::MemorySource bs(bad.data(), static_cast<uint32_t>(bad.size()));
    Collect bc;
    bc.w = w;
    CHECK(!png::decode(bs, 0, static_cast<uint32_t>(bad.size()), window, collect_png, &bc));
    // interlaced: refused
    Bytes il = img;
    il[8 + 8 + 12] = 1;
    dax::MemorySource is(il.data(), static_cast<uint32_t>(il.size()));
    CHECK(!png::probe(is, 0, static_cast<uint32_t>(il.size()), info));
}

// ---- Icons -----------------------------------------------------------------
struct Rendered {
    Bytes px;
    int rows = 0, w = 0;
};
static void collect_icon(int, const uint8_t* rgba, int w, void* ctx)
{
    Rendered& r = *static_cast<Rendered*>(ctx);
    r.w = w;
    r.px.insert(r.px.end(), rgba, rgba + w * 4);
    ++r.rows;
}

static void test_icon()
{
    static uint8_t window[inflate::kWindow];
    const Bytes i16 = make_dib(16, 4, col_idx, clear_corner, false);
    const Bytes i32 = make_dib(32, 32, col_rgb, clear_corner, true);
    const Bytes i32m = make_dib(32, 32, col_rgb, clear_corner, false);   // no alpha: mask decides
    const Bytes i48 = make_dib(48, 24, col_rgb, clear_corner, false);
    const Bytes big = make_png(64, 64, 6, 4, rgba_pattern(64, 64), Bytes(), Bytes());

    const Bytes ico = make_ico({{16, i16}, {32, i32}, {48, i48}});
    dax::MemorySource s(ico.data(), static_cast<uint32_t>(ico.size()));
    icon::Found f;
    CHECK(icon::find(s, f) && f.w == 48 && f.bits == 24 && !f.png);    // the biggest
    Rendered r;
    CHECK(icon::render(s, f, 48, 48, nullptr, collect_icon, &r) && r.rows == 48 && r.w == 48);
    const uint8_t* p = r.px.data() + (5 * 48 + 7) * 4;                  // (7, 5)
    CHECK(p[0] == 28 && p[1] == 20 && p[2] == 0x33 && p[3] == 255);
    CHECK(r.px[3] == 0);                                                // see-through corner
    // halved: 2 x 2 blocks averaged; the corner block is all see-through
    Rendered half;
    CHECK(icon::render(s, f, 24, 24, nullptr, collect_icon, &half) && half.rows == 24 && half.w == 24);
    p = half.px.data() + (2 * 24 + 3) * 4;                              // source (6..7, 4..5)
    CHECK(p[0] == 26 && p[1] == 18 && p[3] == 255 && half.px[3] == 0);
    // doubled: pixels repeated
    Rendered dbl;
    CHECK(icon::render(s, f, 96, 96, nullptr, collect_icon, &dbl) && dbl.rows == 96);
    CHECK(memcmp(dbl.px.data() + (10 * 96 + 14) * 4, r.px.data() + (5 * 48 + 7) * 4, 4) == 0);
    CHECK(memcmp(dbl.px.data() + (11 * 96 + 15) * 4, r.px.data() + (5 * 48 + 7) * 4, 4) == 0);

    // 32-bit with alpha, and the 4-bit palette one, via an .ico of each
    const Bytes ico32 = make_ico({{32, i32}});
    dax::MemorySource s32(ico32.data(), static_cast<uint32_t>(ico32.size()));
    Rendered r32;
    CHECK(icon::find(s32, f) && f.bits == 32 && icon::render(s32, f, 32, 32, nullptr, collect_icon, &r32));
    p = r32.px.data() + (5 * 32 + 7) * 4;
    CHECK(p[0] == 28 && p[1] == 20 && p[3] == 200 && r32.px[3] == 0);
    const Bytes ico4 = make_ico({{16, i16}});
    dax::MemorySource s4(ico4.data(), static_cast<uint32_t>(ico4.size()));
    Rendered r4;
    CHECK(icon::find(s4, f) && f.bits == 4 && icon::render(s4, f, 16, 16, nullptr, collect_icon, &r4));
    p = r4.px.data() + (3 * 16 + 4) * 4;                                // index 7: (112, 7, 248)
    CHECK(p[0] == 112 && p[1] == 7 && p[2] == 248 && p[3] == 255);
    const Bytes icom = make_ico({{32, i32m}});
    dax::MemorySource sm(icom.data(), static_cast<uint32_t>(icom.size()));
    Rendered rm;
    CHECK(icon::find(sm, f) && icon::render(sm, f, 32, 32, nullptr, collect_icon, &rm));
    CHECK(rm.px[3] == 0 && rm.px[(10 * 32 + 10) * 4 + 3] == 255);

    // A PNG entry wins when it's the biggest; it needs the window
    const Bytes icop = make_ico({{32, i32}, {64, big}});
    dax::MemorySource sp(icop.data(), static_cast<uint32_t>(icop.size()));
    CHECK(icon::find(sp, f) && f.png && f.w == 64);
    Rendered rp;
    CHECK(!icon::render(sp, f, 64, 64, nullptr, collect_icon, &rp));
    CHECK(icon::render(sp, f, 64, 64, window, collect_icon, &rp) && rp.rows == 64);
    const Bytes want = rgba_pattern(64, 64);
    bool same = true;
    for (size_t i = 0; i < want.size(); i += 4) {
        if (want[i + 3] != rp.px[i + 3]) same = false;
        if (want[i + 3] && memcmp(&want[i], &rp.px[i], 3) != 0) same = false;
    }
    CHECK(same);
    Rendered rq;
    CHECK(icon::render(sp, f, 32, 32, window, collect_icon, &rq) && rq.rows == 32 && rq.w == 32);
    {
        // A plain PNG file (GOG's Linux installs: support/icon.png) is the image itself
        dax::MemorySource spng(big.data(), static_cast<uint32_t>(big.size()));
        icon::Found fp;
        Rendered rpng;
        CHECK(icon::find(spng, fp) && fp.png && fp.offset == 0 && fp.w == 64 && fp.h == 64);
        CHECK(icon::render(spng, fp, 64, 64, window, collect_icon, &rpng) && rpng.rows == 64);
        // An Apple .icns (GOG's Mac app.icns): its PNG entry, the ARGB one passed over
        Bytes icns = {'i', 'c', 'n', 's', 0, 0, 0, 0};
        auto entry = [&](const char* type, const Bytes& body) {
            const uint32_t n = static_cast<uint32_t>(body.size() + 8);
            icns.insert(icns.end(), type, type + 4);
            icns.push_back(static_cast<uint8_t>(n >> 24)); icns.push_back(static_cast<uint8_t>(n >> 16));
            icns.push_back(static_cast<uint8_t>(n >> 8)); icns.push_back(static_cast<uint8_t>(n));
            icns.insert(icns.end(), body.begin(), body.end());
        };
        entry("ic04", Bytes(64, 7));
        entry("ic08", big);
        const uint32_t tot = static_cast<uint32_t>(icns.size());
        icns[4] = static_cast<uint8_t>(tot >> 24); icns[5] = static_cast<uint8_t>(tot >> 16);
        icns[6] = static_cast<uint8_t>(tot >> 8); icns[7] = static_cast<uint8_t>(tot);
        dax::MemorySource sic(icns.data(), tot);
        icon::Found fi;
        Rendered ric;
        CHECK(icon::find(sic, fi) && fi.png && fi.w == 64 && fi.offset == 8 + 72 + 8);
        CHECK(icon::render(sic, fi, 64, 64, window, collect_icon, &ric) && ric.rows == 64);
    }

    // In a PE (.dll)
    const Bytes pe = make_pe(i16, i32);
    dax::MemorySource spe(pe.data(), static_cast<uint32_t>(pe.size()));
    Rendered rpe;
    CHECK(icon::find(spe, f) && f.w == 32 && icon::render(spe, f, 32, 32, nullptr, collect_icon, &rpe));
    p = rpe.px.data() + (5 * 32 + 7) * 4;
    CHECK(p[0] == 28 && p[1] == 20 && p[3] == 200);
    const Bytes junk(300, 1);
    dax::MemorySource sj(junk.data(), static_cast<uint32_t>(junk.size()));
    CHECK(!icon::find(sj, f));
    Bytes png_only = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    png_only.resize(200, 0);
    const Bytes ico_bad = make_ico({{0, png_only}});
    dax::MemorySource sb(ico_bad.data(), static_cast<uint32_t>(ico_bad.size()));
    CHECK(!icon::find(sb, f));
}

// ---- ECL / GEO / 3D view ----------------------------------------------------
static void op_imm(Bytes& b, uint8_t v) { b.push_back(0); b.push_back(v); }
static void op_addr(Bytes& b, uint16_t a) { b.push_back(1); b.push_back(a & 0xFF); b.push_back(a >> 8); }

static void test_ecl()
{
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    CHECK(p && p->ecl_ops);
    const ecl::OpSet& set = *p->ecl_ops;
    // Code layout (offsets from the code start = VM 0x8000):
    //   0: 5 entry points (4 bytes each); all but the first point at 'quiet'
    //  20: GOTO main                      (5 bytes)
    //  25: junk data the script jumps over
    //  31: main: LOAD FILES 7, 2, 255     (1 + 6)
    //  38: IF =                           (1)
    //  39: GOSUB sub                      (4)
    //  43: LOAD PIECES 3, 127, 9          (1 + 6)
    //  50: LOAD FILES 9, 2, 255           (not the first: ignored)
    //  57: VERTICAL MENU mem, str, 2 + 2 items, then EXIT
    //  quiet: EXIT
    Bytes code;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { code.push_back(0); op_addr(code, 0); }     // patched below
    code.push_back(0x01); op_addr(code, 0);                                   // GOTO main (patched)
    const size_t goto_at = code.size() - 3;
    for (int i = 0; i < 6; ++i) code.push_back(0xEE);                         // junk
    const size_t main_at = code.size();
    code.push_back(0x21); op_imm(code, 7); op_imm(code, 2); op_imm(code, 255);
    code.push_back(0x16);
    code.push_back(0x02); op_addr(code, 0);
    const size_t gosub_at = code.size() - 3;
    code.push_back(0x37); op_imm(code, 3); op_imm(code, 127); op_imm(code, 9);
    code.push_back(0x21); op_imm(code, 9); op_imm(code, 2); op_imm(code, 255);
    code.push_back(0x15); op_addr(code, 0x4B00); code.push_back(0x80); code.push_back(2); code.push_back(0x55); code.push_back(0x66);
    op_imm(code, 2); op_imm(code, 1); op_imm(code, 2);
    code.push_back(0x00);
    const size_t quiet = code.size();
    code.push_back(0x00);
    auto patch = [&](size_t at, size_t target) {
        code[at] = 1;
        code[at + 1] = static_cast<uint8_t>((kBase + target) & 0xFF);
        code[at + 2] = static_cast<uint8_t>((kBase + target) >> 8);
    };
    patch(1, 20);
    for (int i = 1; i < 5; ++i) patch(1 + i * 4, quiet);
    patch(goto_at, main_at);
    patch(gosub_at, quiet);
    Bytes block = {0x12, 0x34};
    block.insert(block.end(), code.begin(), code.end());

    ecl::Insn in;
    CHECK(ecl::decode(code.data(), static_cast<uint32_t>(code.size()), static_cast<uint32_t>(main_at), set, in));
    CHECK(in.op == 0x21 && in.count == 3 && in.ops[0].immediate() && in.ops[0].low == 7 && in.next == main_at + 7);
    CHECK(ecl::decode(code.data(), static_cast<uint32_t>(code.size()), static_cast<uint32_t>(quiet - 15), set, in));
    CHECK(in.op == 0x15 && in.count == 5 && in.next == quiet - 1);
    CHECK(!ecl::decode(code.data(), static_cast<uint32_t>(code.size()), 25, set, in));    // junk
    uint32_t ent[5];
    CHECK(ecl::entries(code.data(), static_cast<uint32_t>(code.size()), set, ent) && ent[0] == 20 && ent[4] == quiet);

    const ecl::MapLoad m = ecl::find_map_load(block.data(), static_cast<uint32_t>(block.size()), set);
    CHECK(m.has_geo() && m.geo == 7);
    CHECK(m.has_walls() && m.walls[0] == 3 && m.walls[1] == ecl::kNone && m.walls[2] == 9);
    // Without the GOTO's target reachable (entry to quiet only): nothing
    Bytes quiet_only = block;
    quiet_only[2 + 1] = static_cast<uint8_t>((kBase + quiet) & 0xFF);
    quiet_only[2 + 2] = static_cast<uint8_t>((kBase + quiet) >> 8);
    const ecl::MapLoad none = ecl::find_map_load(quiet_only.data(), static_cast<uint32_t>(quiet_only.size()), set);
    CHECK(!none.has_geo() && !none.has_walls());

    // The Companion's wilderness places (ecl::find_places): the after-move
    // loop - a bound, GET TABLE count / y with y compared to 0x4BC4, then
    // GET TABLE x with x compared to 0x4BC3; a loop over 0x4BC4 alone isn't
    {
        Bytes c;
        auto cmp_imm = [&](uint16_t a, int v) { c.push_back(0x03); op_addr(c, a); op_imm(c, v); };
        auto cmp = [&](uint16_t a, uint16_t b) { c.push_back(0x03); op_addr(c, a); op_addr(c, b); };
        auto get = [&](uint16_t t, uint16_t i, uint16_t to) { c.push_back(0x2A); op_addr(c, t); op_addr(c, i); op_addr(c, to); };
        get(0x9719, 0x7F79, 0x7F7A); cmp(0x7F7A, 0x035F);             // (the step entry's own lookup)
        cmp_imm(0x4CB3, 0xFE);
        cmp_imm(0x7F79, 9);
        get(0x9761, 0x7F79, 0x7F7B); get(0x974A, 0x7F79, 0x7F7A); cmp(0x7F7A, 0x4BC4);
        cmp(0x7F7C, 0x7F7B);
        get(0x9753, 0x7F7C, 0x7F7D); cmp(0x7F7D, 0x4BC3);
        c.push_back(0x00);
        const ecl::PlaceTables pt = ecl::find_places(c.data(), static_cast<uint32_t>(c.size()), set);
        CHECK(pt.rows == 9 && pt.count_tab == 0x9761 && pt.y_tab == 0x974A && pt.x_tab == 0x9753);
        Bytes c2;
        c.swap(c2);
        cmp_imm(0x7F79, 9);
        get(0x9761, 0x7F79, 0x7F7B); get(0x974A, 0x7F79, 0x7F7A); cmp(0x7F7A, 0x4BC4);
        c.push_back(0x00);
        CHECK(ecl::find_places(c.data(), static_cast<uint32_t>(c.size()), set).rows == 0);   // (no x table)
    }

    // The Cheats tab's Merchant (ecl::find_shops): a shop's TREASURE with the
    // shop word set before its COMBAT (either order), its price factor; a
    // treasure after a fight isn't a shop's
    {
        Bytes s = {0x12, 0x34};
        for (int i = 0; i < 5; ++i) { s.push_back(0); op_addr(s, kBase + 20); }
        auto treasure = [&](int b) { s.push_back(0x27); for (int k = 0; k < 7; ++k) op_imm(s, 0); op_imm(s, b); };
        auto save = [&](int v, uint16_t a) { s.push_back(0x09); op_imm(s, v); op_addr(s, a); };
        auto picture = [&](int p) { s.push_back(0x0E); op_imm(s, p); };
        save(3, 0x7EE1); picture(3); save(0xFF, 0x7EE1);                       // a shopkeeper: head 3, body 3
        treasure(12); save(1, 0x7F6C); save(8, 0x7F6D); s.push_back(0x24);     // a shop: goods first
        save(1, 0x7F6C); save(32, 0x7F6D); treasure(14); s.push_back(0x24);    // a shop: the word first
        treasure(13); s.push_back(0x24);                                       // a fight's treasure
        picture(6); save(1, 0x7EE2); s.push_back(0x24);                        // a temple
        picture(5); save(1, 0x7F6C); save(16, 0x7F6D); s.push_back(0x24);      // a shop at the goods' prices
        s.push_back(0x00);
        ecl::ShopFinds sf;
        ecl::find_shops(s.data(), static_cast<uint32_t>(s.size()), set, sf);
        CHECK(sf.n_blocks == 2 && sf.blocks[0] == 12 && sf.blocks[1] == 14 && sf.factor_lo == 8);
        // (the pictures: the shop at factor 16 wins over the earlier ones; the temple's)
        CHECK(sf.shop_pic == 5 && sf.shop_head == 0xFF && sf.shop_pic_normal);
        CHECK(sf.temple_pic == 6 && sf.temple_head == 0xFF);
        s.resize(s.size() - 1 - 1 - 6 - 6 - 3);                                // (without the last shop)
        s.push_back(0x00);
        ecl::ShopFinds sf2;
        ecl::find_shops(s.data(), static_cast<uint32_t>(s.size()), set, sf2);
        CHECK(sf2.shop_pic == 3 && sf2.shop_head == 3 && !sf2.shop_pic_normal);
    }

    // Pool of Radiance: the same script loaded at 0x9900, its words at Pool's
    // addresses - decoded into Curse's map
    const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pp && pp->ecl_ops && pp->ecl_ops->pool_map);
    if (!pp || !pp->ecl_ops) return;
    const ecl::OpSet& ps = *pp->ecl_ops;
    CHECK(ecl::vm_address(ps, 0x4900) == 0x4B00 && ecl::vm_address(ps, 0x4CFF) == 0x4EFF);
    CHECK(ecl::vm_address(ps, 0x6B72) == 0x7C72 && ecl::vm_address(ps, 0x9700) == 0x7A00);
    CHECK(ecl::vm_address(ps, 0x9914) == 0x8014 && ecl::vm_address(ps, 0xB6FF) == 0x9DFF);
    CHECK(ecl::vm_address(ps, 0xC04B) == 0xC04B && ecl::vm_address(ps, 0x4D00) == 0x4D00);
    CHECK(ecl::vm_address(set, 0x4900) == 0x4900);                        // Curse: as it is
    Bytes pc = code;
    auto ppatch = [&](size_t at, size_t target, uint8_t kind) {
        pc[at] = kind;
        pc[at + 1] = static_cast<uint8_t>((0x9900 + target) & 0xFF);
        pc[at + 2] = static_cast<uint8_t>((0x9900 + target) >> 8);
    };
    ppatch(1, 20, 2);                                  // an entry given as a plain number
    for (int i = 1; i < 5; ++i) ppatch(1 + i * 4, quiet, 1);
    ppatch(goto_at, main_at, 2);                       // GOTO main as a plain number
    ppatch(gosub_at, quiet, 1);
    const size_t menu_at = quiet - 15;
    pc[menu_at + 2] = 0x00; pc[menu_at + 3] = 0x49;    // the menu's answer: Pool's area word 0x4900
    CHECK(ecl::entries(pc.data(), static_cast<uint32_t>(pc.size()), ps, ent) && ent[0] == 20 && ent[4] == quiet);
    CHECK(ecl::decode(pc.data(), static_cast<uint32_t>(pc.size()), 20, ps, in) && in.ops[0].word() == kBase + main_at);
    CHECK(ecl::decode(pc.data(), static_cast<uint32_t>(pc.size()), static_cast<uint32_t>(menu_at), ps, in) &&
          in.op == 0x15 && in.ops[0].word() == 0x4B00);
    Bytes pblock = {0x12, 0x34};
    pblock.insert(pblock.end(), pc.begin(), pc.end());
    const ecl::MapLoad pm = ecl::find_map_load(pblock.data(), static_cast<uint32_t>(pblock.size()), ps);
    CHECK(pm.geo == 7 && pm.walls[0] == 3 && pm.walls[2] == 9);
    // Pool's LOAD PIECES 0x7F ...: block 0 in set 1 (Phlan: WALLDEF3 block 0, three parts)
    {
        Bytes p7 = pblock;
        size_t at = 0;
        for (size_t i = 0; i + 2 < p7.size() && !at; ++i)
            if (p7[i] == 0x37 && p7[i + 1] == 0 && p7[i + 2] == 3) at = i + 2;
        CHECK(at != 0);
        p7[at] = 0x7F;
        const ecl::MapLoad m7 = ecl::find_map_load(p7.data(), static_cast<uint32_t>(p7.size()), ps);
        CHECK(m7.walls[0] == 0 && m7.walls[1] == ecl::kNone && m7.walls[2] == ecl::kNone);
    }
    // ECL CLOCK reads 1 operand in Pool; 0x3E-0x40 aren't opcodes
    const uint8_t clock1[] = {0x34, 0, 5, 0x00};
    CHECK(ecl::decode(clock1, 4, 0, ps, in) && in.count == 1 && in.next == 3);
    const uint8_t dump[] = {0x3E, 0x00};
    CHECK(!ecl::decode(dump, 2, 0, ps, in) && ecl::decode(dump, 2, 0, set, in));
}

// Packs A-Z, space and digits the way the scripts' strings are packed
static void op_str(Bytes& b, const char* t)
{
    std::vector<int> v;
    for (const char* c = t; *c; ++c) v.push_back(*c >= 'A' && *c <= 'Z' ? *c - 0x40 : *c);
    while (v.size() % 4) v.push_back(0);
    Bytes packed;
    for (size_t i = 0; i < v.size(); i += 4) {
        packed.push_back(static_cast<uint8_t>(v[i] << 2 | v[i + 1] >> 4));
        packed.push_back(static_cast<uint8_t>((v[i + 1] & 15) << 4 | v[i + 2] >> 2));
        packed.push_back(static_cast<uint8_t>((v[i + 2] & 3) << 6 | v[i + 3]));
    }
    b.push_back(0x80);
    b.push_back(static_cast<uint8_t>(packed.size()));
    b.insert(b.end(), packed.begin(), packed.end());
}

struct TestHost : ecl::Host {
    Bytes next;                 // the block NEWECL loads
    int map = -1, walls[4] = {-2, -2, -2, -2}, pic = -1, loads = 0, frames = 0;
    int sprite_id = -1, sprite_dist = -1, sprites = 0, items_block = -1, song = 0;
    void load_items(int block, items::Ground&) override { items_block = block; }
    void shop_items(int, items::Ground& g) override { g.n = 2; }        // (a SHOP n's goods: two)
    void music(int n) override { song = n; }
    bool load_script(int, uint8_t* code, uint32_t* len) override
    {
        ++loads;
        if (next.size() < 2) return false;
        memcpy(code, next.data() + 2, next.size() - 2);
        *len = static_cast<uint32_t>(next.size() - 2);
        return true;
    }
    void load_map(int g) override { map = g; }
    int aged = 0;
    void age_party(int years) override { aged += years; }
    void load_walls(int set, int block) override { walls[set] = block; }
    void picture(int id, int) override { pic = id; }
    void redraw() override {}
    void anim_step() override { ++frames; }
    int wall_type(int, int, int) override { return 0; }      // open ground all round
    void sprite(int id, int distance) override
    {
        sprite_id = id;
        sprite_dist = distance;
        ++sprites;
    }
    void log(const char*) override {}
};

// The sound driver: made-up byte code in the games' layout - a PC-speaker
// tone and a Tandy tone with a loop and a noise voice
static void test_sound()
{
    std::vector<uint8_t> seg(0x100, 0);              // offsets 0x100-0x1FF
    auto w16 = [&](int off, int v) { seg[off - 0x100] = static_cast<uint8_t>(v); seg[off - 0x100 + 1] = static_cast<uint8_t>(v >> 8); };
    auto ops = [&](int off, std::initializer_list<int> b) { for (int v : b) seg[off++ - 0x100] = static_cast<uint8_t>(v); };
    w16(0x100 + 8, 0x140);                           // PC table, sound 1, voice 0
    w16(0x110 + 8, 0x160);                           // Tandy table, sound 1, voice 0
    w16(0x110 + 8 + 6, 0x180);                       // ... voice 3 (noise)
    ops(0x140, {0xFF, 0x0A, 3, 0, 0xFF, 0x04, 0xE8, 0x03, 0xFF, 0x00, 5, 0, 0xFF, 0x0A, 0, 0, 0xFF, 0x00, 0, 0});
    ops(0x160, {0xFF, 0x0A, 0xFF, 0xFF, 0xFF, 0x04, 0x00, 0x10, 0xFF, 0x26, 3, 0,
                0xFF, 0x00, 2, 0, 0xFE, 0x26, 0x6C, 0x01, 0xFF, 0x0A, 0, 0, 0xFF, 0x00, 0, 0});
    ops(0x180, {0xFF, 0x04, 0x00, 0x01, 0xFF, 0x0A, 0x00, 0x80, 0xFF, 0x00, 4, 0, 0xFF, 0x0A, 0, 0, 0xFF, 0x00, 0, 0});
    const sound::Layout lay{0, 0x100, 0x200, 0x100, 0x110, 2, 0x2F, 0x33};
    sound::Player p;
    CHECK(p.set_data(lay, seg.data(), seg.size()));
    // The PC speaker: the first tick quiet (the games' divisor is still 0), then 1193182 / 1000 Hz for 4 ticks
    p.start(2, sound::Device::PcSpeaker);
    p.tick();
    CHECK(!p.out().speaker_on && p.busy());
    for (int k = 0; k < 4; ++k) {
        p.tick();
        CHECK(p.out().speaker_on && p.out().divisor == 1000);
    }
    p.tick();
    CHECK(!p.out().speaker_on && !p.busy());
    // Tandy: tone N 64 at full volume for 3 loops of 2 ticks; the noise white, the fastest, 14 dB down
    p.start(2, sound::Device::Tandy);
    p.tick();
    int on = 0;
    for (int k = 0; k < 10; ++k) {
        p.tick();
        if (p.out().atten[0] == 0) {
            ++on;
            CHECK(p.out().tone[0] == 64);
        }
        if (k == 0) CHECK(p.out().noise == 4 && p.out().atten[3] == 7);
    }
    CHECK(on == 5 && !p.busy());                     // (6 ticks of the loop; the first heard from the second)
    // Rendering: sound, then silence and done
    std::vector<uint8_t> buf(4096);
    p.start(2, sound::Device::Tandy);
    CHECK(p.render(buf.data(), 512, 22050, 255));
    bool moved = false;
    for (int i = 0; i < 512; ++i)
        if (buf[i] != 128) moved = true;
    CHECK(moved);
    bool more = true;
    for (int k = 0; k < 20 && more; ++k) more = p.render(buf.data(), 512, 22050, 255);
    CHECK(!more && buf[511] == 128);
    // A second part (Secret's Tandy byte code past the driver's code): the
    // Tandy voice's bytes moved to 0x400, read after the first part
    {
        std::vector<uint8_t> two(seg);
        two.resize(0x100 + 0x40);
        for (int k = 0; k < 0x40; ++k) two[0x100 + k] = seg[0x60 + k];        // (0x160-0x19F at 0x400-0x43F)
        auto t16 = [&](int off, int v) { two[off - 0x100] = static_cast<uint8_t>(v); two[off - 0x100 + 1] = static_cast<uint8_t>(v >> 8); };
        t16(0x110 + 8, 0x400);
        t16(0x110 + 8 + 6, 0x420);
        two[0x100 + 0x10 + 2] = 0x0C;                   // (the loop's target 0x16C -> 0x40C)
        two[0x100 + 0x10 + 3] = 0x04;
        sound::Layout l2 = lay;
        l2.lo2 = 0x400;
        l2.hi2 = 0x440;
        sound::Player p2;
        CHECK(l2.size() == 0x140 && p2.set_data(l2, two.data(), two.size()));
        p2.start(2, sound::Device::Tandy);
        p2.tick();
        int on2 = 0;
        for (int k = 0; k < 10; ++k) {
            p2.tick();
            if (p2.out().atten[0] == 0 && p2.out().tone[0] == 64) ++on2;
        }
        CHECK(on2 == 5 && !p2.busy());
    }
    // A number past the game's last (Champions' PlaySound: 2-12): nothing, the one playing goes on
    {
        sound::Layout l3 = lay;
        l3.last_id = 2;
        sound::Player p3;
        CHECK(p3.set_data(l3, seg.data(), seg.size()));
        p3.start(2, sound::Device::PcSpeaker);
        p3.tick();
        p3.start(3, sound::Device::PcSpeaker);
        p3.tick();
        CHECK(p3.busy() && p3.out().speaker_on);
        l3.last_id = 1;
        sound::Player p4;
        CHECK(p4.set_data(l3, seg.data(), seg.size()));
        p4.start(2, sound::Device::PcSpeaker);
        p4.tick();
        CHECK(!p4.busy());
    }
    // A bad pointer in a table: refused
    w16(0x100 + 8, 0x300);
    sound::Player bad;
    CHECK(!bad.set_data(lay, seg.data(), seg.size()) && !bad.ready());
}

// Digitised effects (Darkness's kind): made-up samples in a made-up DAX
// file, the PC speaker driver's treatment, the player's queue of one
static void test_clips()
{
    // A block read alone (its entry found without the whole index)
    Bytes raw1 = {1, 2, 3, 4, 5};
    Bytes raw5;
    for (int k = 0; k < 300; ++k) raw5.push_back(static_cast<uint8_t>(k < 100 ? 0x80 : k));
    const Bytes file = make_dax({{1, raw1}, {5, raw5}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    dax::Entry e{};
    uint32_t start = 0;
    CHECK(dax::find_entry(src, 5, e, start) && e.raw_size == 300 && e.comp_size < 300 && start == 2 + 18);
    CHECK(!dax::find_entry(src, 2, e, start));
    uint32_t n = 99;
    uint8_t* p = sound::load_clip(src, 5, &n);
    CHECK(p && n == 300 && memcmp(p, raw5.data(), 300) == 0);
    free(p);
    CHECK(!sound::load_clip(src, 2, &n) && n == 0);
    const Bytes junk = {1, 2, 3};
    dax::MemorySource bad(junk.data(), 3);
    CHECK(!sound::load_clip(bad, 1, &n));

    // The PC speaker's widths: byte / 4 + 1, at most 52; a piece of 2,048
    // stretched to 0-255 when its range is 40 or more (0-255 whole: the
    // driver's 8-bit range is 0 - left alone)
    auto levels = [](Bytes b) { sound::pc_speaker_levels(b.data(), static_cast<uint32_t>(b.size())); return b; };
    CHECK((levels({0x80, 0x84, 0x90, 0x88}) == Bytes{33, 34, 37, 35}));
    CHECK((levels({100, 150, 199}) == Bytes{1, 33, 52}));
    CHECK((levels({0, 255, 0x80}) == Bytes{1, 52, 33}));
    Bytes two(2048, 0x80);
    two.push_back(100);
    two.push_back(150);
    two.push_back(199);
    two = levels(two);
    CHECK(two[0] == 33 && two[2047] == 33 && two[2048] == 1 && two[2049] == 33 && two[2050] == 52);

    // The player: the samples in straight lines between them, then silence
    auto clip = [](Bytes b) {
        uint8_t* q = static_cast<uint8_t*>(malloc(b.size()));
        memcpy(q, b.data(), b.size());
        return q;
    };
    std::vector<uint8_t> out(64);
    sound::ClipPlayer cp;
    cp.start(clip({128, 192, 64, 128}), 4, 11025, sound::Device::Tandy);
    CHECK(cp.render(out.data(), 16, 22050, 255));
    CHECK((Bytes(out.begin(), out.begin() + 9) == Bytes{128, 160, 192, 128, 64, 96, 128, 128, 128}));
    CHECK(!cp.render(out.data(), 16, 22050, 255) && out[15] == 128);
    // One waits at most: the newest takes its place; the one playing goes on
    cp.start(clip({128, 192, 64, 128}), 4, 11025, sound::Device::Tandy);
    CHECK(cp.render(out.data(), 1, 11025, 255) && out[0] == 128);
    cp.start(clip({255, 255}), 2, 11025, sound::Device::Tandy);
    cp.start(clip({0, 0}), 2, 11025, sound::Device::Tandy);
    CHECK(cp.render(out.data(), 32, 11025, 255));
    CHECK(out[0] == 192 && out[1] == 64 && out[2] == 128 && out[3] == 0 && out[4] == 0 && out[5] == 128);
    for (int i = 0; i < 32; ++i) CHECK(out[i] != 255);
    // The speaker: a silent sample is half the pulse; the widest +73 of 127
    cp.start(clip({0x80, 0x90, 0x90}), 3, 11025, sound::Device::PcSpeaker);
    CHECK(cp.render(out.data(), 8, 11025, 255));
    CHECK(out[0] == 128 && out[1] == 128 + 4 * 127 / 33 && out[3] == 128);
    cp.start(clip({0x80, 0xFF}), 2, 11025, sound::Device::PcSpeaker);     // (stretched: 1 and 52)
    CHECK(cp.render(out.data(), 8, 11025, 255));
    CHECK(out[0] == 128 - 32 * 127 / 33 && out[1] == 128 + 19 * 127 / 33);
    // Volume; dropped unplayed (LeakSanitizer: nothing left behind)
    cp.start(clip({255, 255}), 2, 11025, sound::Device::Tandy);
    cp.render(out.data(), 2, 11025, 0);
    CHECK(out[0] == 128 && out[1] == 128);
    cp.start(clip({1, 2}), 2, 11025, sound::Device::Tandy);
    cp.start(nullptr, 2, 11025, sound::Device::Tandy);
    cp.start(clip({1}), 0, 11025, sound::Device::Tandy);
    cp.clear();
    CHECK(!cp.render(out.data(), 8, 11025, 255));
}

// Random treasure: a thousand items made with the Curse facts and made-up
// ready-made rows; each is one of the kinds, with its words, plus and weight
static void test_treasure()
{
    const profile::Profile* pr = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    CHECK(pr && pr->random_items);
    if (!pr || !pr->random_items) return;
    const treasure::Facts& f = *pr->random_items;
    treasure::Rows rows{};
    for (int r = 0; r < 7; ++r)
        for (int k = 0; k < 8; ++k) rows.w[1 + 8 * r + k] = static_cast<uint16_t>(r * 10 + k + 1);
    create::Dice d(7);
    uint8_t it[items::kRecordSize];
    int scrolls = 0, potions = 0, weapons = 0, bracers = 0;
    for (int i = 0; i < 1000; ++i) {
        treasure::make(it, f, rows, d);
        const int t = it[0x2E];
        CHECK(it[0x36] == 0 && it[0x34] == 0);                 // never cursed or readied
        if (t == f.mu_scroll || t == f.cleric_scroll) {
            ++scrolls;
            const int n = it[0x30] - f.with_word;
            CHECK(n >= 1 && n <= 3 && it[0x32] == 1 && it[0x3C + n - 1] != 0);
            if (n < 3) CHECK(it[0x3C + n] == 0);
            for (int k = 0; k < n; ++k)
                if (t == f.cleric_scroll) CHECK(it[0x3C + k] >= 1 && it[0x3C + k] <= 0x4C);
        } else if (t == f.potion || t == f.giant || t == f.wand) {
            ++potions;
            CHECK(it[0x32] == 1 && it[0x33] == 1);
            const int row = it[0x2F] / 10;                     // the made-up rows' first word: row x 10 + 1
            CHECK((t == f.potion && (row == 0 || row == 2)) || (t == f.giant && row == 1) || (t == f.wand && row == 4));
        } else if (t == f.bracers) {
            ++bracers;
            CHECK((it[0x32] == 4 && it[0x2F] == f.ac6_word) || (it[0x32] == 6 && it[0x2F] == f.ac4_word));
        } else {
            ++weapons;
            CHECK(t >= 1 && t <= 0x5D && t != f.heavy_crossbow);
            CHECK(it[0x32] == 1 || it[0x32] == 2);               // (a javelin of lightning: row 6, +1)
            CHECK((it[0x37] | it[0x38] << 8) > 0);
        }
    }
    // About 25% magic-user scrolls, 7% clerics', 6% potions / wands, 60% the rest
    CHECK(scrolls > 250 && scrolls < 400 && potions > 25 && potions < 100 && weapons > 500 && bracers > 0);
}

// Champions' random treasure (GAME.OVR 0x2817 / 0x2C92B): about half
// scrolls (45% a magic-user's, Red or White by a d2; 5% clerics'), each spell
// from its robe's list for a d4 level; +1 (a d10 of 10: +2); the ring's plus
// rolled with nothing against saves; potions / the wand / giant strength
// from the ready-made rows with 1 against saves
static void test_treasure_champions()
{
    const profile::Profile* pr = profile::first(games::Game::ChampionsOfKrynn);
    CHECK(pr && pr->random_items && pr->random_items->secret && pr->random_rows == 0x0B8A);
    if (!pr || !pr->random_items || !pr->random_items->secret) return;
    const treasure::SecretFacts& s = *pr->random_items->secret;
    CHECK(s.krynn != nullptr);
    if (!s.krynn) return;
    treasure::Rows rows{};
    for (int r = 0; r < 7; ++r)
        for (int k = 0; k < 8; ++k) rows.w[1 + 8 * r + k] = static_cast<uint16_t>(r * 10 + k + 1);
    // made-up lists: list k, level lv, roll j -> 100 k + 10 lv + j (lists 0, 1, 2: 1.., 101.., 201..)
    for (int k = 0; k < 3; ++k)
        for (int lv = 0; lv < 4; ++lv)
            for (int j = 0; j < 11; ++j) rows.spells[k][lv][j] = static_cast<uint8_t>((100 * k + 10 * lv + j) & 0xFF);
    create::Dice d(11);
    uint8_t it[items::kRecordSize];
    int white = 0, red = 0, cleric = 0, twos = 0, rings = 0, rows_made = 0, armour = 0, n = 0;
    for (int i = 0; i < 4000; ++i, ++n) {
        treasure::make(it, *pr->random_items, rows, d);
        const int t = it[0x2E];
        CHECK(it[0x36] == 0 && it[0x34] == 0);
        if (t == s.mu_scroll || t == s.cleric_scroll) {
            const int c = it[0x2F] - s.count_word;
            CHECK(c >= 1 && c <= 3 && it[0x32] == 1 && (it[0x37] | it[0x38] << 8) == 25);
            const int list = t == s.cleric_scroll ? 2 : it[0x31] == 0x78 ? 0 : 1;
            (list == 0 ? white : list == 1 ? red : cleric)++;
            CHECK(it[0x35] == s.krynn->hidden[list]);
            CHECK(t == s.cleric_scroll ? it[0x31] == 0x26 && it[0x30] == 0x27 : it[0x30] == 0x28 &&
                                             (it[0x31] == 0x78 || it[0x31] == 0x77));
            int value = 0;
            for (int k = 0; k < c; ++k) {
                const int sp = it[0x3C + k];
                const int lv = (sp % 100) / 10 + 1, j = sp % 10;          // (j < 10: the dice are up to 8)
                CHECK(sp / 100 == list && lv >= 1 && lv <= 4 && j >= 1 && j <= s.krynn->dice[list][lv - 1]);
                value += 150 * lv;
            }
            CHECK((it[0x3A] | it[0x3B] << 8) == value);
            if (c < 3) CHECK(it[0x3C + c] == 0);
            continue;
        }
        if (t == s.potion || t == s.wand || t == s.giant || (t == s.javelin && it[0x2F] == 61)) {
            ++rows_made;
            const int row = it[0x2F] / 10;
            CHECK(it[0x32] == 1 && it[0x33] == 1);                       // (Champions keeps 1 against saves)
            CHECK((t == s.potion && (row == 0 || row == 2)) || (t == s.wand && row == 4) ||
                  (t == s.giant && row == 1) || (t == s.javelin && row == 6));
            continue;
        }
        CHECK(it[0x32] == 1 || it[0x32] == 2 || (t == 0x32 && it[0x32] == 4));
        if (it[0x32] == 2) ++twos;
        if (t == 0x3B) {
            ++rings;
            CHECK(it[0x31] == 0x2E && it[0x30] == 0x31 && it[0x2F] == 0x6E + it[0x32] && it[0x33] == 0);
        } else if (t >= 0x1F && t <= 0x24) {
            ++armour;
            CHECK(it[0x31] == t && it[0x30] == (t == 0x1F ? 0x30 : 0x2F) && it[0x2F] == 0x6E + it[0x32] &&
                  it[0x35] == 4);
        } else if (t == 0x32) {
            CHECK(it[0x2F] == 0x6B && it[0x30] == 0x5A && (it[0x3A] | it[0x3B] << 8) == 6000);
        } else {
            CHECK((t >= 1 && t <= 0x1E) || t == 0x25 || t == 0x46 || t == 0x47);
            CHECK(it[0x31] == t && it[0x30] == 0x6E + it[0x32] && it[0x33] == 0);
        }
        CHECK((it[0x37] | it[0x38] << 8) > 0);
    }
    // 45% / 2 each robe, 5% clerics', 5% rings, 10% armour; a tenth of the plus items +2
    CHECK(white > 700 && white < 1100 && red > 700 && red < 1100 && cleric > 120 && cleric < 300);
    CHECK(rings > 120 && rings < 300 && armour > 300 && armour < 520 && rows_made > 60 && twos > 50 && twos < 200);
}

// Pool's random treasure: its kinds (93-98 a d16 of rings, potions,
// necklaces ...; 99-100 type 0x45), each kind's row by its die, +3 on a 20
// (bracers AC 2), 3 scroll bands, the javelin of lightning's odd start
static void treasure_pool_run(bool fixed)
{
    rules::set_fixes_off(fixed ? rules::FixSet{} : rules::with_fix(rules::with_fix(rules::FixSet{}, rules::kFixPTreasure, false),
                                                                   rules::kFixPExtraHeal, false));
    const profile::Profile* pr = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pr && pr->random_items && pr->random_rows == 0x0972);
    if (!pr || !pr->random_items) return;
    const treasure::Facts& f = *pr->random_items;
    treasure::Rows rows{};
    for (int k = 0; k < treasure::kRowWords; ++k) rows.w[k] = static_cast<uint16_t>(k);   // word k = k
    create::Dice d(9);
    uint8_t it[items::kRecordSize];
    uint8_t last = 0;
    int threes = 0, misc = 0, scrolls = 0, extra = 0, wand1 = 0, javelin_fixed = 0;
    for (int i = 0; i < 4000; ++i) {
        treasure::make(it, f, rows, d, &last);
        const int t = it[0x2E];
        CHECK(t == last);
        if (t == f.mu_scroll || t == f.cleric_scroll) {
            ++scrolls;
            const int n = it[0x30] - f.with_word;
            const int value = it[0x3A] | it[0x3B] << 8;
            CHECK(n >= 1 && n <= 3 && value >= 300 * n && value <= 900 * n);   // (bands 1-3)
            for (int k = 0; k < n; ++k) {
                const int sp = it[0x3C + k];
                if (t == f.mu_scroll) CHECK((sp >= 9 && sp <= 21) || (sp >= 29 && sp <= 35) || (sp >= 45 && sp <= 55));
                else CHECK((sp >= 1 && sp <= 8) || (sp >= 22 && sp <= 28) || (sp >= 36 && sp <= 44));
            }
            continue;
        }
        if (t == 0x3F || t == 0x43 || t == 0x45 || t == 0x46 || t == 0x47 || t == 0x4E || t == 0x4F || t == 0x54 ||
            t == 0x5C) {
            ++misc;
            const int start = it[0x2F];                                     // (word k = k: the row's first word)
            if (start == 0) {
                CHECK(!fixed && (t == 0x4E || t == 0x47));                  // (none: a nameless item - the fix: never)
                continue;
            }
            if (fixed && t == 0x47 && start == 0xB9) {                      // (the fix: "Potion Extra Healing")
                CHECK(it[0x30] == 0xBB && (it[0x37] | it[0x38] << 8) == 0x04);
                ++extra;
                continue;
            }
            CHECK(it[0x30] == start + 1 && it[0x31] == start + 2 && (it[0x37] | it[0x38] << 8) == start + 3);
            if (t == 0x45) CHECK(start == 0x29 || start == 0x79 || start == 0x81);
            if (t == 0x47) CHECK(start == 0x11 || (start == 0x01 && !fixed) || start == 0x19 || start == 0x51);
            if (t == 0x46) CHECK(start == 0x59 || start == 0x89);
            if (t == 0x4E) CHECK(start == 0x41 || start == 0x71 || (fixed && start == 0x31));
            if (t == 0x4E && start == 0x31) ++wand1;
            if (t == 0x5C) CHECK(start == 0x61 && it[0x32] == 2 && it[0x33] == 2);
            continue;
        }
        if (t == f.bracers) {
            CHECK((it[0x32] == 4 && it[0x2F] == f.ac6_word) || (it[0x32] == 6 && it[0x2F] == f.ac4_word) ||
                  (it[0x32] == 8 && it[0x2F] == f.ac2_word));
            continue;
        }
        if (t == f.javelin && it[0x2F] == 0x69) ++javelin_fixed;
        if (t == f.javelin && it[0x2F] == 0x90) {
            CHECK(!fixed);
            CHECK(it[0x30] == 0x91 && (it[0x37] | it[0x38] << 8) == 0x93);  // (read across two rows)
            continue;
        }
        if (it[0x32] == 3) ++threes;
        CHECK(it[0x32] >= 1 && it[0x32] <= 3);
    }
    CHECK(threes > 30 && scrolls > 1000 && misc > 200 && misc < 400);
    CHECK(fixed ? (extra > 0 && wand1 > 0) : (extra == 0 && wand1 == 0 && javelin_fixed == 0));
    rules::set_fixes_off(rules::FixSet{});
}

static void test_treasure_pool()
{
    treasure_pool_run(false);
    treasure_pool_run(true);
}

// The scripts and the party: LOAD CHARACTER, the selected character's fields
// written, ROB, DAMAGE, FIND ITEM, DESTROY ITEMS, SPELL, WHO, ADD NPC, DUMP
struct PartyHost : TestHost {
    party::Party* p = nullptr;
    int changed = 0, killed = 0;
    bool add_npc(int id) override
    {
        if (p->count >= party::kMaxParty) return false;
        party::Character& c = p->m[p->count] = party::Character{};
        c.rec[0] = 3; c.rec[1] = 'N'; c.rec[2] = 'P'; c.rec[3] = 'C';
        c.rec[0x126] = static_cast<uint8_t>(id);
        p->selected = p->count++;
        return true;
    }
    void party_changed() override { ++changed; }
    void party_killed() override { ++killed; }
};

// The Dark Queen's DAMAGE after a save (DQK.EXE 0x4256F, round 15): the
// selected one's branch (0x426BC) failed - the whole, made - half with 0x10,
// else none; the whole party's / a random one's (0x42650 / 0x4272A) failed
// - half, made - the whole with 0x10, else none (with the Game Fixes: as
// the selected one's)
static void test_queen_damage()
{
    for (int fixes = 0; fixes < 2; ++fixes)
        for (int fl : {0x80, 0x90}) {
            CHECK(ecl::queen_damage(false, fl, 9, false, fixes) == 9);
            CHECK(ecl::queen_damage(true, fl, 9, false, fixes) == ((fl & 0x10) ? 4 : -1));
            CHECK(ecl::queen_damage(false, fl, 9, true, fixes) == (fixes ? 9 : 4));
            CHECK(ecl::queen_damage(true, fl, 9, true, fixes) == ((fl & 0x10) ? (fixes ? 4 : 9) : -1));
        }
}

// The Dark Queen's DAMAGE attack roll's target hooks (DQK.EXE 0x83D0 /
// event 0x10, round 16): invisible -4 unless the selected one sees it,
// Invisible to Animals -4 on the holder's own flags & 0x45 (the selected
// one's with the Game Fixes), 0x2F -4 against a selected one of flags & 4,
// the Magical Cloak the first a miss (then marked)
static void test_queen_target_hooks()
{
    static party::Character t, s;
    auto aff = [](party::Character& c, uint8_t e) { c.affects[c.n_affects][0] = e; c.affects[c.n_affects++][3] = 0; };
    bool miss = false;
    t = party::Character{};
    s = party::Character{};
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0 && !miss);
    aff(t, 0x19);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == -4);
    aff(s, 0x18);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0);
    t = party::Character{};
    s = party::Character{};
    aff(t, 0x45);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0);
    t.rec[0x14B] = 0x40;
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == -4);
    CHECK(ecl::queen_target_hooks(t, s, true, &miss) == 0);
    s.rec[0x14B] = 0x01;
    CHECK(ecl::queen_target_hooks(t, s, true, &miss) == -4);
    t = party::Character{};
    s = party::Character{};
    aff(t, 0x2F);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0);
    s.rec[0x14B] = 4;
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == -4);
    t = party::Character{};
    aff(t, 0x59);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0 && miss);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == 0 && !miss);
    // (round 17) before any fight ([0xAE4C] 0) a roll made exactly 0 by the
    // hooks before the cloak (invisible -4 on a d20 of 4) makes the cloak
    // fresh again, no miss; a roll of 5 or a fight's round count: as before
    s = party::Character{};
    aff(t, 0x19);
    CHECK(t.affects[0][3] == 0x10);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss, 4, 0) == -4 && !miss && t.affects[0][3] == 0);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss, 5, 0) == -4 && miss && t.affects[0][3] == 0x10);
    t.affects[0][3] = 0;
    CHECK(ecl::queen_target_hooks(t, s, false, &miss, 4, 3) == -4 && miss);
    // 0xCF: one off, after the cloak (a roll of 5 with invisible and 0xCF: 0 at the cloak only after it)
    t = party::Character{};
    aff(t, 0xCF);
    CHECK(ecl::queen_target_hooks(t, s, false, &miss) == -1 && !miss);
    aff(t, 0x59);
    t.affects[1][3] = 0x10;
    CHECK(ecl::queen_target_hooks(t, s, false, &miss, 1, 0) == -1 && t.affects[1][3] == 0x10);
}

// PoolRad's SPELL (who has it memorized - Game Fix Who Has It Memorized): the
// original's search never runs and answers place 1 of the first member;
// with the fix the members' memorized spells are looked through
static void test_pool_spell_fix()
{
    const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pp && pp->ecl_ops && pp->ecl_ops->pool_map);
    if (!pp || !pp->ecl_ops) return;
    static party::Party pa;
    pa = party::Party{};
    pa.count = 3;
    for (int i = 0; i < 3; ++i) {
        pa.m[i].rec[0] = 1;
        pa.m[i].rec[1] = static_cast<uint8_t>('A' + i);
        pa.m[i].rec[0x196] = 1;
    }
    pa.m[2].rec[magic::kListAt + 4] = 7;                   // member 2 has spell 7 in place 4
    Bytes c;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x3B); op_imm(c, 7); op_addr(c, 0x4D04); op_addr(c, 0x4D05);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((0x9900 + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((0x9900 + first) >> 8);
    }
    for (int on = 0; on < 2; ++on) {
        const rules::FixSet keep = rules::fixes_off();
        rules::set_fixes_off(rules::with_fix(keep, rules::kFixPSpell, on));
        static ecl::GameState gs;
        gs = ecl::GameState{};
        PartyHost host;
        host.p = &pa;
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        static const char* const kWords[ecl::kScriptWords] = {"", "", "", "", "", ""};
        ecl::Vm* vm = new ecl::Vm(gs, host, *pp->ecl_ops);
        vm->set_party(&pa);
        vm->set_words(kWords);
        CHECK(vm->init_script());
        vm->run(vm->entry(4));
        if (on) CHECK(vm->get(0x4D04) == 4 && vm->get(0x4D05) == 2);         // the fix: member 2, place 4
        else CHECK(vm->get(0x4D04) == 1 && vm->get(0x4D05) == 0);            // the original: place 1, the first
        delete vm;
        rules::set_fixes_off(keep);
    }
}

// PoolRad's RANDOM 255 (Game Fix Script Dice): the original's range is a byte, so 0 - 254; the fix 0 - 255
// (queen: the same with the Dark Queen's flag in place of PoolRad's - DQK.EXE 0x320A3 has the same guard; the
// script laid out as PoolRad's, only the RANDOM rule read)
static void test_pool_rand_fix(bool queen = false)
{
    const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pp && pp->ecl_ops && pp->ecl_ops->pool_map);
    if (!pp || !pp->ecl_ops) return;
    static ecl::OpSet qops;
    qops = *pp->ecl_ops;
    if (queen) {
        qops.pool_map = false;
        qops.queen_damage = true;
    }
    const ecl::OpSet& ops = queen ? qops : *pp->ecl_ops;
    static party::Party pa;
    pa = party::Party{};
    pa.count = 1;
    pa.m[0].rec[0] = 1; pa.m[0].rec[1] = 'A'; pa.m[0].rec[0x196] = 1;
    Bytes c;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x08); op_imm(c, 255); op_addr(c, queen ? 0x4B00 : 0x4D04);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>(((queen ? 0x8000 : 0x9900) + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>(((queen ? 0x8000 : 0x9900) + first) >> 8);
    }
    for (int on = 0; on < 2; ++on) {
        const rules::FixSet keep = rules::fixes_off();
        rules::set_fixes_off(rules::with_fix(keep, rules::kFixPRand, on));
        static ecl::GameState gs;
        gs = ecl::GameState{};
        PartyHost host;
        host.p = &pa;
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        static const char* const kWords[ecl::kScriptWords] = {"", "", "", "", "", ""};
        ecl::Vm* vm = new ecl::Vm(gs, host, ops);
        vm->set_party(&pa);
        vm->set_words(kWords);
        CHECK(vm->init_script());
        int top = 0, zeros = 0;
        for (int k = 0; k < 4000; ++k) {
            vm->run(vm->entry(4));
            const int v = vm->get(queen ? 0x4B00 : 0x4D04);
            CHECK(v >= 0 && v <= 255);
            if (v > top) top = v;
            zeros += v == 0;
        }
        CHECK(zeros > 0);
        if (on) CHECK(top == 255);
        else CHECK(top == 254);
        delete vm;
        rules::set_fixes_off(keep);
    }
}

// PoolRad's DAMAGE without bit 7 (Game Fix Script Damage Flags): the original counts the flags byte as the
// number of hits, each rolled to hit; the fix reads bit 6 as every member, bit 5 as no roll, the low five bits
// the hits. DAMAGE 0x60 1 1 4 0 against AC 255: the original - 96 tries, none hit; the fix - all three take 5
static void test_pool_damage_fix()
{
    const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pp && pp->ecl_ops && pp->ecl_ops->pool_map);
    if (!pp || !pp->ecl_ops) return;
    Bytes c;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x2E); op_imm(c, 0x60); op_imm(c, 1); op_imm(c, 1); op_imm(c, 4); op_imm(c, 0);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((0x9900 + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((0x9900 + first) >> 8);
    }
    for (int on = 0; on < 2; ++on) {
        static party::Party pa;
        pa = party::Party{};
        pa.count = 3;
        for (int i = 0; i < 3; ++i) {
            pa.m[i].rec[0] = 1; pa.m[i].rec[1] = static_cast<uint8_t>('A' + i);
            pa.m[i].rec[0x196] = 1; pa.m[i].rec[0x1A4] = pa.m[i].rec[0x78] = 100;
            pa.m[i].rec[0x19A] = 255;
        }
        const rules::FixSet keep = rules::fixes_off();
        rules::set_fixes_off(rules::with_fix(keep, rules::kFixPDamage, on));
        static ecl::GameState gs;
        gs = ecl::GameState{};
        PartyHost host;
        host.p = &pa;
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        static const char* const kWords[ecl::kScriptWords] = {"", "", "", "", "", ""};
        ecl::Vm* vm = new ecl::Vm(gs, host, *pp->ecl_ops);
        vm->set_party(&pa);
        vm->set_words(kWords);
        CHECK(vm->init_script());
        vm->run(vm->entry(4));
        for (int k = 0; k < 40 && vm->in_damage(); ++k) vm->resume();      // (Pool: a line, then its hit)
        for (int i = 0; i < 3; ++i) CHECK(pa.m[i].rec[0x1A4] == (on ? 95 : 100));
        delete vm;
        rules::set_fixes_off(keep);
    }
}

static void test_ecl_party()
{
    const profile::Profile* pr = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    CHECK(pr && pr->ecl_ops);
    if (!pr || !pr->ecl_ops) return;
    static party::Party pa;
    pa = party::Party{};
    pa.count = 3;
    for (int i = 0; i < 3; ++i) {
        party::Character& c = pa.m[i];
        c.rec[0] = 1; c.rec[1] = static_cast<uint8_t>('A' + i);
        c.rec[0x196] = 1; c.rec[0x1A4] = c.rec[0x78] = 20;
        c.rec[0x101] = 100;                                   // 100 gold
        for (int k = 0; k < 5; ++k) c.rec[0xDF + k] = 30;     // never saves (but on a 20)
    }
    pa.m[1].n_items = 2;
    pa.m[1].items[0][0x2E] = 40; pa.m[1].items[1][0x2E] = 41;
    pa.m[2].rec[0x1E + 4] = 7;                                // member 2 has spell 7 in place 4 (record 0x1E + 4)
    // The script:
    //   LOAD CHARACTER 1; COMPARE [0x7D00] 1; SAVE 250 -> 0x7CC1 (gold); LOAD CHARACTER 9;
    //   SAVE [0x7D00] -> 0x4C00 (0: not found); SAVE [0x7D00] -> 0x4C01 (again: 1);
    //   FIND ITEM 41; IF= SAVE 1 -> 0x4C02; DESTROY ITEMS 41; FIND ITEM 41; IF= SAVE 1 -> 0x4C03;
    //   SPELL 7 0x4C04 0x4C05; ROB 1 50 0; DAMAGE 0xE0 1 1 4 0 (everyone, 5 points, no save);
    //   WHO "WHO"; ADD NPC 22 100; EXIT
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x0A); op_imm(c, 1);
    c.push_back(0x09); op_imm(c, 250); op_addr(c, 0x7CC1);
    c.push_back(0x0A); op_imm(c, 9);
    c.push_back(0x09); op_addr(c, 0x7D00); op_addr(c, 0x4C00);
    c.push_back(0x09); op_addr(c, 0x7D00); op_addr(c, 0x4C01);
    c.push_back(0x32); op_imm(c, 41);
    c.push_back(0x16); c.push_back(0x09); op_imm(c, 1); op_addr(c, 0x4C02);
    c.push_back(0x40); op_imm(c, 41);
    c.push_back(0x32); op_imm(c, 41);
    c.push_back(0x16); c.push_back(0x09); op_imm(c, 1); op_addr(c, 0x4C03);
    c.push_back(0x3B); op_imm(c, 7); op_addr(c, 0x4C04); op_addr(c, 0x4C05);
    c.push_back(0x28); op_imm(c, 1); op_imm(c, 50); op_imm(c, 0);
    c.push_back(0x2E); op_imm(c, 0xE0); op_imm(c, 1); op_imm(c, 1); op_imm(c, 4); op_imm(c, 0);
    c.push_back(0x39); op_str(c, "WHO");
    c.push_back(0x36); op_imm(c, 22); op_imm(c, 100);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((kBase + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((kBase + first) >> 8);
    }
    ecl::GameState gs;
    PartyHost host;
    host.p = &pa;
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    static const char* const kWords[ecl::kScriptWords] = {"", "", " dies. ", " is hit FOR ", " points of Damage.",
                                                         "killed"};
    static ecl::Vm vm(gs, host, *pr->ecl_ops);
    vm.set_party(&pa);
    vm.set_words(kWords);
    CHECK(vm.init_script());
    ecl::Stop r = vm.run(vm.entry(4));
    // DAMAGE: a line each ("\n" before it), then "press <enter>"
    int lines = 0;
    while (r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print) {
        if (strcmp(vm.text(), "\n") != 0) {
            CHECK(strstr(vm.text(), " is hit FOR 5 points of Damage.") != nullptr);
            ++lines;
        }
        r = vm.resume();
    }
    CHECK(lines == 3 && r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Key);
    CHECK(pa.m[1].rec[0x101] == 250 / 2 && pa.m[0].rec[0x101] == 50);   // gold set, then half robbed
    CHECK(vm.get(0x4C00) == 0 && vm.get(0x4C01) == 1);                  // not found once
    CHECK(vm.get(0x4C02) == 1 && vm.get(0x4C03) == 0 && pa.m[1].n_items == 1 && pa.m[1].items[0][0x2E] == 40);
    CHECK(vm.get(0x4C04) == 4 && vm.get(0x4C05) == 2);
    CHECK(pa.m[0].hp() == 15 && pa.m[2].hp() == 15);
    r = vm.resume();
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Who && strcmp(vm.prompt(), "WHO") == 0);
    r = vm.answer(2);
    // ADD NPC: the new member, selected, an NPC with morale 100 / 2; EXIT puts back LOAD CHARACTER's choice
    CHECK(r == ecl::Stop::Stopped && pa.count == 4 && pa.m[3].rec[0xF7] == (0x80 | 50) && vm.get(0x7F3E) == 4);
    CHECK(pa.selected == 0);                                             // restored to the start's
    CHECK(host.changed >= 3 && host.killed == 0);
    // Removal: LOAD CHARACTER i, SAVE 0 -> 0x7C00, SAVE 0 -> 0x7D00, LOAD CHARACTER i + 0x80; DUMP
    Bytes c2;
    for (int i = 0; i < 5; ++i) { c2.push_back(0); op_addr(c2, 0); }
    const size_t f2 = c2.size();
    c2.push_back(0x0A); op_imm(c2, 3);
    c2.push_back(0x09); op_imm(c2, 0); op_addr(c2, 0x7C00);
    c2.push_back(0x09); op_imm(c2, 0); op_addr(c2, 0x7D00);
    c2.push_back(0x0A); op_imm(c2, 0x83);
    c2.push_back(0x3E);
    c2.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c2[1 + i * 4] = 1;
        c2[2 + i * 4] = static_cast<uint8_t>((kBase + f2) & 0xFF);
        c2[3 + i * 4] = static_cast<uint8_t>((kBase + f2) >> 8);
    }
    memcpy(gs.code, c2.data(), c2.size());
    gs.code_len = static_cast<uint32_t>(c2.size());
    CHECK(vm.init_script());
    pa.m[3].rec[0x196] = 1;
    r = vm.run(vm.entry(4));
    // The NPC (member 3) gone; the one before it (member 2) selected, then dumped too
    CHECK(r == ecl::Stop::Stopped && pa.count == 2 && vm.get(0x7F3E) == 2);
    // Everyone killed: "killed", press <enter>, the host told
    for (int i = 0; i < pa.count; ++i) pa.m[i].rec[0x1A4] = 3;
    Bytes c3;
    for (int i = 0; i < 5; ++i) { c3.push_back(0); op_addr(c3, 0); }
    const size_t f3 = c3.size();
    c3.push_back(0x2E); op_imm(c3, 0xE0); op_imm(c3, 1); op_imm(c3, 1); op_imm(c3, 19); op_imm(c3, 0);
    c3.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c3[1 + i * 4] = 1;
        c3[2 + i * 4] = static_cast<uint8_t>((kBase + f3) & 0xFF);
        c3[3 + i * 4] = static_cast<uint8_t>((kBase + f3) >> 8);
    }
    memcpy(gs.code, c3.data(), c3.size());
    gs.code_len = static_cast<uint32_t>(c3.size());
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    bool said_killed = false, said_dies = false;
    while (r == ecl::Stop::Waiting) {
        if (vm.wait() == ecl::Wait::Print && strcmp(vm.text(), "killed") == 0) said_killed = true;
        if (vm.wait() == ecl::Wait::Print && strstr(vm.text(), " dies. ")) said_dies = true;
        r = vm.resume();
    }
    CHECK(said_killed && said_dies && host.killed == 1 && pa.m[0].health() == party::Dead);
    // PROGRAM 8 (the game won): the ending waits, the script is over; PROGRAM 5: nothing at all
    Bytes c4;
    for (int i = 0; i < 5; ++i) { c4.push_back(0); op_addr(c4, 0); }
    const size_t f4 = c4.size();
    c4.push_back(0x38); op_imm(c4, 5);
    c4.push_back(0x09); op_imm(c4, 7); op_addr(c4, 0x4C06);
    c4.push_back(0x38); op_imm(c4, 8);
    c4.push_back(0x09); op_imm(c4, 9); op_addr(c4, 0x4C07);
    c4.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c4[1 + i * 4] = 1;
        c4[2 + i * 4] = static_cast<uint8_t>((kBase + f4) & 0xFF);
        c4[3 + i * 4] = static_cast<uint8_t>((kBase + f4) >> 8);
    }
    memcpy(gs.code, c4.data(), c4.size());
    gs.code_len = static_cast<uint32_t>(c4.size());
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Won && vm.get(0x4C06) == 7);
    r = vm.resume();
    CHECK(r == ecl::Stop::Stopped && vm.get(0x4C07) != 9);
    // Pool's: after its ending the script goes on (PROGRAM 3 does nothing)
    static ecl::OpSet pool_set;
    pool_set = *pr->ecl_ops;
    pool_set.program_ends = false;
    pool_set.program_kills = false;
    static ecl::Vm pvm(gs, host, pool_set);
    pvm.set(0x4C07, 0);
    CHECK(pvm.init_script());
    r = pvm.run(pvm.entry(4));
    CHECK(r == ecl::Stop::Waiting && pvm.wait() == ecl::Wait::Won);
    r = pvm.resume();
    CHECK(pvm.get(0x4C07) == 9);
    // The Dark Queen's PROGRAM 1 (ending_program): its song (ending_sound
    // 0x27 = song 8 of 0x20 on), then its picture show; the script goes on
    static ecl::OpSet q_set;
    q_set = *pr->ecl_ops;
    q_set.music_ids = 0x20;
    q_set.ending_program = 8;
    q_set.ending_sound = 0x27;
    static ecl::Vm qvm(gs, host, q_set);
    qvm.set(0x4C07, 0);
    host.song = 0;
    CHECK(qvm.init_script());
    r = qvm.run(qvm.entry(4));
    CHECK(r == ecl::Stop::Waiting && qvm.wait() == ecl::Wait::Finale && host.song == 8);
    r = qvm.resume();
    CHECK(qvm.get(0x4C07) == 9);
    // Darkness's PROGRAM 2 (program_quit): the game ends - quit to DOS, the
    // script over; without program_quit (Curse's set) it does nothing
    Bytes c5;
    for (int i = 0; i < 5; ++i) { c5.push_back(0); op_addr(c5, 0); }
    const size_t f5 = c5.size();
    c5.push_back(0x38); op_imm(c5, 2);
    c5.push_back(0x09); op_imm(c5, 9); op_addr(c5, 0x4C07);
    c5.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c5[1 + i * 4] = 1;
        c5[2 + i * 4] = static_cast<uint8_t>((kBase + f5) & 0xFF);
        c5[3 + i * 4] = static_cast<uint8_t>((kBase + f5) >> 8);
    }
    memcpy(gs.code, c5.data(), c5.size());
    gs.code_len = static_cast<uint32_t>(c5.size());
    static ecl::OpSet quit_set;
    quit_set = *pr->ecl_ops;
    quit_set.program_quit = true;
    static ecl::Vm xvm(gs, host, quit_set);
    xvm.set(0x4C07, 0);
    CHECK(xvm.init_script());
    r = xvm.run(xvm.entry(4));
    CHECK(r == ecl::Stop::Waiting && xvm.wait() == ecl::Wait::Quit);
    r = xvm.resume();
    CHECK(r == ecl::Stop::Stopped && xvm.get(0x4C07) != 9);
    vm.set(0x4C07, 0);
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    CHECK(r == ecl::Stop::Stopped && vm.get(0x4C07) == 9);
    // Darkness's PROGRAM 1 (program_movie): VACE's FINAL movie, then the
    // script goes on after it (the original's restart comes back there)
    c5[f5 + 2] = 1;
    memcpy(gs.code, c5.data(), c5.size());
    static ecl::OpSet movie_set;
    movie_set = *pr->ecl_ops;
    movie_set.program_movie = true;
    static ecl::Vm mvm(gs, host, movie_set);
    mvm.set(0x4C07, 0);
    CHECK(mvm.init_script());
    r = mvm.run(mvm.entry(4));
    CHECK(r == ecl::Stop::Waiting && mvm.wait() == ecl::Wait::Movie && mvm.get(0x4C07) != 9);
    r = mvm.resume();
    CHECK(mvm.get(0x4C07) == 9);
    vm.set(0x4C07, 0);
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    CHECK(r == ecl::Stop::Stopped && vm.get(0x4C07) == 9);      // (Curse's set: PROGRAM 1 does nothing)
    // Treasures' PROGRAM 5 (tr_ops): the party made well, then a key, then on
    struct HealHost : PartyHost {
        int healed = 0;
        void party_healed() override { ++healed; }
    };
    static HealHost hh;
    hh.p = &pa;
    c5[f5 + 2] = 5;
    memcpy(gs.code, c5.data(), c5.size());
    static ecl::OpSet tr_set;
    tr_set = *pr->ecl_ops;
    tr_set.tr_ops = true;
    static ecl::Vm tvm(gs, hh, tr_set);
    tvm.set(0x4C07, 0);
    CHECK(tvm.init_script());
    r = tvm.run(tvm.entry(4));
    CHECK(r == ecl::Stop::Waiting && tvm.wait() == ecl::Wait::Key && hh.healed == 1 && tvm.get(0x4C07) != 9);
    r = tvm.resume();
    CHECK(hh.healed == 1 && tvm.get(0x4C07) == 9);
    vm.set(0x4C07, 0);
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    CHECK(r == ecl::Stop::Stopped && vm.get(0x4C07) == 9 && hh.healed == 1);    // (Curse's set: PROGRAM 5 does nothing)
}

// The original's ways (coab's facts / the listing): RETURN with nothing to
// return to is an EXIT (the step's member put back); SURPRISE's result
// goes nowhere the scripts or the fight see (0x02CB); the encounter menu's
// Flee weighs every member, out of action too, hasted x2 / slowed / 2
static void test_vm_events_facts()
{
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    if (!p || !p->ecl_ops) return;
    const uint16_t kBase = 0x8000;
    static party::Party pa;
    static ecl::GameState gs;
    auto run = [&](const Bytes& body, PartyHost& host, ecl::Vm*& vm, ecl::Vm& v) {
        Bytes c;
        for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, static_cast<uint16_t>(kBase + 20)); }
        c.insert(c.end(), body.begin(), body.end());
        gs = ecl::GameState{};
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        (void)host;
        vm = &v;
        CHECK(v.init_script());
        return v.run(v.entry(0));
    };
    auto party = [&](int n) {
        pa = party::Party{};
        pa.count = n;
        for (int i = 0; i < n; ++i) {
            party::Character& c = pa.m[i];
            c.rec[0] = 1; c.rec[1] = static_cast<uint8_t>('A' + i);
            c.rec[0x196] = 1; c.rec[0x1A4] = c.rec[0x78] = 20;
            c.rec[0x1A5] = 12;                                // movement 12
        }
    };
    PartyHost host;
    host.p = &pa;
    ecl::Vm* vp = nullptr;
    // RETURN, nothing to return to: the member selected before put back
    {
        party(4);
        pa.selected = 2;
        ecl::Vm vm(gs, host, *p->ecl_ops);
        vm.set_party(&pa);
        Bytes b;
        b.push_back(0x0A); op_imm(b, 0);                     // LOAD CHARACTER 0
        b.push_back(0x13);                                    // RETURN
        CHECK(run(b, host, vp, vm) == ecl::Stop::Stopped && pa.selected == 2);
    }
    // 0x7F12: the area's number (Secret's too - its interpreter's set-area)
    {
        gs = ecl::GameState{};
        gs.game_area = 2;
        ecl::OpSet sset = *p->ecl_ops;
        sset.area_by_block = true;
        ecl::Vm sv(gs, host, sset);
        CHECK(sv.get(0x7F12) == 2);
        sv.set(0x7F12, 5);
        CHECK(gs.game_area == 5 && sv.get(0x7F12) == 5);
    }
    // SURPRISE: 0x7ECB untouched
    {
        party(2);
        ecl::Vm vm(gs, host, *p->ecl_ops);
        vm.set_party(&pa);
        Bytes b;
        b.push_back(0x23); op_imm(b, 0); op_imm(b, 9); op_imm(b, 0); op_imm(b, 9);   // both sides sure to be surprised
        b.push_back(0x00);
        Bytes c;
        for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, static_cast<uint16_t>(kBase + 20)); }
        c.insert(c.end(), b.begin(), b.end());
        gs = ecl::GameState{};
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        CHECK(vm.init_script());
        vm.set(0x7ECB, 0x33);
        vm.run(vm.entry(0));
        CHECK(vm.get(0x7ECB) == 0x33);
    }
    // The dry run (Vm::probe - the Companion map's secret doors): COMPARE 4C8D, 0; IF =; SAVE 0xFF to 7EC9;
    // EXIT - refused while 4C8D is 0, passed otherwise, memory as it was after each; a PRINT or a write to a
    // character's field can't be followed (-1)
    {
        auto load = [&](const Bytes& body) {
            Bytes c;
            for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, static_cast<uint16_t>(kBase + 20)); }
            c.insert(c.end(), body.begin(), body.end());
            gs = ecl::GameState{};
            memcpy(gs.code, c.data(), c.size());
            gs.code_len = static_cast<uint32_t>(c.size());
        };
        ecl::Vm vm(gs, host, *p->ecl_ops);
        Bytes b;
        b.push_back(0x03); op_addr(b, 0x4C8D); op_imm(b, 0);
        b.push_back(0x16);
        b.push_back(0x09); op_imm(b, 0xFF); op_addr(b, 0x7EC9);
        b.push_back(0x00);
        load(b);
        CHECK(vm.init_script());
        vm.set(0x7EC9, 0x12);
        CHECK(vm.begin_probe());
        CHECK(vm.probe(vm.entry(0)) == 1);
        vm.probe_restore();
        CHECK(vm.get(0x7EC9) == 0x12);
        vm.set(0x4C8D, 1);
        CHECK(vm.probe(vm.entry(0)) == 0);
        vm.probe_restore();
        CHECK(vm.get(0x4C8D) == 0 && vm.get(0x7EC9) == 0x12);      // (the 4C8D written after begin_probe goes too)
        vm.end_probe();
        Bytes q;
        q.push_back(0x11); q.push_back(0x80); q.push_back(2); q.push_back('H'); q.push_back('I');   // PRINT "HI"
        q.push_back(0x00);
        load(q);
        CHECK(vm.init_script());
        CHECK(vm.begin_probe());
        CHECK(vm.probe(vm.entry(0)) == -1);
        vm.end_probe();
        Bytes w;
        w.push_back(0x09); op_imm(w, 5); op_addr(w, 0x7C10);       // SAVE 5 to a character's field
        w.push_back(0x00);
        load(w);
        CHECK(vm.init_script());
        CHECK(vm.begin_probe());
        CHECK(vm.probe(vm.entry(0)) == -1);
        vm.end_probe();
        CHECK(vm.get(0x7C10) == 0);
    }
    // ENCOUNTER MENU, every result Combat-or-flee (code 0), the party chooses Flee: 2 when
    // its slowest is as fast as the speed asked (12), else 1
    auto flee = [&](int want) {
        ecl::Vm vm(gs, host, *p->ecl_ops);
        vm.set_party(&pa);
        vm.set_move_affects(0x40, 0x41);
        Bytes b;
        b.push_back(0x29);
        op_imm(b, 1); op_imm(b, 0); op_imm(b, 1); op_addr(b, 0x4C00);
        for (int k = 0; k < 5; ++k) op_imm(b, 0);
        op_str(b, ""); op_str(b, ""); op_str(b, "");
        op_imm(b, 12); op_imm(b, 12);
        b.push_back(0x00);
        ecl::Stop r = run(b, host, vp, vm);
        for (int g = 0; g < 5 && r == ecl::Stop::Waiting && vm.wait() != ecl::Wait::Menu; ++g) r = vm.resume();
        CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Menu);
        vm.answer(2);
        CHECK(vm.get(0x4C00) == want);
    };
    party(3);
    flee(2);
    party(3);
    pa.m[1].rec[0x1A5] = 6; pa.m[1].rec[0x195] = party::Dead; pa.m[1].rec[0x196] = 0;   // dead and slow: still counts
    flee(1);
    party(3);
    pa.m[2].rec[0x1A5] = 6; pa.m[2].n_affects = 1; pa.m[2].affects[0][0] = 0x40;        // hasted: 12
    flee(2);
    party(3);
    pa.m[0].n_affects = 1; pa.m[0].affects[0][0] = 0x41;                                 // slowed: 6
    flee(1);
    // LOAD CHARACTER past the party: the loaded monsters (the original's list
    // goes on into them) - their fields read and written; past them: not found
    {
        struct MonHost : PartyHost {
            uint8_t mon[2][party::kRecordSize] = {};
            uint8_t* monster_record(int k) override { return k >= 0 && k < 2 ? mon[k] : nullptr; }
        } mh;
        mh.p = &pa;
        mh.mon[1][0x197] = 1;
        mh.mon[1][0x75] = 9;
        party(3);
        pa.selected = 1;
        ecl::Vm vm(gs, mh, *p->ecl_ops);
        vm.set_party(&pa);
        Bytes b;
        b.push_back(0x0A); op_imm(b, 4);                                     // the 2nd monster
        b.push_back(0x09); op_addr(b, 0x7C73); op_addr(b, 0x4C00);         // its class
        b.push_back(0x09); op_imm(b, 0x80); op_addr(b, 0x7D0C);             // to the party's side
        b.push_back(0x09); op_addr(b, 0x7EB1); op_addr(b, 0x4C01);         // its place in the list
        b.push_back(0x0A); op_imm(b, 5);                                     // past them
        b.push_back(0x09); op_addr(b, 0x7D00); op_addr(b, 0x4C02);
        b.push_back(0x00);
        CHECK(run(b, mh, vp, vm) == ecl::Stop::Stopped);
        CHECK(vm.get(0x4C00) == 9 && vm.get(0x4C01) == 4 && vm.get(0x4C02) == 0);
        CHECK(mh.mon[1][0x197] == 0 && mh.mon[1][0x198] == 1 && pa.m[1].rec[0x198] == 0 && pa.selected == 1);
    }
    // Pool of Radiance's map: SAVE 5 -> area word 0x4A00, GOTO over junk
    // (a plain number), SAVE 7 -> table 0x9710, the game word 0x6C20 = 3
    {
        const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
        CHECK(pp && pp->ecl_ops);
        if (!pp || !pp->ecl_ops) return;
        Bytes c;
        auto paddr = [&](Bytes& b, uint8_t kind, uint16_t a) { b.push_back(kind); b.push_back(a & 0xFF); b.push_back(a >> 8); };
        for (int i = 0; i < 5; ++i) { c.push_back(0); paddr(c, 1, 0x9900 + 20); }
        c.push_back(0x09); op_imm(c, 5); paddr(c, 1, 0x4A00);
        c.push_back(0x01); paddr(c, 2, 0);
        const size_t go = c.size() - 2;
        c.push_back(0x09); op_imm(c, 1); paddr(c, 1, 0x4A01);              // jumped over
        const size_t to = c.size();
        c.push_back(0x09); op_imm(c, 7); paddr(c, 1, 0x9710);
        c.push_back(0x09); op_imm(c, 3); paddr(c, 1, 0x6C20);
        c.push_back(0x34); op_imm(c, 75);                                 // Pool's ECL CLOCK: one operand
        c.push_back(0x00);
        c[go] = static_cast<uint8_t>((0x9900 + to) & 0xFF);
        c[go + 1] = static_cast<uint8_t>((0x9900 + to) >> 8);
        ecl::GameState gs;
        TestHost host;
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        ecl::Vm vm(gs, host, *pp->ecl_ops);
        CHECK(vm.init_script() && vm.entry(0) == 0x8000 + 20);
        CHECK(vm.run(vm.entry(0)) == ecl::Stop::Stopped);
        CHECK(vm.get(0x4C00) == 5 && vm.get(0x4C01) == 0 && vm.get(0x7A10) == 7 && vm.get(0x7D20) == 3);
        CHECK(vm.get(0x4BC7) == 5 && vm.get(0x4BC8) == 1);                 // 1:15
    }
}

// Darkness's scripts' memory (darkness_facts.md S3): bytes and words by
// the operand's code, the game block, the selected character's record at
// Death Knights' CALL (its GAME.OVR 0x2AB1): Curse-style addresses, not
// Darkness's 1 / 2 / 3 - CALL 0xC01E a step ahead by the facing (Turef's
// trapdoor: facing 3 = west, one square west), CALL 0x2DCB the 3D view again
// only when something moved; CALL 2 is nothing there
static void test_vm_knights_call()
{
    // (the Dark Queen's JOURNAL sentence, DQK.EXE DS 0x78A1 "This is recorded as journal entry %s." - without it the
    // VM printed the bare number and the journal was never offered: play.cpp open_script_words splits it at %s)
    if (const profile::Profile* q = profile::find(games::Game::DarkQueenOfKrynn, 449664, 449664))
        CHECK(q->script_words[ecl::kWDkJournal] == (text::kCString | (q->data_base + 0x78A1)));
    const profile::Profile* p = profile::find(games::Game::DeathKnightsOfKrynn, 74299, 82336);
    if (!p || !p->ecl_ops) return;
    struct DrawHost : TestHost {
        int redraws = 0;
        void redraw() override { ++redraws; }
    };
    auto run = [&](const Bytes& body, ecl::GameState& gs, DrawHost& h) {
        Bytes c;
        const uint16_t kBase = 0x8000;
        for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, static_cast<uint16_t>(kBase + 20)); }
        c.insert(c.end(), body.begin(), body.end());
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        ecl::Vm vm(gs, h, *p->ecl_ops);
        CHECK(vm.init_script());
        return vm.run(vm.entry(0));
    };
    static ecl::GameState gs;
    {
        gs = ecl::GameState{};
        gs.x = 6; gs.y = 9; gs.dir = 0;
        DrawHost h;
        Bytes b;
        b.push_back(0x09); op_imm(b, 3); op_addr(b, 0xC04D);      // SAVE 3 -> the facing: west
        b.push_back(0x2D); op_addr(b, 0xC01E);                    // CALL C01E: a step ahead
        b.push_back(0x2D); op_addr(b, 0x2DCB);                    // CALL 2DCB: the view again
        b.push_back(0x00);
        run(b, gs, h);
        CHECK(gs.x == 5 && gs.y == 9 && gs.dir == 6 && h.redraws == 1);
    }
    {
        gs = ecl::GameState{};
        gs.x = 0; gs.y = 15; gs.dir = 4;                           // south, at the edge: round to 0
        DrawHost h;
        Bytes b;
        b.push_back(0x2D); op_addr(b, 0xC01E);
        b.push_back(0x2D); op_imm(b, 2);                          // (Darkness's step: nothing here)
        b.push_back(0x00);
        run(b, gs, h);
        CHECK(gs.x == 0 && gs.y == 0 && h.redraws == 0);
    }
    {
        // A script's write to the party's x / y (0x34 / 0x35): 4 bits on the
        // 16 x 16 games, the whole byte on the Dark Queen's (big_maps -
        // Naulidis, 20 x 39, arrives at 11,17; v0.219.2)
        for (int big = 0; big < 2; ++big) {
            gs = ecl::GameState{};
            DrawHost h;
            Bytes c;
            for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0x8000 + 20); }
            c.push_back(0x09); op_imm(c, 11); op_addr(c, 0x34);
            c.push_back(0x09); op_imm(c, 17); op_addr(c, 0x35);
            c.push_back(0x00);
            memcpy(gs.code, c.data(), c.size());
            gs.code_len = static_cast<uint32_t>(c.size());
            static ecl::OpSet bset;
            bset = *p->ecl_ops;
            bset.big_maps = big != 0;
            ecl::Vm vm(gs, h, bset);
            CHECK(vm.init_script());
            vm.run(vm.entry(0));
            CHECK(gs.x == 11 && gs.y == (big ? 17 : 1));
        }
    }
    {
        gs = ecl::GameState{};
        gs.x = 3; gs.y = 3; gs.dir = 2;
        DrawHost h;
        Bytes b;
        b.push_back(0x2D); op_addr(b, 0x2DCB);                    // nothing moved: no redraw
        b.push_back(0x00);
        run(b, gs, h);
        CHECK(gs.x == 3 && h.redraws == 0);
    }
}

// 0x401 + its offset, the engine's Curse addresses turned into its places,
// CALL 2's step, YES NO's flags, EXPERIENCE x 100 split by classes
static void test_vm_darkness()
{
    const profile::Profile* p = profile::find(games::Game::PoolsOfDarkness, 64203, 72784);
    if (!p || !p->ecl_ops) return;
    auto op_word_addr = [](Bytes& b, uint16_t a) { b.push_back(3); b.push_back(a & 0xFF); b.push_back(a >> 8); };
    auto op_w = [](Bytes& b, uint16_t v) { b.push_back(2); b.push_back(v & 0xFF); b.push_back(v >> 8); };
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x09); op_w(c, 0x1234); op_word_addr(c, 0x0A0);     // SAVE word 0x1234 -> 0xA0 / 0xA1
    c.push_back(0x09); op_imm(c, 0x77); op_addr(c, 0x0A2);          // SAVE byte -> 0xA2
    c.push_back(0x04); op_word_addr(c, 0x0A0); op_imm(c, 1); op_word_addr(c, 0x0A4);   // ADD: word 0x1235
    c.push_back(0x09); op_addr(c, 0x401 + 0x1FC); op_addr(c, 0x0A6);      // the selected's HP (record 0x1FC)
    c.push_back(0x09); op_imm(c, 3); op_addr(c, 0x401 + 0x1FC);          // ... made 3
    c.push_back(0x2D); op_imm(c, 2);                                 // CALL 2: a step ahead
    c.push_back(0x41); op_imm(c, 0); op_imm(c, 30);                   // EXPERIENCE: the selected, 3,000
    c.push_back(0x22);                                               // YES NO
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((kBase + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((kBase + first) >> 8);
    }
    static ecl::GameState gs;
    gs = ecl::GameState{};
    gs.area1[0x21] = 1;                     // (game byte 0x22: in 3D)
    gs.area1[0x15] = 16;                    // the block (0x16)
    gs.x = 5;
    gs.y = 5;
    gs.dir = 2;                             // east
    TestHost host;
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    static party::Party pt;
    pt.clear();
    pt.count = 1;
    pt.m[0] = party::Character{};
    pt.m[0].rec[0x1A4] = 40;                // HP
    pt.m[0].rec[0x10B] = 9;                 // fighter 9
    pt.m[0].rec[0x10F] = 9;                 // thief 9: two classes
    ecl::Vm vm(gs, host, *p->ecl_ops);
    vm.set_party(&pt);
    CHECK(vm.init_script());
    CHECK(vm.run(vm.entry(0)) == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Menu && vm.items() == 2);
    CHECK(gs.area1[0x9F] == 0x34 && gs.area1[0xA0] == 0x12 && gs.area1[0xA1] == 0x77 &&
          gs.area1[0xA3] == 0x35 && gs.area1[0xA4] == 0x12 && gs.area1[0xA5] == 40);
    CHECK(pt.m[0].hp() == 3 && gs.x == 6 && gs.y == 5 && pt.m[0].exp() == 1500);
    CHECK(vm.get(0x4BF2) == 16 && vm.get(0xC04B) == 6 && vm.get(0x7F3E) == 0 && vm.dk_read(0x0A0, 2) == 0x1234);
    vm.answer(1);                           // No: "<>"
    CHECK(!vm.flag(0) && vm.flag(1));
}

// AND / OR: the flags as the original sets them - 0 against the result
static void test_vm_and()
{
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    if (!p || !p->ecl_ops) return;
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x2F); op_imm(c, 3); op_imm(c, 1); op_addr(c, 0x4C00);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((kBase + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((kBase + first) >> 8);
    }
    static ecl::GameState gs;
    gs = ecl::GameState{};
    TestHost host;
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    ecl::Vm vm(gs, host, *p->ecl_ops);
    CHECK(vm.init_script());
    vm.run(vm.entry(0));
    CHECK(vm.get(0x4C00) == 1 && !vm.flag(0) && vm.flag(1) && vm.flag(2) && !vm.flag(3) && vm.flag(4) && !vm.flag(5));

    // ON GOTO with a long table (more than an instruction's operands): the
    // 26th place; past the table when out of range
    for (int sel : {25, 40}) {
        Bytes g;
        for (int i = 0; i < 5; ++i) { g.push_back(0); op_addr(g, 0); }
        const size_t at = g.size();
        g.push_back(0x25); op_imm(g, sel); op_imm(g, 30);
        std::vector<size_t> slots;
        for (int i = 0; i < 30; ++i) { slots.push_back(g.size()); op_addr(g, 0); }
        const size_t after = g.size();
        g.push_back(0x09); op_imm(g, 7); op_addr(g, 0x4C01);          // (out of range: on to here)
        g.push_back(0x00);
        const size_t hit = g.size();
        g.push_back(0x09); op_imm(g, 9); op_addr(g, 0x4C01);
        g.push_back(0x00);
        for (int i = 0; i < 30; ++i) {
            const size_t t = i == 25 ? hit : after;
            g[slots[i] + 1] = static_cast<uint8_t>((kBase + t) & 0xFF);
            g[slots[i] + 2] = static_cast<uint8_t>((kBase + t) >> 8);
        }
        for (int i = 0; i < 5; ++i) {
            g[1 + i * 4] = 1;
            g[2 + i * 4] = static_cast<uint8_t>((kBase + at) & 0xFF);
            g[3 + i * 4] = static_cast<uint8_t>((kBase + at) >> 8);
        }
        gs = ecl::GameState{};
        memcpy(gs.code, g.data(), g.size());
        gs.code_len = static_cast<uint32_t>(g.size());
        ecl::Vm v2(gs, host, *p->ecl_ops);
        CHECK(v2.init_script());
        CHECK(v2.run(v2.entry(0)) == ecl::Stop::Stopped);
        CHECK(v2.get(0x4C01) == (sel == 25 ? 9 : 7));
    }
}

// Game Fixes' money (Tom, 2026-10-31): any coins worth a price pay it, the
// change exact, the money then in the highest coins - the rules' part, and
// a script that reads a member's platinum (Phlan's inn) and writes a reward
// in copper
static void test_coin_fixes()
{
    party::Character ch{};
    auto set = [&](std::initializer_list<int> v) {
        int i = 0;
        for (int n : v) { ch.rec[0xFB + i * 2] = static_cast<uint8_t>(n); ch.rec[0xFC + i * 2] = static_cast<uint8_t>(n >> 8); ++i; }
    };
    auto is = [&](std::initializer_list<int> v) {
        int i = 0;
        for (int n : v) if (ch.money(i++) != n) return false;
        return true;
    };
    set({7, 50, 4, 3, 0, 2, 1});               // 7 + 500 + 400 + 600 copper's worth
    ch.rec[0x187] = 100;                        // carried: 64 coins + 36
    CHECK(rules::copper_worth(ch) == 1507);
    rules::coins_up(ch);
    CHECK(is({7, 0, 1, 2, 1, 2, 1}) && ch.encumbrance() == 100 - (64 - 11));   // (gems, jewels kept)
    CHECK(rules::pay_any(ch, nullptr, 5) && is({7, 0, 1, 2, 0}));             // 1 platinum's worth paid
    int counter[7] = {0, 0, 0, 0, 1, 0, 0};
    CHECK(!rules::pay_any(ch, counter, 8) && is({7, 0, 1, 2, 0}) && counter[4] == 1);   // 1507: not enough
    CHECK(rules::pay_any(ch, counter, 6) && is({0, 0, 0, 0, 0}));             // 507 + 1000 - 1200
    CHECK(counter[0] == 7 && counter[1] == 0 && counter[2] == 1 && counter[3] == 1 && counter[4] == 0);
    int up[7] = {0, 0, 0, 0, 0xFFFF, 0, 0};
    up[3] = 10;
    rules::coins_up(up);                        // (platinum full: the gold stays)
    CHECK(up[4] == 0xFFFF && up[3] == 10);

    // Champions' own worths (places 0-4: copper 5, bronze 10, silver 1 - weightless, steel 50, platinum 25)
    static const int kChamp[5] = {5, 10, 1, 50, 25};
    rules::set_coin_worths(kChamp, 2);
    CHECK(rules::coin_unit() == 50);
    set({10, 5, 3, 0, 1, 0, 0});                // 50 + 50 + 3 + 25 = 128
    ch.rec[0x187] = 40;                          // carried: 16 coins (the silver weighs nothing) + 24
    CHECK(rules::copper_worth(ch) == 128);
    rules::coins_up(ch);
    CHECK(is({0, 0, 3, 2, 1}) && ch.encumbrance() == 40 - (16 - 3));        // 125: 2 steel 1 platinum, silver kept
    CHECK(rules::pay_any(ch, nullptr, 2) && is({0, 0, 3, 0, 1}));           // 2 steel paid: 28 left
    CHECK(!rules::pay_any(ch, nullptr, 1));                                   // 28 < 50
    int counter2[7] = {20, 0, 0, 0, 0, 0, 0};                                  // 100 in copper
    CHECK(rules::pay_any(ch, counter2, 2) && is({0, 0, 0, 0, 0}));            // 28 + 100 - 100
    CHECK(counter2[0] == 0 && counter2[1] == 0 && counter2[2] == 3 && counter2[3] == 0 && counter2[4] == 1);
    rules::set_coin_worths(nullptr, -1);
    CHECK(rules::coin_unit() == 200);

    // The script: 0x4C00 = the platinum, copper + 500, then EXIT
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    if (!p || !p->ecl_ops) return;
    CHECK(p->ecl_ops->five_coins);
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    const size_t first = c.size();
    c.push_back(0x09); op_addr(c, 0x7CC3); op_addr(c, 0x4C00);
    c.push_back(0x04); op_addr(c, 0x7CBB); c.push_back(2); c.push_back(500 & 0xFF); c.push_back(500 >> 8); op_addr(c, 0x7CBB);
    c.push_back(0x09); op_addr(c, 0x7CBB); op_addr(c, 0x4C01);
    c.push_back(0x00);
    for (int i = 0; i < 5; ++i) {
        c[1 + i * 4] = 1;
        c[2 + i * 4] = static_cast<uint8_t>((kBase + first) & 0xFF);
        c[3 + i * 4] = static_cast<uint8_t>((kBase + first) >> 8);
    }
    for (bool fix : {true, false}) {
        rules::set_all(fix);
        static ecl::GameState gs;
        gs = ecl::GameState{};
        TestHost host;
        memcpy(gs.code, c.data(), c.size());
        gs.code_len = static_cast<uint32_t>(c.size());
        static party::Party pt;
        pt.clear();
        pt.count = 1;
        pt.m[0] = party::Character{};
        pt.m[0].rec[0x101] = 30;                // 30 gold, no platinum
        ecl::Vm vm(gs, host, *p->ecl_ops);
        vm.set_party(&pt);
        CHECK(vm.init_script());
        CHECK(vm.run(vm.entry(0)) == ecl::Stop::Stopped);
        const party::Character& m = pt.m[0];
        if (fix) {
            // read as 6 platinum; the 500 copper (read back as written) made gold and electrum at the end
            CHECK(vm.get(0x4C00) == 6 && vm.get(0x4C01) == 500);
            CHECK(m.money(0) == 0 && m.money(1) == 0 && m.money(2) == 1 && m.money(3) == 2 && m.money(4) == 6);
        } else {
            CHECK(vm.get(0x4C00) == 0 && m.money(0) == 500 && m.money(3) == 30 && m.money(4) == 0);
        }
    }
    rules::set_all(true);
}

// Pool's PROTECTION runes read as the word of the script's that fits
// (synthetic: SAVE "word" -> 0x7B90 lines; runes 2 cells each)
static void test_rune_word()
{
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    CHECK(p && p->ecl_ops);
    if (!p || !p->ecl_ops) return;
    auto build = [](std::vector<uint8_t>& c, const char* const* words, int n) {
        c.clear();
        for (int i = 0; i < n; ++i) {
            const char* w = words[i];
            std::vector<uint8_t> six;
            for (const char* q = w; *q; ++q) six.push_back(static_cast<uint8_t>(*q - 0x40));
            while (six.size() % 4) six.push_back(0);
            std::vector<uint8_t> packed;
            for (size_t k = 0; k < six.size(); k += 4) {
                packed.push_back(static_cast<uint8_t>(six[k] << 2 | six[k + 1] >> 4));
                packed.push_back(static_cast<uint8_t>((six[k + 1] & 0xF) << 4 | six[k + 2] >> 2));
                packed.push_back(static_cast<uint8_t>((six[k + 2] & 3) << 6 | six[k + 3]));
            }
            const size_t bytes = (strlen(w) * 6 + 7) / 8;
            packed.resize(bytes);
            c.push_back(0x09);
            c.push_back(0x80);
            c.push_back(static_cast<uint8_t>(packed.size()));
            c.insert(c.end(), packed.begin(), packed.end());
            c.push_back(0x81);
            c.push_back(0x90);
            c.push_back(0x7B);
        }
        c.push_back(0x00);
    };
    auto cells = [](const char* runes, uint8_t* out) {     // a letter -> its rune's 2 cells (this test's own runes)
        int n = 0;
        for (const char* q = runes; *q; ++q) {
            out[n++] = static_cast<uint8_t>(0x41 + (*q - 'A') * 2);
            out[n++] = static_cast<uint8_t>(0x42 + (*q - 'A') * 2);
        }
        return n;
    };
    static const char* const kWords[] = {"LEAVE", "TOPATRY", "ZOB", "TIGTANK"};
    std::vector<uint8_t> code;
    build(code, kWords, 4);
    char map[128] = {}, out[16];
    uint8_t r[24];
    int n = cells("ZOB", r);
    CHECK(ecl::rune_word(code.data(), static_cast<uint32_t>(code.size()), *p->ecl_ops, r, n, map, out, sizeof out) &&
          strcmp(out, "ZOB") == 0);
    n = cells("TIGTANK", r);
    CHECK(ecl::rune_word(code.data(), static_cast<uint32_t>(code.size()), *p->ecl_ops, r, n, map, out, sizeof out) &&
          strcmp(out, "TIGTANK") == 0);
    n = cells("TOPATRY", r);
    CHECK(ecl::rune_word(code.data(), static_cast<uint32_t>(code.size()), *p->ecl_ops, r, n, map, out, sizeof out) &&
          strcmp(out, "TOPATRY") == 0);
    // Two words of the same shape and nothing learned: neither said
    static const char* const kTwo[] = {"ZOB", "AXE"};
    build(code, kTwo, 2);
    char fresh[128] = {};
    n = cells("ZOB", r);
    CHECK(!ecl::rune_word(code.data(), static_cast<uint32_t>(code.size()), *p->ecl_ops, r, n, fresh, out, sizeof out));
    // ... but with the runes' letters learned before, the one that fits
    CHECK(ecl::rune_word(code.data(), static_cast<uint32_t>(code.size()), *p->ecl_ops, r, n, map, out, sizeof out) &&
          strcmp(out, "ZOB") == 0);
}

static void test_ecl_vm()
{
    {
        char out[16];
        const uint8_t hi[] = {0x20, 0x90};     // "HI"
        ecl::unpack_string(hi, 2, out, sizeof out);
        CHECK(strcmp(out, "HI") == 0);
    }
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    CHECK(p && p->ecl_ops);
    if (!p || !p->ecl_ops) return;
    // first (entry 4):
    //   SAVE 5 -> 0x4C00; ADD [0x4C00] + 3 -> 0x4C01; COMPARE [0x4C01], 8;
    //   IF = PRINTCLEAR "HELLO"; IF != PRINT "WRONG"
    //   SAVE 9 -> party x; LOAD FILES 4, 2, 255; LOAD PIECES 3, 255, 9
    //   GOSUB clock; VERTICAL MENU 0x4C02 "PICK" 2 items "ONE" "TWO"
    //   RANDOM 3 -> 0x4C03; NEWECL 7
    // clock: ECL CLOCK 75 minutes (slot 1); PICTURE 12; RETURN
    // other entries: EXIT
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, 0); }
    auto patch = [&](size_t at, size_t target) {
        c[at] = 1;
        c[at + 1] = static_cast<uint8_t>((kBase + target) & 0xFF);
        c[at + 2] = static_cast<uint8_t>((kBase + target) >> 8);
    };
    const size_t first = c.size();
    c.push_back(0x09); op_imm(c, 5); op_addr(c, 0x4C00);
    c.push_back(0x04); op_addr(c, 0x4C00); op_imm(c, 3); op_addr(c, 0x4C01);
    c.push_back(0x03); op_addr(c, 0x4C01); op_imm(c, 8);
    c.push_back(0x16); c.push_back(0x12); op_str(c, "HELLO");
    c.push_back(0x17); c.push_back(0x11); op_str(c, "WRONG");
    c.push_back(0x09); op_imm(c, 9); op_addr(c, 0xC04B);
    c.push_back(0x21); op_imm(c, 4); op_imm(c, 2); op_imm(c, 255);
    c.push_back(0x37); op_imm(c, 3); op_imm(c, 255); op_imm(c, 9);
    c.push_back(0x02); op_addr(c, 0);
    const size_t gosub_at = c.size() - 3;
    c.push_back(0x15); op_addr(c, 0x4C02); op_str(c, "PICK"); op_imm(c, 2); op_str(c, "ONE"); op_str(c, "TWO");
    c.push_back(0x08); op_imm(c, 3); op_addr(c, 0x4C03);
    c.push_back(0x20); op_imm(c, 7);
    const size_t clock = c.size();
    c.push_back(0x34); op_imm(c, 75); op_imm(c, 1);
    c.push_back(0x0E); op_imm(c, 12);
    c.push_back(0x13);
    const size_t quiet = c.size();
    c.push_back(0x00);
    for (int i = 0; i < 4; ++i) patch(1 + i * 4, quiet);
    patch(1 + 4 * 4, first);
    patch(gosub_at, clock);

    ecl::GameState gs;
    TestHost host;
    host.next = {0, 0, 0x00};               // the block NEWECL loads: no entries (fails init)
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    ecl::Vm vm(gs, host, *p->ecl_ops);
    static const char* const kWords[ecl::kScriptWords] = {"Both sides wait.", "The monsters flee.", " dies. ",
                                                         " is hit FOR ", " points of Damage.", "killed"};
    vm.set_words(kWords);
    CHECK(vm.init_script());
    CHECK(vm.entry(4) == kBase + first && vm.entry(0) == kBase + quiet);
    CHECK(vm.run(vm.entry(0)) == ecl::Stop::Stopped);

    ecl::Stop r = vm.run(vm.entry(4));
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print && vm.clear() && strcmp(vm.text(), "HELLO") == 0);
    CHECK(vm.get(0x4C00) == 5 && vm.get(0x4C01) == 8 && vm.flag(0) && !vm.flag(1));
    r = vm.resume();
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::ListMenu);
    CHECK(strcmp(vm.prompt(), "PICK") == 0 && vm.items() == 2 && strcmp(vm.item(1), "TWO") == 0);
    CHECK(gs.x == 9 && gs.moved);
    CHECK(host.map == 4 && vm.get(0x4BC5) == 4);
    CHECK(host.walls[1] == 3 && host.walls[2] == -1 && host.walls[3] == 9);
    CHECK(host.pic == 12);
    CHECK(vm.get(0x4BC7) == 5 && vm.get(0x4BC8) == 1 && vm.get(0x4BC9) == 1);   // 1:15
    // The answer, then NEWECL whose block won't load: an error, nothing run
    r = vm.answer(1);
    CHECK(vm.get(0x4C02) == 1 && vm.get(0x4C03) <= 3);
    CHECK(host.loads == 1 && r == ecl::Stop::Error);

    // A loadable next block: NEWECL switches script
    Bytes nb = {0x12, 0x34};
    for (int i = 0; i < 5; ++i) { nb.push_back(0); op_addr(nb, kBase + 20); }
    nb.push_back(0x00);
    host.next = nb;
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    CHECK(vm.init_script());
    r = vm.run(vm.entry(4));
    while (r == ecl::Stop::Waiting) r = vm.wait() == ecl::Wait::ListMenu ? vm.answer(0) : vm.resume();
    CHECK(r == ecl::Stop::NewScript && gs.script == 7 && gs.code_len == nb.size() - 2);
    CHECK(vm.entry(4) == kBase + 20);
    CHECK(vm.get(0x4C00) == 0);             // a new script clears its variables

    // CALL 6803: the picture's next frame, then the game's delay (speed 4 = 0.4 s)
    Bytes an;
    for (int i = 0; i < 5; ++i) { an.push_back(0); op_addr(an, kBase + 20); }
    an.push_back(0x2D); op_addr(an, 0x6803);
    an.push_back(0x00);
    memcpy(gs.code, an.data(), an.size());
    gs.code_len = static_cast<uint32_t>(an.size());
    CHECK(vm.init_script());
    vm.set(0x4BFC, 4);
    r = vm.run(vm.entry(0));
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Pause && vm.pause_ms() == 400 && host.frames == 1);
    CHECK(vm.resume() == ecl::Stop::Stopped);
    // speed 0, the fastest: no delay at all (Turbo Pascal's Delay(0))
    vm.set(0x4BFC, 0);
    r = vm.run(vm.entry(0));
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Pause && vm.pause_ms() == 0 && host.frames == 2);
    CHECK(vm.resume() == ecl::Stop::Stopped);

    // SETUP MONSTER sprite 7, at most 1 square away, picture 9: the sprite
    // one square off; APPROACH: the sprite next to the party, then (after a
    // pause) the picture
    Bytes mon;
    for (int i = 0; i < 5; ++i) { mon.push_back(0); op_addr(mon, kBase + 20); }
    mon.push_back(0x0C); op_imm(mon, 7); op_imm(mon, 1); op_imm(mon, 9);
    mon.push_back(0x0D);
    mon.push_back(0x00);
    memcpy(gs.code, mon.data(), mon.size());
    gs.code_len = static_cast<uint32_t>(mon.size());
    CHECK(vm.init_script());
    vm.set(0x4BE6, 1);
    host.pic = -1;
    r = vm.run(vm.entry(0));
    CHECK(host.sprites == 2 && host.sprite_id == 7 && host.sprite_dist == 0);
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Pause && host.pic == -1);
    CHECK(vm.resume() == ecl::Stop::Stopped && host.pic == 9);
    {
        // OpSet::enc_none (Darkness, Treasures, Death Knights - v0.274.1): sprite
        // 0xFF draws no sprite (the view stays as it is) and, with no sprite, the
        // picture comes at any distance; picture 0xFF draws nothing - the
        // picture already up stays (Treasures' "GUARDS! GUARDS!")
        static ecl::OpSet none_set;
        none_set = *p->ecl_ops;
        none_set.enc_none = true;
        static ecl::Vm nvm(gs, host, none_set);
        Bytes nm;
        for (int i = 0; i < 5; ++i) { nm.push_back(0); op_addr(nm, kBase + 20); }
        nm.push_back(0x0C); op_imm(nm, 0xFF); op_imm(nm, 1); op_imm(nm, 9);
        nm.push_back(0x00);
        memcpy(gs.code, nm.data(), nm.size());
        gs.code_len = static_cast<uint32_t>(nm.size());
        CHECK(nvm.init_script());
        nvm.set(0x4BE6, 1);
        host.pic = -1;
        const int sprites = host.sprites;
        ecl::Stop nr = nvm.run(nvm.entry(0));
        while (nr == ecl::Stop::Waiting) nr = nvm.resume();
        CHECK(host.sprites == sprites && host.pic == 9);
        nm.clear();
        for (int i = 0; i < 5; ++i) { nm.push_back(0); op_addr(nm, kBase + 20); }
        nm.push_back(0x0C); op_imm(nm, 0xFF); op_imm(nm, 0); op_imm(nm, 0xFF);
        nm.push_back(0x00);
        memcpy(gs.code, nm.data(), nm.size());
        gs.code_len = static_cast<uint32_t>(nm.size());
        CHECK(nvm.init_script());
        host.pic = 0x14;
        nr = nvm.run(nvm.entry(0));
        while (nr == ecl::Stop::Waiting) nr = nvm.resume();
        CHECK(host.sprites == sprites && host.pic == 0x14);
    }

    // ENCOUNTER MENU: 2 squares off (open ground, max 2), the far text, then
    // Combat Wait Flee Advance. Results all "1" (fight on Combat, Wait = both
    // wait, Advance = come closer)
    Bytes em;
    for (int i = 0; i < 5; ++i) { em.push_back(0); op_addr(em, kBase + 20); }
    em.push_back(0x29);
    op_imm(em, 3); op_imm(em, 2); op_imm(em, 4); op_addr(em, 0x4C05);
    for (int i = 0; i < 5; ++i) op_imm(em, 1);
    op_str(em, "NEAR"); op_str(em, "MID"); op_str(em, "FAR");
    op_imm(em, 6); op_imm(em, 9);
    em.push_back(0x00);
    memcpy(gs.code, em.data(), em.size());
    gs.code_len = static_cast<uint32_t>(em.size());
    CHECK(vm.init_script());
    vm.set(0x4BE6, 1);
    vm.set(0x4C05, 77);
    r = vm.run(vm.entry(0));
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print && strcmp(vm.text(), "FAR") == 0);
    CHECK(host.sprite_id == 3 && host.sprite_dist == 2);
    r = vm.resume();
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Menu && strcmp(vm.item(3), "Advance") == 0);
    r = vm.answer(3);                       // Advance: one square closer, the menu again
    CHECK(host.sprite_dist == 1 && r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print &&
          strcmp(vm.text(), "MID") == 0);
    r = vm.resume();
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Menu);
    r = vm.answer(1);                       // Wait: "Both sides wait."
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print && strcmp(vm.text(), "Both sides wait.") == 0);
    r = vm.resume();                        // the text again, then the menu
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Print);
    r = vm.resume();
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Menu);
    CHECK(vm.get(0x4C05) == 77);
    r = vm.answer(0);                       // Combat
    CHECK(r == ecl::Stop::Stopped && vm.get(0x4C05) == 1);

    // An endless loop is stopped
    Bytes loop;
    for (int i = 0; i < 5; ++i) { loop.push_back(0); op_addr(loop, kBase + 20); }
    loop.push_back(0x01); op_addr(loop, kBase + 20);
    memcpy(gs.code, loop.data(), loop.size());
    gs.code_len = static_cast<uint32_t>(loop.size());
    CHECK(vm.init_script());
    CHECK(vm.run(vm.entry(0)) == ecl::Stop::Error);
}

// A small PDF like the GOG journals: each page one JPEG (synthetic ones)
struct MemOut : journal::Output {
    Bytes b;
    bool write_at(uint32_t pos, const uint8_t* d, size_t n) override
    {
        if (b.size() < pos + n) b.resize(pos + n);
        memcpy(b.data() + pos, d, n);
        return true;
    }
};

static Bytes make_pdf()
{
    std::string s = "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
    std::vector<size_t> off(10, 0);
    auto obj = [&](int n, const std::string& body) {
        off[n] = s.size();
        s += std::to_string(n) + " 0 obj\n" + body + "\nendobj\n";
    };
    auto image = [&](int n, int w, int h, const uint8_t* data, size_t len, int len_obj) {
        off[n] = s.size();
        s += std::to_string(n) + " 0 obj\n<</Type/XObject/Subtype/Image/Width " + std::to_string(w) + "/Height " +
             std::to_string(h) + "/BitsPerComponent 8/Filter/DCTDecode/ColorSpace/DeviceRGB/Length " +
             std::to_string(len_obj) + " 0 R>>stream\r\n";
        s.append(reinterpret_cast<const char*>(data), len);
        s += "\r\nendstream\nendobj\n";
        off[len_obj] = s.size();
        s += std::to_string(len_obj) + " 0 obj\n" + std::to_string(len) + "\nendobj\n";
    };
    obj(1, "<</Type/Catalog/Pages 2 0 R>>");
    obj(2, "<</Type/Pages/Kids[3 0 R 4 0 R]/Count 2/Resources<</XObject<</Im9 7 0 R>>>>>>");
    obj(3, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 31 23]/Resources<</XObject<</Im1 5 0 R>>/ProcSet[/PDF/ImageC]>>>>");
    obj(4, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 20 16]>>");       // inherits its /Resources
    image(5, kJpeg0W, kJpeg0H, kJpeg0, sizeof kJpeg0, 6);
    image(7, kJpeg1W, kJpeg1H, kJpeg1, sizeof kJpeg1, 8);
    const size_t xref = s.size();
    s += "xref\n0 9\n0000000000 65535 f \n";
    for (int n = 1; n <= 8; ++n) {
        char e[24];
        snprintf(e, sizeof e, "%010zu 00000 n \n", off[n]);
        s += e;
    }
    s += "trailer\n<</Size 9/Root 1 0 R/ID[<0A1B2C3D4E5F60718293A4B5C6D7E8F9><00112233445566778899AABBCCDDEEFF>]>>\n";
    s += "startxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return Bytes(s.begin(), s.end());
}

// A spread a page (the Treasures journal's way): two pictures, the right
// one first in the dictionary, the content stream placing them
static Bytes make_pdf2()
{
    std::string s = "%PDF-1.4\n";
    std::vector<size_t> off(10, 0);
    auto obj = [&](int n, const std::string& body) {
        off[n] = s.size();
        s += std::to_string(n) + " 0 obj\n" + body + "\nendobj\n";
    };
    auto image = [&](int n, int w, int h, const uint8_t* data, size_t len) {
        off[n] = s.size();
        s += std::to_string(n) + " 0 obj\n<</Type/XObject/Subtype/Image/Width " + std::to_string(w) + "/Height " +
             std::to_string(h) + "/BitsPerComponent 8/Filter/DCTDecode/Length " + std::to_string(len) + ">>stream\r\n";
        s.append(reinterpret_cast<const char*>(data), len);
        s += "\r\nendstream\nendobj\n";
    };
    const std::string content = "q 1 i 0 0 cm\rq 31 0 0 23 300.5 8.5 cm/ImR DoQ q 23 0 0 17 18.4 8.6 cm\n/ImL Do Q";
    obj(1, "<</Type/Catalog/Pages 2 0 R>>");
    obj(2, "<</Type/Pages/Kids[3 0 R]/Count 1>>");
    obj(3, "<</Type/Page/Parent 2 0 R/Contents 4 0 R/Resources<</XObject<</ImR 5 0 R/ImL 6 0 R>>>>>>");
    off[4] = s.size();
    s += "4 0 obj\n<</Length " + std::to_string(content.size()) + ">>stream\n" + content + "\nendstream\nendobj\n";
    image(5, kJpeg0W, kJpeg0H, kJpeg0, sizeof kJpeg0);
    image(6, kJpeg1W, kJpeg1H, kJpeg1, sizeof kJpeg1);
    const size_t xref = s.size();
    s += "xref\n0 7\n0000000000 65535 f \n";
    for (int n = 1; n <= 6; ++n) {
        char e[24];
        snprintf(e, sizeof e, "%010zu 00000 n \n", off[n]);
        s += e;
    }
    s += "trailer\n<</Size 7/Root 1 0 R/ID[<00000000000000000000000000000002><00>]>>\n";
    s += "startxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return Bytes(s.begin(), s.end());
}

// PDF 1.5 the Champions of Krynn journal's way: a cross-reference stream
// (PNG Up rows) and the catalog, page tree and pages inside an object stream;
// the streams zlib with one stored DEFLATE block (no compression needed)
static std::string zstored(const std::string& d)
{
    std::string z = "\x78\x01";
    z += '\x01';                                            // final, stored
    const uint16_t n = static_cast<uint16_t>(d.size());
    z += static_cast<char>(n & 255);
    z += static_cast<char>(n >> 8);
    z += static_cast<char>(~n & 255);
    z += static_cast<char>((~n >> 8) & 255);
    return z + d + std::string("\0\0\0\0", 4);             // (the Adler-32 isn't checked)
}

// (many_index: the table as an updated file's - each object a /Index pair
// of its own, ten free ones after them: 17 pairs)
static Bytes make_pdf3(bool many_index = false)
{
    std::string s = "%PDF-1.5\n";
    std::vector<size_t> off(8, 0);
    // object stream 5: objects 1 (catalog), 2 (pages), 3 (the page)
    const std::string o1 = "<</Type/Catalog/Pages 2 0 R>>", o2 = "<</Type/Pages/Kids[3 0 R]/Count 1>>",
                      o3 = "<</Type/Page/Parent 2 0 R/Resources<</XObject<</Im0 4 0 R>>>>>>";
    const std::string head = "1 0 2 " + std::to_string(o1.size() + 1) + " 3 " + std::to_string(o1.size() + o2.size() + 2) + " ";
    const std::string body = o1 + "\n" + o2 + "\n" + o3;
    off[4] = s.size();
    s += "4 0 obj\n<</Type/XObject/Subtype/Image/Width " + std::to_string(kJpeg1W) + "/Height " + std::to_string(kJpeg1H) +
         "/BitsPerComponent 8/Filter/DCTDecode/Length " + std::to_string(sizeof kJpeg1) + ">>stream\n";
    s.append(reinterpret_cast<const char*>(kJpeg1), sizeof kJpeg1);
    s += "\nendstream\nendobj\n";
    const std::string zs = zstored(head + body);
    off[5] = s.size();
    s += "5 0 obj\n<</Type/ObjStm/N 3/First " + std::to_string(head.size()) + "/Filter/FlateDecode/Length " +
         std::to_string(zs.size()) + ">>stream\n" + zs + "\nendstream\nendobj\n";
    off[6] = s.size();
    // the xref stream: W [1 3 1]; rows type 0 (free), 2 x3 (in stream 5), 1 (4, 5, 6)
    const uint32_t rows[7][3] = {{0, 0, 0}, {2, 5, 0}, {2, 5, 1}, {2, 5, 2}, {1, static_cast<uint32_t>(off[4]), 0},
                                 {1, static_cast<uint32_t>(off[5]), 0}, {1, static_cast<uint32_t>(off[6]), 0}};
    std::string x;
    uint8_t up[5] = {};
    for (int k = 0; k < (many_index ? 17 : 7); ++k) {
        static const uint32_t kFree[3] = {0, 0, 0};
        const uint32_t* r = k < 7 ? rows[k] : kFree;
        const uint8_t raw[5] = {static_cast<uint8_t>(r[0]), static_cast<uint8_t>(r[1] >> 16), static_cast<uint8_t>(r[1] >> 8),
                                static_cast<uint8_t>(r[1]), static_cast<uint8_t>(r[2])};
        x += '\x02';                                        // PNG Up
        for (int i = 0; i < 5; ++i) x += static_cast<char>(static_cast<uint8_t>(raw[i] - up[i]));
        memcpy(up, raw, 5);
    }
    const std::string zx = zstored(x);
    std::string index;
    if (many_index) {
        index = "/Index[";
        for (int k = 0; k < 17; ++k) index += std::to_string(k < 7 ? k : k + 3) + " 1 ";
        index += "]";
    }
    s += std::string("6 0 obj\n<</Type/XRef/Size ") + (many_index ? "20" : "7") + index +
         "/W[1 3 1]/Root 1 0 R/ID[<00000000000000000000000000000003><00>]"
         "/DecodeParms<</Columns 5/Predictor 12>>/Filter/FlateDecode/Length " + std::to_string(zx.size()) + ">>stream\n" +
         zx + "\nendstream\nendobj\n";
    s += "startxref\n" + std::to_string(off[6]) + "\n%%EOF\n";
    return Bytes(s.begin(), s.end());
}

// The Gold Box Companion's journal (Steam / SNEG): a synthetic Game.dat
// The icon gallery's tables: every choice in range, no see-through colour
// 0, every look distinct; apply / match round trips, the size untouched
static void test_icon_looks()
{
    using namespace icon_looks;
    for (int i = 0; i < kSchemes; ++i)
        for (int k = 0; k < 6; ++k) CHECK((kScheme[i].c[k] & 15) && (kScheme[i].c[k] >> 4));
    for (int i = 0; i < kLooks; ++i) {
        CHECK(kLook[i].head < kHeads && kLook[i].body < kBodies && kLook[i].scheme < kSchemes);
        for (int j = 0; j < i; ++j)
            CHECK(kLook[i].head != kLook[j].head || kLook[i].body != kLook[j].body || kLook[i].scheme != kLook[j].scheme);
    }
    for (int i = 0; i < kSchemes; ++i)
        for (int j = 0; j < i; ++j) CHECK(memcmp(kScheme[i].c, kScheme[j].c, 6) != 0);
    CHECK(count(Page::Looks) == kLooks && count(Page::Heads) == kHeads && count(Page::Bodies) == kBodies &&
          count(Page::Colours) == kSchemes);
    uint8_t rec[0x200] = {};
    rec[0x141] = 3;
    rec[0x142] = 9;
    rec[0x144] = 1;
    const uint8_t mine[6] = {0x21, 0x43, 0x65, 0x87, 0xA9, 0xCB};
    memcpy(rec + 0x145, mine, 6);
    CHECK(match(Page::Heads, rec) == 3 && match(Page::Bodies, rec) == 9);
    CHECK(match(Page::Colours, rec) == -1 && match(Page::Looks, rec) == -1);
    apply(Page::Heads, 11, rec);
    CHECK(rec[0x141] == 11 && rec[0x142] == 9 && memcmp(rec + 0x145, mine, 6) == 0);
    apply(Page::Bodies, 30, rec);
    CHECK(rec[0x141] == 11 && rec[0x142] == 30);
    apply(Page::Colours, 5, rec);
    CHECK(memcmp(rec + 0x145, kScheme[5].c, 6) == 0 && rec[0x141] == 11 && rec[0x142] == 30);
    CHECK(match(Page::Colours, rec) == 5);
    apply(Page::Looks, 7, rec);
    CHECK(rec[0x141] == kLook[7].head && rec[0x142] == kLook[7].body &&
          memcmp(rec + 0x145, kScheme[kLook[7].scheme].c, 6) == 0);
    CHECK(match(Page::Looks, rec) == 7 && rec[0x144] == 1);
    uint8_t h, b, c[6];
    preview(Page::Heads, 2, rec, &h, &b, c);
    CHECK(h == 2 && b == kLook[7].body && rec[0x141] == kLook[7].head);   // the record unchanged
    preview(Page::Heads, 99, rec, &h, &b, c);                             // out of range: as it is
    CHECK(h == kLook[7].head);
}

// The Companion's icons (a synthetic 24 x 24 BMP) and the picks file
static void test_gbc_icons()
{
    for (int bits : {24, 32}) {
        const int bytes = bits / 8, stride = (24 * bytes + 3) & ~3;
        Bytes bmp(54 + stride * 24, 0);
        auto le32 = [&](int at, uint32_t v) { for (int k = 0; k < 4; ++k) bmp[at + k] = static_cast<uint8_t>(v >> (8 * k)); };
        bmp[0] = 'B'; bmp[1] = 'M';
        le32(10, 54); le32(14, 40); le32(18, 24); le32(22, 24);
        bmp[26] = 1; bmp[28] = static_cast<uint8_t>(bits);
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 24; ++x) {
                uint8_t* px = &bmp[54 + (23 - y) * stride + x * bytes];          // bottom-up
                // background dark grey; (2,1) black; (3,1) bright red; (5,4) near-yellow
                int r = 85, g = 85, b = 85;
                if (y == 1 && x == 2) r = g = b = 0;
                if (y == 1 && x == 3) r = 255, g = 85, b = 85;
                if (y == 4 && x == 5) r = 250, g = 250, b = 90;
                px[0] = static_cast<uint8_t>(b); px[1] = static_cast<uint8_t>(g); px[2] = static_cast<uint8_t>(r);
            }
        dax::MemorySource src(bmp.data(), static_cast<uint32_t>(bmp.size()));
        uint8_t pic4[gbc_icons::kPicBytes];
        CHECK(gbc_icons::bmp_to_pic4(src, pic4));
        auto nib = [&](int x, int y) { const uint8_t b = pic4[y * 12 + x / 2]; return x & 1 ? b & 15 : b >> 4; };
        CHECK(nib(0, 0) == 0 && nib(2, 1) == 8 && nib(3, 1) == 12 && nib(5, 4) == 14 && nib(23, 23) == 0);
    }
    Bytes junk(60, 0);
    dax::MemorySource jsrc(junk.data(), static_cast<uint32_t>(junk.size()));
    uint8_t pic4[gbc_icons::kPicBytes];
    CHECK(!gbc_icons::bmp_to_pic4(jsrc, pic4));
    gbc_icons::Choices c;
    const char* text = "MATHEW=3\r\nSHARA=12\nbad line\nX=0\nTOOLONGNAMEXXXXXXXXX=4\n";
    gbc_icons::parse(text, strlen(text), c);
    CHECK(c.count == 2 && gbc_icons::find(c, "MATHEW") == 3 && gbc_icons::find(c, "SHARA") == 12 &&
          gbc_icons::find(c, "MARK") == 0);
    gbc_icons::set(c, "MARK", 7);
    gbc_icons::set(c, "MATHEW", 0);
    CHECK(c.count == 2 && gbc_icons::find(c, "MATHEW") == 0 && gbc_icons::find(c, "MARK") == 7);
    char out[100];
    const size_t n = gbc_icons::write(c, out, sizeof out);
    gbc_icons::Choices d;
    gbc_icons::parse(out, n, d);
    CHECK(d.count == 2 && gbc_icons::find(d, "SHARA") == 12 && gbc_icons::find(d, "MARK") == 7);
}

static void test_journal_gbc()
{
    const std::string dat =
        "junk <items>\r\nSword\r\n</items>\r\n"
        "<journal 1>\r\n(this is a long note, see elsewhere)\r\n\r\n</journal>\r\n"
        "<journal 2>\r\nThe first line of a paragraph\r\n  goes on here.\r\n\r\nA second\r\nparagraph.\r\n\r\n</journal>\r\n"
        "<journal 7>\r\n(map)\r\n\r\n</journal>\r\n"
        "<journal 12>\r\n\r\n</journal>"
        "<journal 26>\r\nA small book:\r\n\r\nBefore the\r\npicture.\r\n\r\n(picture)\r\n\r\nAfter it.\r\n</journal>"
        "<journal 27>\r\nNo file:\r\n\r\n(picture)\r\n\r\nThe end.\r\n</journal>";
    dax::MemorySource src(reinterpret_cast<const uint8_t*>(dat.data()), dat.size());
    journal::GbcEntry es[8];
    CHECK(journal::gbc_entries(src, es, 8) == 6);
    CHECK(es[0].number == 1 && es[0].picture && es[1].number == 2 && !es[1].picture && es[2].number == 7 && es[2].picture &&
          es[3].number == 12 && !es[3].picture);
    char t[200];
    CHECK(journal::gbc_text(src, es[1], t, sizeof t) == strlen(t));
    CHECK(strcmp(t, "The first line of a paragraph goes on here.\nA second paragraph.") == 0);
    CHECK(journal::gbc_text(src, es[2], t, sizeof t) == 5 && strcmp(t, "(map)") == 0);
    // JOURNAL.DAT: entry 7's picture there (the JPEG at its own size), entry 1's not (its note as text)
    struct Pics : journal::GbcPictures {
        dax::MemorySource jpg{kJpeg0, sizeof kJpeg0};
        dax::ByteSource* open(int number) override { return number == 7 || number == 26 ? &jpg : nullptr; }
    } pics;
    MemOut out;
    CHECK(journal::make_gbc(src, pics, "gbc:1234", out, nullptr, nullptr));
    dax::MemorySource js(out.b.data(), out.b.size());
    journal::Info info;
    // (26: text, picture, text = 3 pieces; 27 has no picture: one text piece)
    CHECK(journal::read_info(js, info) && info.entries == 6 && info.pieces == 8 && strcmp(info.pdf_id, "gbc:1234") == 0);
    int first = 0, count = 0;
    journal::PieceInfo pi;
    CHECK(journal::find(js, info, 'J', 2, &first, &count) && count == 1 && journal::piece(js, info, first, pi) && pi.text() &&
          pi.h == static_cast<int>(strlen("The first line of a paragraph goes on here.\nA second paragraph.")) &&
          memcmp(out.b.data() + pi.offset, "The first line", 14) == 0);
    CHECK(journal::find(js, info, 'J', 7, &first, &count) && journal::piece(js, info, first, pi) && !pi.text() &&
          pi.w == kJpeg0W && pi.h == kJpeg0H);
    CHECK(journal::find(js, info, 'J', 1, &first, &count) && journal::piece(js, info, first, pi) && pi.text() &&
          memcmp(out.b.data() + pi.offset, "(this is", 8) == 0);
    CHECK(journal::find(js, info, 'J', 12, &first, &count) && journal::piece(js, info, first, pi) && pi.text() && pi.h == 1);
    CHECK(!journal::find(js, info, 'J', 3, &first, &count));
    CHECK(journal::find(js, info, 'J', 26, &first, &count) && count == 3);
    CHECK(journal::piece(js, info, first, pi) && pi.text() && pi.h == static_cast<int>(strlen("A small book:\nBefore the picture.")) &&
          memcmp(out.b.data() + pi.offset, "A small book:\nBefore the picture.", pi.h) == 0);
    CHECK(journal::piece(js, info, first + 1, pi) && !pi.text() && pi.w == kJpeg0W && pi.h == kJpeg0H);
    CHECK(journal::piece(js, info, first + 2, pi) && pi.text() && pi.h == 9 && memcmp(out.b.data() + pi.offset, "After it.", 9) == 0);
    CHECK(journal::find(js, info, 'J', 27, &first, &count) && count == 1 && journal::piece(js, info, first, pi) && pi.text() &&
          memcmp(out.b.data() + pi.offset, "No file:\n(picture)\nThe end.", pi.h) == 0);
    // The note finder
    size_t ma = 0, mb = 0;
    const char* tx = "Text.\n(map)\nMore (x).";
    CHECK(journal::gbc_marker(tx, strlen(tx), &ma, &mb) && ma == 6 && mb == 11);
    CHECK(!journal::gbc_marker("Plain (text) here.", 18, &ma, &mb));
}

// A typeset journal (the Steam / SNEG PDFs' way, synthetic): objects past
// pdf::kMaxObjects (the tagged books have thousands), content streams in
// FlateDecode (stored blocks here), a simple font with /Differences and a
// /ToUnicode CMap, a composite (Type0, Identity-H) font with /W widths, q / Q
// keeping the font, TJ's spacing, a dingbat font's check boxes
static std::string stored_zlib(const std::string& data)
{
    // zlib header, one stored (BTYPE 00) final block, a dummy Adler-32
    std::string z = "\x78\x01";
    z += '\x01';
    const uint16_t n = static_cast<uint16_t>(data.size());
    z += static_cast<char>(n & 0xFF);
    z += static_cast<char>(n >> 8);
    z += static_cast<char>(~n & 0xFF);
    z += static_cast<char>((~n >> 8) & 0xFF);
    z += data;
    z += std::string("\0\0\0\0", 4);
    return z;
}

static Bytes make_typeset_pdf()
{
    std::string s = "%PDF-1.4\n";
    std::vector<std::pair<int, size_t>> off;
    auto obj = [&](int n, const std::string& body) {
        off.push_back({n, s.size()});
        s += std::to_string(n) + " 0 obj\n" + body + "\nendobj\n";
    };
    auto stream = [&](int n, const std::string& dict, const std::string& data, bool flate) {
        off.push_back({n, s.size()});
        const std::string d = flate ? stored_zlib(data) : data;
        s += std::to_string(n) + " 0 obj\n<<" + dict + (flate ? "/Filter/FlateDecode" : "") + "/Length " +
             std::to_string(d.size()) + ">>stream\r\n" + d + "\r\nendstream\nendobj\n";
    };
    // Font F1 (1501): codes 1 and 2 by /Differences (T, a), 3 by its
    // ToUnicode (a right quote), the rest WinAnsi; every glyph 500 wide
    std::string widths = "[";
    for (int c = 1; c <= 126; ++c) widths += " 500";
    widths += "]";
    obj(1, "<</Type/Catalog/Pages 2 0 R>>");
    obj(2, "<</Type/Pages/Kids[3 0 R 4 0 R]/Count 2>>");
    obj(3, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 400 500]/Contents 1510 0 R"
           "/Resources<</Font<</F1 1501 0 R/F2 1502 0 R/F3 1505 0 R>>>>>>");
    obj(4, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 400 500]/Contents[1511 0 R 1512 0 R]"
           "/Resources<</Font<</F1 1501 0 R/F2 1502 0 R>>>>>>");
    obj(1501, "<</Type/Font/Subtype/Type1/BaseFont/ABCDEF+Body/FirstChar 1/LastChar 126/Widths " + widths +
                  "/Encoding<</Type/Encoding/BaseEncoding/WinAnsiEncoding/Differences[1/T/a]>>/ToUnicode 1503 0 R>>");
    stream(1503, "", "/CIDInit /ProcSet findresource begin\n1 begincodespacerange <00> <FF> endcodespacerange\n"
                     "1 beginbfchar\n<03> <2019>\nendbfchar\nendcmap\n", true);
    // Font F2 (1502): Identity-H, CIDs 5.. "Journal Entry 3" by a bfrange
    // and a bfchar; widths from /W
    obj(1502, "<</Type/Font/Subtype/Type0/BaseFont/GHIJKL+Head/Encoding/Identity-H/DescendantFonts[1504 0 R]"
              "/ToUnicode 1506 0 R>>");
    obj(1504, "<</Type/Font/Subtype/CIDFontType2/BaseFont/GHIJKL+Head/DW 1000/W[5[600 600 600]8 40 550]>>");
    // (CIDs 5-16: J o u r n a l, space, E t y 3; 32-34: A B C by an incrementing range)
    stream(1506, "", "1 begincodespacerange <0000> <FFFF> endcodespacerange\n2 beginbfrange\n"
                     "<0005> <0010> [<004A> <006F> <0075> <0072> <006E> <0061> <006C> <0020> <0045> <0074> <0079> <0033>]\n"
                     "<0020> <0022> <0041>\nendbfrange\n", true);
    obj(1505, "<</Type/Font/Subtype/TrueType/BaseFont/MNOPQR+ZapfDingbats/FirstChar 32/LastChar 126/Widths " + widths +
                  ">>");
    // Page 1: two tavern tales down the first column (a word broken over
    // two lines, a big heading between them in the content), a
    // proclamation at the top of the second (its first line indented)
    std::string c1 =
        "/Span <</MCID 1>>BDC BT /F1 9 Tf 1 0 0 1 20 400 Tm (\\001ale 1: Far to the north-)Tj ET EMC\n"
        "BT /F1 9 Tf 1 0 0 1 20 390 Tm (east lies a swamp.)Tj ET\n"
        "q BT /F2 16 Tf 1 0 0 1 20 450 Tm <0005000600070008>Tj ET Q\n"         // (a title: "Jour" at 16 pt)
        "BT 1 0 0 1 20 372 Tm (\\001ale 2: Wells hide)Tj ET\n"                  // (F1 again after Q)
        "BT 1 0 0 1 20 362 Tm [(old)-300(dens)] TJ ET\n"
        "BT /F3 9 Tf 1 0 0 1 200 410 Tm (o)Tj /F1 9 Tf 1 0 0 1 210 410 Tm (Proclamation CXIV)Tj ET\n"
        "BT /F1 1 Tf 9 0 0 9 228 400 Tm 0 Tc (Be it known that)Tj ET\n"
        "BT /F1 9 Tf 10 TL 1 0 0 1 200 400 Tm (the council p\\141ys)' ET\n";
    // (the last line by ' : the next line down from the line matrix)
    stream(1510, "", c1, true);
    // Page 2, two content streams: a heading in the composite font, its
    // entry's text in two paragraphs, then "13" (a page number)
    std::string c2a = "BT /F2 11 Tf 1 0 0 1 20 450 Tm <0005000600070008>Tj [<0009000A>]TJ ";
    std::string c2b = "<000B000C000D0009000E0008000F000C0010>Tj ET\nBT /F1 9 Tf 12 TL 1 0 0 1 20 436 Tm (\\001he book\\003s end.)Tj T* T* (More.)Tj ET\n"
                      "BT /F1 9 Tf 1 0 0 1 200 20 Tm (13)Tj ET\n";
    stream(1511, "", c2a, false);
    stream(1512, "", c2b, true);
    // The cross-reference table in sections (0-4, 1501-1512)
    const size_t xref = s.size();
    s += "xref\n0 5\n0000000000 65535 f \n";
    auto at = [&](int n) {
        for (auto& o : off)
            if (o.first == n) return o.second;
        return static_cast<size_t>(0);
    };
    for (int n = 1; n <= 4; ++n) {
        char e[24];
        snprintf(e, sizeof e, "%010zu 00000 n \n", at(n));
        s += e;
    }
    s += "1501 12\n";
    for (int n = 1501; n <= 1512; ++n) {
        char e[24];
        if (at(n)) snprintf(e, sizeof e, "%010zu 00000 n \n", at(n));
        else snprintf(e, sizeof e, "0000000000 00001 f \n");
        s += e;
    }
    s += "trailer\n<</Size 1513/Root 1 0 R/ID[<00000000000000000000000000000077><00>]>>\n";
    s += "startxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return Bytes(s.begin(), s.end());
}

// A PDF whose fonts are the standard ones named without /Widths (the Steam Treasures journal's OCR layer:
// Times-Roman), and an OCR layer's small "of" set close before "the" (the Steam Champions journal's Courier)
static Bytes make_std14_pdf()
{
    std::string s = "%PDF-1.4\n";
    std::vector<size_t> off(7, 0);
    auto obj = [&](int n, const std::string& body) {
        off[static_cast<size_t>(n)] = s.size();
        s += std::to_string(n) + " 0 obj\n" + body + "\nendobj\n";
    };
    std::string widths = "[";
    for (int c = 32; c <= 126; ++c) widths += " 600";
    widths += "]";
    obj(1, "<</Type/Catalog/Pages 2 0 R>>");
    obj(2, "<</Type/Pages/Kids[3 0 R]/Count 1>>");
    obj(3, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 400 500]/Contents 6 0 R/Resources<</Font<</T1 4 0 R/C1 5 0 R>>>>>>");
    obj(4, "<</Type/Font/Subtype/Type1/BaseFont/Times-Roman/Encoding/WinAnsiEncoding>>");
    obj(5, "<</Type/Font/Subtype/Type1/BaseFont/Courier/FirstChar 32/LastChar 126/Widths " + widths + ">>");
    // "th" then "e " each placed by its own Tm (t 278 + h 500 at 16 pt: 12.448 on), then "party"; "of" at 8.5 pt
    // squeezed to 88%, "the" 2 pt after it at 10.5 (under a fifth of 10.5)
    const std::string c = "BT /T1 1 Tf 16 0 0 16 100 400 Tm (th)Tj 16 0 0 16 112.3 400 Tm (e )Tj (party)Tj ET\n"
                          "BT /C1 8.5 Tf 88 Tz 1 0 0 1 145 300 Tm (of)Tj /C1 10.5 Tf 77 Tz 1 0 0 1 156 300 Tm (the)Tj ET\n";
    off[6] = s.size();
    s += "6 0 obj\n<</Length " + std::to_string(c.size()) + ">>stream\r\n" + c + "\r\nendstream\nendobj\n";
    const size_t xref = s.size();
    s += "xref\n0 7\n0000000000 65535 f \n";
    for (int n = 1; n <= 6; ++n) {
        char e[24];
        snprintf(e, sizeof e, "%010zu 00000 n \n", off[static_cast<size_t>(n)]);
        s += e;
    }
    s += "trailer\n<</Size 7/Root 1 0 R>>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
    return Bytes(s.begin(), s.end());
}

static void test_pdf_std14()
{
    const Bytes b = make_std14_pdf();
    dax::MemorySource src(b.data(), b.size());
    static pdf::Doc doc;
    CHECK(pdf::open(src, doc));
    int pages[2];
    CHECK(pdf::pages(src, doc, pages, 2) == 1);
    struct Lines : pdf::TextSink {
        std::vector<std::string> t;
        std::vector<pdf::TextLine> l;
        bool line(const pdf::TextLine& x) override
        {
            t.emplace_back(x.text, static_cast<size_t>(x.len));
            l.push_back(x);
            return true;
        }
    } lines;
    pdf::TextReader tr;
    CHECK(tr.ok() && tr.page(src, doc, pages[0], lines) == 2);
    if (lines.t.size() == 2) {
        CHECK(lines.t[0] == "the party");               // (no gap read inside "the": Times-Roman's own widths)
        // (its end: "party" 500 + 333 + 333 + 278 + 500 at 16 pt after "e ", 444 + 250)
        CHECK(std::fabs(lines.l[0].x_end - (112.3f + (444 + 250 + 500 + 444 + 333 + 278 + 500) * 0.016f)) < 0.05f);
        CHECK(lines.t[1] == "of the");                  // (the gap measured by the smaller "of")
    }
}

// The Steam journals' corrections (journal_fixes.cpp): an entry's own fixes, the apostrophes typed as spaces,
// a tale's ornament, a space before a stop; another journal's text untouched
static void test_journal_fixes()
{
    char t[256];
    auto run = [&](uint32_t key, char kind, int number, const char* in) {
        const size_t n = strlen(in);
        memcpy(t, in, n);
        const size_t m = journal::fix_text(key, kind, number, t, n, sizeof t - 1);
        t[m] = 0;
        return std::string(t);
    };
    const uint32_t treasures = 0xc17e5f3bu, champions = 0x57472e23u, gateway = 0xaacc44c2u;
    CHECK(run(treasures, 'J', 10, "\"My names is Jarbarkas.") == "\"My name is Jarbarkas.");
    CHECK(run(treasures, 'J', 11, "\"My names is Jarbarkas.") == "\"My names is Jarbarkas.");     // (J10's alone)
    CHECK(run(treasures, 'I', 1, "~i INTRODUCTION ~\nUorkh and Uorkh") == "INTRODUCTION\nLlorkh and Llorkh");
    CHECK(run(champions, 'T', 1, "0 Tavern Tale 1\n\"I ll win it back from you .\"") ==
          "Tavern Tale 1\n\"I'll win it back from you.\"");
    CHECK(run(champions, 'J', 1, "I didn t, they re off, the intruder s heads") == "I didn't, they're off, the intruder's heads");
    CHECK(run(champions, 'J', 1, "a 2 d 6, a sword, A sharp") == "a 2 d 6, a sword, A sharp");
    CHECK(run(gateway, 'J', 36, "te t al t") == "te t al t");             // (Gateway's ciphered notes)
    CHECK(run(0x12345678u, 'J', 1, "I ll go .") == "I ll go .");            // (an unknown journal: as it is)
    CHECK(run(0, 'J', 10, "My names is") == "My names is");
}

static void test_journal_typeset()
{
    // Headings
    char k = 0;
    int n = 0;
    CHECK(journal::section_heading("Tale 12: A bedraggled adventurer", 32, &k, &n) && k == 'T' && n == 12);
    CHECK(journal::section_heading("Tavern Tale 3", 13, &k, &n) && k == 'T' && n == 3);
    {
        // (a contents line - the Steam Gateway journal's - is no heading)
        const char* toc = "Introduction: First Night in Yartar .......... 1";
        CHECK(!journal::section_heading(toc, static_cast<int>(strlen(toc)), &k, &n));
        CHECK(journal::section_heading("INTRODUCTION:", 13, &k, &n) && k == 'I');
        // (scans' check boxes before the heading, glued or not; a map entry's title on its line)
        CHECK(journal::section_heading("L7 Journal Entry 1", 18, &k, &n) && k == 'J' && n == 1);
        CHECK(journal::section_heading("U journal Entry 5", 17, &k, &n) && k == 'J' && n == 5);
        CHECK(journal::section_heading("JJournal Entry 41", 17, &k, &n) && k == 'J' && n == 41);
        CHECK(journal::section_heading(".JJournal Entry 69", 18, &k, &n) && k == 'J' && n == 69);
        CHECK(journal::section_heading("JOURNAL ENTRY 44 THE RUFFIAN'S MAP", 34, &k, &n) && k == 'J' && n == 44);
        CHECK(!journal::section_heading("Journal Entry 12 tells of it", 28, &k, &n));
        CHECK(journal::section_heading("JOVRNAL ENTRY 17", 16, &k, &n) && k == 'J' && n == 17);
    }
    CHECK(journal::section_heading("TAVERN TALE #7", 14, &k, &n) && k == 'T' && n == 7);
    CHECK(journal::section_heading("Journal Entry 44:", 17, &k, &n) && k == 'J' && n == 44);
    CHECK(journal::section_heading("JOURNAL ENTRY 2", 15, &k, &n) && k == 'J' && n == 2);
    CHECK(journal::section_heading("Proclamation CXIV", 17, &k, &n) && k == 'P' && n == 114);
    CHECK(journal::section_heading("Introduction", 12, &k, &n) && k == 'I' && n == 1);
    // (a scanned heading's ornaments read as letters: still the heading)
    CHECK(journal::section_heading("~i INTRODUCTION ~", 17, &k, &n) && k == 'I' && n == 1);
    CHECK(journal::section_heading(",* INTRODUCTION tw", 18, &k, &n) && k == 'I');
    CHECK(!journal::section_heading("INTRODUCTION ......... 1", 24, &k, &n));
    CHECK(!journal::section_heading("LENORE INTRODUCTION", 19, &k, &n));
    CHECK(!journal::section_heading("An introduction to it", 21, &k, &n));
    CHECK(journal::section_heading("U Tavern Tale 12", 16, &k, &n) && k == 'T' && n == 12);
    CHECK(journal::section_heading("0 Tavern Tale 9", 15, &k, &n) && k == 'T' && n == 9);
    CHECK(!journal::section_heading("A tavern tale 3", 15, &k, &n));
    CHECK(!journal::section_heading("tale 3 of the city", 18, &k, &n));
    CHECK(!journal::section_heading("Journal Entry 52) You are", 25, &k, &n));
    CHECK(!journal::section_heading("Proclamation I have heard", 25, &k, &n));
    CHECK(!journal::section_heading("Journal Entries", 15, &k, &n));
    char f[4];
    CHECK(pdf::fold(0x2019, f) == 1 && f[0] == '\'' && pdf::fold(0xFB01, f) == 2 && strcmp(f, "fi") == 0 &&
          pdf::fold(0xE9, f) == 1 && f[0] == 'e' && pdf::fold(0x2014, f) == 2 && pdf::fold(0x2610, f) == 0);

    const Bytes pdfb = make_typeset_pdf();
    dax::MemorySource src(pdfb.data(), pdfb.size());
    // The plain open sees nothing past kMaxObjects; open_large does
    static pdf::Doc doc;
    uint32_t* more = nullptr;
    CHECK(pdf::open(src, doc) && doc.size == 1513 && pdf::slot(doc, 1501) == 0);
    CHECK(pdf::open_large(src, doc, &more) && more && doc.more_n == 1513 - pdf::kMaxObjects && pdf::slot(doc, 1501) != 0);
    int pages[4];
    CHECK(pdf::pages(src, doc, pages, 4) == 2);
    struct Lines : pdf::TextSink {
        std::vector<std::string> t;
        std::vector<pdf::TextLine> l;
        bool line(const pdf::TextLine& x) override
        {
            t.emplace_back(x.text, static_cast<size_t>(x.len));
            l.push_back(x);
            return true;
        }
    } lines;
    {
        pdf::TextReader tr;
        CHECK(tr.ok());
        CHECK(tr.page(src, doc, pages[0], lines) == 8);
        CHECK(lines.t.size() == 8);
        if (lines.t.size() == 8) {
            CHECK(lines.t[0] == "Tale 1: Far to the north-" && lines.l[0].x == 20 && lines.l[0].y == 400 &&
                  lines.l[0].size == 9);
            CHECK(lines.t[2] == "Jour" && lines.l[2].size == 16);
            CHECK(lines.t[3] == "Tale 2: Wells hide");
            CHECK(lines.t[4] == "old dens");                           // (TJ's -300: a word space)
            CHECK(lines.t[5] == "Proclamation CXIV" && lines.l[5].x == 210);     // (the check box dropped)
            CHECK(lines.t[6] == "Be it known that" && lines.l[6].x == 228 && lines.l[6].size == 9);
            CHECK(lines.t[7] == "the council pays" && lines.l[7].y == 390);
            // (the line's end: 16 glyphs of 500 at 9 pt from 228)
            CHECK(std::fabs(lines.l[6].x_end - (228 + 16 * 4.5f)) < 0.01f);
        }
        lines.t.clear();
        lines.l.clear();
        CHECK(tr.page(src, doc, pages[1], lines) == 4);
        if (lines.t.size() == 4) {
            CHECK(lines.t[0] == "Journal Entry 3" && lines.l[0].size == 11);
            CHECK(lines.t[1] == "The book's end." && lines.l[1].y == 436);
            CHECK(lines.t[2] == "More." && lines.l[2].y == 412);
            CHECK(lines.t[3] == "13");
        }
    }
    free(more);

    // The book and its sections
    MemOut book, sect;
    static journal::Section secs[journal::kMaxSections];
    journal::BookInfo info;
    CHECK(journal::make_book(src, book, sect, secs, journal::kMaxSections, info, nullptr, nullptr));
    CHECK(info.pages == 2 && info.failed == 0 && info.sections == 4 && info.count[0] == 1 && info.count[1] == 2 &&
          info.count[2] == 1);
    dax::MemorySource bs(book.b.data(), book.b.size());
    uint32_t a = 0, len = 0;
    CHECK(journal::book_pages(bs) == 2 && journal::book_page(bs, 1, &a, &len));
    const std::string p1(reinterpret_cast<const char*>(book.b.data()) + a, len);
    CHECK(p1 == "Tale 1: Far to the northeast lies a swamp.\nJour\nTale 2: Wells hide old dens\nProclamation CXIV\n"
                "Be it known that the council pays");
    CHECK(journal::book_page(bs, 2, &a, &len));
    const std::string p2(reinterpret_cast<const char*>(book.b.data()) + a, len);
    CHECK(p2 == "Journal Entry 3\nThe book's end.\nMore.");             // (the page number left out)
    CHECK(!journal::book_page(bs, 3, &a, &len));
    auto sec = [&](char kind, int num) {
        for (int i = 0; i < info.sections; ++i)
            if (secs[i].kind == kind && secs[i].number == num)
                return std::string(reinterpret_cast<const char*>(sect.b.data()) + secs[i].at, secs[i].len);
        return std::string("(none)");
    };
    CHECK(sec('T', 1) == "Tale 1: Far to the northeast lies a swamp.");      // (not the 16 pt title)
    CHECK(sec('T', 2) == "Tale 2: Wells hide old dens");
    CHECK(sec('P', 114) == "Proclamation CXIV\nBe it known that the council pays");
    CHECK(sec('J', 3) == "Journal Entry 3\nThe book's end.\nMore.");

    // JOURNAL.DAT: Game.dat's entries and the PDF's sections it lacks
    const std::string dat = "<journal 3>\r\nThe Companion's own text.\r\n</journal>\r\n"
                            "<journal 4>\r\nFour.\r\n</journal>\r\n";
    dax::MemorySource ds(reinterpret_cast<const uint8_t*>(dat.data()), dat.size());
    struct NoPics : journal::GbcPictures {
        dax::ByteSource* open(int) override { return nullptr; }
    } pics;
    struct Extra : journal::ExtraText {
        dax::MemorySource* src = nullptr;
        int opened = 0, closed = 0;
        dax::ByteSource* open() override
        {
            ++opened;
            return src;
        }
        void close() override { ++closed; }
    } extra;
    dax::MemorySource ss(sect.b.data(), sect.b.size());
    extra.src = &ss;
    extra.items = secs;
    extra.n = info.sections;
    MemOut out;
    CHECK(journal::make_gbc(ds, pics, "gbc4:1:2", out, nullptr, nullptr, &extra));
    CHECK(extra.opened == 1 && extra.closed == 1);
    dax::MemorySource js(out.b.data(), out.b.size());
    journal::Info ji;
    CHECK(journal::read_info(js, ji) && ji.entries == 5 && ji.pieces == 5 && strcmp(ji.pdf_id, "gbc4:1:2") == 0);
    int first = 0, count = 0;
    journal::PieceInfo pi;
    CHECK(journal::find(js, ji, 'J', 3, &first, &count) && journal::piece(js, ji, first, pi) && pi.text() &&
          memcmp(out.b.data() + pi.offset, "The Companion's", 15) == 0);        // (Game.dat's, not the PDF's)
    CHECK(journal::find(js, ji, 'T', 2, &first, &count) && count == 1 && journal::piece(js, ji, first, pi) && pi.text() &&
          pi.h == 27 && memcmp(out.b.data() + pi.offset, "Tale 2: Wells hide old dens", 27) == 0);
    CHECK(journal::find(js, ji, 'P', 114, &first, &count) && journal::piece(js, ji, first, pi) && pi.text());
    CHECK(journal::find(js, ji, 'J', 4, &first, &count));
    // A Game.dat entry cut short mid-word: the rest from the book's section of it (Steam Curse 51 - 2026-12-05);
    // its first words not in the book: the fewer that are (PoolRad 16); none of its words there: as it was
    auto finished = [&](const char* entry) {
        const std::string cut = std::string("<journal 3>\r\n") + entry + "\r\n</journal>\r\n";
        dax::MemorySource cs(reinterpret_cast<const uint8_t*>(cut.data()), cut.size());
        MemOut oc;
        if (!journal::make_gbc(cs, pics, "gbc4:1:3", oc, nullptr, nullptr, &extra)) return std::string("(failed)");
        dax::MemorySource jc(oc.b.data(), oc.b.size());
        journal::Info ic;
        int f3 = 0, c3 = 0;
        journal::PieceInfo p3;
        if (!journal::read_info(jc, ic) || !journal::find(jc, ic, 'J', 3, &f3, &c3) || c3 != 1 ||
            !journal::piece(jc, ic, f3, p3))
            return std::string("(none)");
        return std::string(reinterpret_cast<const char*>(oc.b.data()) + p3.offset, static_cast<size_t>(p3.h));
    };
    CHECK(finished("The book's en-") == "The book's end.\nMore.");
    CHECK(finished("At the very The book's end") == "At the very The book's end.\nMore.");
    CHECK(finished("A line the book hasn't got at all") == "A line the book hasn't got at all");
    CHECK(finished("Ends as a sentence should.") == "Ends as a sentence should.");
    // Without Game.dat: the sections alone
    dax::MemorySource none(nullptr, 0);
    MemOut out2;
    CHECK(journal::make_gbc(none, pics, "text1:9", out2, nullptr, nullptr, &extra));
    dax::MemorySource js2(out2.b.data(), out2.b.size());
    CHECK(journal::read_info(js2, ji) && ji.entries == 4 && journal::find(js2, ji, 'J', 3, &first, &count) &&
          journal::piece(js2, ji, first, pi) && memcmp(out2.b.data() + pi.offset, "Journal Entry 3\nThe book", 24) == 0);
    // A scanned book (no text): nothing found, a book without characters
    const Bytes scanned = make_pdf();
    dax::MemorySource sc(scanned.data(), scanned.size());
    MemOut b3, s3;
    journal::BookInfo i3;
    CHECK(!journal::make_book(sc, b3, s3, secs, journal::kMaxSections, i3, nullptr, nullptr) && i3.sections == 0 &&
          i3.chars == 0 && i3.failed == 2);
}

// The journal viewers' scaling (synthetic pictures): 1:1 copies, halving
// averages, enlarging keeps the ends and stays between its neighbours,
// Turn puts the picture's top along the left edge; the book's columns
// from a print profile; levels for grey print
static void test_journal_view()
{
    using resample::Tap;
    // taps: 1:1 is the pixel itself
    for (int i = 0; i < 5; ++i) {
        const Tap t = resample::tap(i, 65536, 5);
        int sum = 0, own = 0;
        for (int j = 0; j < resample::kTaps; ++j) {
            sum += t.w[j];
            if (resample::tap_index(t, j, 5) == i) own += t.w[j];
        }
        CHECK(sum == resample::kOne && own == resample::kOne);
    }
    // weights always add up, every index in range (enlarging, shrinking, far shrinking)
    const int64_t ks[] = {65536 * 3, 65536 * 19 / 10, 65536 * 7 / 10, 65536 / 2, 65536 / 3, 65536 / 7};
    for (int64_t k : ks)
        for (int i = 0; i < resample::shown(100, k); ++i) {
            const Tap t = resample::tap(i, k, 100);
            int sum = 0;
            for (int j = 0; j < resample::kTaps; ++j) {
                sum += t.w[j];
                const int x = resample::tap_index(t, j, 100);
                CHECK(x >= 0 && x < 100);
            }
            CHECK(sum == resample::kOne);
        }
    CHECK(resample::shown(168, resample::fit(168, 320)) == 320 && resample::shown(1086, resample::fit(1086, 480)) == 480);
    CHECK(resample::fit(10, 320) == 4 * 65536);                 // (at most 4 times enlarged)

    // A palette picture: a grey ramp (indexes 216 + 39 * x / (w - 1))
    struct Pic : resample::RowSource {
        int w = 0, h = 0;
        std::vector<uint8_t> px;
        int reads = 0;
        bool row(int y, uint8_t* out) override
        {
            ++reads;
            if (y < 0 || y >= h) return false;
            memcpy(out, px.data() + static_cast<size_t>(y) * w, static_cast<size_t>(w));
            return true;
        }
    };
    static uint8_t pal[256][3];
    for (int i = 0; i < 256; ++i) journal::palette_rgb(i, &pal[i][0], &pal[i][1], &pal[i][2]);
    Pic p;
    p.w = 40;
    p.h = 6;
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) p.px.push_back(static_cast<uint8_t>(216 + 39 * x / (p.w - 1)));
    std::vector<uint8_t> cache(resample::Scaler::cache_bytes(p.w));
    static resample::Scaler sc;
    uint8_t line[480 * 3];
    // 1:1 - the palette's colours exactly
    sc.begin(p.w, p.h, 65536, false, cache.data(), &p, pal);
    CHECK(sc.shown_w() == 40 && sc.shown_h() == 6);
    sc.line(2, 0, 40, line);
    bool same = true;
    for (int x = 0; x < 40; ++x) same = same && line[x * 3] == pal[p.px[2 * p.w + x]][0];
    CHECK(same);
    // halved: each shown pixel the mean of its two
    sc.begin(p.w, p.h, 65536 / 2, false, cache.data(), &p, pal);
    CHECK(sc.shown_w() == 20 && sc.shown_h() == 3);
    sc.line(1, 0, 20, line);
    same = true;
    for (int x = 0; x < 20; ++x) {
        const int want = (pal[p.px[2 * x]][0] + pal[p.px[2 * x + 1]][0] + 1) / 2;
        same = same && std::abs(line[x * 3] - want) <= 1;
    }
    CHECK(same);
    // three times: the ramp still rises, ends kept
    sc.begin(p.w, p.h, 65536 * 3, false, cache.data(), &p, pal);
    CHECK(sc.shown_w() == 120);
    sc.line(9, 0, 120, line);
    bool rising = true;
    for (int x = 1; x < 120; ++x) rising = rising && line[x * 3] + 1 >= line[(x - 1) * 3];
    CHECK(rising && line[0] == pal[216][0] && line[119 * 3] == pal[255][0]);
    // rows are read once each going down the picture (the card's reads)
    sc.begin(p.w, p.h, 65536 * 3, false, cache.data(), &p, pal);
    p.reads = 0;
    for (int y = 0; y < sc.shown_h(); ++y) sc.line(y, 0, 120, line);
    CHECK(p.reads == p.h);
    // Turned: a 3 x 2 picture of distinct colours a b c / d e f shows as
    // c f / b e / a d (its top along the left edge)
    Pic q;
    q.w = 3;
    q.h = 2;
    q.px = {0, 5, 30, 180, 185, 215};
    std::vector<uint8_t> qc(resample::Scaler::cache_bytes(q.w));
    sc.begin(q.w, q.h, 65536, true, qc.data(), &q, pal);
    CHECK(sc.shown_w() == 2 && sc.shown_h() == 3);
    uint8_t col0[9], col1[9];
    sc.column(0, 0, 3, col0);
    sc.column(1, 0, 3, col1);
    auto is = [&](const uint8_t* c, int index) {
        return c[0] == pal[index][0] && c[1] == pal[index][1] && c[2] == pal[index][2];
    };
    CHECK(is(col0, 30) && is(col0 + 3, 5) && is(col0 + 6, 0));
    CHECK(is(col1, 215) && is(col1 + 3, 185) && is(col1 + 6, 180));
    // turned and fitted: a tall map (40 x 120) at the width's fit is 320 across
    {
        Pic m;
        m.w = 40;
        m.h = 120;
        m.px.assign(static_cast<size_t>(m.w) * m.h, 215);
        std::vector<uint8_t> mc(resample::Scaler::cache_bytes(m.w));
        const int64_t k = resample::fit(m.h, 320);
        sc.begin(m.w, m.h, k, true, mc.data(), &m, pal);
        CHECK(sc.shown_w() == 320 && sc.shown_h() >= 106 && sc.shown_h() <= 107);
        uint8_t c[480 * 3];
        sc.column(sc.shown_w() - 1, 0, sc.shown_h(), c);
        CHECK(c[0] == 255 && c[(sc.shown_h() - 1) * 3 + 2] == 255);
    }

    // The book's columns: a spread - margin, two columns, the fold, two
    // more; a page number at the fold (narrow), a picture across the
    // first gutter in 4 of the 16 strips (a gutter: clear in half of them)
    {
        const int B = journal::kColumnBands;
        uint8_t clear[200];
        for (int x = 0; x < 200; ++x) clear[x] = static_cast<uint8_t>(B);
        auto print = [&](int a0, int b0, int strips) {
            for (int x = a0; x < b0; ++x) clear[x] = static_cast<uint8_t>(clear[x] > strips ? clear[x] - strips : 0);
        };
        print(8, 50, 12);
        print(54, 96, 13);
        print(106, 148, 11);
        print(152, 192, 12);
        print(98, 101, 1);              // the page number (one strip: still a gutter)
        print(40, 70, 4);               // the picture
        int x0[8], x1[8];
        const int n = journal::find_columns(clear, 200, B, x0, x1, 8);
        CHECK(n == 4);
        if (n == 4) {
            CHECK(x0[0] <= 8 && x0[0] >= 5 && x1[0] >= 50 && x1[0] <= 54);
            CHECK(x0[1] >= 50 && x0[1] <= 54 && x1[1] >= 96 && x1[1] <= 106);
            CHECK(x0[2] <= 106 && x1[2] >= 148 && x0[3] <= 152 && x1[3] >= 192);
            for (int i = 0; i + 1 < n; ++i) CHECK(x1[i] <= x0[i + 1]);
        }
        // a picture across most of a gutter closes it: three columns
        uint8_t c2[200];
        memcpy(c2, clear, sizeof c2);
        for (int x = 50; x < 54; ++x) c2[x] = static_cast<uint8_t>(B / 2 - 1);
        CHECK(journal::find_columns(c2, 200, B, x0, x1, 8) == 3 && x1[0] >= 96);
        // one picture across the page: one column
        uint8_t one[100];
        for (int x = 0; x < 100; ++x) one[x] = static_cast<uint8_t>(x >= 5 && x < 95 ? 2 : B);
        CHECK(journal::find_columns(one, 100, B, x0, x1, 8) == 1 && x0[0] <= 5 && x1[0] >= 95);
        // a blank page: the whole of it
        uint8_t none[50];
        memset(none, B, sizeof none);
        CHECK(journal::find_columns(none, 50, B, x0, x1, 8) == 1 && x0[0] == 0 && x1[0] == 50);
        // at most `max`
        CHECK(journal::find_columns(clear, 200, B, x0, x1, 2) == 2);
        // From the strips' print: a full column, a gutter, a column that
        // ends half way down (its blank lower half is no gutter); faint
        // print counts on a page of faint print
        static uint16_t ink[journal::kColumnBands * 80];
        for (int b = 0; b < B; ++b)
            for (int x = 0; x < 80; ++x) {
                const bool full = x >= 5 && x < 35, half = x >= 42 && x < 75 && b < B / 2;
                ink[b * 80 + x] = static_cast<uint16_t>(full || half ? 40 + (x * 7 + b) % 13 : (x % 9 == 0 ? 2 : 0));
            }
        uint8_t cs[80];
        journal::clear_strips(ink, 80, 80, B, 10, cs);
        CHECK(cs[38] == B && cs[20] == 0 && cs[60] == 0);
        CHECK(journal::find_columns(cs, 80, B, x0, x1, 8) == 2 && x0[0] <= 5 && x1[0] >= 35 && x0[1] <= 42 &&
              x1[1] >= 75 && x1[0] <= x0[1]);
    }
    // The book's margins (Tom, 2026-11-17): PoolRad's first page - borders 76 and
    // 56 wide round one 532 wide column - is one column; a spread's four columns
    // stay four; a sliver beside a column joins its nearer neighbour
    {
        int a0[3] = {0, 78, 610}, a1[3] = {76, 610, 666};
        CHECK(journal::join_margins(a0, a1, 3) == 1 && a0[0] == 0 && a1[0] == 666);
        int b0[4] = {0, 340, 696, 1000}, b1[4] = {332, 692, 996, 1328};
        CHECK(journal::join_margins(b0, b1, 4) == 4 && b1[1] == 692 && b0[2] == 696);
        int c0[4] = {17, 61, 260, 299}, c1[4] = {57, 260, 295, 332};
        CHECK(journal::join_margins(c0, c1, 4) == 1 && c0[0] == 17 && c1[0] == 332);
        int d0[3] = {0, 305, 322}, d1[3] = {290, 320, 620};      // (the sliver nearer the right)
        CHECK(journal::join_margins(d0, d1, 3) == 2 && d1[0] == 290 && d0[1] == 305 && d1[1] == 620);
        int e0[1] = {5}, e1[1] = {50};
        CHECK(journal::join_margins(e0, e1, 1) == 1 && e0[0] == 5 && e1[0] == 50);
    }

    // Levels: grey print (the 72 dpi scans) is drawn black, paper stays white
    {
        uint32_t hist[256] = {};
        hist[journal::kPaper] = 5000;
        hist[journal::index_of(64, 64, 64)] = 300;
        hist[journal::index_of(150, 150, 150)] = 500;
        const int black = journal::black_point(hist);
        CHECK(black >= 50 && black <= 72);
        uint8_t r, g, b;
        journal::level_rgb(journal::index_of(64, 64, 64), black, &r, &g, &b);
        CHECK(r < 16 && r == g && g == b);
        journal::level_rgb(journal::kPaper, black, &r, &g, &b);
        CHECK(r == 255 && g == 255 && b == 255);
        // real black print: nothing changes
        uint32_t h2[256] = {};
        h2[journal::kPaper] = 5000;
        h2[journal::index_of(0, 0, 0)] = 300;
        CHECK(journal::black_point(h2) == 0);
        uint32_t h3[256] = {};
        CHECK(journal::black_point(h3) == 0);
    }
}

static void test_journal()
{
    // JPEG: decodes close to what PIL makes of it, and want() skips MCUs
    {
        dax::MemorySource src(kJpeg0, sizeof kJpeg0);
        static uint8_t pool[jpeg::kPoolSize];
        jpeg::Info info;
        CHECK(jpeg::probe(src, 0, sizeof kJpeg0, pool, info) && info.width == kJpeg0W && info.height == kJpeg0H &&
              info.mcu_w == 16 && info.mcu_h == 16);
        struct Got { std::vector<uint8_t> rgb; int blocks = 0; } got;
        got.rgb.assign(kJpeg0W * kJpeg0H * 3, 0);
        auto block = [](int x, int y, int w, int h, const uint8_t* rgb, void* ctx) {
            Got& g = *static_cast<Got*>(ctx);
            ++g.blocks;
            for (int r = 0; r < h; ++r)
                memcpy(&g.rgb[((y + r) * kJpeg0W + x) * 3], rgb + r * w * 3, w * 3);
            return true;
        };
        CHECK(jpeg::decode(src, 0, sizeof kJpeg0, pool, nullptr, block, &got));
        long diff = 0;
        for (size_t i = 0; i < got.rgb.size(); ++i) diff += std::abs(got.rgb[i] - kJpeg0Rgb[i]);
        CHECK(got.blocks == 12 && diff / static_cast<long>(got.rgb.size()) < 4);
        // Only the top-left MCU, then stop
        Got one;
        one.rgb.assign(kJpeg0W * kJpeg0H * 3, 0);
        auto want = [](int x, int y, int, int, void*) { return y > 0 ? -1 : (x == 0 ? 1 : 0); };
        CHECK(jpeg::decode(src, 0, sizeof kJpeg0, pool, want, block, &one) && one.blocks == 1);
    }

    // PDF: the pages in order, their pictures (the second inherits /Resources)
    Bytes pdf_bytes = make_pdf();
    dax::MemorySource psrc(pdf_bytes.data(), pdf_bytes.size());
    static pdf::Doc doc;
    CHECK(pdf::open(psrc, doc) && doc.root == 1 && strcmp(doc.id, "0a1b2c3d4e5f60718293a4b5c6d7e8f9") == 0);
    int pages[8];
    CHECK(pdf::pages(psrc, doc, pages, 8) == 2 && pages[0] == 3 && pages[1] == 4);
    pdf::Image im;
    CHECK(pdf::page_image(psrc, doc, 3, im) && im.jpeg && im.width == kJpeg0W && im.data_len == sizeof kJpeg0 &&
          memcmp(pdf_bytes.data() + im.data_at, kJpeg0, sizeof kJpeg0) == 0);
    CHECK(pdf::page_image(psrc, doc, 4, im) && im.width == kJpeg1W && im.data_len == sizeof kJpeg1);
    // Several pictures a page: page_image's index, page_pictures left to right
    {
        Bytes two = make_pdf2();
        dax::MemorySource tsrc(two.data(), two.size());
        static pdf::Doc d2;
        int p2[2];
        CHECK(pdf::open(tsrc, d2) && pdf::pages(tsrc, d2, p2, 2) == 1);
        CHECK(pdf::page_image(tsrc, d2, p2[0], im, 1) && im.width == kJpeg1W && im.images == 2);
        CHECK(pdf::page_image(tsrc, d2, p2[0], im) && im.width == kJpeg0W);
        CHECK(!pdf::page_image(tsrc, d2, p2[0], im, 2));
        pdf::Picture pics[pdf::kMaxPictures];
        CHECK(pdf::page_pictures(tsrc, d2, p2[0], pics, pdf::kMaxPictures) == 2);
        CHECK(pics[0].index == 1 && pics[0].x == 18 && pics[0].width == kJpeg1W && pics[1].index == 0 && pics[1].x == 300);
        // A table's piece on the second picture
        static const journal::Piece kP2[] = {{1, 0, 0, kJpeg1W, kJpeg1H, 1}};
        static const journal::EntryDef kE2[] = {{'J', 3, 0, 1}};
        static const journal::Table kT2 = {"two", static_cast<uint32_t>(two.size()), "00000000000000000000000000000002",
                                           kE2, 1, kP2, 1};
        MemOut o2;
        CHECK(journal::make(tsrc, kT2, o2, nullptr, nullptr));
        dax::MemorySource j2(o2.b.data(), o2.b.size());
        static journal::Info i2;
        journal::PieceInfo pi2;
        int f2 = 0, c2 = 0;
        CHECK(journal::read_info(j2, i2) && journal::find(j2, i2, 'J', 3, &f2, &c2) && journal::piece(j2, i2, f2, pi2) &&
              pi2.w == kJpeg1W && pi2.h == kJpeg1H);
    }
    // A kClean map: its piece kCleanScale times bigger, the pieces after it where they should be
    {
        Bytes two = make_pdf2();
        dax::MemorySource tsrc(two.data(), two.size());
        static const journal::Piece kP3[] = {{1, 0, 0, kJpeg1W, kJpeg1H, 1}, {1, 0, 0, 8, 8, 0}};
        static const journal::EntryDef kE3[] = {{'J', 1, 0, 1, journal::kMap | journal::kClean}, {'J', 2, 1, 1}};
        static const journal::Table kT3 = {"clean", static_cast<uint32_t>(two.size()), "00000000000000000000000000000003",
                                           kE3, 2, kP3, 2};
        MemOut o3;
        CHECK(journal::make(tsrc, kT3, o3, nullptr, nullptr));
        dax::MemorySource j3(o3.b.data(), o3.b.size());
        static journal::Info i3;
        journal::PieceInfo a, b;
        int f = 0, c = 0, f1 = 0;
        CHECK(journal::read_info(j3, i3) && i3.revision == journal::kRevision && journal::find(j3, i3, 'J', 1, &f, &c) &&
              journal::find(j3, i3, 'J', 2, &f1, &c) && journal::piece(j3, i3, f, a) && journal::piece(j3, i3, f1, b));
        constexpr int S = journal::kCleanScale;
        CHECK(a.w == kJpeg1W * S && a.h == kJpeg1H * S && b.w == 8 && b.h == 8 &&
              b.offset == a.offset + static_cast<uint32_t>(a.w) * a.h && o3.b.size() == b.offset + 64);
    }
    // clean_map: print black, paper paper, a blotchy shaded area one grey, three times the size
    {
        constexpr int W = 24, H = 24, S = journal::kCleanScale;
        auto grey = [](int v) { return static_cast<uint8_t>(216 + (v * 39 + 127) / 255); };
        uint8_t px[W * H];
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                uint8_t v = journal::kPaper;
                if (x >= 12 && y >= 4 && y < 20) v = grey(170 + (x * 7 + y * 13) % 40);     // (the blotches)
                if (x == 4) v = grey(0);                                                       // (a wall)
                px[y * W + x] = v;
            }
        MemOut o;
        CHECK(journal::clean_map(px, W, H, o, 10));
        CHECK(o.b.size() == 10u + W * S * H * S);
        auto out = [&](int x, int y) { return o.b[10 + static_cast<size_t>(y) * W * S + x]; };
        CHECK(out(4 * S + 1, 12 * S) == grey(0));                    // the wall's middle
        CHECK(out(1, 1) == journal::kPaper && out(8 * S, 12 * S) == journal::kPaper);
        bool flat = true;
        for (int y = 7 * S; y < 17 * S; ++y)
            for (int x = 15 * S; x < 22 * S; ++x) flat = flat && out(x, y) == grey(200);
        CHECK(flat);
    }
    // A cross-reference stream and an object stream (Champions' journal)
    {
        Bytes three = make_pdf3();
        dax::MemorySource s3(three.data(), three.size());
        static pdf::Doc d3;
        int p3[2];
        CHECK(pdf::open(s3, d3) && d3.root == 1 && strcmp(d3.id, "00000000000000000000000000000003") == 0);
        CHECK((d3.offset[2] & pdf::kInStream) && !(d3.offset[4] & pdf::kInStream));
        CHECK(pdf::pages(s3, d3, p3, 2) == 1 && p3[0] == 3);
        CHECK(pdf::page_image(s3, d3, p3[0], im) && im.jpeg && im.width == kJpeg1W && im.data_len == sizeof kJpeg1 &&
              memcmp(three.data() + im.data_at, kJpeg1, sizeof kJpeg1) == 0);
        // (an updated file's table - 17 /Index pairs: the Steam Krynn journals have up to 38)
        {
            Bytes many = make_pdf3(true);
            dax::MemorySource sm(many.data(), many.size());
            static pdf::Doc dm;
            int pm[2];
            CHECK(pdf::open(sm, dm) && dm.root == 1 && dm.size == 20);
            CHECK(pdf::pages(sm, dm, pm, 2) == 1 && pm[0] == 3);
        }
        // (a damaged row filter: not read)
        Bytes bad = three;
        const std::string bs(bad.begin(), bad.end());
        const size_t at = bs.find("stream\n", bs.find("/Type/XRef"));
        CHECK(at != std::string::npos);
        if (at != std::string::npos) bad[at + 7 + 2 + 5] = 9;       // (past the zlib and stored-block headers: row 0's filter)
        dax::MemorySource sb(bad.data(), bad.size());
        CHECK(!pdf::open(sb, d3));
    }
    Bytes notpdf = {'%', 'P', 'S', '!'};
    dax::MemorySource nsrc(notpdf.data(), notpdf.size());
    CHECK(!pdf::open(nsrc, doc));
    CHECK(pdf::open(psrc, doc));

    // JOURNAL.DAT from a table: J1 = two pieces on page 1, T7 = one on page 2
    static const journal::Piece kPieces[] = {{1, 2, 3, 40, 20}, {1, 30, 30, 20, 18}, {2, 0, 5, 40, 27}};
    static const journal::EntryDef kEntries[] = {{'J', 1, 0, 2}, {'T', 7, 2, 1}};
    static const journal::Table kTable = {"test", static_cast<uint32_t>(pdf_bytes.size()),
                                          "0a1b2c3d4e5f60718293a4b5c6d7e8f9", kEntries, 2, kPieces, 3};
    MemOut out;
    int calls = 0;
    auto prog = [](int done, int total, void* ctx) { ++*static_cast<int*>(ctx); (void)done; (void)total; };
    CHECK(journal::make(psrc, kTable, out, prog, &calls) && calls == 2);
    dax::MemorySource jsrc(out.b.data(), out.b.size());
    journal::Info info;
    CHECK(journal::read_info(jsrc, info) && info.entries == 2 && info.pieces == 3 &&
          strcmp(info.pdf_id, "0a1b2c3d4e5f60718293a4b5c6d7e8f9") == 0);
    int first = -1, count = 0;
    CHECK(!journal::find(jsrc, info, 'J', 7, &first, &count));
    CHECK(journal::find(jsrc, info, 'T', 7, &first, &count) && first == 2 && count == 1);
    CHECK(journal::find(jsrc, info, 'J', 1, &first, &count) && first == 0 && count == 2);
    // Each piece holds the page's pixels there, as index_of() stores them
    const struct { const uint8_t* rgb; int w; } page_rgb[2] = {{kJpeg0Rgb, kJpeg0W}, {kJpeg1Rgb, kJpeg1W}};
    for (int i = 0; i < 3; ++i) {
        journal::PieceInfo pi;
        CHECK(journal::piece(jsrc, info, i, pi) && pi.w == kPieces[i].w && pi.h == kPieces[i].h);
        int close = 0, total = 0;
        for (int y = 0; y < pi.h; ++y)
            for (int x = 0; x < pi.w; ++x) {
                const uint8_t* p = page_rgb[kPieces[i].page - 1].rgb +
                                   ((kPieces[i].y + y) * page_rgb[kPieces[i].page - 1].w + kPieces[i].x + x) * 3;
                uint8_t r, g, b;
                journal::palette_rgb(out.b[pi.offset + y * pi.w + x], &r, &g, &b);
                const uint8_t want = journal::index_of(p[0], p[1], p[2]);
                uint8_t wr, wg, wb;
                journal::palette_rgb(want, &wr, &wg, &wb);
                close += std::abs(r - wr) + std::abs(g - wg) + std::abs(b - wb) <= 60;
                ++total;
            }
        CHECK(close * 100 >= total * 97);
    }
    // A table for another PDF: not found
    CHECK(journal::find_table(123, "00") == nullptr);
    // The firmware's tables (positions only): each found by its PDF's size
    // and /ID; entries in range, one of each number, pieces on a page
    // picture (the GOG journals: spreads of 1650 x 1275 at most)
    CHECK(journal::kTableCount >= 5);
    for (int ti = 0; ti < journal::kTableCount; ++ti) {
        const journal::Table& t = *journal::kTables[ti];
        CHECK(journal::find_table(t.pdf_size, t.pdf_id) == &t && journal::find_table(t.pdf_id) == &t);
        int maps = 0;
        for (int e = 0; e < t.n_entries; ++e)
            if (t.entries[e].flags & journal::kMap) {
                ++maps;
                CHECK(t.entries[e].kind == 'J');
            }
        CHECK(maps >= 2);                               // (every journal has its maps marked; Death Knights' has two)
        CHECK(strlen(t.pdf_id) == 32 && t.n_entries > 0 && t.n_pieces >= t.n_entries);
        for (int e = 0; e < t.n_entries; ++e) {
            const journal::EntryDef& d = t.entries[e];
            CHECK((d.kind == 'J' || d.kind == 'T' || d.kind == 'I' || d.kind == 'P') && d.number > 0 && d.count > 0 &&
                  d.first + d.count <= t.n_pieces);
            for (int k = 0; k < e; ++k)
                CHECK(!(t.entries[k].kind == d.kind && t.entries[k].number == d.number));
        }
        for (int i = 0; i < t.n_pieces; ++i) {
            const journal::Piece& p = t.pieces[i];
            CHECK(p.page >= 1 && p.w >= 30 && p.h >= 8 && p.x + p.w <= 1650 && p.y + p.h <= 1275);
        }
    }
    // Half made (no "GBJ2"): not read
    Bytes half = out.b;
    half[0] = 0;
    dax::MemorySource hsrc(half.data(), half.size());
    CHECK(!journal::read_info(hsrc, info));
    // Palette: paper is white, ink is kept
    uint8_t r, g, b;
    journal::palette_rgb(journal::index_of(240, 236, 220), &r, &g, &b);
    CHECK(r == 255 && g == 255 && b == 255);
    journal::palette_rgb(journal::index_of(30, 110, 180), &r, &g, &b);
    CHECK(b > r + 60);
    // (v0.150.0) light greys stay grey - the Treasures maps' shading -
    // and only near-white is paper
    journal::palette_rgb(journal::index_of(200, 200, 200), &r, &g, &b);
    CHECK(r > 180 && r < 230 && r == g && g == b);
    CHECK(journal::index_of(236, 236, 236) == journal::kPaper && journal::index_of(228, 228, 228) != journal::kPaper);
    CHECK(info.revision == journal::kRevision && info.maps == 0 && info.version == 1);
    // Map entries (the viewer's Turn) and the Companion's map pictures in
    // their place when there are some
    {
        static const journal::EntryDef kEm[] = {{'J', 1, 0, 2, journal::kMap}, {'T', 7, 2, 1}};
        static const journal::Table kTm = {"maps", static_cast<uint32_t>(pdf_bytes.size()),
                                           "0a1b2c3d4e5f60718293a4b5c6d7e8f9", kEm, 2, kPieces, 3};
        CHECK(journal::is_map(kTm, 'J', 1) && !journal::is_map(kTm, 'T', 7) && !journal::is_map(kTm, 'J', 7));
        struct Pics : journal::GbcPictures {
            dax::MemorySource jpg{kJpeg1, sizeof kJpeg1};
            int asked = 0;
            dax::ByteSource* open(int number) override
            {
                ++asked;
                return number == 1 ? &jpg : nullptr;
            }
        } pics;
        MemOut om;
        CHECK(journal::make(psrc, kTm, om, nullptr, nullptr, &pics) && pics.asked >= 1);
        dax::MemorySource ms(om.b.data(), om.b.size());
        static journal::Info mi;
        CHECK(journal::read_info(ms, mi) && mi.maps == 1 && mi.pieces == 4 && mi.entries == 2);
        int f = 0, c = 0;
        journal::PieceInfo pi;
        CHECK(journal::find(ms, mi, 'J', 1, &f, &c) && f == 3 && c == 1 && journal::piece(ms, mi, f, pi) &&
              pi.w == kJpeg1W && pi.h == kJpeg1H);
        int close = 0;
        for (int y = 0; y < kJpeg1H; ++y)
            for (int x = 0; x < kJpeg1W; ++x) {
                const uint8_t* q = kJpeg1Rgb + (y * kJpeg1W + x) * 3;
                uint8_t r1, g1, b1, r2, g2, b2;
                journal::palette_rgb(om.b[pi.offset + y * pi.w + x], &r1, &g1, &b1);
                journal::palette_rgb(journal::index_of(q[0], q[1], q[2]), &r2, &g2, &b2);
                close += std::abs(r1 - r2) + std::abs(g1 - g2) + std::abs(b1 - b2) <= 60;
            }
        CHECK(close * 100 >= kJpeg1W * kJpeg1H * 97);
        CHECK(journal::find(ms, mi, 'T', 7, &f, &c) && f == 2 && c == 1);
        // (without the Companion: the table's pieces)
        MemOut on;
        CHECK(journal::make(psrc, kTm, on, nullptr, nullptr, nullptr));
        dax::MemorySource ns(on.b.data(), on.b.size());
        CHECK(journal::read_info(ns, mi) && mi.maps == 0 && mi.pieces == 3 && journal::find(ns, mi, 'J', 1, &f, &c) &&
              f == 0 && c == 2);
    }

    // Mentions in the games' text
    int n = 0;
    CHECK(journal::find_mention("YOU LISTEN, AND YOU RECORD IT IN JOURNAL ENTRY 31. 'PERHAPS", &n) == 'J' && n == 31);
    CHECK(journal::find_mention("YOU PLACE IT IN YOUR JOURNAL AS ENTRY 59.", &n) == 'J' && n == 59);
    CHECK(journal::find_mention("LOG IT AS JOURNAL \nENTRY 5.", &n) == 'J' && n == 5);
    CHECK(journal::find_mention("YOU MAKE HASSAD AHWAL'S TALK ENTRY 55 IN YOUR JOURNAL.", &n) == 'J' && n == 55);   // (Pool)
    CHECK(journal::find_mention("THE ENTRY 4 TO THE CITY.", &n) == 0);
    // (Gateway's start: the journal's Introduction)
    CHECK(journal::find_mention("YOU RECORD THE HIGHLIGHTS OF THE EVENING AS THE INTRODUCTION TO YOUR JOURNAL.", &n) == 'I' &&
          n == 1);
    CHECK(journal::find_mention("YOU RECORD HIS WORDS AS THE INTRODUCTION TO YOUR JOURNAL.", &n) == 'I' && n == 1);   // (Treasures)
    CHECK(journal::find_mention("YOU OVERHEAR TAVERN TALE #12 ", &n) == 'T' && n == 12);
    CHECK(journal::find_mention("YOU OVERHEAR TAVERN TALE 7", &n) == 'T' && n == 7);
    // (Champions: the number printed after the words; "AS JOURNAL ENTRY")
    CHECK(journal::find_mention("YOU HEAR TAVERN TALE 17", &n) == 'T' && n == 17);
    CHECK(journal::find_mention("RECORD IT AS JOURNAL ENTRY 29.", &n) == 'J' && n == 29);
    CHECK(journal::find_mention("AND YOU NOTE THIS AS JOURNAL ENTRY 42.", &n) == 'J' && n == 42);
    // (Champions: "TAVERN TALE NUMBER " and the number)
    CHECK(journal::find_mention("A STRANGER MUTTERS TAVERN TALE NUMBER 9", &n) == 'T' && n == 9);
    // (Gateway: "# 40")
    CHECK(journal::find_mention("YOU WRITE IT DOWN AS JOURNAL ENTRY # 40.", &n) == 'J' && n == 40);
    // (Pool, Tom 2026-10-31: the references that didn't open their entries)
    {
        journal::Mention m[8];
        // JOURNAL further before ENTRY in the same sentence
        CHECK(journal::find_mention("THE GUIDES TALK; YOU DRAW A PLAN IN YOUR JOURNAL AND NAME IT ENTRY 12.", &n) == 'J' &&
              n == 12);
        // ... but not across a sentence's end
        CHECK(journal::find_mention("YOU CLOSE YOUR JOURNAL. THE LEDGER'S ENTRY 7 IS BLANK.", &n) == 0);
        // a list: two entries, in order
        CHECK(journal::find_mentions("YOU PUSH THE NOTES INTO YOUR JOURNAL UNDER ENTRIES 23 AND 14.", m, 8) == 2 &&
              m[0].kind == 'J' && m[0].number == 23 && m[1].kind == 'J' && m[1].number == 14);
        CHECK(journal::find_mentions("FILED IN YOUR JOURNAL AS ENTRIES 3, 8, AND 41.", m, 8) == 3 && m[0].number == 3 &&
              m[1].number == 8 && m[2].number == 41);
        // a line of a list after "... INTO YOUR JOURNAL:" - the entry in brackets
        CHECK(journal::find_mention("A BILL OF SALE FOR SIX GOATS. (ENTRY 33)", &n) == 'J' && n == 33);
        CHECK(journal::find_mention("THE TOLL IS TWO COPPERS (ENTRY FEE 5)", &n) == 0);
        // Pool's City Hall: the proclamations by their numerals ('P', the value)
        CHECK(journal::find_mentions("NOTICES HANG HERE, IN YOUR JOURNAL YOU NOTE PROCLAMATIONS XLII, CXV, CCIX, AND LX.", m,
                                     8) == 4 &&
              m[0].kind == 'P' && m[0].number == 42 && m[1].number == 115 && m[2].number == 209 && m[3].number == 60);
        // (the word and the numeral printed as two texts, joined as heard)
        CHECK(journal::find_mention("IN YOUR JOURNAL YOU NOTE PROCLAMATIONCXIV.", &n) == 'P' && n == 114);
        CHECK(journal::find_mentions("PROCLAMATIONCXXVI AND CX.", m, 8) == 2 && m[0].number == 126 && m[1].number == 110);
        CHECK(journal::find_mention("PROCLAMATION LXXVIII", &n) == 'P' && n == 78);
        // not a numeral: words after it, other words, a bad numeral
        CHECK(journal::find_mention("THE HERALD'S PROCLAMATION I HAVE HEARD.", &n) == 0);
        CHECK(journal::find_mention("PROCLAMATIONS ARE POSTED ON THE WALLS.", &n) == 0);
        CHECK(journal::find_mention("A PROCLAMATION OF PURE EVIL.", &n) == 0);
        CHECK(journal::find_mention("PROCLAMATION IIII.", &n) == 0);
        CHECK(journal::find_mention("THE STEWARD READS A PROCLAMATION.", &n) == 0);
        // the names the viewer shows
        char nm[40];
        journal::mention_name('P', 214, nm, sizeof nm);
        CHECK(strcmp(nm, "Proclamation CCXIV") == 0);
        journal::mention_name('P', 78, nm, sizeof nm);
        CHECK(strcmp(nm, "Proclamation LXXVIII") == 0);
        journal::mention_name('T', 3, nm, sizeof nm);
        CHECK(strcmp(nm, "Tavern Tale 3") == 0);
        journal::mention_name('J', 58, nm, sizeof nm);
        CHECK(strcmp(nm, "Journal Entry 58") == 0);
    }
    // Pool's GOG journal (6,325,424 bytes): 58 entries, 23 tavern tales, the
    // 18 proclamations (CCXIV the last)
    {
        const journal::Table* pt = journal::find_table(6325424u, "1d9365f3923839543e16fb839aa4631a");
        CHECK(pt != nullptr);
        int nj = 0, nt = 0, np = 0;
        bool p214 = false;
        for (int i = 0; pt && i < pt->n_entries; ++i) {
            const char k = pt->entries[i].kind;
            (k == 'T' ? nt : k == 'P' ? np : nj)++;
            if (k == 'P' && pt->entries[i].number == 214) p214 = true;
        }
        CHECK(nj == 58 && nt == 23 && np == 18 && p214);
    }
    // Champions' GOG journal (8,017,944 bytes): 88 entries and 57 tavern tales
    {
        const journal::Table* ck = journal::find_table(8017944u, "d589480a8abe1017dfb963d1fe03217a");
        CHECK(ck != nullptr);
        int js = 0, ts = 0;
        for (int e = 0; ck && e < ck->n_entries; ++e) {
            js += ck->entries[e].kind == 'J' && ck->entries[e].number <= 88;
            ts += ck->entries[e].kind == 'T' && ck->entries[e].number <= 57;
        }
        CHECK(ck && js == 88 && ts == 57 && ck->n_entries == 145);
    }
    CHECK(journal::find_mention("AND YOU RECORD IT IN JOURNAL ENTRY ", &n) == 0);
    // (Secret prints the number as a text of its own; play::heard joins them)
    CHECK(journal::find_mention(" AND YOU NOTE IT IN JOURNAL ENTRY 37.", &n) == 'J' && n == 37);
    // (Darkness: the program's sentence in mixed case)
    CHECK(journal::find_mention("It is noted as journal entry 12.", &n) == 'J' && n == 12);
    CHECK(journal::find_mention("TAVERN TALES WITH YOU,", &n) == 0);
}

static Bytes make_geo(const std::vector<std::tuple<int, int, int, int, int>>& walls)
{
    // walls: x, y, dir, type, door
    Bytes raw(1026, 0);
    uint8_t* pl = raw.data() + 2;
    for (const auto& w : walls) {
        const int x = std::get<0>(w), y = std::get<1>(w), d = std::get<2>(w), t = std::get<3>(w), door = std::get<4>(w);
        const int i = x + y * 16;
        if (d == 0) pl[i] = static_cast<uint8_t>((pl[i] & 0x0F) | t << 4);
        if (d == 2) pl[i] = static_cast<uint8_t>((pl[i] & 0xF0) | t);
        if (d == 4) pl[256 + i] = static_cast<uint8_t>((pl[256 + i] & 0x0F) | t << 4);
        if (d == 6) pl[256 + i] = static_cast<uint8_t>((pl[256 + i] & 0xF0) | t);
        pl[768 + i] = static_cast<uint8_t>(pl[768 + i] | door << d);
    }
    pl[512 + 3 + 4 * 16] = 0x90;
    return raw;
}

static void test_geo_view()
{
    // A corridor: the party at (5, 9) facing north; a wall type 2 across the
    // front of (5, 7) - two squares ahead; a door (locked) east of (5, 9)
    const Bytes g = make_geo({{5, 7, 0, 2, 0}, {5, 9, 2, 1, 2}, {5, 9, 6, 1, 1}, {0, 0, 0, 3, 0}});
    const Bytes file = make_dax({{40, g}, {41, Bytes(10, 0)}});
    dax::MemorySource src(file.data(), static_cast<uint32_t>(file.size()));
    static dax::Index idx;
    CHECK(dax::read_index(src, idx) == dax::Status::Ok);
    static geo::Map m;
    CHECK(!geo::load(src, idx, 41, m));
    CHECK(geo::load(src, idx, 40, m) && m.loaded);
    CHECK(geo::wall(m, 5, 7, geo::North) == 2 && geo::wall(m, 5, 7, geo::East) == 0);
    CHECK(geo::passage(m, 5, 9, geo::East) == 2 && geo::passage(m, 5, 9, geo::West) == 1 && geo::passage(m, 5, 9, geo::North) == 1);
    CHECK(geo::door(m, 5, 9, geo::East) == 2 && geo::flags(m, 3, 4) == 0x90);
    CHECK(geo::wall(m, 16, 16, geo::North) == 3 && geo::wall(m, -16, 0, geo::North) == 3);      // wraps
    CHECK(geo::dx(geo::East) == 1 && geo::dy(geo::North) == -1 && strcmp(geo::dir_name(5), "SW") == 0);
    {
        // A step wraps on a 16 x 16 map
        int sx = 15, sy = 0;
        CHECK(geo::step(m, sx, sy, geo::East) && sx == 0 && sy == 0);
        CHECK(geo::step(m, sx, sy, geo::North) && sx == 0 && sy == 15);
    }
    // HLIB maps (Dark Queen's GEO.GLB entries): h, w (the height first -
    // v0.219.1: Naulidis 20 wide, 39 tall), 6 header bytes, then four planes
    // of w x h bytes, x + y * w; any size up to kMaxSquares; the edges wrap round (the
    // New Aurim palace's spy passage, 27,24 east to 0,24 - DOSBox, v0.221.17)
    for (int big = 0; big < 2; ++big) {
        const int w = big ? 30 : 10, h = big ? 21 : 12, n = w * h;
        std::vector<uint8_t> g(geo::kHlibHeader + 4 * n + 2, 0);
        g[0] = static_cast<uint8_t>(h), g[1] = static_cast<uint8_t>(w);
        for (int k = 0; k < 6; ++k) g[2 + k] = static_cast<uint8_t>(k + 1);
        auto sq = [&](int plane, int x, int y) -> uint8_t& { return g[geo::kHlibHeader + plane * n + x + y * w]; };
        sq(0, w - 1, h - 1) = 0x52;          // north 5, east 2
        sq(1, 3, 2) = 0x0C;                  // west 12
        sq(2, 3, 2) = 0x85;
        sq(3, 3, 2) = 0x80;                  // the west side's door bits 2: shut (the Queen's low bit - v0.219.4)
        dax::MemorySource gs(g.data(), static_cast<uint32_t>(g.size()));
        static geo::Map hm;
        CHECK(geo::load_hlib(gs, 0, static_cast<uint32_t>(g.size()), hm) && hm.loaded && hm.wraps);
        CHECK(hm.w == w && hm.h == h && (hm.big != nullptr) == (n > 256) && hm.head[0] == 1 && hm.head[5] == 6);
        CHECK(geo::wall(hm, w - 1, h - 1, geo::North) == 5 && geo::wall(hm, w - 1, h - 1, geo::East) == 2);
        CHECK(geo::wall(hm, 3, 2, geo::West) == 12 && geo::passage(hm, 3, 2, geo::West) == 0 && geo::flags(hm, 3, 2) == 0x85);
        CHECK(geo::wall(hm, w, 2, geo::North) == geo::wall(hm, 0, 2, geo::North) && geo::flags(hm, -1, 2) == geo::flags(hm, w - 1, 2));
        int sx = w - 1, sy = 0;
        CHECK(geo::step(hm, sx, sy, geo::East) && sx == 0 && sy == 0);     // round: the far side
        CHECK(geo::step(hm, sx, sy, geo::North) && sx == 0 && sy == h - 1);
        CHECK(geo::step(hm, sx, sy, geo::South) && sy == 0);
        geo::unlock(hm, 3, 2, geo::West);
        CHECK(geo::door(hm, 3, 2, geo::West) == 1 && geo::door(hm, 2, 2, geo::East) == 1);
        CHECK(!geo::load_hlib(gs, 0, static_cast<uint32_t>(g.size()) - 4, hm) && !hm.loaded && !hm.big);   // short
        geo::release(hm);
        CHECK(hm.w == geo::kSize && hm.wraps);
    }
    {
        std::vector<uint8_t> g(geo::kHlibHeader + 4 * 40 * 40, 0);
        g[0] = g[1] = 40;                    // 1,600 squares: more than the engine takes
        dax::MemorySource gs(g.data(), static_cast<uint32_t>(g.size()));
        static geo::Map hm;
        CHECK(!geo::load_hlib(gs, 0, static_cast<uint32_t>(g.size()), hm));
    }
    // A locked door opened (Bash / Pick): this side and the next square's west side
    {
        static geo::Map u;
        u = m;
        geo::unlock(u, 5, 9, geo::East);
        CHECK(geo::door(u, 5, 9, geo::East) == 1 && geo::door(u, 6, 9, geo::West) == 1);
        CHECK(geo::door(u, 5, 9, geo::West) == geo::door(m, 5, 9, geo::West));     // the rest kept
        geo::unlock(u, 15, 3, geo::East);                                        // off the map: this side only
        CHECK(geo::door(u, 15, 3, geo::East) == 1);
        // Bash by Strength: 25 always, nothing below 3 never; a not-pickable
        // door is too strong for Str 17 (Bash goes); Pick needs a thief
        static party::Party bp;
        bp = party::Party{};
        bp.count = 1;
        bp.m[0].rec[0x11] = 25;
        create::Dice dd(5);
        bool gone = false;
        CHECK(rules::bash_door(bp, 2, dd, &gone) && rules::bash_door(bp, 3, dd, &gone) && !gone);
        bp.m[0].rec[0x11] = 2;
        CHECK(!rules::bash_door(bp, 2, dd, &gone) && !gone);
        bp.m[0].rec[0x11] = 17;
        CHECK(!rules::bash_door(bp, 3, dd, &gone) && gone);
        CHECK(!rules::has_thief(bp));
        bp.m[0].rec[0x109 + 6] = 1;
        CHECK(rules::has_thief(bp));
        bp.m[0].rec[0xEB] = 100;
        CHECK(rules::pick_lock(bp, dd));
        bp.m[0].rec[0x195] = party::Dead;
        CHECK(!rules::pick_lock(bp, dd));
        CHECK(rules::knock_member(bp, 0x1F) == -1);
        bp.m[0].rec[0x1E + 3] = 0x1F;
        CHECK(rules::knock_member(bp, 0x1F) == 0);
    }

    // A world: common tile n is solid colour n % 16 (colour 13 -> 12); wall
    // set 1, piece 2 (type 2) uses tile 9 everywhere, set 2 its own tile 46
    static view3d::World w;
    Bytes common;
    put16(common, 8); put16(common, 1); put16(common, 0); put16(common, 0); common.push_back(45);
    for (int i = 0; i < 8; ++i) common.push_back(0);
    for (int t = 0; t < 45; ++t) {
        int c = (t + 1) % 16;
        if (c == 13) c = 12;
        for (int b = 0; b < 32; ++b) common.push_back(static_cast<uint8_t>(c << 4 | c));
    }
    Bytes wd(780 * 2, 0);
    for (int k = 0; k < 156; ++k) wd[1 * 156 + k] = 9;          // set 1 piece 1 (type 2)
    for (int k = 0; k < 156; ++k) wd[780 + 0 * 156 + k] = 46;   // set 2 piece 0 (type 6): own tile 1
    const Bytes tiles = make_dax({{203, common}, {7, wd}});
    dax::MemorySource ts(tiles.data(), static_cast<uint32_t>(tiles.size()));
    CHECK(dax::read_index(ts, idx) == dax::Status::Ok);
    CHECK(view3d::load_tiles(ts, idx, 203, w.common) && w.common.count == 45);
    int n = 0;
    CHECK(!view3d::load_walls(ts, idx, 3, 7, w, &n));              // 2 parts don't fit from set 3
    CHECK(view3d::load_walls(ts, idx, 1, 7, w, &n) && n == 2 && w.walls[0].loaded && w.walls[1].loaded);
    CHECK(w.walls[1].id[0][0] == 46);                              // part 2 numbers its own tiles already
    CHECK(view3d::tiles_block(7, 1, 0) == 7 && view3d::tiles_block(14, 2, 1) == 142);
    CHECK(view3d::tiles_block(0, 3, 0) == 101 && view3d::tiles_block(0, 3, 2) == 103 && view3d::tiles_block(0, 1, 0) == 0);

    static uint8_t px[pic::kScreenW * pic::kScreenH];
    pic::Canvas c{px, pic::kScreenW, pic::kScreenH};
    c.clear(1);
    view3d::draw(c, w, m, 5, 9, geo::North, 11);
    auto at = [&](int x, int y) { return px[y * pic::kScreenW + x]; };
    CHECK(at(30, 30) == 11 && at(30, 100) == 8 && at(30, 24 + 45) == 0);   // sky, ground, the line
    CHECK(at(1, 1) == 1);                                          // outside the view: untouched
    // The far front wall: view cells rows 4-5, column 5 = pixels (64-71, 56-71)
    CHECK(at(67, 60) == 9 && at(67, 70) == 9);
    // Turned east: the locked door is in the near right side wall (group 8)
    c.clear(1);
    view3d::draw(c, w, m, 5, 9, geo::East, 0);
    CHECK(at(30, 30) == 0);                                        // indoor sky
    // Pool's flat bands: sky y 24-66, line 67, band 68-69, floor 70-111
    c.clear(1);
    view3d::draw(c, w, m, 5, 9, geo::East, view3d::Bands{11, 15, 7, 6});
    CHECK(at(25, 24) == 11 && at(25, 66) == 11 && at(25, 67) == 15 && at(25, 68) == 7 && at(25, 69) == 7 &&
          at(25, 70) == 6 && at(25, 111) == 6 && at(25, 112) == 1 && at(23, 50) == 1);
    {
        const view3d::Bands d0 = view3d::pool_bands(11, 0x41, 0x09);    // an area's start
        CHECK(d0.sky == 11 && d0.line == 15 && d0.band == 7 && d0.floor == 6);
        const view3d::Bands d1 = view3d::pool_bands(0, 0x0B, 0x08);
        CHECK(d1.line == 0 && d1.band == 8 && d1.floor == 8);
        const view3d::Bands d2 = view3d::pool_bands(0, 0x06, 0x41);
        CHECK(d2.line == 0 && d2.band == 7 && d2.floor == 1);
    }
    // Type 1 = set 1 piece 0: not filled in (no tiles) -> nothing drawn there
    // Area map without frame tiles: nothing; with: arrow at the party
    static layout::Tiles ft;
    for (int t = 0; t < layout::kTiles; ++t)
        for (int i = 0; i < 64; ++i) ft.px[t][i] = static_cast<uint8_t>(t < 4 ? 14 : (t - 4) % 16 == 13 ? 12 : (t - 4) % 16);
    ft.count = layout::kTiles;
    ft.loaded = true;
    w.frame = &ft;
    c.clear(1);
    view3d::draw_area_map(c, w, m, 5, 9, geo::East);
    // window: x from 0, y from 4 (9 - 5); the party at cell (5, 5) of the window
    CHECK(at(24 + 5 * 8 + 3, 24 + 5 * 8 + 3) == 14);
    // (5, 7) has a north wall: map piece 4 + 1 -> colour 1, at window (5, 3)
    CHECK(at(24 + 5 * 8 + 3, 24 + 3 * 8 + 3) == 1);
    CHECK(at(24 + 2 * 8 + 3, 24 + 2 * 8 + 3) == 0);                // nothing there: piece 4 -> colour 0
}

// A made-up character record, items, effects, a saved game and the
// scripts reading the selected character
static void test_party()
{
    // Darkness's 510-byte record (darkness_facts.md 30) into Curse's layout
    // (+ ext) and back: every byte but the pointers and the item count
    {
        uint8_t dk[party::kDarknessRecordSize];
        for (size_t i = 0; i < sizeof dk; ++i) dk[i] = static_cast<uint8_t>(i * 7 + 3);
        auto zero = [&](size_t a, size_t b) { memset(dk + a, 0, b - a); };
        zero(0x143, 0x147); zero(0x1A6, 0x1DF); zero(0x1E3, 0x1EB);
        dk[0] = 9;
        dk[0xAD] = 5;                                       // human
        static party::Character dc;
        party::from_darkness(dk, dc);
        CHECK(dc.race() == 7 && dc.cls() == dk[0xAE] && dc.age() == (dk[0xB0] | dk[0xB1] << 8) && dc.hp_max() == dk[0xB2]);
        CHECK(dc.rec[0x79] == dk[0xB3] && dc.ext[party::kExtBook] == dk[0x117] && dc.ext[party::kExtBook2 + 8] == dk[0x130]);
        CHECK(dc.money(4) == (dk[0x14B] | dk[0x14C] << 8) && dc.level(0) == dk[0x151] && dc.old_level(6) == dk[0x15E]);
        CHECK(dc.exp() == (dk[0x172] | dk[0x173] << 8 | dk[0x174] << 16 | (uint32_t)dk[0x175] << 24));
        CHECK(dc.rec[0x12D] == dk[0x17D] && dc.ext[party::kExtCleric89 + 1] == dk[0x185] && dc.rec[0x137] == dk[0x18F] &&
              dc.ext[party::kExtMage67] == dk[0x194]);
        // (the memorized places packed from the end into the record's 84: place 140 -> 83, place 56 -> ext's last)
        CHECK(dc.rec[0x1E + 83] == dk[0xAA] && dc.rec[0x1E] == dk[0x1E + 57] && dc.ext[party::kExtMemorized + 56] == dk[0x1E + 56]);
        CHECK(dc.health() == dk[0x1ED] && dc.hp() == dk[0x1FC] && dc.rec[0x191] == dk[0xAF] &&
              dc.ext[party::kExtMagicRes] == dk[0x1EB] && dc.ext[party::kExtTrain] == dk[0x1EC]);
        uint8_t back[party::kDarknessRecordSize];
        party::to_darkness(dc, back);
        CHECK(memcmp(back, dk, sizeof dk) == 0);
        CHECK(party::race_from_darkness(0) == 2 && party::race_from_darkness(2) == 1 && party::race_to_darkness(4) == 1 &&
              party::race_to_darkness(0) == 6);
        // The scripts write only their program's fields; status sets "enabled"
        CHECK(party::darkness_script_set(dc, 0x1FC, 33) && dc.hp() == 33);
        CHECK(party::darkness_script_set(dc, 0x1ED, 0) && dc.rec[0x195] == 0 && dc.rec[0x196] == 1);
        CHECK(party::darkness_script_set(dc, 0x1EB, 40) && dc.ext[party::kExtMagicRes] == 40);
        CHECK(party::darkness_script_set(dc, 0xA0, 7) && dc.ext[party::kExtMemorized + 0xA0 - 0x72] == 7);
        CHECK(!party::darkness_script_set(dc, 0xB2, 1) && dc.hp_max() == dk[0xB2]);
    }
    // Secret's 439-byte record into Curse's layout (+ ext) and back: every
    // byte but the in-memory pointers and the item count comes back
    {
        uint8_t sec[party::kSecretRecordSize];
        for (size_t i = 0; i < sizeof sec; ++i) sec[i] = static_cast<uint8_t>(i * 5 + 1);
        auto zero = [&](size_t a, size_t b) { memset(sec + a, 0, b - a); };
        zero(0xFB, 0xFF); zero(0x160, 0x199); zero(0x19D, 0x1A5);
        sec[0] = 7;
        memset(sec + 0x1E, 0, party::kSecretMemorized);
        sec[0x1E] = 4; sec[0x1E + 74] = 0x6F;                // memorized
        static party::Character sc;
        party::from_secret(sec, sc);
        CHECK(sc.stat(0) == sec[0x11] && sc.stat_now(5) == sec[0x1A] && sc.str00() == sec[0x1C]);
        CHECK(sc.race() == party::race_from_secret(sec[0x6B]) && sc.cls() == sec[0x6C] && sc.age() == (sec[0x6E] | sec[0x6F] << 8) &&
              sc.hp_max() == sec[0x70] && sc.hp() == sec[0x1B5] && sc.movement() == sec[0x1B6]);
        CHECK(sc.rec[0x79] == sec[0x71] && sc.rec[0xDC] == sec[0xD4] && sc.ext[party::kExtBook] == sec[0xD5] &&
              sc.ext[party::kExtBook + 16] == sec[0xE5] && sc.rec[0xDD] == sec[0xE6] && sc.rec[0xDE] == sec[0xE7]);
        CHECK(sc.money(3) == (sec[0x109] | sec[0x10A] << 8) && sc.level(5) == sec[0x116] && sc.old_level(6) == sec[0x11E]);
        CHECK(sc.sex() == sec[0x11F] && sc.alignment() == sec[0x120] && sc.rec[0x11A] == 0 && sc.rec[0x110] == 0);
        CHECK(sc.exp() == (sec[0x12C] | sec[0x12D] << 8 | sec[0x12E] << 16 | (uint32_t)sec[0x12F] << 24));
        CHECK(sc.rec[0x12D] == sec[0x132] && sc.rec[0x132] == sec[0x139] && sc.rec[0x137] == sec[0x147] &&
              sc.ext[party::kExtCleric67] == sec[0x137] && sc.ext[party::kExtMage67 + 1] == sec[0x14D]);
        CHECK(sc.rec[0x141] == sec[0x153] && sc.rec[0x14B] == sec[0x15D] && sc.ext[party::kExtFlags2] == sec[0x15E] &&
              sc.ext[party::kExtMagicRes] == sec[0x1A5] && sc.rec[0x191] == sec[0x6D]);
        CHECK(sc.encumbrance() == (sec[0x19B] | sec[0x19C] << 8) && sc.health() == sec[0x1A6] && sc.thac0() == 60 - sec[0x1AA]);
        CHECK(sc.rec[0x1E] == 4 && sc.rec[0x1E + 74] == 0x6F && sc.rec[0x1E + 75] == 0);
        uint8_t back[party::kSecretRecordSize];
        party::to_secret(sc, back);
        CHECK(memcmp(back, sec, sizeof sec) == 0);
        // Races: Secret's human (6) is Curse's 7; a tribble (0) stays one; a
        // changed race goes back in Secret's numbers
        CHECK(party::race_from_secret(6) == 7 && party::race_from_secret(3) == 1 && party::race_to_secret(7) == 6 &&
              party::race_to_secret(2) == 1);
        {
            static party::Character tc;
            uint8_t t2[party::kSecretRecordSize];
            memcpy(t2, sec, sizeof t2);
            t2[0x6B] = 0;
            party::from_secret(t2, tc);
            uint8_t b2[party::kSecretRecordSize];
            party::to_secret(tc, b2);
            CHECK(tc.race() == 0 && b2[0x6B] == 0);
            tc.rec[0x74] = 2;                                // made an elf
            party::to_secret(tc, b2);
            CHECK(b2[0x6B] == 1);
        }
        // Spells memorized past its 75 places go into free ones (from the end)
        sc.rec[0x1E + 80] = 0x22;
        sc.n_items = 3;
        party::to_secret(sc, back);
        CHECK(back[0x1E + 73] == 0x22 && back[0x1E + 74] == 0x6F && back[0x160] == 3);
        dax::MemorySource ms(sec, sizeof sec);
        static party::Character rc;
        size_t n = 0;
        CHECK(party::read_record(ms, rc, party::Format::Secret) && rc.race() == party::race_from_secret(sec[0x6B]) &&
              party::record_bytes(rc, party::Format::Secret, back, &n) == back && n == party::kSecretRecordSize &&
              memcmp(back, sec, n) == 0);
        // Items of 67 bytes (.STF): the first 63 kept
        uint8_t stf[2 * party::kSecretItemSize];
        for (size_t i = 0; i < sizeof stf; ++i) stf[i] = static_cast<uint8_t>(i);
        dax::MemorySource is(stf, sizeof stf);
        party::read_items(is, rc, party::kSecretItemSize);
        CHECK(rc.n_items == 2 && rc.items[1][0] == party::kSecretItemSize && rc.items[1][62] == party::kSecretItemSize + 62);
    }

    // Pool of Radiance's 285-byte record into Curse's layout and back: every
    // byte but the in-memory pointers and the item count comes back
    {
        uint8_t pool[party::kPoolRecordSize];
        for (size_t i = 0; i < sizeof pool; ++i) pool[i] = static_cast<uint8_t>(i * 7 + 3);
        auto zero = [&](size_t a, size_t b) { memset(pool + a, 0, b - a); };
        zero(0x7F, 0x83); zero(0xC7, 0x100); zero(0x104, 0x10C);
        pool[0] = 9;                                         // the name's length
        memset(pool + 0x17, 0, party::kPoolMemorized);
        pool[0x17 + 18] = 3; pool[0x17 + 19] = 5; pool[0x17 + 20] = 0x15;   // memorized, at the end (as Pool keeps them)
        static party::Character pc;
        party::from_pool(pool, pc);
        CHECK(pc.stat(0) == pool[0x10] && pc.stat_now(5) == pool[0x15] && pc.rec[0x1C] == pool[0x16] && pc.rec[0x1D] == pool[0x16]);
        CHECK(pc.race() == pool[0x2E] && pc.cls() == pool[0x2F] && pc.hp_max() == pool[0x32] && pc.hp() == pool[0x11B]);
        CHECK(pc.money(3) == (pool[0x8E] | pool[0x8F] << 8) && pc.level(5) == pool[0x9B] && pc.alignment() == pool[0xA0]);
        CHECK(pc.exp() == (pool[0xAC] | pool[0xAD] << 8 | pool[0xAE] << 16 | (uint32_t)pool[0xAF] << 24));
        CHECK(pc.rec[0x1E + 20] == 0x15 && pc.rec[0x13F] == pool[0xBB] && pc.rec[0x145] == pool[0xC1]);
        uint8_t back[party::kPoolRecordSize];
        party::to_pool(pc, back);
        CHECK(memcmp(back, pool, sizeof pool) == 0);
        // Spells the engine memorized past Pool's 21 places go into its free ones (from the end)
        pc.rec[0x1E + 30] = 0x22;
        pc.n_items = 2;
        party::to_pool(pc, back);
        CHECK(back[0x17 + 17] == 0x22 && back[0x17 + 20] == 0x15 && back[0xC7] == 2);
        // read_record / record_bytes in Pool's format
        dax::MemorySource ms(pool, sizeof pool);
        static party::Character rc;
        CHECK(party::read_record(ms, rc, party::Format::Pool) && rc.race() == pool[0x2E]);
        size_t n = 0;
        CHECK(party::record_bytes(rc, party::Format::Pool, back, &n) == back && n == party::kPoolRecordSize &&
              memcmp(back, pool, n) == 0);
        CHECK(party::record_bytes(rc, party::Format::Curse, back, &n) == rc.rec && n == party::kRecordSize);
        dax::MemorySource shortsrc(pool, 100);
        CHECK(!party::read_record(shortsrc, rc, party::Format::Pool));
    }
    static party::Character ch;
    ch = party::Character{};
    uint8_t rec[party::kRecordSize] = {};
    rec[0] = 5;
    memcpy(rec + 1, "ALICE", 5);
    rec[0x10] = 17; rec[0x11] = 18;        // Str 17 / 18
    rec[0x13] = 15;                         // Int full
    rec[0x74] = 7; rec[0x75] = 2;           // human fighter
    rec[0x76] = 0x2C; rec[0x77] = 0x01;     // age 300
    rec[0x78] = 40; rec[0x1A4] = 31;        // HP 31 / 40
    rec[0x19A] = 55;                        // AC 5
    rec[0x10B] = 6;                         // fighter level 6
    rec[0xEC] = 33;                         // thief skill 3
    rec[0x103] = 0x2C; rec[0x104] = 0x01;   // 300 platinum
    rec[0x127] = 0x10; rec[0x128] = 0x27;   // 10000 xp
    rec[0x196] = 1;
    rec[0x1B] = 16;                         // Cha 16
    {
        dax::MemorySource src(rec, sizeof rec);
        CHECK(party::read_record(src, ch));
        dax::MemorySource shorter(rec, 100);
        party::Character bad;
        CHECK(!party::read_record(shorter, bad));
    }
    char name[20];
    ch.name(name, sizeof name);
    CHECK(strcmp(name, "ALICE") == 0);
    ch.name(name, 3);
    CHECK(strcmp(name, "AL") == 0);
    CHECK(ch.hp() == 31 && ch.hp_max() == 40 && ch.ac() == 5 && ch.race() == 7 && ch.cls() == 2);
    CHECK(ch.age() == 300 && ch.level(2) == 6 && ch.stat(0) == 18 && ch.stat_now(0) == 17);
    CHECK(ch.money(4) == 300 && ch.exp() == 10000 && ch.in_combat() && !ch.npc());

    uint8_t items[party::kItemSize * 2 + 5] = {};
    items[0] = 0xAA;
    items[party::kItemSize] = 0xBB;
    dax::MemorySource isrc(items, sizeof items);
    party::read_items(isrc, ch);
    CHECK(ch.n_items == 2 && ch.items[1][0] == 0xBB);
    uint8_t fx[party::kAffectSize * 3] = {};
    fx[party::kAffectSize * 2] = 0x7E;
    dax::MemorySource fsrc(fx, sizeof fx);
    party::read_affects(fsrc, ch);
    CHECK(ch.n_affects == 3 && ch.affects[2][0] == 0x7E);

    party::Party pt;
    uint16_t v = 0;
    CHECK(!party::script_value(pt, 0x72, &v));        // no party
    pt.m[0] = ch;
    pt.m[1] = ch;
    pt.m[1].rec[0x74] = 2;                             // an elf
    pt.count = 2;
    pt.selected = 1;
    CHECK(party::script_value(pt, 0x72, &v) && v == 2);
    CHECK(party::script_value(pt, 0x73, &v) && v == 2);
    CHECK(party::script_value(pt, 0xA7, &v) && v == 33);
    CHECK(party::script_value(pt, 0xC3, &v) && v == 300);
    CHECK(party::script_value(pt, 0x15, &v) && v == 15);
    CHECK(party::script_value(pt, 0x100, &v) && v == 1);
    CHECK(party::script_value(pt, 0x2B1, &v) && v == 1);
    CHECK(party::script_value(pt, 0x2CF, &v) && v == 50);
    CHECK(!party::script_value(pt, 0x15, &v, true) && party::script_value(pt, 0x18, &v, true));   // Pool's program: Int is the scripts' memory
    CHECK(party::script_value(pt, 0x72, &v, true) && v == pt.sel()->race());   // race: given (Pool's bug corrected, v0.85.1)
    CHECK(!party::script_value(pt, 0x2C9, &v));
    // Secret's scripts: race in its numbers (an elf: 1), its own fields
    {
        const party::Character keep = pt.m[1];
        party::Character& sc = pt.m[1];
        sc.ext[party::kExtRace] = 0;                   // (not the record's race: worked out)
        CHECK(party::script_value_secret(pt, 0x72, &v) && v == 1);
        sc.rec[0x74] = 7;                              // human
        sc.ext[party::kExtRace] = 6;
        CHECK(party::script_value_secret(pt, 0x72, &v) && v == 6);
        sc.rec[0x78] = 40; sc.rec[0x1A4] = 33; sc.rec[0x1B] = 16; sc.rec[0x105] = 7;
        CHECK(party::script_value_secret(pt, 0x76, &v) && v == 40 && party::script_value_secret(pt, 0x119, &v) && v == 33);
        CHECK(party::script_value_secret(pt, 0x19, &v) && v == 16 && party::script_value_secret(pt, 0xC5, &v) && v == 7);
        sc.rec[0x10B] = 5;                             // fighter 5
        CHECK(party::script_value_secret(pt, 0xCC, &v) && v == 5);
        sc.rec[0x195] = 6;                             // dead: the scripts' 3
        CHECK(party::script_value_secret(pt, 0x100, &v) && v == 3);
        CHECK(!party::script_value_secret(pt, 0xE4, &v) && party::script_value_secret(pt, 0x2CF, &v) && v == 50);
        party::script_set_secret(pt, 0x100, 1);
        CHECK(sc.rec[0x195] == 0 && sc.rec[0x196] == 1);
        party::script_set_secret(pt, 0x1B + 74, 0x2A);
        party::script_set_secret(pt, 0xC5, 300);
        party::script_set_secret(pt, 0x119, 12);
        CHECK(sc.rec[0x1E + 74] == 0x2A && sc.rec[0x105] == 44 && sc.rec[0x106] == 1 && sc.hp() == 12);
        CHECK(party::script_value_secret(sc.rec, nullptr, 3, 0x72, &v) && v == 6 &&
              party::script_value_secret(sc.rec, nullptr, 3, 0x2B1, &v) && v == 3);
        pt.m[1] = keep;
    }

    // A saved game
    std::vector<uint8_t> sv(savegame::kSize, 0);
    CHECK(savegame::kSize == 13149);
    sv[0] = 2;
    sv[1 + (0x4BE6 - 0x4B00) * 2] = 1;                // in a 3D area
    sv[1 + 0x800 + (0x7F3E - 0x7C00) * 2] = 2;         // party size
    sv[1 + 0x800 + 0x800 + 0x400] = 0x42;              // first script byte
    size_t o = 1 + 0x800 + 0x800 + 0x400 + 0x1E00;
    sv[o] = 7; sv[o + 1] = 13; sv[o + 2] = 4; sv[o + 3] = 1; sv[o + 4] = 0x80;
    o += 5;
    sv[o] = 0; sv[o + 1] = 1;
    o += 2;
    sv[o] = 3; sv[o + 2] = 1;                          // walls block 3, set 1
    sv[o + 4] = 0xFF; sv[o + 5] = 0xFF;                // none
    o += 12;
    sv[o++] = 2;
    sv[o] = 8; memcpy(&sv[o + 1], "CHRDATA1", 8);
    sv[o + 41] = 8; memcpy(&sv[o + 42], "CHRDATA2", 8);
    ecl::GameState gs;
    savegame::Header h;
    {
        dax::MemorySource src(sv.data(), static_cast<uint32_t>(sv.size()));
        CHECK(savegame::read(src, gs, h));
        dax::MemorySource shorter(sv.data(), 1000);
        ecl::GameState g2;
        CHECK(!savegame::read(shorter, g2, h));
        dax::MemorySource again(sv.data(), static_cast<uint32_t>(sv.size()));
        CHECK(savegame::read(again, gs, h));
    }
    CHECK(h.game_area == 2 && gs.game_area == 2 && gs.x == 7 && gs.y == 13 && gs.dir == 4);
    CHECK(gs.wall_ahead == 1 && gs.roof == 0x80 && h.state == 1 && gs.code[0] == 0x42);
    CHECK(h.wall_block[0] == 3 && h.wall_set[0] == 1 && h.wall_block[1] == -1);
    CHECK(h.count == 2 && strcmp(h.names[1], "CHRDATA2") == 0);
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    if (p && p->ecl_ops) {
        TestHost host;
        ecl::Vm vm(gs, host, *p->ecl_ops);
        CHECK(vm.get(0x4BE6) == 1 && vm.get(0x7F3E) == 2 && vm.get(0x7D00) == 0);
        vm.set_party(&pt);
        CHECK(vm.get(0x7C72) == 2 && vm.get(0x7D00) == 1 && vm.get(0x7F3E) == 2);
    }

    // Writing gives back the same bytes
    struct VecSink : savegame::Sink {
        std::vector<uint8_t> v;
        bool put(const uint8_t* p, size_t n) override { v.insert(v.end(), p, p + n); return true; }
    } sink;
    CHECK(savegame::write(sink, gs, h));
    CHECK(sink.v.size() == savegame::kSize && sink.v == sv);
    char name2[16];
    savegame::char_file('B', 3, name2, sizeof name2);
    CHECK(strcmp(name2, "CHRDATB3") == 0);
    savegame::file_name('C', name2, sizeof name2);
    CHECK(strcmp(name2, "SAVGAMC.DAT") == 0);
    char dir[32];
    const char cfg[] = "E\r\nP\r\nC:\\SAVE\\\r\nF\r\n";
    savegame::save_dir(cfg, sizeof cfg - 1, dir, sizeof dir);
    CHECK(strcmp(dir, "SAVE") == 0);
    const char cfg2[] = "E\nC:\\GAMES\\CURSE\\SAVES\n";
    savegame::save_dir(cfg2, sizeof cfg2 - 1, dir, sizeof dir);
    CHECK(strcmp(dir, "GAMES/CURSE/SAVES") == 0);
    savegame::save_dir("E\nP\n", 4, dir, sizeof dir);
    CHECK(dir[0] == 0);
    // Darkness's POOL4.CFG: its own save folder first, then Secret's
    const char cfg4[] = "1\r\nV\r\nM\r\nC:\\SAVE\\\r\nC:\\SECRET\\SAVE\\\r\nF\r\n0\r\n";
    savegame::save_dir(cfg4, sizeof cfg4 - 1, dir, sizeof dir, 0);
    CHECK(strcmp(dir, "SAVE") == 0);
    savegame::save_dir(cfg4, sizeof cfg4 - 1, dir, sizeof dir, 1);
    CHECK(strcmp(dir, "SECRET/SAVE") == 0);
    // Darkness's .PTY (1,364 bytes): the game block, position, modes, look,
    // names - read and written back the same
    {
        std::vector<uint8_t> pty(savegame::kDarknessSize, 0);
        for (uint32_t i = 0; i < savegame::kDarknessBlock; ++i) pty[i] = static_cast<uint8_t>(i * 3);
        const uint8_t pos[11] = {7, 13, 2, 5, 0x81, 4, 4, 3, 0, 1, 0};
        memcpy(pty.data() + savegame::kDarknessBlock, pos, sizeof pos);
        pty[savegame::kDarknessBlock + 11] = 2;
        memcpy(pty.data() + savegame::kDarknessBlock + 12, "\x08" "CHRDATA1", 9);
        memcpy(pty.data() + savegame::kDarknessBlock + 12 + 41, "\x08" "CHRDATA2", 9);
        dax::MemorySource ps(pty.data(), static_cast<uint32_t>(pty.size()));
        static ecl::GameState dgs;
        savegame::Header dh;
        CHECK(savegame::read_darkness(ps, dgs, dh));
        CHECK(dgs.area1[5] == 15 && dgs.x == 7 && dgs.y == 13 && dgs.dir == 2 && dgs.roof == 0x81 && dh.state == 4 &&
              dh.look == 3 && dh.look_slot == 1 && dh.count == 2 && !strcmp(dh.names[1], "CHRDATA2"));
        VecSink ds;
        CHECK(savegame::write_darkness(ds, dgs, dh) && ds.v == pty);
        savegame::file_name_darkness('B', name2, sizeof name2);
        CHECK(strcmp(name2, "SAVGAMB.PTY") == 0);
    }
    // Dark Queen's .QSV: the game block, Darkness's position and modes, a
    // count, then each character's record, items (17) and effects (a chain of 9)
    {
        std::vector<uint8_t> q(savegame::kQueenHead, 0);
        for (uint32_t i = 0; i < savegame::kDarknessBlock; ++i) q[i] = static_cast<uint8_t>(i * 7);
        // (a map wider than 16; bytes 11-12 a u16 not worked out - kept on a save)
        const uint8_t pos[15] = {30, 21, 6, 1, 0x80, 4, 0, 2, 0, 0, 0, 0x34, 0x12, 2, 0};
        memcpy(q.data() + savegame::kDarknessBlock, pos, sizeof pos);
        auto add = [&](const char* nm, int race, int cls, int items, int effects) {
            std::vector<uint8_t> r(party::kQueenRecordSize, 0);
            memcpy(&r[0x68], nm, strlen(nm));
            r[0x58] = static_cast<uint8_t>(race);
            r[0x5A] = static_cast<uint8_t>(cls);
            r[0x78] = 17, r[0x79] = 18;                 // Str own / in use
            r[0x84] = 50, r[0x85] = 60;                 // Str00 in use / own (queen_facts_4.md 2)
            r[0x89] = 77, r[0x198] = 70;                // HP max / now
            r[0x18E] = 64;                              // AC 60 - 64 = -4
            r[0xA6] = 9, r[0xA5] = 3, r[0xAB] = 5;      // knight 9, cleric 3, thief 5
            r[0x44] = 0x40, r[0x45] = 0x42, r[0x46] = 0x0F;   // 1,000,000 experience
            r[0x4C] = 0x10, r[0x4D] = 0x27;            // 10,000 steel
            r[0x19A] = 2;                               // the Sword
            r[0xC9] = static_cast<uint8_t>(items);
            if (effects) r[4] = 0x51, r[6] = 0xF0, r[7] = 0x5E;
            q.insert(q.end(), r.begin(), r.end());
            for (int i = 0; i < items; ++i) q.insert(q.end(), savegame::kQueenItem, static_cast<uint8_t>(0x20 + i));
            for (int e = 0; e < effects; ++e) {
                uint8_t ef[savegame::kQueenEffect] = {0x5F, 0, 0, 0xFF, 0, 0, 0, 0, 0};
                if (e + 1 < effects) ef[5] = 9, ef[7] = 0x5E;      // a successor
                q.insert(q.end(), ef, ef + sizeof ef);
            }
        };
        add("SIR TEST", 6, 1, 2, 2);
        add("neacail", 5, 12, 1, 0);
        q.insert(q.end(), 50, 0xAA);                    // (the file goes on)
        dax::MemorySource qs(q.data(), static_cast<uint32_t>(q.size()));
        static ecl::GameState qgs;
        static party::Party qp;
        savegame::Header qh;
        CHECK(savegame::read_queen(qs, qgs, qh, qp));
        CHECK(qgs.area1[3] == 21 && qgs.x == 30 && qgs.y == 21 && qgs.dir == 6 && qgs.roof == 0x80 && qh.last_state == 4 &&
              qh.look == 2 && qh.count == 2 && qp.count == 2 && !strcmp(qh.names[1], "neacail"));
        const party::Character& k = qp.m[0];
        char nm[20];
        k.name(nm, sizeof nm);
        CHECK(!strcmp(nm, "SIR TEST") && k.race() == party::race_from_krynn(6) && k.cls() == 7 && k.stat(0) == 18 &&
              k.stat_now(0) == 17 && k.str00() == 50 && k.hp() == 70 && k.hp_max() == 77 && k.ac() == -4);
        CHECK(k.level(7) == 9 && k.level(0) == 3 && k.level(6) == 5 && k.level(1) == 0 && k.exp() == 1000000 &&
              k.money(4) == 10000 && k.ext[party::kExtKnight] == 2 && k.ext[party::kExtRace] == 6);
        CHECK(qp.m[1].cls() == 12 && qp.m[1].race() == party::race_from_krynn(5));
        {
            // Saved over the loaded game: the unknown u16 (bytes 11-12) as it
            // was; with no game to lay it over, 0 (as the GOG save's)
            VecSink qo;
            CHECK(savegame::write_queen(qo, qgs, qh, qp, &qs) && qo.v.size() > savegame::kQueenHead);
            CHECK(qo.v[savegame::kDarknessBlock + 11] == 0x34 && qo.v[savegame::kDarknessBlock + 12] == 0x12 &&
                  qo.v[savegame::kDarknessBlock + 13] == 2);
            VecSink qn;
            CHECK(savegame::write_queen(qn, qgs, qh, qp, nullptr) && qn.v[savegame::kDarknessBlock + 11] == 0 &&
                  qn.v[savegame::kDarknessBlock + 12] == 0);
            // each record's 0x08 = its item count (DQK.EXE's loader counts by it),
            // also for a character with no record of its own in the save
            CHECK(qn.v[savegame::kQueenHead + 8] == 2);
            const uint32_t second = savegame::kQueenHead + party::kQueenRecordSize + 2 * savegame::kQueenItem +
                                    2 * savegame::kQueenEffect;
            CHECK(qn.v[second + 8] == 1 && qn.v[second + 0x68] == 'n');
            // an NPC's MONCHA number (0xBD) and 0x5E kept through the engine's own
            // record - a save with a joined NPC written with 0 there didn't load in the
            // original ("INSERT DISK 2", Grunschka, 2026-11-27)
            {
                static party::Party np;
                np = qp;
                np.m[1].rec[0x126] = 0x71;
                np.m[1].ext[party::kExtQ5E] = 0x11;
                VecSink nn;
                CHECK(savegame::write_queen(nn, qgs, qh, np, nullptr) && nn.v[second + 0xBD] == 0x71 && nn.v[second + 0x5E] == 0x11 &&
                      nn.v[savegame::kQueenHead + 0xBD] == 0);
                dax::MemorySource ns(nn.v.data(), static_cast<uint32_t>(nn.v.size()));
                static party::Party back;
                CHECK(savegame::read_queen(ns, qgs, qh, back) && back.m[1].rec[0x126] == 0x71 &&
                      back.m[1].ext[party::kExtQ5E] == 0x11 && back.m[0].rec[0x126] == 0);
            }
            // A bundle (the Scroll Bundles Enhancement, queen_bundle_facts.md): written as its scrolls, one
            // plain record each (0x08 / 0xC9 counting them - DQK.EXE drops its own type 0x49 bundles as it
            // loads), and rebuilt from the groups beside the save as it's read
            {
                bundle::configure_own(77, 39, true);
                static party::Party bp;
                bp = qp;
                party::Character& c = bp.m[0];             // (two items: 0x20.. and 0x21..)
                c.items[0][0x2E] = 0x28;
                c.items[1][0x2E] = 0x27;
                CHECK(bundle::make(c.items[0]) && bundle::add(c.items[0], c.items[1]));
                rules::remove_item(c, 1);
                c.items[0][0x39] = 2;
                CHECK(c.n_items == 1 && bundle::count(c.items[0]) == 2);
                VecSink bs;
                CHECK(savegame::write_queen(bs, qgs, qh, bp, nullptr));
                const uint32_t it0 = savegame::kQueenHead + party::kQueenRecordSize;
                CHECK(bs.v[savegame::kQueenHead + 8] == 2 && bs.v[savegame::kQueenHead + 0xC9] == 2 && bs.v[it0] == 0x28 &&
                      bs.v[it0 + savegame::kQueenItem] == 0x27);
                dax::MemorySource src(bs.v.data(), static_cast<uint32_t>(bs.v.size()));
                static party::Party back;
                CHECK(savegame::read_queen(src, qgs, qh, back) && back.m[0].n_items == 2);       // (no groups: two scrolls)
                savegame::QueenBundles groups;
                groups.g[0] = savegame::QueenBundles::Group{0, 0, 2};
                groups.n = 1;
                CHECK(savegame::read_queen(src, qgs, qh, back, &groups) && back.m[0].n_items == 1 &&
                      bundle::is(back.m[0].items[0]) && bundle::count(back.m[0].items[0]) == 2 &&
                      back.m[0].items[0][0x31] == 77 && back.m[0].items[0][0x2F] == 39 &&
                      bundle::scroll(back.m[0].items[0], 1)[0x2E] == 0x27 && back.m[1].n_items == 1);
                bundle::configure_own(77, 39, false);       // (Scroll Bundles off: the scrolls stay as they are)
                CHECK(savegame::read_queen(src, qgs, qh, back, &groups) && back.m[0].n_items == 2);
                bundle::configure(false, false);
                bundle::clear();
            }
            // the rest cut at the original's file size
            std::vector<uint8_t> big(q);
            big.insert(big.end(), 9000, 0x55);
            dax::MemorySource bs(big.data(), static_cast<uint32_t>(big.size()));
            VecSink qb;
            CHECK(savegame::write_queen(qb, qgs, qh, qp, &bs) && qb.v.size() == savegame::kQueenFile);
        }
        // short: the second character cut
        q.resize(q.size() - 60);
        dax::MemorySource qs2(q.data(), static_cast<uint32_t>(q.size()));
        CHECK(!savegame::read_queen(qs2, qgs, qh, qp) && qp.count == 0);
        savegame::file_name_queen('C', name2, sizeof name2);
        CHECK(strcmp(name2, "SAVGAMC.QSV") == 0);
    }
    // Steam / SNEG: "C:\CURSE\SAVE\" with the files in <folder>/GAME/CURSE
    char sub[32] = "CURSE/SAVE";
    CHECK(savegame::drop_own_folder("CURSE/GAME/CURSE", sub) && strcmp(sub, "SAVE") == 0);
    char sub2[32] = "curse/Save/Old";
    CHECK(savegame::drop_own_folder("X/GAME/Curse/", sub2) && strcmp(sub2, "Save/Old") == 0);
    char sub3[32] = "SAVE";
    CHECK(!savegame::drop_own_folder("CURSE/GAME/CURSE", sub3) && strcmp(sub3, "SAVE") == 0);
    char sub4[32] = "CURSES/SAVE";
    CHECK(!savegame::drop_own_folder("GAME/CURSE", sub4));
    char sub5[32] = "CURSE/";
    CHECK(!savegame::drop_own_folder("GAME/CURSE", sub5));
    // Pool of Radiance: POOL.CFG names the game's folder, then the saves'
    const char cfg3[] = "E\r\nP\r\nC:\\POOLRAD\\\r\nC:\\POOLRAD\\SAVE\\\r\nF\r\n";
    savegame::save_dir(cfg3, sizeof cfg3 - 1, dir, sizeof dir);
    CHECK(strcmp(dir, "POOLRAD/SAVE") == 0);
    char sub6[32] = "POOLRAD";                         // GOG: the saves beside the game's files
    CHECK(savegame::drop_own_folder("Pool of Radiance/POOLRAD", sub6) && sub6[0] == 0);
    char sub7[32] = "POOLRAD/SAVE";                    // Steam / SNEG
    CHECK(savegame::drop_own_folder("POOLRAD/GAME/POOLRAD", sub7) && strcmp(sub7, "SAVE") == 0);
    // Pool's saved game: no wall sets (12 bytes fewer)
    {
        std::vector<uint8_t> ps(sv.begin(), sv.end());
        const size_t walls = 1 + 0x800 + 0x800 + 0x400 + 0x1E00 + 5 + 2;
        ps.erase(ps.begin() + walls, ps.begin() + walls + 12);
        CHECK(ps.size() == savegame::kPoolSize && savegame::kPoolSize == 13137);
        ecl::GameState pg;
        savegame::Header ph;
        dax::MemorySource src(ps.data(), static_cast<uint32_t>(ps.size()));
        CHECK(savegame::read(src, pg, ph, false));
        CHECK(pg.x == 7 && pg.y == 13 && ph.count == 2 && strcmp(ph.names[1], "CHRDATA2") == 0 && ph.wall_block[0] == 0);
        CHECK(!savegame::read(src, pg, ph, true));    // too short for Curse's
        VecSink ps_sink;
        CHECK(savegame::write(ps_sink, pg, ph, false) && ps_sink.v == ps);
    }
    // Secret's: no script bytes (0x1E00 fewer)
    {
        std::vector<uint8_t> ss(sv.begin(), sv.end());
        const size_t code = 1 + 0x800 + 0x800 + 0x400;
        ss.erase(ss.begin() + code, ss.begin() + code + 0x1E00);
        CHECK(ss.size() == savegame::kSecretSize && savegame::kSecretSize == 5469);
        static ecl::GameState sg;
        savegame::Header sh;
        dax::MemorySource src(ss.data(), static_cast<uint32_t>(ss.size()));
        CHECK(savegame::read(src, sg, sh, true, false) && sg.code_len == 0);
        CHECK(sg.x == 7 && sg.y == 13 && sh.count == 2 && strcmp(sh.names[1], "CHRDATA2") == 0);
        CHECK(!savegame::read(src, sg, sh, true, true));    // too short for Curse's
        VecSink ss_sink;
        CHECK(savegame::write(ss_sink, sg, sh, true, false) && ss_sink.v == ss);
    }
}

// Item names, types, the rules' recalculation, money, the shop in the VM
static void test_items()
{
    // Made-up words in 21-byte slots: 1 "Long Sword", 2 "+1", 3 "Long", 4 "Arrow"
    const char* words[] = {"Long Sword", "+1", "Long", "Arrow", "Flask of Oil"};
    std::vector<uint8_t> tab(21 * 5, 0);
    for (int i = 0; i < 5; ++i) {
        tab[i * 21] = static_cast<uint8_t>(strlen(words[i]));
        memcpy(&tab[i * 21 + 1], words[i], strlen(words[i]));
    }
    items::Names n;
    n.set_words(tab.data(), 5, 21);
    n.set_plural(items::Names::Plural{73, 28, 9, 86, 0x87, 0xB1});
    CHECK(strcmp(n.word(3), "Long") == 0 && n.word(0)[0] == 0 && n.word(9)[0] == 0);
    // Types: 36 a one-handed melee weapon d8; 58 armour AC 3 (0x80 + 57); 59 a shield
    std::vector<uint8_t> types(2 + items::kTypes * 16, 0);
    auto ty = [&](int t, int k) -> uint8_t& { return types[2 + t * 16 + k]; };
    ty(36, 0) = 0; ty(36, 1) = 1; ty(36, 9) = 1; ty(36, 10) = 8; ty(36, 13) = 0xFF; ty(36, 14) = 0x04;
    ty(58, 0) = 2; ty(58, 6) = 0x80 + 57;   // AC 3 = 57 ty(58, 13) = 0xFF;
    ty(59, 0) = 1; ty(59, 1) = 1; ty(59, 6) = 0x81; ty(59, 13) = 0xFF;
    ty(73, 0) = 10; ty(73, 13) = 0xFF;
    // (90 a cloak - slot 7, 91 a slot-5 piece, 92 a helm - slot 4: their plus is their armour class)
    ty(90, 0) = 7; ty(90, 6) = 0x80; ty(91, 0) = 5; ty(91, 6) = 0x80; ty(92, 0) = 4; ty(92, 6) = 0x80;
    dax::MemorySource tsrc(types.data(), static_cast<uint32_t>(types.size()));
    CHECK(n.read_types(tsrc) && n.type(58).slot == 2 && n.type(58).ac == 0x80 + 57 && n.type(36).dice == 1);
    {
        // Darkness's ITEMS has no 2-byte head (rows from offset 0)
        items::Names nd;
        dax::MemorySource dsrc(types.data() + 2, static_cast<uint32_t>(types.size() - 2));
        CHECK(nd.read_types(dsrc, 0) && nd.type(58).slot == 2 && nd.type(58).ac == 0x80 + 57 && nd.type(36).dice == 1);
    }

    uint8_t sword[items::kRecordSize] = {}, plate[items::kRecordSize] = {}, shield[items::kRecordSize] = {},
            arrows[items::kRecordSize] = {};
    sword[0x2E] = 36; sword[0x31] = 1; sword[0x30] = 2; sword[0x32] = 1; sword[0x35] = 2;
    sword[0x37] = 60; sword[0x3A] = 15;
    plate[0x2E] = 58; plate[0x31] = 1; plate[0x37] = 0xC2; plate[0x38] = 1;   // weight 450
    plate[0x3A] = 0x90; plate[0x3B] = 1;                                         // value 400
    shield[0x2E] = 59; shield[0x31] = 1; shield[0x37] = 100;
    arrows[0x2E] = 73; arrows[0x31] = 4; arrows[0x39] = 10;
    char t[64];
    n.name(items::Item{sword}, t, sizeof t);
    CHECK(strcmp(t, "Long Sword") == 0);                 // word 2 ("+1") hidden until identified
    n.name(items::Item{sword}, t, sizeof t, true);
    CHECK(strcmp(t, "Long Sword +1") == 0);
    n.name(items::Item{arrows}, t, sizeof t);
    CHECK(strcmp(t, "10 Arrows") == 0);

    // A fighter: Str 18/00, Dex 17, base AC 10 (50), THAC0 20 (40), move 12
    static party::Character ch;
    ch = party::Character{};
    ch.rec[0x10] = ch.rec[0x11] = 18; ch.rec[0x1C] = ch.rec[0x1D] = 100; ch.rec[0x16] = ch.rec[0x17] = 17;
    ch.rec[0x73] = 40; ch.rec[0x74] = 7; ch.rec[0x10B] = 5; ch.rec[0xE4] = 12;
    ch.rec[0x11E] = 1; ch.rec[0x120] = 2; ch.rec[0x124] = 50; ch.rec[0x125] = 1; ch.rec[0x12B] = 0xFF;
    ch.rec[0x103] = 0x2C; ch.rec[0x104] = 0x01;          // 300 platinum
    const rules::ItemFacts f{73, 28, {41, 42, 43, 44, 37, 36}};
    CHECK(rules::strength_group(ch) == 23 && rules::dex_ac_bonus(ch) == 3 && rules::max_encumbrance(ch) == 3000);
    rules::recalc(ch, n, f);
    CHECK(ch.ac() == 7 && ch.thac0() == 17 && ch.dice() == 1 && ch.dice_sides() == 2 && ch.damage_bonus() == 6);
    CHECK(ch.encumbrance() == 300 && ch.movement() == 12);
    CHECK(rules::gold_worth(ch) == 1500);
    // Buy and ready a sword, plate and shield
    CHECK(rules::price(plate, 0x10) == 400 && rules::price(plate, 0x08) == 200 && rules::price(arrows, 0x10) == 1);
    CHECK(!rules::too_heavy(ch, plate, n, f));
    for (const uint8_t* it : {sword, plate, shield}) {
        CHECK(rules::add_item(ch, it));
        ch.items[ch.n_items - 1][0x34] = 1;
    }
    rules::pay(ch, 415);
    CHECK(rules::gold_worth(ch) == 1085);
    CHECK(ch.money(4) == 217 && ch.money(3) == 0);       // 84 platinum paid, 1 back in change
    rules::recalc(ch, n, f);
    CHECK(ch.ac() == -1);                                // plate 57 + shield 1 + dex 3 = 61
    CHECK(ch.thac0() == 16 && ch.dice() == 1 && ch.dice_sides() == 8 && ch.damage_bonus() == 7);   // +1 sword, Str 18/00
    // (plain plate: 6 - the +3 only for magic armour, GAME.OVR 0x37920)
    CHECK(ch.movement() == 6 && ch.encumbrance() == 217 + 60 + 450 + 100);
    CHECK(items::readied_in(ch.items, ch.n_items, n, items::kSlotArmour) == 1);
    {
        // Darkness's and Treasures' cloaks (slot 7), Treasures' slot 5: a bonus
        // of their own - the last one readied, and nothing with magic armour
        // on (their GAME.OVR routines; Treasures in DOSBox: plate +3, shield
        // +1, helm +2, a cloak +1, Dexterity 18 list AC -8, not -9). A helm's
        // plus always counts. Without the slots named (the other games) the
        // plus is summed as before
        party::Character c2 = ch;
        uint8_t cloak[items::kRecordSize] = {}, belt[items::kRecordSize] = {}, helm[items::kRecordSize] = {};
        cloak[0x2E] = 90; cloak[0x31] = 1; cloak[0x32] = 1; cloak[0x34] = 1;
        belt[0x2E] = 91; belt[0x31] = 1; belt[0x32] = 2; belt[0x34] = 1;
        helm[0x2E] = 92; helm[0x31] = 1; helm[0x32] = 2; helm[0x34] = 1;
        CHECK(rules::add_item(c2, cloak) && rules::add_item(c2, belt) && rules::add_item(c2, helm));
        rules::ItemFacts f2 = f;
        rules::recalc(c2, n, f2);
        CHECK(c2.ac() == -1 - 5);                           // (no slots named: 1 + 2 + 2 summed)
        f2.cloak_slot = 7;
        f2.belt_slot = 5;
        rules::recalc(c2, n, f2);
        CHECK(c2.ac() == -1 - 5);                           // (plain plate: all three count)
        const int behind = c2.rec[0x19B];
        for (int i = 0; i < c2.n_items; ++i)
            if (c2.items[i][0x2E] == 58) c2.items[i][0x32] = 3;     // (the plate now +3)
        rules::recalc(c2, n, f2);
        CHECK(c2.ac() == -1 - 3 - 2);                       // (plate +3 and the helm; cloak and slot 5 nothing)
        CHECK(c2.rec[0x19B] == behind + 3 - 1);             // (from behind: the cloak had counted, slot 5 never)
        f2.belt_slot = 0;                                   // (Darkness: slot 5 is summed with the rest)
        rules::recalc(c2, n, f2);
        CHECK(c2.ac() == -1 - 3 - 2 - 2);
        for (int i = 0; i < c2.n_items; ++i)
            if (c2.items[i][0x2E] == 90) c2.items[i][0x32] = static_cast<uint8_t>(-1);  // (a cursed cloak stays)
        rules::recalc(c2, n, f2);
        CHECK(c2.ac() == -1 - 3 - 2 - 2 + 1);
    }
    int pool[7] = {50, 0, 0, 0, 0, 0, 0};
    CHECK(rules::gold_worth(pool) == 0);
    pool[3] = 3;
    rules::pay(pool, 2);
    CHECK(rules::gold_worth(pool) == 1);

    // Pool and share: 2 player characters and an NPC
    party::Party pp;
    pp.m[0] = ch;
    pp.m[1] = ch;
    pp.m[2] = ch;
    pp.m[2].rec[0xF7] = 0x80;
    pp.count = 3;
    int pot[7] = {};
    rules::pool(pp, pot);
    CHECK(pot[4] == 434 && pp.m[0].money(4) == 0 && pp.m[2].money(4) == 217);
    CHECK(pp.m[0].encumbrance() == 610);
    pot[3] = 5;
    rules::share(pp, pot);
    CHECK(pp.m[0].money(4) == 217 && pp.m[1].money(4) == 217 && pp.m[0].money(3) == 3 && pp.m[1].money(3) == 2);
    CHECK(pot[3] == 0 && pot[4] == 0 && pp.m[0].encumbrance() == 610 + 220);

    // The VM: TREASURE sets out goods, COMBAT with the shop flag opens the shop
    const profile::Profile* p = profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432);
    if (!p || !p->ecl_ops) return;
    Bytes c;
    const uint16_t kBase = 0x8000;
    for (int i = 0; i < 5; ++i) { c.push_back(0); op_addr(c, kBase + 20); }
    c.push_back(0x09); op_imm(c, 1); op_addr(c, 0x7F6C);
    c.push_back(0x1C);
    c.push_back(0x27); for (int i = 0; i < 7; ++i) op_imm(c, i == 3 ? 9 : 0); op_imm(c, 5);
    c.push_back(0x24);
    c.push_back(0x24);                                   // a second COMBAT: no flag, no monsters
    c.push_back(0x00);
    ecl::GameState gs;
    TestHost host;
    memcpy(gs.code, c.data(), c.size());
    gs.code_len = static_cast<uint32_t>(c.size());
    items::Ground g;
    g.n = 3;
    ecl::Vm vm(gs, host, *p->ecl_ops);
    vm.set_ground(&g);
    CHECK(vm.init_script());
    ecl::Stop r = vm.run(kBase + 20);
    CHECK(r == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Shop);
    CHECK(g.n == 0 && g.money[3] == 9 && host.items_block == 5 && vm.get(0x7F6C) == 0);
    // The second COMBAT: the after-fight step (treasure)
    CHECK(vm.resume() == ecl::Stop::Waiting && vm.wait() == ecl::Wait::Treasure);
    CHECK(vm.resume() == ecl::Stop::Stopped);
    if (const profile::Profile* tp = profile::first(games::Game::TreasuresOfTheSavageFrontier); tp && tp->ecl_ops) {
        // SHOP n: its goods on the item list while the shop is open, gone when it is left (they came up in the
        // next fight's treasure - v0.214.10)
        Bytes sc;
        for (int i = 0; i < 5; ++i) { sc.push_back(0); op_addr(sc, kBase + 20); }
        sc.push_back(0x3C); op_imm(sc, 1);
        sc.push_back(0x00);
        ecl::GameState ss;
        memcpy(ss.code, sc.data(), sc.size());
        ss.code_len = static_cast<uint32_t>(sc.size());
        TestHost sh;
        items::Ground sg;
        sg.n = 5;                                       // (something left from before: gone at the shop's door)
        ecl::Vm sv(ss, sh, *tp->ecl_ops);
        sv.set_ground(&sg);
        CHECK(sv.init_script());
        CHECK(sv.run(kBase + 20) == ecl::Stop::Waiting && sv.wait() == ecl::Wait::Shop && sg.n == 2);
        CHECK(sv.resume() == ecl::Stop::Stopped && sg.n == 0);
    }
    if (const profile::Profile* kp = profile::first(games::Game::DeathKnightsOfKrynn); kp && kp->ecl_ops) {
        // Death Knights' memory: 033D the facing (its loader's "else" part,
        // [0xC075]), 03DE nothing; a write to the name's place sets the flag
        // whatever the value, but LOAD CHARACTER | 0x80 removes no one (its
        // other flag is never set in the program)
        Bytes kc;
        for (int i = 0; i < 5; ++i) { kc.push_back(0); op_addr(kc, kBase + 20); }
        kc.push_back(0x09); op_imm(kc, 0x41); op_addr(kc, 0x7C00);          // SAVE 'A' -> the name's first letter
        kc.push_back(0x0A); op_imm(kc, 0x80);                                // LOAD CHARACTER 0 | 0x80
        kc.push_back(0x00);
        ecl::GameState ks;
        memcpy(ks.code, kc.data(), kc.size());
        ks.code_len = static_cast<uint32_t>(kc.size());
        ks.dir = 6;
        TestHost kh;
        party::Party kpt;
        kpt.count = 2;
        ecl::Vm kv(ks, kh, *kp->ecl_ops);
        kv.set_party(&kpt);
        CHECK(kv.get(0x033D) == 6 && kv.get(0x03DE) == 0);
        CHECK(kv.init_script());
        kv.run(kBase + 20);
        CHECK(kpt.count == 2);
    }
    {
        // A fight never resumed (lost: the party menu, then a load): the next
        // script's COMBAT without monsters is its shop again, not a fight
        Bytes lc;
        for (int i = 0; i < 5; ++i) { lc.push_back(0); op_addr(lc, kBase + 20); }
        lc.push_back(0x0B); op_imm(lc, 1); op_imm(lc, 1); op_imm(lc, 1);      // LOAD MONSTER
        lc.push_back(0x24);                                                  // COMBAT: a fight
        lc.push_back(0x00);
        const uint16_t shop_at = static_cast<uint16_t>(kBase + lc.size());
        lc.push_back(0x09); op_imm(lc, 1); op_addr(lc, 0x7F6C);
        lc.push_back(0x24);                                                  // COMBAT: the shop
        lc.push_back(0x00);
        ecl::GameState ls;
        memcpy(ls.code, lc.data(), lc.size());
        ls.code_len = static_cast<uint32_t>(lc.size());
        TestHost lh;
        ecl::Vm lv(ls, lh, *p->ecl_ops);
        CHECK(lv.init_script());
        CHECK(lv.run(kBase + 20) == ecl::Stop::Waiting && lv.wait() == ecl::Wait::Combat && lv.monsters());
        CHECK(lv.init_script());                                             // (lost: no resume)
        CHECK(lv.run(shop_at) == ecl::Stop::Waiting && lv.wait() == ecl::Wait::Shop && !lv.monsters());
    }
    // The temple flag: COMBAT opens the temple
    Bytes tc;
    for (int i = 0; i < 5; ++i) { tc.push_back(0); op_addr(tc, kBase + 20); }
    tc.push_back(0x09); op_imm(tc, 1); op_addr(tc, 0x7EE2);
    tc.push_back(0x24);
    tc.push_back(0x00);
    ecl::GameState gt;
    memcpy(gt.code, tc.data(), tc.size());
    gt.code_len = static_cast<uint32_t>(tc.size());
    ecl::Vm vt(gt, host, *p->ecl_ops);
    CHECK(vt.init_script());
    r = vt.run(kBase + 20);
    CHECK(r == ecl::Stop::Waiting && vt.wait() == ecl::Wait::Temple && vt.get(0x7EE2) == 0);
    CHECK(vt.resume() == ecl::Stop::Stopped);
    // Game time passing, in minutes (effects run out by it)
    vt.take_minutes();
    vt.advance_clock(2, 1);
    vt.advance_clock(1, 5);
    vt.advance_clock(3, 1);
    CHECK(vt.take_minutes() == 75 && vt.take_minutes() == 0);

    // Darkness / Treasures: the years kept below 100, reaching it ages
    // everyone a year (their clock routine); Game Fixes: a year a year
    const profile::Profile* dk = profile::find(games::Game::PoolsOfDarkness, 64203, 72784);
    if (dk && dk->ecl_ops) {
        ecl::GameState gd;
        TestHost hd;
        ecl::Vm vd(gd, hd, *dk->ecl_ops);
        rules::set_all(false);
        vd.set(0x4BCC, 98);
        vd.set(0x4BCB, 11);
        vd.advance_clock(5, 1);                       // a month: a year passes
        CHECK(vd.get(0x4BCB) == 0 && vd.get(0x4BCC) == 99 && hd.aged == 0);
        vd.advance_clock(5, 12);
        CHECK(vd.get(0x4BCC) == 0 && hd.aged == 1);
        rules::set_all(true);
        vd.advance_clock(5, 24);
        CHECK(vd.get(0x4BCC) == 2 && hd.aged == 3);
    }
    // Secret: the same at 100 years (GAME.OVR 0x2B912); Curse at 256
    for (int g = 0; g < 2; ++g) {
        const profile::Profile* pf = g ? profile::find(games::Game::CurseOfTheAzureBonds, 57789, 62432)
                                       : profile::find(games::Game::SecretOfTheSilverBlades, 72097, 79824);
        CHECK(pf && pf->ecl_ops);
        if (!pf || !pf->ecl_ops) continue;
        const int lim = g ? 256 : 100;
        ecl::GameState gy;
        TestHost hy;
        ecl::Vm vy(gy, hy, *pf->ecl_ops);
        rules::set_all(false);
        vy.set(0x4BCC, static_cast<uint16_t>(lim - 2));
        vy.advance_clock(5, 12);
        CHECK(vy.get(0x4BCC) == lim - 1 && hy.aged == 0);
        vy.advance_clock(5, 12);
        CHECK(vy.get(0x4BCC) == 0 && hy.aged == 1);
        rules::set_all(true);
        vy.advance_clock(5, 24);
        CHECK(vy.get(0x4BCC) == 2 && hy.aged == (g ? 1 : 3));   // (Age with Time: Secret's, not Curse's)
    }
    // Champions: a day passing steps the moons - each counter up, or at
    // 8 / 1 / 6 back to 0 with the phase on (3 back to 0)
    const profile::Profile* ck = profile::find(games::Game::ChampionsOfKrynn, 61607, 65568);
    CHECK(ck && ck->ecl_ops);
    if (ck && ck->ecl_ops) {
        ecl::GameState gk;
        TestHost hk;
        ecl::Vm vk(gk, hk, *ck->ecl_ops);
        for (int m = 0; m < 3; ++m) vk.set(static_cast<uint16_t>(0x4CF9 + m), 2);
        vk.advance_clock(3, 23);                      // (no day yet)
        CHECK(vk.get(0x4CFC) == 0 && vk.get(0x4CFD) == 0);
        vk.advance_clock(3, 1);                       // day 1: every counter 1
        CHECK(vk.get(0x4CFC) == 1 && vk.get(0x4CFD) == 1 && vk.get(0x4CFE) == 1 && vk.get(0x4CFA) == 2);
        vk.advance_clock(3, 24);                      // day 2: red's counter was 1 - its phase on
        CHECK(vk.get(0x4CFA) == 3 && vk.get(0x4CFD) == 0 && vk.get(0x4CFC) == 2);
        vk.advance_clock(3, 48);                      // days 3, 4: red 3 -> 0
        CHECK(vk.get(0x4CFA) == 0 && vk.get(0x4CF9) == 2);
        vk.advance_clock(3, 24 * 5);                  // days 5-9: white's counter reaches 8, then on
        CHECK(vk.get(0x4CF9) == 3 && vk.get(0x4CFC) == 0 && vk.get(0x4CFB) == 3);
    }
}

// Darkness's table shapes (darkness_facts.md 37): THAC0 rows of 22, saves
// rows of 105 to 21st level, 301-byte class records - experience to 11th
// level then steps, slot totals at +0x26 + level x 9 (to 29th) - slots 1-9
// (8th / 9th in the extension), spells to 126, a dual-class human's saves
// from the former class once the new one has passed it
static void test_dk_tables()
{
    classes::Layout l{};
    l.lo = 0x1000; l.hi = 0x2500;
    l.spells = 0x1000; l.spell_count = 127;
    l.thac0 = 0x1800; l.saves = 0x1900; l.class_records = 0x1C00; l.xp_step = 0x2480;
    l.secret = true; l.dk = true;
    static uint8_t ds[0x1500];
    memset(ds, 0, sizeof ds);
    auto at = [&](int off) -> uint8_t& { return ds[off - 0x1000]; };
    auto put32 = [&](int off, uint32_t v) { for (int i = 0; i < 4; ++i) at(off + i) = static_cast<uint8_t>(v >> (8 * i)); };
    // spell 120: magic-user (class code 2) level 8; spell 126: cleric 9 (Secret's shape: byte 0 its own)
    at(0x1000 + 120 * 16 + 1) = 2; at(0x1000 + 120 * 16 + 2) = 8;
    at(0x1000 + 126 * 16 + 1) = 0; at(0x1000 + 126 * 16 + 2) = 9;
    for (int c = 0; c < 7; ++c) {
        for (int lv = 0; lv < 22; ++lv) at(0x1800 + c * 22 + lv) = static_cast<uint8_t>(30 + lv);
        // (levels 1-21: a class's 21st is the next class's 0th place, as the original's table)
        for (int lv = 1; lv <= 21; ++lv)
            for (int k = 0; k < 5; ++k) at(0x1900 + c * 105 + lv * 5 + k) = static_cast<uint8_t>(20 - lv / 2 - (c == 0 ? 3 : 0));
        const int r = l.class_records + c * 301;
        for (int lv = 0; lv <= 11; ++lv) put32(r + lv * 4, static_cast<uint32_t>(lv * 1000));
        put32(0x2480 + c * 4, 50000);
        for (int lv = 1; lv <= 29; ++lv)
            for (int sl = 1; sl <= 9; ++sl) at(r + 0x26 + lv * 9 + sl) = static_cast<uint8_t>(lv >= sl * 2 ? lv / 3 + 1 : 0);
    }
    classes::Tables t;
    CHECK(t.set(l, ds, sizeof ds));
    CHECK(t.top_level() == 40 && t.slot_levels() == 9 && t.record_size() == 301 && t.classes() == 7);
    CHECK(t.thac0(classes::Fighter, 30) == 51 && t.thac0(classes::Fighter, 5) == 35);
    CHECK(t.save(classes::Fighter, 30, 0) == 10 && t.save(classes::Fighter, 4, 0) == 18);
    CHECK(t.exp_needed(classes::Fighter, 3) == 4000 && t.exp_needed(classes::Fighter, 10) == 11000);
    CHECK(t.exp_needed(classes::Fighter, 11) == 11000 + 50000 && t.exp_needed(classes::Fighter, 20) == 11000 + 10 * 50000);
    CHECK(t.exp_needed(classes::Fighter, 40) == -1);
    CHECK(t.slots_at(classes::MagicUser, 20, 8) == 7 && t.slots_at(classes::MagicUser, 35, 1) == 10);
    CHECK(t.spell_class(120) == 2 && t.spell_level(120) == 8 && t.spell_class(126) == 0 && t.spell_level(126) == 9);
    {
        // Training's hit points (GAME.OVR 0x270DD): the byte wraps past 255 and
        // the hit points go to 0 when more damage was taken than the new
        // maximum - Game Fixes' Hit Points Past 255 stops the maximum at 255
        create::Facts hf{};
        create::Dice hd(7);
        auto fighter = [](int max, int now) {
            party::Character h;
            h.rec[0x74] = 7;
            h.rec[0x109 + classes::Fighter] = 30;
            h.rec[0x78] = static_cast<uint8_t>(max);
            h.rec[0x1A4] = static_cast<uint8_t>(now);
            return h;
        };
        // (a level's gain here: 1 - no hit dice in the test's facts)
        party::Character h = fighter(255, 250);
        create::train_classes(h, t, hf, hd, 1 << classes::Fighter, false);
        CHECK(h.hp_max() == 255 && h.hp() == 250);
        rules::set_fixes_off(1ull << rules::kFixHp255);
        h = fighter(255, 255);
        create::train_classes(h, t, hf, hd, 1 << classes::Fighter, false);
        CHECK(h.hp_max() == 0 && h.hp() == 0);
        h = fighter(255, 200);
        create::train_classes(h, t, hf, hd, 1 << classes::Fighter, false);
        CHECK(h.hp_max() == 0 && h.hp() == 0);
        rules::set_fixes_off(0);
    }
    party::Character c;
    c.rec[0x10E] = 20;                  // magic-user 20 (levels at 0x109 + class)
    c.rec[0x12] = c.rec[0x13] = 18;     // Int 18
    classes::spell_slots(c, t);
    CHECK(classes::slots(c, 2, 8) == 7 && classes::slots(c, 2, 9) == 7 && classes::slots(c, 2, 1) == 7);
    c.rec[0x13] = 15;                   // Int 15: no 8th / 9th level spells
    classes::spell_slots(c, t);
    CHECK(classes::slots(c, 2, 8) == 0 && classes::slots(c, 2, 7) == 7);
    // Spells past 117 in the extension
    classes::to_book(c, 120);
    CHECK(classes::in_book(c, 120) && c.ext[party::kExtBook2 + 2] == 1 && !classes::in_book(c, 121));
    // A human magic-user 12 who was a cleric 11: the cleric's saves once 12 > 11
    party::Character h;
    h.rec[0x74] = 7;                    // human
    h.rec[0x10E] = 12;                  // magic-user 12
    h.rec[0x111] = 11;                  // former cleric 11 (old levels at 0x111)
    h.rec[0xE6] = 11;
    classes::saving_throws(h, t);
    CHECK(h.rec[0xDF] == 20 - 5 - 3);   // (the cleric row at 11th: 20 - 5 - 3, better than the magic-user's 14)
}

// Synthetic rule tables (made-up numbers in the games' layout) for the
// class rules and Create New Character
static void make_tables(classes::Tables& t)
{
    classes::Layout l{};
    l.lo = 0x1000; l.hi = 0x1C00;
    l.spells = 0x1000; l.spell_count = 10;
    l.thac0 = 0x1100; l.class_flags = 0x1170; l.class_masks = 0x1178; l.max_hit_dice = 0x1180;
    l.thief_base = 0x1190; l.thief_race = 0x1210; l.thief_dex = 0x1260; l.stat_limits = 0x1300;
    l.race_classes = 0x1380; l.race_ages = 0x13F0; l.age_brackets = 0x14D0; l.class_min = 0x1520;
    l.class_alignments = 0x1590; l.class_records = 0x1640; l.saves = 0x1960;
    static uint8_t ds[0xC00];
    memset(ds, 0, sizeof ds);
    auto at = [&](int off) -> uint8_t& { return ds[off - 0x1000]; };
    auto put32 = [&](int off, uint32_t v) { for (int i = 0; i < 4; ++i) at(off + i) = static_cast<uint8_t>(v >> (8 * i)); };
    // spells 1-3 cleric level 1, 4 cleric level 2, 5-6 magic-user 1, 7 magic-user 2, 8 druid 1
    const uint8_t sp[9][2] = {{0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 2}, {2, 1}, {2, 1}, {2, 2}, {1, 1}};
    for (int s = 1; s < 9; ++s) { at(0x1000 + s * 16) = sp[s][0]; at(0x1000 + s * 16 + 1) = sp[s][1]; }
    for (int c = 0; c < 8; ++c) {
        for (int lv = 0; lv <= 12; ++lv) at(0x1100 + c * 13 + lv) = static_cast<uint8_t>(40 + lv);
        at(0x1170 + c) = static_cast<uint8_t>(1 << c);
        at(0x1178 + c) = static_cast<uint8_t>(1 << c);
        at(0x1180 + c) = 10;
        const uint32_t first = c == classes::MagicUser ? 2500 : c == classes::Cleric ? 1500 : 2000;
        for (int lv = 1; lv <= 11; ++lv) put32(0x1640 + c * 99 + (lv - 1) * 4, first << (lv - 1));
        for (int lv = 2; lv <= 12; ++lv) {
            at(0x1640 + c * 99 + 44 + (lv - 2) * 5) = 1;
            if (lv >= 3) at(0x1640 + c * 99 + 44 + (lv - 2) * 5 + 1) = 1;
        }
        for (int lv = 0; lv <= 12; ++lv)
            for (int k = 0; k < 5; ++k) at(0x1960 + c * 60 + lv * 5 + k) = static_cast<uint8_t>((c == 2 ? 17 : 16) - lv);
    }
    for (int lv = 0; lv <= 12; ++lv)
        for (int s = 1; s <= 8; ++s) at(0x1190 + lv * 8 + s) = static_cast<uint8_t>(10 + lv * 5 + s);
    at(0x1210 + 1 * 8 + 2) = static_cast<uint8_t>(-50);   // dwarves: skill 2 far down
    for (int s = 1; s <= 5; ++s) at(0x1260 + 18 * 5 + s) = 5;
    for (int r = 0; r < 8; ++r) {
        const int o = 0x1300 + r * 16;
        at(o) = 3; at(o + 1) = 3; at(o + 2) = 18; at(o + 3) = 18; at(o + 4) = 100; at(o + 5) = 50;
        for (int i = 1; i < 6; ++i) { at(o + 4 + i * 2) = 3; at(o + 5 + i * 2) = 18; }
        for (int e = 0; e < 7; ++e) { at(0x13F0 + r * 28 + e * 4) = 15; at(0x13F0 + r * 28 + e * 4 + 2) = 1; at(0x13F0 + r * 28 + e * 4 + 3) = 4; }
        const uint16_t br[5] = {200, 300, 400, 500, 600};
        for (int b = 0; b < 5; ++b) { at(0x14D0 + r * 10 + b * 2) = static_cast<uint8_t>(br[b]); at(0x14D0 + r * 10 + b * 2 + 1) = static_cast<uint8_t>(br[b] >> 8); }
    }
    // dwarves: the first age bracket at 10 (every dwarf is past it: Str +1, Wis -1)
    at(0x14D0 + 1 * 10) = 10; at(0x14D0 + 1 * 10 + 1) = 0;
    const uint8_t human[4] = {3, 2, 5, 0}, elf[4] = {3, 13, 2, 5};
    memcpy(&at(0x1380 + 7 * 14), human, 4);
    memcpy(&at(0x1380 + 2 * 14), elf, 4);
    for (int c = 0; c < 17; ++c) {
        at(0x1520 + c * 6 + 0) = c == create::Fighter ? 9 : 3;
        at(0x1590 + c * 10) = 9;
        for (int a = 0; a < 9; ++a) at(0x1590 + c * 10 + 1 + a) = static_cast<uint8_t>(a);
    }
    at(0x1590 + create::Paladin * 10) = 1;
    CHECK(t.set(l, ds, sizeof ds));
}

static create::Facts make_facts()
{
    create::Facts f{};
    for (int i = 0; i < 6; ++i) f.icon_colours[i] = static_cast<uint8_t>(i);
    for (int c = 0; c < 8; ++c) { f.hp_dice[c] = c == classes::MagicUser ? 4 : 10; f.hp_count[c] = 1; }
    f.con_save = 0x61; f.dwarf_orc = 0x1A; f.giants = 0x2F; f.gnome_giant = 0x12; f.gnome_extra = 0x30;
    f.elf_sleep = 0x6B; f.halfelf = 0x7C; f.prot_evil = 0x08; f.ranger_giant = 0x86;
    f.mu_first[0] = 5; f.mu_first[1] = 6; f.mu_level2 = 7;
    return f;
}

// Pool of Radiance's shapes (create_facts.md 2): THAC0 11 levels, saves
// class * 45, 56-byte class records with TOTAL slots, race classes 12
// bytes, the spell class byte 1 = magic-user, money dice, flags elsewhere
static void make_pool_tables(classes::Tables& t)
{
    classes::Layout l{};
    l.pool = true;
    l.lo = 0x1000; l.hi = 0x1C00; l.lo2 = 0x500; l.hi2 = 0x510;
    l.spells = 0x1000; l.spell_count = 10;
    l.thac0 = 0x1100; l.class_flags = 0x500; l.class_masks = 0x508;
    l.thief_base = 0x1190; l.thief_race = 0x1210; l.thief_dex = 0x1260; l.stat_limits = 0x1300;
    l.race_classes = 0x1380; l.race_ages = 0x13F0; l.age_brackets = 0x14D0; l.class_min = 0x1520;
    l.class_alignments = 0x1590; l.class_records = 0x1640; l.saves = 0x1960; l.money_dice = 0x1B00;
    static uint8_t ds[0xC00], ds2[16];
    memset(ds, 0, sizeof ds);
    auto at = [&](int off) -> uint8_t& { return ds[off - 0x1000]; };
    auto put32 = [&](int off, uint32_t v) { for (int i = 0; i < 4; ++i) at(off + i) = static_cast<uint8_t>(v >> (8 * i)); };
    // spells 1-3 cleric 1, 4 cleric 2, 5-6 magic-user 1 (class byte 1), 7 an item's (2)
    const uint8_t sp[8][2] = {{0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 2}, {1, 1}, {1, 1}, {2, 6}};
    for (int s = 1; s < 8; ++s) { at(0x1000 + s * 16) = sp[s][0]; at(0x1000 + s * 16 + 1) = sp[s][1]; }
    for (int c = 0; c < 8; ++c) {
        ds2[c] = static_cast<uint8_t>(1 << c);
        ds2[8 + c] = static_cast<uint8_t>(1 << c);
        for (int lv = 0; lv <= 10; ++lv) at(0x1100 + c * 11 + lv) = static_cast<uint8_t>(40 + lv);
        for (int lv = 1; lv <= 8; ++lv) put32(0x1640 + c * 56 + (lv - 1) * 4, c == classes::Fighter && lv >= 5 ? 0xFFFFFFFFu : 1000u << (lv - 1));
        for (int lv = 2; lv <= 9; ++lv) {
            at(0x1640 + c * 56 + 32 + (lv - 2) * 3) = static_cast<uint8_t>(lv);       // totals: level 1 spells = level
            at(0x1640 + c * 56 + 32 + (lv - 2) * 3 + 1) = static_cast<uint8_t>(lv >= 3 ? 1 : 0);
        }
        for (int lv = 1; lv <= 9; ++lv)        // (level 9 of a class is the next class's place 0)
            for (int k = 0; k < 5; ++k) at(0x1960 + c * 45 + lv * 5 + k) = static_cast<uint8_t>(16 - lv);
        at(0x1B00 + c * 2) = 2;                      // money: 2d4
        at(0x1B00 + c * 2 + 1) = 4;
    }
    for (int r = 0; r < 8; ++r) {
        const int o = 0x1300 + r * 16;
        at(o) = 3; at(o + 1) = 3; at(o + 2) = 18; at(o + 3) = 18; at(o + 4) = 100; at(o + 5) = 50;
        for (int i = 1; i < 6; ++i) { at(o + 4 + i * 2) = 3; at(o + 5 + i * 2) = 18; }
        for (int e = 0; e < 7; ++e) { at(0x13F0 + r * 28 + e * 4) = 15; at(0x13F0 + r * 28 + e * 4 + 2) = 1; at(0x13F0 + r * 28 + e * 4 + 3) = 4; }
        for (int b = 0; b < 5; ++b) { at(0x14D0 + r * 10 + b * 2) = 0xF4; at(0x14D0 + r * 10 + b * 2 + 1) = 0x01; }
    }
    const uint8_t human[5] = {4, 0, 2, 5, 6};
    memcpy(&at(0x1380 + 7 * 12), human, 5);
    for (int c = 0; c < 17; ++c) {
        at(0x1590 + c * 10) = 9;
        for (int a = 0; a < 9; ++a) at(0x1590 + c * 10 + 1 + a) = static_cast<uint8_t>(a);
    }
    CHECK(t.set(l, ds, sizeof ds, ds2, sizeof ds2));
}

// Paladins and Rangers in Pool of Radiance (the Enhancement, 2026-12-06): off - the tables as read;
// on - a human's classes with the two, a half-elf's Ranger after its Thief, the least abilities,
// the ranger's good alignments, experience to 8th level (PHB pp.24-25), the paladin's saves 2
// better than the fighter's, the ranger's class bit the paladin's
static void test_pool_classes()
{
    const uint8_t was = static_cast<uint8_t>((rules::enh(rules::kEnhCoins) ? rules::kEnhCoins : 0) | (rules::enh(rules::kEnhOil) ? rules::kEnhOil : 0) |
                                             (rules::enh(rules::kEnhThrownStr) ? rules::kEnhThrownStr : 0) |
                                             (rules::enh(rules::kEnhBundles) ? rules::kEnhBundles : 0) |
                                             (rules::enh(rules::kEnhCloudNear) ? rules::kEnhCloudNear : 0));
    CHECK(!(rules::kEnhAll & rules::kEnhPoolClasses));                 // (off unless turned on)
    int list[16];
    {
        rules::set_enh(was);
        static classes::Tables t;
        make_pool_tables(t);
        CHECK(create::classes_for(t, 7, list, 16) == 4);
        CHECK(t.u8(0x504) == 16 && t.exp_needed(3, 1) == 1000);        // (the synthetic rows, untouched)
    }
    {
        rules::set_enh(static_cast<uint8_t>(was | rules::kEnhPoolClasses));
        static classes::Tables t;
        make_pool_tables(t);
        CHECK(create::classes_for(t, 7, list, 16) == 6 && list[0] == 0 && list[1] == 2 && list[2] == 5 && list[3] == 6 &&
              list[4] == classes::Paladin && list[5] == classes::Ranger);
        CHECK(create::classes_for(t, 1, list, 16) == 0);               // (a race with no row: nothing added)
        static const int32_t kPal[8] = {2751, 5501, 12001, 24001, 45001, 95001, 175001, -1};
        static const int32_t kRan[8] = {2251, 4501, 10001, 20001, 40001, 90001, 150001, -1};
        for (int lv = 1; lv <= 8; ++lv) {
            CHECK(t.exp_needed(classes::Paladin, lv) == kPal[lv - 1]);
            CHECK(t.exp_needed(classes::Ranger, lv) == kRan[lv - 1]);
            for (int k = 0; k < 5; ++k) {
                CHECK(t.save(classes::Paladin, lv, k) == t.save(classes::Fighter, lv, k) - 2);
                CHECK(t.save(classes::Ranger, lv, k) == t.save(classes::Fighter, lv, k));
            }
        }
        CHECK(t.exp_needed(classes::Fighter, 1) == 1000 && t.exp_needed(classes::Cleric, 8) == 128000);     // (the others' as read)
        CHECK(t.u8(0x1520 + 3 * 6) == 12 && t.u8(0x1520 + 3 * 6 + 2) == 13 && t.u8(0x1520 + 3 * 6 + 5) == 17);
        CHECK(t.u8(0x1520 + 4 * 6) == 13 && t.u8(0x1520 + 4 * 6 + 1) == 13 && t.u8(0x1520 + 4 * 6 + 2) == 14 && t.u8(0x1520 + 4 * 6 + 4) == 14);
        CHECK(create::alignments_for(t, classes::Ranger, list, 16) == 3 && list[0] == 0 && list[1] == 3 && list[2] == 6);
        CHECK(create::alignments_for(t, classes::Fighter, list, 16) == 9);
        CHECK(t.u8(0x504) == t.u8(0x503) && t.u8(0x502) == 4);         // (the ranger's bit the paladin's; the fighter's its own)
        // A half-elf's row with a Thief in it: the Ranger right after
        static classes::Tables h;
        h = t;
        CHECK(create::classes_for(h, 7, list, 16) == 6);
        // Attacks: 3 / 2 from a paladin's 7th and a ranger's 8th
        party::Character c{};
        c.rec[0x109 + classes::Paladin] = 6;
        classes::class_bonuses(c, t);
        CHECK(c.rec[0x11C] == 2);
        c.rec[0x109 + classes::Paladin] = 7;
        classes::class_bonuses(c, t);
        CHECK(c.rec[0x11C] == 3);
        c = party::Character{};
        c.rec[0x109 + classes::Ranger] = 7;
        classes::class_bonuses(c, t);
        CHECK(c.rec[0x11C] == 2);
        c.rec[0x109 + classes::Ranger] = 8;
        classes::class_bonuses(c, t);
        CHECK(c.rec[0x11C] == 3);
    }
    rules::set_enh(was);
}

// Pool's outdoor fields (poolrad_combat_facts.md 1.2): the place's flags
// from the compare chain, and the generator's field
static void test_pool_outdoors()
{
    CHECK(combat::pool_terrain(1, false) == 0x01);
    CHECK(combat::pool_terrain(0x2B, false) == 0x01);         // (0x27-0x2C -> 5, but 0x2B matched first)
    CHECK(combat::pool_terrain(0x2A, false) == 0x05);
    CHECK(combat::pool_terrain(7, false) == 0x03);            // (3-4, 6-9 before 7 -> 2)
    CHECK(combat::pool_terrain(0x0A, false) == 0x02);
    CHECK(combat::pool_terrain(0x7C, false) == 0x08);         // (0x79-0x7C before 0x7C-0x7D -> 9)
    CHECK(combat::pool_terrain(0x7D, false) == 0x09);
    CHECK(combat::pool_terrain(0xD3, false) == 0x12);
    CHECK(combat::pool_terrain(0x6D, false) == 0x80);
    CHECK(combat::pool_terrain(0x6D, true) == 0x01);          // the area's word: the 0x80 goes, 1 comes
    CHECK(combat::pool_terrain(0x70, true) == 0x01);
    CHECK(combat::pool_terrain(0x66, true) == 0x11);
    CHECK(combat::pool_terrain(0, false) == 0);
    CHECK(combat::pool_terrain(0xFF, false) == 0);
    static combat::Battle b;
    int streams = 0;
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        fresh_battle(b);
        create::Dice d(seed);
        const int f = seed & 1 ? 0x10 : 0x48;             // a stream likely / woods, no stream
        combat::build_outdoors_pool(b, f, d);
        bool stream = false, crossing = false, bad = false;
        for (int y = 0; y < combat::kH; ++y)
            for (int x = 0; x < combat::kW; ++x) {
                const uint8_t g = b.ground[y][x];
                if (g < 0x1F || g > 0x41) bad = true;     // outdoor ground only
                if (g == 0x32) stream = true;
                if (g == 0x34) crossing = true;
                // a tree's top only over a tree that has one
                if (g >= 0x20 && g <= 0x23 && (y + 1 >= combat::kH || b.ground[y + 1][x] != g + 4)) bad = true;
            }
        CHECK(!bad);
        if (!(f & 0x10)) CHECK(!stream && !crossing);
        if (stream) {
            ++streams;
            CHECK(crossing);                              // always a way over
        }
    }
    CHECK(streams > 75 && streams < 150);                 // 75% of the 150 stream fields
}

// Secret of the Silver Blades' table shapes (classes::Layout secret): made-up
// tables at made-up places
static void test_secret_rules()
{
    classes::Layout l{};
    l.lo = 0x100; l.hi = 0x1300; l.secret = true;
    l.spells = 0x100; l.spell_count = 119; l.thac0 = 0x900; l.saves = 0xA00; l.class_records = 0xD00;
    l.thief_race = 0xC00;
    std::vector<uint8_t> b(l.hi - l.lo, 0);
    auto at = [&](int ds) -> uint8_t& { return b[ds - l.lo]; };
    // spell 9: Secret's own byte, then class 3 (magic-user), level 1; spell 101: class 0 level 6
    at(0x100 + 9 * 16) = 7; at(0x100 + 9 * 16 + 1) = 3; at(0x100 + 9 * 16 + 2) = 1; at(0x100 + 9 * 16 + 5) = 12;   // (its "lasts": Curse's byte 4, one on)
    at(0x100 + 101 * 16 + 1) = 0; at(0x100 + 101 * 16 + 2) = 6;
    at(0x100 + 50 * 16 + 1) = 4;                                       // the items' / monsters'
    for (int lv = 0; lv < 19; ++lv) at(0x900 + 2 * 19 + lv) = static_cast<uint8_t>(40 + lv);   // fighter
    at(0xA00 + 5 * 90 + 17 * 5 + 2) = 4;                              // magic-user level 17, rods
    for (int i = 0; i < 17; ++i) {                                    // cleric: experience, slots
        const int32_t e = 1000 * (i + 1);
        for (int k = 0; k < 4; ++k) at(0xD00 + i * 4 + k) = static_cast<uint8_t>(e >> (8 * k));
    }
    at(0xD00 + 68 + (14 - 2) * 7 + 6) = 1;                            // cleric level 14: a 7th level slot
    at(0xD00 + 187 + 0) = 0xFF; at(0xD00 + 187 + 1) = 0xFF; at(0xD00 + 187 + 2) = 0xFF; at(0xD00 + 187 + 3) = 0xFF;
    at(0xC00 + 3 * 8 + 2) = 10;                                       // Secret's dwarf (3), open locks
    static classes::Tables t;
    CHECK(t.set(l, b.data(), b.size()));
    CHECK(t.top_level() == 18 && t.classes() == 7 && t.record_size() == 187 && t.slot_levels() == 7);
    CHECK(t.spell_class(9) == 2 && t.spell_level(9) == 1 && t.spell_class(101) == 0 && t.spell_level(101) == 6 &&
          t.spell_class(50) == 3);
    CHECK(spells::entry(t, 9).cls == 2 && spells::entry(t, 9).lasts == 12);
    CHECK(t.thac0(2, 0) == 40 && t.thac0(2, 18) == 58 && t.thac0(2, 25) == 58 && t.thac0(7, 5) == 0);
    CHECK(t.save(5, 17, 2) == 4 && t.save(7, 3, 0) == 20);
    CHECK(t.exp_needed(0, 1) == 1000 && t.exp_needed(0, 17) == 17000 && t.exp_needed(0, 18) == -1 &&
          t.exp_needed(1, 1) == -1 && t.slots_gained(0, 14, 6) == 1);
    CHECK(t.race_row(1) == 3 && t.race_row(7) == 6 && t.s8(static_cast<uint16_t>(l.thief_race + t.race_row(1) * 8 + 2)) == 10);
    // Saves (GAME.OVR 0x3C644): a fighter 8 / thief 9 - the thief's level-0 row counts in the original
    // (its former-class check with the loop's last index); Thieves' Saves: the tables at their levels
    {
        static classes::Tables ts;
        std::vector<uint8_t> sb(b);
        auto row = [&](int cls, int lv, std::initializer_list<int> v) {
            int k = 0;
            for (int x : v) sb[0xA00 + cls * 90 + lv * 5 + k++ - l.lo] = static_cast<uint8_t>(x);
        };
        for (int c2 = 0; c2 < 7; ++c2)
            for (int lv = 0; lv < 19; ++lv) row(c2, lv, {20, 20, 20, 20, 20});
        row(2, 8, {10, 11, 12, 12, 13});
        row(6, 9, {11, 10, 10, 14, 11});
        row(6, 0, {10, 7, 5, 9, 6});
        CHECK(ts.set(l, sb.data(), sb.size()));
        static party::Character m;
        m.rec[0x109 + 2] = 8;
        m.rec[0x109 + 6] = 9;
        m.rec[0x19] = 15;
        rules::set_fixes(false);
        classes::saving_throws(m, ts);
        CHECK(m.rec[0xDF] == 10 && m.rec[0xE0] == 7 && m.rec[0xE1] == 5 && m.rec[0xE2] == 9 && m.rec[0xE3] == 6);
        rules::set_fixes(true);
        classes::saving_throws(m, ts);
        CHECK(m.rec[0xDF] == 10 && m.rec[0xE0] == 10 && m.rec[0xE1] == 10 && m.rec[0xE2] == 12 && m.rec[0xE3] == 11);
    }
    // A copy keeps its own bytes
    classes::Tables t2 = t;
    CHECK(t2.thac0(2, 18) == 58 && t2.spell_class(9) == 2);
    // Spell slots: a 14th level cleric's 7th level slot goes to the record's extension
    static party::Character ch;
    ch.rec[0x109] = 14;                                               // cleric level 14
    ch.rec[0x74] = 7;
    ch.rec[0x15] = 17;                                                // Wisdom 17: no 7th level slot (Secret's rule)
    classes::spell_slots(ch, t);
    CHECK(ch.ext[party::kExtCleric67 + 1] == 0);
    ch.rec[0x15] = 18;                                                // 18: there (and Wisdom's 1st level two more)
    classes::spell_slots(ch, t);
    CHECK(ch.ext[party::kExtCleric67 + 1] == 1 && ch.ext[party::kExtCleric67] == 0 && ch.rec[0x12D] == 3);
    // Magic past 5th level: slots 6 / 7 and spells 101-117 in the extension
    CHECK(classes::slots(ch, 0, 7) == 1 && classes::slots(ch, 0, 6) == 0 && classes::slots(ch, 0, 1) == 3);
    ch.rec[0x15] = 15;                                                // Wisdom
    CHECK(!magic::add(ch, t, 101));                                   // (6th level: no slot)
    ch.ext[party::kExtCleric67] = 1;
    CHECK(magic::room(ch, t, 0, 6) == 1 && magic::add(ch, t, 101) && magic::room(ch, t, 0, 6) == 0);
    CHECK(!classes::in_book(ch, 101));
    classes::to_book(ch, 101);
    uint8_t ids[120];
    const int nk = magic::known(ch, t, ids, 120);
    CHECK(classes::in_book(ch, 101) && ch.ext[party::kExtBook] == 1 && nk >= 1 && ids[nk - 1] == 101);
    magic::cancel(ch);
}

// Secret's item names: the records' own
static void test_secret_items()
{
    static items::Names nm;
    nm.stored_names = true;
    uint8_t r[items::kRecordSize] = {};
    const char* txt = "Two-Handed Sword of Giant Slaying";
    r[0] = static_cast<uint8_t>(strlen(txt));
    memcpy(r + 1, txt, strlen(txt));
    r[0x2E] = 20; r[0x2F] = 84; r[0x30] = 90; r[0x31] = 20; r[0x32] = 2;
    char out[64];
    nm.name(items::Item{r}, out, sizeof out);
    CHECK(strcmp(out, txt) == 0);
    nm.detect = true;
    nm.name(items::Item{r}, out, sizeof out);
    CHECK(strcmp(out, "* Two-Handed Sword of Giant Slaying") == 0);
    nm.name(items::Item{r}, out, 8);
    CHECK(strlen(out) == 7);
}

static void test_pool_rules()
{
    static classes::Tables t;
    make_pool_tables(t);
    create::Facts f = make_facts();
    f.poison_save = 0x5A;
    int list[16];
    CHECK(create::classes_for(t, 7, list, 16) == 4 && list[0] == 0 && list[3] == 6);
    CHECK(t.thac0(2, 3) == 43 && t.thac0(2, 12) == 50 && t.save(2, 9, 0) == 7 && t.save(2, 12, 0) == 7);
    CHECK(t.spell_class(5) == 2 && t.spell_class(1) == 0 && t.spell_class(7) == 3);
    CHECK(t.exp_needed(0, 1) == 1000 && t.exp_needed(0, 8) == 128000 && t.exp_needed(0, 9) == -1);
    CHECK(t.slots_total(0, 3, 0) == 3 && t.max_hit_dice(2) == 99 && t.u8(0x503) == 8);
    // A human cleric / magic-user: no experience, no silent training, 1 slot each, gold only
    static party::Character c;
    create::Dice d(5);
    create::begin(c, t, f, d, 7, 0, create::ClericMU, 0);
    create::roll(c, t, f, d);
    CHECK(c.exp() == 0 && c.level(0) == 1 && c.level(5) == 1 && c.money(4) == 0);
    CHECK(c.money(3) >= 20 && c.money(3) <= 80 && c.money(3) % 5 == 0);    // (2d4 + 2d4) x 10 / 2
    CHECK(c.rec[0x12D] >= 1 && c.rec[0x137] == 1 && c.rec[0x79 + 0] && c.rec[0x79 + 2] && !c.rec[0x79 + 3]);
    CHECK(c.rec[0x79 + 4] && c.rec[0x79 + 5]);                 // f.mu_first: 5 and 6
    CHECK(c.rec[0x13F] == 1 && c.rec[0x140] == 1);             // the portrait: head 1, body 1
    for (int i = 0; i < 6; ++i) CHECK(c.stat(i) >= 3 && c.stat(i) <= 18);
    // Level 3 cleric: the TOTALS for level 3 (3 first, 1 second) and the level-2 spell learnt
    c.rec[0x109] = 3;
    classes::class_bonuses(c, t);
    const int wis = c.stat(2), bonus = (wis >= 13) + (wis >= 14);
    CHECK(c.rec[0x12D] == 3 + bonus && c.rec[0x12E] == 1 + (wis >= 15) + (wis >= 16) && c.rec[0x79 + 3]);
    CHECK(c.rec[0x73] == 43 && c.rec[0xDF] == 13);           // THAC0 from the 11-level rows, saves level 3
    // Dwarves and halflings: the poison effect too
    static party::Character dw;
    create::begin(dw, t, f, d, 1, 0, create::Fighter, 0);
    CHECK(dw.n_affects == 4 && dw.affects[0][0] == 0x5A && dw.affects[1][0] == 0x61);
    // Training: fighters stop where the table does
    dw.rec[0x109 + 2] = 5;
    dw.rec[0x127] = 0; dw.rec[0x128] = 0; dw.rec[0x129] = 0x10;
    CHECK(create::trainable(dw, t) == 0);

    // The behaviour checks' findings (create_facts.md 2-5):
    static party::Character p;
    auto setxp = [&](uint32_t v) { for (int i = 0; i < 4; ++i) p.rec[0x127 + i] = static_cast<uint8_t>(v >> (8 * i)); };
    auto bare = [&](int race, int cls) {
        p = party::Character{};
        p.rec[0x74] = static_cast<uint8_t>(race);
        p.rec[0x75] = static_cast<uint8_t>(cls);
        for (int i = 0; i < 6; ++i) p.rec[0x10 + i * 2] = p.rec[0x11 + i * 2] = 12;
        p.rec[0x11C] = 2;
    };
    // a fighter's attacks by its level: 3 past 6th, 2 again when it's 6th
    bare(7, create::Fighter);
    p.rec[0x109 + 2] = 7;
    classes::class_bonuses(p, t);
    CHECK(p.rec[0x11C] == 3);
    p.rec[0x109 + 2] = 6;
    classes::class_bonuses(p, t);
    CHECK(p.rec[0x11C] == 2);
    // Constitution: the table per class; a single-class fighter +1 over 16, +1 more over 17
    p.rec[0x19] = 19;
    CHECK(create::con_hp_adj(p, t) == 4);
    p.rec[0x19] = 17;
    CHECK(create::con_hp_adj(p, t) == 3);
    bare(7, create::ClericFighter);
    p.rec[0x109] = p.rec[0x109 + 2] = 1;
    p.rec[0x19] = 18;
    const bool fixes0 = rules::all_fixes();
    rules::set_all(false);
    CHECK(create::con_hp_adj(p, t) == 4);                  // (2 a class, no fighter's extra)
    // Modify's bounds: the most every die high, then the adjustment (4) once, averaged
    CHECK(create::hp_most(p, t, f) == (f.hp_dice[0] * f.hp_count[0] + f.hp_dice[2] * f.hp_count[2] + 4) / 2);
    CHECK(create::hp_least(p, t, f) == (f.hp_count[0] + f.hp_count[2] + 4) / 2);
    // (Game Fixes - Tom, 2026-11-06: each class's own figure, the fighter's extra too: 2 + 4)
    rules::set_all(true);
    CHECK(create::con_hp_adj(p, t) == 6);
    CHECK(create::hp_most(p, t, f) == (f.hp_dice[0] * f.hp_count[0] + f.hp_dice[2] * f.hp_count[2] + 6) / 2);
    CHECK(create::hp_least(p, t, f) == (f.hp_count[0] + f.hp_count[2] + 6) / 2);
    rules::set_all(fixes0);
    // Modify: Strength 17 -> 18 first, then a fighter's 18/01
    bare(7, create::Fighter);
    p.rec[0x109 + 2] = 1;
    p.rec[0x10] = p.rec[0x11] = 17;
    create::modify_stat(p, t, f, 0, 1);
    CHECK(p.stat(0) == 18 && p.stat(6) == 0);
    create::modify_stat(p, t, f, 0, 1);
    CHECK(p.stat(0) == 18 && p.stat(6) == 1);
    // Training: every ready class together; one under the next-but-one figure kept
    bare(7, create::ClericFighter);
    p.rec[0x109] = 2;
    p.rec[0x109 + 2] = 2;
    setxp(4500);                                           // (2 -> 3: 2000 each; 3 -> 4: 4000)
    uint32_t keep = 0;
    CHECK(create::train_pick(p, t, &keep) == ((1 << 0) | (1 << 2)) && keep == 3999);
    // Training's gold: half a gold piece rounds up (200 copper a gold piece)
    const int coins[7] = {100, 0, 0, 999, 0, 0, 0}, fewer[7] = {99, 0, 0, 999, 0, 0, 0};
    CHECK(rules::gold_worth(coins, true) == 1000 && rules::gold_worth(fewer, true) == 999 && rules::gold_worth(coins) == 999);
}

// The original's class rules (the behaviour checks' findings, from its
// listing): starting experience, race limits, a training hall's choice and
// the experience kept, levels lost made up, Restoration's own limits, the
// Constitution saving bonus
static void test_class_rules()
{
    static classes::Tables t;
    make_tables(t);
    const create::Facts f = make_facts();
    static party::Character c;
    create::Dice d(5);
    auto xp = [&](uint32_t v) { for (int i = 0; i < 4; ++i) c.rec[0x127 + i] = static_cast<uint8_t>(v >> (8 * i)); };
    // A magic-user / thief starts with 8,333 (as the three-class ones); two classes 12,500
    create::begin(c, t, f, d, 2, 0, create::MUThief, 0);
    CHECK(c.exp() == 8333);
    create::begin(c, t, f, d, 2, 0, create::FighterMU, 0);
    CHECK(c.exp() == 12500);
    create::begin(c, t, f, d, 2, 0, create::FighterMUThief, 0);
    CHECK(c.exp() == 8333);
    // A half-elf magic-user's limit goes by Intelligence: level 6 stops below 17
    c = party::Character{};
    c.rec[0x74] = 4;
    c.rec[0x109 + classes::MagicUser] = 6;
    c.rec[0x11] = 18;
    c.rec[0x13] = 16;
    xp(3000000);
    CHECK(create::trainable(c, t) == 0);
    c.rec[0x13] = 18;
    CHECK(create::trainable(c, t) == 1 << classes::MagicUser);
    // A training hall: a fighter 3 with the experience for level 5 trains one
    // level and keeps one under level 5's figure (4 -> 5: 16000)
    c = party::Character{};
    c.rec[0x74] = 7;
    c.rec[0x109 + classes::Fighter] = 3;
    xp(20000);
    uint32_t keep = 0;
    CHECK(create::train_pick(c, t, &keep) == 1 << classes::Fighter && keep == 15999);
    xp(9000);
    CHECK(create::train_pick(c, t, &keep) == 1 << classes::Fighter && keep == 9000);
    // A fighter 3 / magic-user 2 with both ready: the original compares the
    // figures at the last class's level (2): magic-user 5000 over fighter 4000
    c.rec[0x109 + classes::MagicUser] = 2;
    xp(10000);
    // (Curse's own - Game Fixes' Training Every Class off; on: both classes)
    rules::set_fixes_off(1ull << rules::kFixTrainAll);
    CHECK(create::train_pick(c, t, &keep) == 1 << classes::MagicUser && keep == 9999);
    rules::set_fixes_off(0);
    CHECK(create::train_pick(c, t, &keep) == (1 << classes::MagicUser | 1 << classes::Fighter) && keep >= 5000);
    // Levels lost (0xE7, hit points 0xE8): a level trained makes one up
    c = party::Character{};
    c.rec[0x74] = 7;
    c.rec[0x109 + classes::Fighter] = 4;
    c.rec[0xE5] = 4;
    c.rec[0xE7] = 2;
    c.rec[0xE8] = 15;
    create::train_classes(c, t, f, d, 1 << classes::Fighter, false);
    CHECK(c.level(classes::Fighter) == 5 && c.rec[0xE7] == 1 && c.rec[0xE8] == 8);
    // Restoration has its own limits: an elf magic-user 9 with Int 16 can't
    // train on, but a lost level comes back
    c = party::Character{};
    c.rec[0x74] = 2;
    c.rec[0x109 + classes::MagicUser] = 9;
    c.rec[0x13] = 16;
    c.rec[0xE7] = 1;
    c.rec[0xE8] = 4;
    xp(3000000);
    CHECK(create::trainable(c, t) == 0);
    CHECK(create::restore(c, t) && c.level(classes::MagicUser) == 10);
    // A dwarf fighter 9 (the race-limit cheat), drained to 7 with Strength 16: Restoration's own limit holds at 7
    // with the cheat off; with it on the level comes back (2026-12-05)
    for (int cheat = 0; cheat < 2; ++cheat) {
        c = party::Character{};
        c.rec[0x74] = 1;
        c.rec[0x109 + classes::Fighter] = 7;
        c.rec[0x10] = 16;
        c.rec[0x11] = 16;
        c.rec[0xE7] = 2;
        c.rec[0xE8] = 16;
        xp(3000000);
        create::set_race_limits(cheat == 0);
        CHECK(create::restore(c, t) && c.level(classes::Fighter) == (cheat ? 8 : 7) && c.rec[0xE7] == 1);
    }
    create::set_race_limits(true);
    // The Constitution saving bonus (dwarves, gnomes, halflings): against
    // spells and wands, Con 14-17 +4 - nothing against breath
    static combat::Facts fx{};
    fx.race.con_save = 0x61;
    static uint8_t rec[party::kRecordSize];
    static uint8_t aff[2][party::kAffectSize];
    static int naff = 1;
    memset(rec, 0, sizeof rec);
    memset(aff, 0, sizeof aff);
    aff[0][0] = 0x61;
    rec[0x19] = 14;
    static combat::Battle b;
    fresh_battle(b);
    b.fx = &fx;
    b.f[0].rec = rec;
    b.f[0].aff = aff;
    b.f[0].n_aff = &naff;
    b.f[0].max_aff = 2;
    b.n = 1;
    combat::set_actor(b, 0);
    bool tried = false;
    for (uint32_t seed = 1; seed < 50; ++seed) {
        create::Dice probe(seed);
        const int r = probe.roll(20, 1);
        if (r <= 1 || r >= 16) continue;
        for (int k = 0; k < 5; ++k) rec[0xDF + k] = static_cast<uint8_t>(r + 4);
        create::Dice d1(seed), d2(seed), d3(seed), d4(seed);
        CHECK(combat::saving_throw(b.f[0], 4, 0, d1) && combat::saving_throw(b.f[0], 2, 0, d2));
        CHECK(!combat::saving_throw(b.f[0], 3, 0, d3));
        naff = 0;
        CHECK(!combat::saving_throw(b.f[0], 4, 0, d4));
        naff = 1;
        tried = true;
        break;
    }
    CHECK(tried);
}

// The computer's Cure Light Wounds (Curse / Pool, Facts::foe_byte): the hurt
// one of its side with the fewest hit points in the 3 x 3 round it (itself
// first under half); with none under 8 a body lying there, any side (the
// original's) - its own side only with the fixes
static void test_heal_target()
{
    static combat::Battle b;
    fresh_battle(b);
    static uint8_t rec[4][party::kRecordSize];
    memset(rec, 0, sizeof rec);
    const int pos[4][2] = {{10, 10}, {11, 10}, {9, 11}, {10, 12}};
    for (int i = 0; i < 4; ++i) {
        uint8_t* r = rec[i];
        r[0x196] = 1; r[0x197] = i == 3 ? 0 : 1;     // 0-2 the computer's side, 3 the party's
        r[0x78] = 20; r[0x1A4] = 20;
        b.f[i].rec = r;
        b.f[i].member = i == 3 ? 0 : -1;
        b.f[i].size = 1;
        b.f[i].x = static_cast<int16_t>(pos[i][0]);
        b.f[i].y = static_cast<int16_t>(pos[i][1]);
    }
    b.n = 4;
    combat::occupancy(b);
    CHECK(combat::heal_target(b, 0) == -1);         // no one hurt
    rec[1][0x1A4] = 15; rec[2][0x1A4] = 12;
    CHECK(combat::heal_target(b, 0) == 2);          // the fewest
    rec[0][0x1A4] = 9;                              // itself under half: itself
    CHECK(combat::heal_target(b, 0) == 0);
    rec[0][0x1A4] = 20;
    // A party member down (unconscious) two squares away: not in reach; then next to it
    rec[3][0x196] = 0; rec[3][0x195] = party::Unconscious; b.f[3].size = 0;
    b.ground[12][10] = 0x1F;
    combat::occupancy(b);
    CHECK(combat::heal_target(b, 0) == 2);
    b.ground[12][10] = 0x37; b.f[3].y = 11; b.f[3].x = 11; b.ground[11][11] = 0x1F;
    const bool was = rules::all_fixes();
    rules::set_all(false);
    CHECK(combat::heal_target(b, 0) == 3);          // none under 8: the body (any side)
    rec[2][0x1A4] = 7;
    CHECK(combat::heal_target(b, 0) == 2);          // one under 8 first
    rec[2][0x1A4] = 12;
    rules::set_all(true);
    CHECK(combat::heal_target(b, 0) == 2);          // the fixes: not the enemy's body
    rec[3][0x195] = party::Dead;
    rules::set_all(false);
    CHECK(combat::heal_target(b, 0) == 2);          // not the dead
    rules::set_all(was);
}

// The items' rules in fights (behaviour_facts.md items, coab's facts): a
// missile weapon's rate of fire and its pile, the range's penalty, the magic
// weapons' bonuses by the target's kind, displacement, the ring's
// invisibility, the large and backstab size tests
static void test_item_combat()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;
    static combat::Battle b;
    fresh_battle(b);
    for (int y = 0; y < combat::kH; ++y)
        for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
    static uint8_t rec[2][party::kRecordSize];
    static uint8_t aff[2][party::kMaxAffects][party::kAffectSize];
    static int naff[2];
    static uint8_t its[2][4][items::kRecordSize];
    memset(rec, 0, sizeof rec);
    memset(aff, 0, sizeof aff);
    memset(its, 0, sizeof its);
    naff[0] = naff[1] = 0;
    for (int i = 0; i < 2; ++i) {
        uint8_t* r = rec[i];
        r[0x196] = 1; r[0x197] = static_cast<uint8_t>(i); r[0xDE] = 1;
        r[0x78] = r[0x1A4] = 250; r[0x1A5] = 12; r[0x11C] = 2;
        r[0x199] = 40;                                       // a 10 hits AC 10
        r[0x19A] = r[0x19B] = 50;
        r[0x19E] = 1; r[0x1A0] = 6; r[0x17] = 10;
        b.f[i].rec = r;
        b.f[i].aff = aff[i];
        b.f[i].n_aff = &naff[i];
        b.f[i].max_aff = party::kMaxAffects;
        b.f[i].items = its[i];
        b.f[i].member = i == 0 ? 0 : -1;
        b.f[i].monster = i == 0 ? -1 : 0;
        b.f[i].size = 1;
        b.f[i].y = 10;
    }
    b.f[0].x = 10;
    b.f[1].x = 11;
    b.n = 2;
    b.party_size = 1;
    combat::occupancy(b);
    // The types: long bow 43 (2 hands, 1d6, 4 half attacks, range 22, arrows),
    // arrows 73, darts 9 (6 half attacks, range 6, thrown), sling 47 (2, range
    // 21), long sword 36 (1d8 / 1d12 large, melee)
    static items::Names names;
    std::vector<uint8_t> ty(2 + items::kTypes * 16, 0);
    auto def = [&](int k, int hands, int dice, int sides, int attacks, int range, int flags, int ld, int ls) {
        uint8_t* q = &ty[2 + k * 16];
        q[0] = 0; q[1] = (uint8_t)hands; q[2] = (uint8_t)ld; q[3] = (uint8_t)ls; q[5] = (uint8_t)attacks;
        q[9] = (uint8_t)dice; q[10] = (uint8_t)sides; q[12] = (uint8_t)range; q[13] = 0xFF; q[14] = (uint8_t)flags;
    };
    def(43, 2, 1, 6, 4, 22, 0x0B, 1, 6);
    def(9, 1, 1, 3, 6, 6, 0x1A, 1, 2);
    def(47, 1, 1, 4, 2, 21, 0x0A, 1, 6);
    def(36, 1, 1, 8, 0, 0, 0x04, 1, 12);
    def(86, 1, 2, 6, 2, 4, 0x1A, 2, 6);                      // a flask of oil (thrown, 2d6)
    ty[2 + 73 * 16] = 10;                                    // arrows: slot 10
    dax::MemorySource src(ty.data(), static_cast<uint32_t>(ty.size()));
    CHECK(names.read_types(src));
    static combat::Facts fx;
    fx = combat::Facts{};
    fx.invisible = 0x19;
    fx.haste = 0x27;
    fx.items.flame_tongue = 0x06; fx.items.dragon_slayer = 0x4B; fx.items.frost_brand = 0x4C;
    fx.items.displace = 0x59; fx.items.ring_invisible = 0x38;
    fx.items.vs_undead = 0x03; fx.items.elvenkind = 0x48;     // (Pool's 0x03; 0x48 both games)
    b.fx = &fx;
    b.names = &names;
    b.arrow = 73;
    b.quarrel = 28;
    b.tables = &t;
    create::Dice d(7);
    uint8_t (*it)[items::kRecordSize] = its[0];
    auto hold = [&](int type, int pile, bool arrows, int arrow_pile) {
        memset(its[0], 0, sizeof its[0]);
        it[0][0x2E] = (uint8_t)type; it[0][0x34] = 1; it[0][0x39] = (uint8_t)pile;
        b.f[0].n_items = 1;
        if (arrows) {
            it[1][0x2E] = 73; it[1][0x34] = 1; it[1][0x39] = (uint8_t)arrow_pile;
            b.f[0].n_items = 2;
        }
    };
    // Rate of fire: a bow with its arrows 2 a round, no more than the pile;
    // without arrows readied the fighter's own 1; Haste doubles; darts 3; a sling 1
    hold(43, 0, true, 12);
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 2);
    it[1][0x39] = 1;
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 1);
    it[1][0x34] = 0;
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 1);
    it[1][0x34] = 1; it[1][0x39] = 12;
    aff[0][0][0] = 0x27; naff[0] = 1;                        // hasted
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 4);
    naff[0] = 0;
    hold(9, 12, false, 0);
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 3);
    it[0][0x39] = 2;
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 2);
    hold(47, 0, false, 0);
    combat::start_round(b, d);
    CHECK(b.f[0].attacks[0] == 1);
    // After attacking this round a new weapon gives no more attacks
    hold(36, 0, false, 0);
    combat::start_round(b, d);
    b.f[0].attacked = true;
    hold(43, 0, true, 12);
    combat::recount_attacks(b, 0);
    CHECK(b.f[0].attacks[0] == 1);
    // The range: a bow's third is 7 squares; beyond it AC 2 better, beyond 14 5 better
    auto swing = [&](int a, int c) {
        b.f[a].attacks[0] = 1; b.f[a].attacks[1] = 0;
        b.f[c].received = 0;
        b.f[c].rec[0x1A4] = 250; b.f[c].rec[0x195] = 0; b.f[c].rec[0x196] = 1;
        return combat::attack(b, a, c, &names, d, false);
    };
    hold(43, 0, true, 50);
    const int dists[] = {1, 7, 8, 14, 15, 21};
    const int pens[] = {0, 0, 2, 2, 5, 5};
    for (int k = 0; k < 6; ++k) {
        b.f[1].x = 10 + dists[k];
        combat::occupancy(b);
        bool ok = true;
        for (int n = 0; n < 40; ++n) {
            create::Dice peek = d;
            const int r = peek.roll(20, 1);
            const bool want = r == 20 || (r != 1 && r + 40 >= 50 + pens[k]);
            if (swing(0, 1).hits[0].hit != want) ok = false;
        }
        CHECK(ok);
    }
    // Magic weapons by the target's kind (0x11A): Flame Tongue (effect 6)
    // trolls (10) +1, 9 / 12 +2, the animated dead (4) +3; Frost Brand (0x4C)
    // fire (8) +3; Dragon Slayer (0x4B) dragons (3): +2 and 3 x d12 + 4
    hold(36, 0, false, 0);
    b.f[1].x = 11;
    combat::occupancy(b);
    struct W { uint8_t fx; int kind, bonus; bool slayer; };
    // (and Pool's sword against undead, 0x03: the animated dead +2, nothing else)
    const W ws[] = {{6, 10, 1, false}, {6, 9, 2, false}, {6, 12, 2, false}, {6, 4, 3, false}, {6, 3, 0, false},
                    {0x4C, 8, 3, false}, {0x4C, 10, 0, false}, {0x4B, 3, 2, true}, {0x4B, 8, 0, false},
                    {0x03, 4, 2, false}, {0x03, 10, 0, false}};
    for (const W& w : ws) {
        naff[0] = 1;
        memset(aff[0][0], 0, party::kAffectSize);
        aff[0][0][0] = w.fx; aff[0][0][3] = 0xFF;
        rec[1][0x11A] = (uint8_t)w.kind;
        bool ok = true;
        for (int n = 0; n < 30; ++n) {
            create::Dice peek = d;
            const int r = peek.roll(20, 1);
            const int extra = r > 1 ? w.bonus : 0;
            const bool want = r == 20 || (r != 1 && r + 40 + extra >= 50);
            const combat::Attack at = swing(0, 1);
            if (at.hits[0].hit != want) ok = false;
            if (want) {
                int dmg = peek.roll(6, 1) + (w.slayer ? 0 : w.bonus);       // (rec dice 1d6: the long sword's 1d8 isn't
                if (w.slayer) dmg = peek.roll(12, 1) * 3 + 4;               // in the record here)
                if (at.hits[0].damage != dmg) ok = false;
            }
        }
        CHECK(ok);
    }
    naff[0] = 0;
    rec[1][0x11A] = 0;
    // Displacement: its data's 0x10 set by the first attack (past a 1) - that one
    // misses even on a 20; a fight's start clears it
    naff[1] = 1;
    memset(aff[1][0], 0, party::kAffectSize);
    aff[1][0][0] = 0x59; aff[1][0][3] = 0xFF;
    combat::battle_start(b);
    CHECK(aff[1][0][3] == 0x0F);
    rec[0][0x199] = 100;                                     // all but a 1 would hit
    int misses = 0, swings = 0;
    for (int n = 0; n < 12; ++n) {
        create::Dice peek = d;
        const int r = peek.roll(20, 1);
        const combat::Attack at = swing(0, 1);
        ++swings;
        if (!at.hits[0].hit) {
            ++misses;
            if (r > 1) CHECK(misses == 1 || r == 1);
        }
        if (r > 1 && swings == 1) CHECK(!at.hits[0].hit);
    }
    CHECK((aff[1][0][3] & 0x10) != 0);
    rec[0][0x199] = 40;
    naff[1] = 0;
    // The Ring of Invisibility: invisible at the start, seen after attacking, again after the round
    naff[0] = 1;
    memset(aff[0][0], 0, party::kAffectSize);
    aff[0][0][0] = 0x38; aff[0][0][3] = 0xFF;
    combat::battle_start(b);
    CHECK(b.f[0].has(0x19));
    swing(0, 1);
    CHECK(!b.f[0].has(0x19));
    combat::tick(b);
    CHECK(b.f[0].has(0x19));
    combat::tick(b);
    CHECK(b.f[0].has(0x19));
    naff[0] = 0;
    // The elves' stealth (0x48: the Cloak of Elvenkind): invisible at the start
    // and after each round on 95 or less of a d100
    {
        naff[0] = 1;
        memset(aff[0][0], 0, party::kAffectSize);
        aff[0][0][0] = 0x48; aff[0][0][3] = 12;
        bool ok = true;
        int seen = 0, unseen = 0;
        for (int n = 0; n < 200; ++n) {
            naff[0] = 1;                                     // (the invisibility off again)
            create::Dice peek = d;
            const bool want = peek.roll(100, 1) <= 95;
            if (n % 2) combat::battle_start(b, &d);
            else combat::tick(b);
            if (b.f[0].has(0x19) != want) ok = false;
            ++(want ? seen : unseen);
        }
        CHECK(ok);
        CHECK(seen > 0 && unseen > 0);
        naff[0] = 0;
    }
    // Large targets: size byte over 0x80, or & 7 over 1 (0x80 itself is man-sized): the large dice
    rec[0][0x19E] = 1; rec[0][0x1A0] = 8; rec[0][0x199] = 100;
    for (int sz : {0x80, 0x81, 0x02, 0x01}) {
        rec[1][0xDE] = (uint8_t)sz;
        bool ok = true;
        for (int n = 0; n < 20; ++n) {
            create::Dice peek = d;
            const int r = peek.roll(20, 1);
            const int dmg = peek.roll(sz > 0x80 || (sz & 7) > 1 ? 12 : 8, 1);
            const combat::Attack at = swing(0, 1);
            if (r != 1 && at.hits[0].damage != dmg) ok = false;
        }
        CHECK(ok);
    }
    // Free attacks: none from one with the Dragon Slayer's (0x4B) or the Robe of Vermin's (0x4A) effect
    fx.items.vermin = 0x4A;
    rec[1][0xDE] = 1;
    b.f[1].delay = 5;
    CHECK(combat::free_attack_ok(b, t, 1, 0));
    for (uint8_t e : {static_cast<uint8_t>(0x4B), static_cast<uint8_t>(0x4A)}) {
        naff[1] = 1;
        memset(aff[1][0], 0, party::kAffectSize);
        aff[1][0][0] = e;
        CHECK(!combat::free_attack_ok(b, t, 1, 0));
    }
    naff[1] = 0;
    // Backstab: man-sized or smaller is (size & 0x7F) 1 or less
    rec[0][0x10F] = 3;                                       // a thief
    hold(36, 0, false, 0);
    for (int sz : {0x01, 0x81, 0x02, 0x09}) {
        rec[1][0xDE] = (uint8_t)sz;
        b.f[1].received = 2;
        b.f[1].facing = 2;                                   // its back to the thief (west of it)
        CHECK(combat::can_backstab(b, 0, 1, nullptr) == ((sz & 0x7F) <= 1));
    }
    rec[1][0xDE] = 1;
    // A flask of oil burns (Tom, 2026-10-12): a troll it brings down stays
    // down; one a sword brings down gets up again - unless the sword is a
    // Flame Tongue (its effect 0x06 on the wielder: fire, 9)
    fx.mon.troll_death = 0x64;
    fx.mon.troll_up = 0x66;
    for (int oil = 0; oil < 3; ++oil) {
        hold(oil == 1 ? 86 : 36, oil == 1 ? 5 : 0, false, 0);
        naff[0] = oil == 2 ? 1 : 0;
        memset(aff[0][0], 0, party::kAffectSize);
        aff[0][0][0] = 0x06; aff[0][0][3] = 0xFF;
        bool done = false;
        for (int tries = 0; tries < 40 && !done; ++tries) {
            naff[1] = 1;
            memset(aff[1], 0, sizeof aff[1]);
            aff[1][0][0] = 0x64;
            b.f[1].attacks[0] = b.f[1].attacks[1] = 0;
            b.f[0].attacks[0] = 1; b.f[0].attacks[1] = 0;
            b.f[1].received = 0;
            rec[1][0x1A4] = 1; rec[1][0x195] = 0; rec[1][0x196] = 1;
            const combat::Attack a = combat::attack(b, 0, 1, &names, d, false);
            if (!a.down) continue;
            done = true;
            CHECK(b.f[1].has(0x66) == (oil == 0));
        }
        CHECK(done);
    }
    naff[0] = 0;
}

static void test_create()
{
    static classes::Tables t;
    make_tables(t);
    const create::Facts f = make_facts();
    int list[16];

    CHECK(create::races(list, 16) == 6 && list[0] == 1 && list[5] == 7);
    CHECK(create::classes_for(t, 7, list, 16) == 3 && list[0] == 2 && list[1] == 5 && list[2] == 0);
    CHECK(create::classes_for(t, 2, list, 16) == 3 && list[0] == create::FighterMU);
    CHECK(create::alignments_for(t, create::Paladin, list, 16) == 1 && list[0] == 0);
    CHECK(create::alignments_for(t, create::Fighter, list, 16) == 9 && list[8] == 8);

    create::Dice d(1234);
    for (int i = 0; i < 200; ++i) {
        const int v = d.roll(6, 3);
        CHECK(v >= 3 && v <= 18);
    }

    // A human fighter: 25000 xp buys level 5 (2000 doubling)
    static party::Character a, b;
    create::Dice d1(77), d2(77);
    create::begin(a, t, f, d1, 7, 0, create::Fighter, 3);
    create::roll(a, t, f, d1);
    create::begin(b, t, f, d2, 7, 0, create::Fighter, 3);
    create::roll(b, t, f, d2);
    CHECK(memcmp(a.rec, b.rec, party::kRecordSize) == 0);        // same dice, same character
    CHECK(a.race() == 7 && a.cls() == create::Fighter && a.alignment() == 3 && a.sex() == 0);
    CHECK(a.level(classes::Fighter) == 5 && a.exp() == 25000);
    CHECK(a.rec[0x73] == 45 && a.rec[0xDF] == 12 && a.rec[0xE3] == 12);   // THAC0 / saves for level 5
    CHECK(a.rec[0x12B] == 1 << classes::Fighter);
    CHECK(a.age() >= 16 && a.age() <= 19);
    for (int i = 0; i < 6; ++i) CHECK(a.stat(i) >= 3 && a.stat(i) <= 18 && a.stat_now(i) == a.stat(i));
    CHECK(a.stat(0) >= 9);                                          // the class minimum
    CHECK(a.stat(0) != 18 || (a.str00() >= 1 && a.str00() <= 100));
    CHECK(a.money(4) == 300 && a.hp_max() >= 1 && a.hp() == a.hp_max());
    CHECK(a.n_affects == 0 && a.rec[0x145] == ((0 + 8) << 4));
    // A reroll starts again from level 1 and comes back to level 5
    create::roll(a, t, f, d1);
    CHECK(a.level(classes::Fighter) == 5 && a.exp() == 25000);
    // More experience: one more level, then nothing to train
    a.rec[0x127] = 0x40; a.rec[0x128] = 0x9C; a.rec[0x129] = 0;   // 40000
    CHECK(create::trainable(a, t) == 1 << classes::Fighter);
    const int hp = a.hp_max();
    CHECK(create::train(a, t, f, d1, false));
    CHECK(a.level(classes::Fighter) == 6 && a.rec[0x73] == 46 && a.hp_max() > hp);
    CHECK(!create::train(a, t, f, d1, false) && create::trainable(a, t) == 0);

    create::set_name(a, "A VERY LONG NAME INDEED");
    char name[20];
    a.name(name, sizeof name);
    CHECK(strlen(name) == 15 && strncmp(name, "A VERY LONG NAM", 15) == 0);

    // Constitution's hit points: fighters get extra at 17+
    a.rec[0x19] = 18;
    CHECK(create::con_hp_adj(a, t) == 4);
    a.rec[0x19] = 3;
    CHECK(create::con_hp_adj(a, t) == -2);

    // Modify Character: only as made (25000 xp); stats within limits, the
    // fighter's 18 going on into 18/01 .. 18/00 (17 -> 18 first), hit points within bounds
    {
        party::Character& m = b;
        auto set = [&](int i, int v) { m.rec[0x10 + i * 2] = m.rec[0x11 + i * 2] = static_cast<uint8_t>(v); };
        CHECK(create::can_modify(m));
        m.rec[0x127] = 0xA9;                                        // 25001
        CHECK(!create::can_modify(m));
        m.rec[0x127] = 0xA8;
        CHECK(create::can_modify(m) && m.exp() == 25000);
        set(0, 17); set(6, 0);
        create::modify_stat(m, t, f, 0, 1);                        // (17 -> 18 first: GAME.OVR 0x22F40)
        CHECK(m.stat(0) == 18 && m.str00() == 0);
        create::modify_stat(m, t, f, 0, 1);
        CHECK(m.stat(0) == 18 && m.str00() == 1);
        set(6, 100);
        create::modify_stat(m, t, f, 0, 1);
        CHECK(m.str00() == 100);
        create::modify_stat(m, t, f, 0, -1);
        CHECK(m.stat(0) == 18 && m.str00() == 99);
        set(6, 1);
        create::modify_stat(m, t, f, 0, -1);
        CHECK(m.stat(0) == 18 && m.str00() == 0);
        create::modify_stat(m, t, f, 0, -1);
        CHECK(m.stat(0) == 17 && m.str00() == 0);
        set(0, 9);
        create::modify_stat(m, t, f, 0, -1);
        CHECK(m.stat(0) == 9);                                      // the fighter's minimum
        set(1, 18);
        create::modify_stat(m, t, f, 1, 1);
        CHECK(m.stat(1) == 18);
        set(1, 3);
        create::modify_stat(m, t, f, 1, -1);
        CHECK(m.stat(1) == 3);
        // Hit points: level 5 fighter, d10; Con 10: 5 .. 50; Con 18: 9 .. 70
        set(4, 10);
        CHECK(create::hp_least(m, t, f) == 5 && create::hp_most(m, t, f) == 50);
        m.rec[0x78] = 50;
        create::modify_hp(m, t, f, 1);
        CHECK(m.hp_max() == 50 && m.hp() == 50);
        m.rec[0x78] = 5;
        create::modify_hp(m, t, f, -1);
        CHECK(m.hp_max() == 5);
        set(4, 18);
        CHECK(create::hp_least(m, t, f) == 9 && create::hp_most(m, t, f) == 70);
        m.rec[0x78] = 70;
        create::modify_stat(m, t, f, 4, -1);                        // Con 17: at most 65
        CHECK(m.stat(4) == 17 && m.hp_max() == 65 && m.hp() == 65);
        create::modify_done(m, t, f);
        CHECK(m.rec[0x12C] == 65 - 5 * 3);
        // Pool (poolrad_create_facts.md 5): experience 0 only; down past the
        // class's minimum goes to the race's minimum; Keep marks it modified
        CHECK(!create::can_modify(m, true));
        m.rec[0x127] = m.rec[0x128] = m.rec[0x129] = m.rec[0x12A] = 0;
        CHECK(create::can_modify(m, true));
        classes::Tables tp = t;
        tp.lay.pool = true;
        set(0, 9); set(6, 0);
        create::modify_stat(m, tp, f, 0, -1);
        CHECK(m.stat(0) == t.u8(static_cast<uint16_t>(t.lay.stat_limits + m.race() * 16 + (m.sex() ? 1 : 0))));
        m.rec[0xF8] = 0;
        create::modify_done(m, tp, f);
        CHECK(m.rec[0xF8] == 1);
    }

    // PoolRad's race adjustments (Game Fix Race Adjustments; poolrad-decomp ovl16:1236): the original never adds
    // them; with the fix a halfling's Dex +1, Str -1 - the averages over many rolls
    {
        classes::Tables tp = t;
        tp.lay.pool = true;
        static party::Character h;
        double sum[2][6] = {};
        for (int on = 0; on < 2; ++on) {
            rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixRaceAdj, on));
            create::Dice dh(31);
            for (int k = 0; k < 600; ++k) {
                create::begin(h, tp, f, dh, 5, 0, create::Fighter, 0);
                create::roll(h, tp, f, dh);
                for (int i = 0; i < 6; ++i) sum[on][i] += h.stat(i);
            }
        }
        rules::set_fixes_off(rules::FixSet{});
        const double dex = (sum[1][3] - sum[0][3]) / 600, wis = (sum[1][2] - sum[0][2]) / 600;
        CHECK(dex > 0.5 && dex < 1.5 && wis > -0.4 && wis < 0.4);
    }

    // Human Change: a human fighter with Str 15+ may become a cleric or a
    // magic-user (the fixture's classes for humans; no 9+ minimums there)
    {
        static party::Character h;
        h = b;
        create::Facts fc = f;
        fc.mu_change[0] = 5; fc.mu_change[1] = 6; fc.mu_change[2] = 7;
        h.rec[0x10] = h.rec[0x11] = 14;
        int cl[8];
        CHECK(create::can_change(h) && create::change_classes(h, t, cl, 8) == 0);   // Str 14: no
        h.rec[0x10] = h.rec[0x11] = 15;
        CHECK(create::change_classes(h, t, cl, 8) == 2 && cl[0] == create::MagicUser && cl[1] == create::Cleric);
        const int hd = h.rec[0xE5];
        create::change_class(h, t, fc, create::MagicUser);
        CHECK(h.exp() == 0 && h.level(classes::Fighter) == 0 && h.old_level(classes::Fighter) == 5 &&
              h.level(classes::MagicUser) == 1 && h.rec[0xE5] == 1 && h.rec[0xE6] == hd && h.cls() == create::MagicUser);
        CHECK(h.rec[0x79 + 4] && h.rec[0x79 + 5] && h.rec[0x79 + 6]);              // spells 5, 6, 7 known
        CHECK(!create::can_change(h) && !create::can_modify(h));
    }

    // A human magic-user: level 5 (2500 doubling), first spells and silent training's
    static party::Character m;
    create::Dice d3(5);
    create::begin(m, t, f, d3, 7, 1, create::MagicUser, 0);
    create::roll(m, t, f, d3);
    CHECK(m.level(classes::MagicUser) == 5 && m.sex() == 1);
    CHECK(m.rec[0x79 + 4] && m.rec[0x79 + 5] && m.rec[0x79 + 6] && !m.rec[0x79 + 0]);   // spells 5, 6, 7
    CHECK(m.rec[0x12D + 10] == 5 && m.rec[0x12D + 11] == 3);        // magic-user slots: 1 + 4, 3

    // A cleric: knows every cleric spell of the levels they have slots for
    static party::Character c;
    create::Dice d4(9);
    create::begin(c, t, f, d4, 7, 0, create::Cleric, 0);
    create::roll(c, t, f, d4);
    CHECK(c.level(classes::Cleric) == 6);
    CHECK(c.rec[0x79] && c.rec[0x7A] && c.rec[0x7B] && c.rec[0x7C] && !c.rec[0x7D] && !c.rec[0x80]);
    CHECK(c.rec[0x12D] >= 6 && c.rec[0x12D + 1] >= 4);

    // An elf fighter / magic-user: 12500 xp each, both classes level 4, the elf's effect
    static party::Character e;
    create::Dice d5(3);
    create::begin(e, t, f, d5, 2, 0, create::FighterMU, 0);
    create::roll(e, t, f, d5);
    CHECK(e.exp() == 12500 && e.level(classes::Fighter) == 4 && e.level(classes::MagicUser) == 4);
    CHECK(e.has_affect(0x6B) && e.n_affects == 1);
    CHECK(e.age() == 19);                                           // multi-classes: the dice's top
    CHECK(e.rec[0x12B] == ((1 << classes::Fighter) | (1 << classes::MagicUser)));

    // A dwarf: three effects; past the first age bracket (Str +1 / Wis -1 applied, still in limits)
    static party::Character w;
    create::Dice d6(11);
    create::begin(w, t, f, d6, 1, 0, create::Fighter, 0);
    CHECK(w.n_affects == 3 && w.has_affect(0x61) && w.has_affect(0x1A) && w.has_affect(0x2F));
    create::roll(w, t, f, d6);
    CHECK(w.stat(0) >= 9 && w.stat(0) <= 18);

    // Thief skills: base by level, the race's and dexterity's adjustments, never below 0
    static party::Character th;
    create::Dice d7(21);
    create::begin(th, t, f, d7, 7, 0, create::Thief, 0);
    th.rec[0x10B] = 0; th.rec[0x10F] = 3;                           // thief level 3
    th.rec[0x17] = 18;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA] == 10 + 15 + 1 + 5 && th.rec[0xEA + 5] == 10 + 15 + 6);
    th.rec[0x74] = 1;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA + 1] == 0);
    // The thief items (listing ovr026:0AEA): Gloves of Thievery (0x8B) - skill
    // 1 at 5th level below it, else +5; skill 2 at 7th below it, else +5; that
    // bonus on for skills 3-8 (0 when skill 2 was raised to 7th); Gauntlets of
    // Dexterity (0x82) - below 4th level the skills of 4th, else +10 on each,
    // added even to a skill the race made 0; the race's floor counts the bonus
    th.rec[0x74] = 7;
    th.n_items = 1;
    memset(th.items[0], 0, sizeof th.items[0]);
    th.items[0][0x34] = 1;
    th.items[0][0x3E] = 0x8B;
    auto base = [](int lv, int s) { return 10 + 5 * lv + s; };
    classes::thief_skills(th, t);                                   // level 3
    CHECK(th.rec[0xEA] == base(5, 1) + 5 && th.rec[0xEB] == base(7, 2) + 5 && th.rec[0xEC] == base(3, 3) + 5 &&
          th.rec[0xEF] == base(3, 6));
    th.rec[0x10F] = 6;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA] == base(6, 1) + 5 + 5 && th.rec[0xEB] == base(7, 2) + 5 && th.rec[0xEC] == base(6, 3) + 5);
    th.rec[0x10F] = 8;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA] == base(8, 1) + 10 && th.rec[0xEB] == base(8, 2) + 10 && th.rec[0xEC] == base(8, 3) + 10 &&
          th.rec[0xEF] == base(8, 6) + 5);
    th.rec[0x74] = 1;                                               // a dwarf: skill 2 -50, 52 < 50 + 5: 0
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEB] == 0);
    th.items[0][0x3E] = 0x82;                                       // gauntlets
    th.rec[0x74] = 7;
    th.rec[0x10F] = 3;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA] == base(4, 1) + 5 && th.rec[0xEF] == base(4, 6));
    th.rec[0x10F] = 5;
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEA] == base(5, 1) + 5 + 10 && th.rec[0xEF] == base(5, 6) + 10);
    th.rec[0x74] = 1;
    th.rec[0x10F] = 7;                                              // 47 < 50: 0, then the +10
    classes::thief_skills(th, t);
    CHECK(th.rec[0xEB] == 10);
    th.n_items = 0;

    // A Pool of Radiance record (285 bytes): the fields go where Curse keeps
    // them; stats held to the race's and sex's limits; no Animate Dead;
    // 300 platinum whatever they had; levels and experience as they were
    static uint8_t pool[create::kPoolRecordSize];
    memset(pool, 0, sizeof pool);
    pool[0] = 6; memcpy(pool + 1, "TESTER", 6);
    pool[0x10] = 20; pool[0x11] = 2; pool[0x12] = 12; pool[0x13] = 15; pool[0x14] = 16; pool[0x15] = 9;
    pool[0x16] = 99;
    pool[0x2E] = 7; pool[0x2F] = 2; pool[0x30] = 30; pool[0x32] = 33;
    pool[0x33 + 0x23] = 0x24; pool[0x33] = 1;
    pool[0x84] = 0x10; pool[0x88] = 0xFF;
    pool[0x96 + 2] = 4; pool[0x9E] = 1; pool[0xA0] = 1;
    pool[0xAC] = 0x28; pool[0xAD] = 0x23;                          // 9000 experience
    pool[0xBD] = 3; pool[0xBE] = 7; pool[0xC0] = 2; pool[0xC1] = 0x91;
    pool[0x11B] = 30;
    char pn[16];
    create::pool_name(pool, pn, sizeof pn);
    CHECK(strcmp(pn, "TESTER") == 0 && create::pool_is_pc(pool));
    static party::Character pc;
    pc.n_items = 3;
    create::from_pool(pool, pc, t);
    char cn[20];
    pc.name(cn, sizeof cn);
    CHECK(strcmp(cn, "TESTER") == 0 && pc.n_items == 0);
    CHECK(pc.stat(0) == 18 && pc.str00() == 50 && pc.stat(1) == 3 && pc.stat(2) == 12 && pc.stat(5) == 9);
    CHECK(pc.race() == 7 && pc.cls() == 2 && pc.level(2) == 4 && pc.sex() == 1 && pc.alignment() == 1);
    CHECK((pc.rec[0x127] | pc.rec[0x128] << 8) == 9000 && pc.hp() == 30 && pc.hp_max() == 33);
    CHECK(pc.rec[0x79] == 1 && pc.rec[0x79 + 0x23] == 0);
    CHECK((pc.rec[0x103] | pc.rec[0x104] << 8) == 300 && pc.rec[0xFB] == 0);
    CHECK(pc.rec[0x141] == 3 && pc.rec[0x142] == 7 && pc.rec[0x144] == 2 && pc.rec[0x145] == 0x91 && pc.rec[0xF7] == 0x10);
    CHECK(create::pool_effect_kept(0x61) && !create::pool_effect_kept(0x01));
    pool[0x84] = 0x80;
    CHECK(!create::pool_is_pc(pool));
}

static void test_item_piles()
{
    party::Character c;
    uint8_t arrows[items::kRecordSize] = {};
    arrows[0x2E] = 73; arrows[0x31] = 5; arrows[0x39] = 21; arrows[0x3A] = 2;   // 21 arrows, value 2
    uint8_t sword[items::kRecordSize] = {};
    sword[0x2E] = 7; sword[0x39] = 0; sword[0x3A] = 0x2C; sword[0x3B] = 1;      // value 300
    CHECK(rules::add_item(c, sword) && rules::add_item(c, arrows));
    // Halve: 21 -> 11 + 10, the new pile not readied
    c.items[1][0x34] = 1;
    CHECK(rules::halve(c, 1) && c.n_items == 3 && c.items[1][0x39] == 11 && c.items[2][0x39] == 10 && c.items[2][0x34] == 0);
    CHECK(!rules::halve(c, 0));                                  // a sword: one of it
    {
        // the new pile right after the item, not at the end (every game's Halve)
        party::Character m;
        CHECK(rules::add_item(m, arrows) && rules::add_item(m, sword));
        CHECK(rules::halve(m, 0) && m.n_items == 3 && m.items[0][0x39] == 11 && m.items[1][0x39] == 10 &&
              m.items[1][0x2E] == 73 && m.items[2][0x2E] == 7);
    }
    // Join them back (the sword stays as it is)
    CHECK(rules::join(c, 2) == 1 && c.n_items == 2 && c.items[1][0x39] == 21 && c.items[0][0x2E] == 7);
    // Join stops at 255 a pile
    uint8_t big[items::kRecordSize];
    memcpy(big, arrows, sizeof big);
    big[0x39] = 250;
    CHECK(rules::add_item(c, big) && rules::join(c, 2) == 1 && c.items[2][0x39] == 255 && c.items[1][0x39] == 16);
    // Different things don't join
    c.items[1][0x32] = 1;                                         // +1 arrows
    CHECK(rules::join(c, 1) == 0);
    rules::remove_item(c, 0);
    CHECK(c.n_items == 2 && c.items[0][0x2E] == 73);
    // Sell: half the value; every pile / 20 (Curse's arrows' test never
    // holds - GAME.OVR 0x2984E)
    const rules::ItemFacts f{73, 28, {}};
    rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixSellStack, false));
    CHECK(rules::sell_value(sword, f) == 150);
    CHECK(rules::sell_value(arrows, f) == 1);                     // 21 x (2 / 2) / 20
    uint8_t darts[items::kRecordSize];
    memcpy(darts, arrows, sizeof darts);
    darts[0x2E] = 9; darts[0x3A] = 100; darts[0x39] = 10;
    CHECK(rules::sell_value(darts, f) == 10 * 50 / 20);
    uint8_t one[items::kRecordSize];
    memcpy(one, arrows, sizeof one);
    one[0x39] = 1; one[0x3A] = 40;
    CHECK(rules::sell_value(one, f) == 20);                       // (a single arrow: the bundle's price)
    // Selling a Stack (the fix): a pile its count times, arrows a twentieth at any count, within a word
    rules::set_fixes_off(rules::FixSet{});
    CHECK(rules::sell_value(sword, f) == 150);
    CHECK(rules::sell_value(arrows, f) == 1);
    CHECK(rules::sell_value(darts, f) == 10 * 50);
    CHECK(rules::sell_value(one, f) == 1);
    darts[0x39] = 200; darts[0x3A] = 0xFF; darts[0x3B] = 0x7F;
    CHECK(rules::sell_value(darts, f) == 0xFFFF);
}

static void test_temple()
{
    rules::CureFacts f{};
    f.blinded = 0x21; f.disease[0] = 0x1F; f.disease[1] = 0x22; f.poisoned = 0x37; f.slow_poison = 0x16;
    f.poison_damage = 0x0F; f.animate_dead = 0x20; f.curse = 0x24; f.feeblemind = 0x44;
    party::Character c;
    c.rec[0x78] = 30; c.rec[0x1A4] = 10;                    // HP 10 / 30
    c.n_affects = 3;
    c.affects[0][0] = 0x21; c.affects[1][0] = 0x37; c.affects[2][0] = 0x21;
    CHECK(rules::needs_cure(c, rules::kCureBlindness, f) && !rules::needs_cure(c, rules::kCureDisease, f));
    CHECK(rules::needs_cure(c, rules::kCureLight, f) && !rules::needs_cure(c, rules::kRaiseDead, f));
    create::Dice d(7);
    rules::apply_cure(c, rules::kCureBlindness, f, d);
    CHECK(c.n_affects == 1 && c.affects[0][0] == 0x37 && !rules::needs_cure(c, rules::kCureBlindness, f));
    rules::apply_cure(c, rules::kNeutralizePoison, f, d);
    CHECK(c.n_affects == 0);
    rules::apply_cure(c, rules::kCureLight, f, d);
    CHECK(c.hp() >= 11 && c.hp() <= 18);
    rules::apply_cure(c, rules::kHealCure, f, d);
    CHECK(c.hp() >= 26 && c.hp() <= 29);
    rules::heal(c, 100);
    CHECK(c.hp() == 30);
    // The dead: no healing; raised with 1 HP
    c.rec[0x195] = party::Dead; c.rec[0x1A4] = 0;
    rules::heal(c, 5);
    CHECK(c.hp() == 0 && rules::needs_cure(c, rules::kRaiseDead, f));
    rules::apply_cure(c, rules::kRaiseDead, f, d);
    CHECK(c.health() == party::Okay && c.hp() == 1 && c.in_combat());
    // A cursed item comes off
    c.n_items = 1; c.items[0][0x36] = 1; c.items[0][0x34] = 1;
    CHECK(rules::needs_cure(c, rules::kRemoveCurse, f));
    rules::apply_cure(c, rules::kRemoveCurse, f, d);
    CHECK(c.items[0][0x34] == 0);
    // Appraising
    CHECK(rules::gem_value(1) == 10 && rules::gem_value(50) == 50 && rules::gem_value(99) == 1000 && rules::gem_value(100) == 5000);
    for (int r = 1; r <= 100; r += 7) {
        const int v = rules::jewel_value(r, d);
        CHECK(v >= 100 && v < 12000);
    }
    // Secret's: halved (gems 5 / 25 / 50 / 250 / 500 / 2500; jewels 1-10: 50-499)
    CHECK(rules::gem_value(1, 2) == 5 && rules::gem_value(26, 2) == 25 && rules::gem_value(71, 2) == 250 &&
          rules::gem_value(99, 2) == 500 && rules::gem_value(100, 2) == 2500);
    for (int i = 0; i < 50; ++i) {
        const int v = rules::jewel_value(5, d, 2);
        CHECK(v >= 50 && v < 500);
    }
}

static void test_magic()
{
    static classes::Tables t;
    make_tables(t);
    static party::Party p;
    p = party::Party{};
    p.count = 1;
    party::Character& c = p.m[0];
    c.rec[0x109] = 3;                                         // a level 3 cleric
    c.rec[0x15] = 12;                                        // Wis 12
    c.rec[0x12D] = 2; c.rec[0x12E] = 1;                      // 2 first-level, 1 second-level spells a day
    c.rec[0x79 + 0] = c.rec[0x79 + 1] = c.rec[0x79 + 3] = 1;    // knows spells 1, 2, 4
    c.rec[0x79 + 4] = 1;                                       // and 5, a magic-user's (Int 0: can't use it)
    uint8_t ids[16];
    CHECK(magic::known(c, t, ids, 16) == 3 && ids[0] == 1 && ids[1] == 2 && ids[2] == 4);
    CHECK(magic::any_room(c, t) && magic::room(c, t, magic::Cleric, 1) == 2);
    CHECK(magic::add(c, t, 1) && magic::add(c, t, 2) && !magic::add(c, t, 3) && magic::add(c, t, 4) && !magic::add(c, t, 4));
    CHECK(magic::room(c, t, magic::Cleric, 1) == 0 && magic::memorizing(c));
    CHECK(magic::in_memory(c, t, true, ids, 16) == 3 && magic::in_memory(c, t, false, ids, 16) == 0);
    CHECK(magic::rest_minutes(c, t) == 4 * 60 + 4 * 15 && c.rec[0x72] == 4);
    // Cancel and again
    magic::cancel(c);
    CHECK(!magic::memorizing(c) && magic::room(c, t, magic::Cleric, 1) == 2);
    CHECK(magic::add(c, t, 1) && magic::add(c, t, 2) && magic::add(c, t, 4));
    magic::rest_minutes(c, t);
    // The rest: 4 hours' start, then 2 steps, 3 steps (a 1st), 6 steps (a 2nd)
    c.rec[0x78] = 20; c.rec[0x1A4] = 10;
    c.n_affects = 2;
    c.affects[0][0] = 0x21; c.affects[0][1] = 30;           // 30 minutes
    c.affects[1][0] = 0x22;                                  // lasting
    magic::Rest r;
    magic::begin(r);
    int learnt[3] = {}, n = 0, steps = 0;
    while (n < 3 && steps < 400) {
        const magic::Step st = magic::step(r, p, t);
        ++steps;
        if (st.learnt[0]) learnt[n++] = st.learnt[0];
    }
    CHECK(n == 3 && learnt[0] == 1 && learnt[1] == 2 && learnt[2] == 4 && steps == 59);
    CHECK(!magic::memorizing(c) && magic::in_memory(c, t, false, ids, 16) == 3);
    CHECK(c.n_affects == 1 && c.affects[0][0] == 0x22);       // the timed one ran out
    // A day's rest heals a point
    for (int k = steps; k < 288; ++k) magic::step(r, p, t);
    CHECK(c.hp() == 11);
    // Casting takes it out
    CHECK(magic::remove(c, 2) && !magic::remove(c, 2) && magic::in_memory(c, t, false, ids, 16) == 2);

    // Scrolls: type 61 a magic-user's scroll (slot 11), 62 a cleric's (slot 12)
    static items::Names names;
    std::vector<uint8_t> types(2 + items::kTypes * 16, 0);
    types[2 + 61 * 16] = 11;
    types[2 + 62 * 16] = 12;
    dax::MemorySource tsrc(types.data(), static_cast<uint32_t>(types.size()));
    CHECK(names.read_types(tsrc));
    magic::Scrolls sc;
    sc.names = &names;
    sc.one_spell = 0xD2;
    sc.read_magic = 0x10;
    party::Character& m = p.m[0];
    m = party::Character{};
    m.rec[0x109 + classes::MagicUser] = 3;
    m.rec[0x13] = 15;                                         // Int 15
    m.rec[0x137] = 2; m.rec[0x138] = 1;                       // magic-user: 2 first-level, 1 second-level a day
    m.rec[0x79 + 5 - 1] = 1;                                  // knows spell 5
    m.n_items = 3;
    m.items[0][0x2E] = 61; m.items[0][0x30] = 0xD4;           // "With 3 Spells": 5, 6, 7
    m.items[0][0x3C] = 5; m.items[0][0x3D] = 6; m.items[0][0x3E] = 7;
    m.items[1][0x2E] = 62; m.items[1][0x30] = 0xD2; m.items[1][0x3C] = 1;   // a cleric's: hidden
    m.items[1][0x35] = 4;
    m.items[2][0x2E] = 36;                                    // not a scroll
    CHECK(magic::is_scroll(sc, m.items[0]) && magic::is_scroll(sc, m.items[1]) && !magic::is_scroll(sc, m.items[2]));
    CHECK(magic::scroll_spells(m, t, sc, false, ids, 16) == 3 && ids[0] == 5 && ids[1] == 6 && ids[2] == 7);
    CHECK(magic::scribe(m, t, sc, 5) == magic::Scribe::Known);
    CHECK(magic::scribe(m, t, sc, 6) == magic::Scribe::Ok && magic::scribe(m, t, sc, 6) == magic::Scribe::Already);
    m.rec[0x138] = 0;
    CHECK(magic::scribe(m, t, sc, 7) == magic::Scribe::Cannot);  // no second-level spells
    CHECK(magic::scribing(m, sc) && magic::scroll_spells(m, t, sc, true, ids, 16) == 1 && ids[0] == 6);
    // Read Magic reads the hidden one
    magic::scribe(m, t, sc, 7);
    spells::add_affect(m, 0x10, 30, 0, false);
    CHECK(magic::scroll_spells(m, t, sc, false, ids, 16) == 4 && m.items[1][0x35] == 0);
    // The rest: 4 hours + a first-level spell; then it's in the book and off the scroll
    CHECK(magic::rest_minutes(m, t, sc) == 4 * 60 + 15);
    p.count = 1;
    magic::begin(r);
    int got = 0;
    for (int k = 0; k < 100 && !got; ++k) got = magic::step(r, p, t, sc).scribed[0];
    CHECK(got == 6 && m.rec[0x79 + 6 - 1] == 1 && m.items[0][0x3D] == 0 && m.items[0][0x30] == 0xD3 && m.n_items == 3);
    CHECK(!magic::scribing(m, sc));
    // Used up: the last spell scribed takes the scroll
    m.items[1][0x3C] = 1 | 0x80;
    m.rec[0x12D] = 1;
    magic::scribed(m, sc, 1, 0);
    CHECK(m.n_items == 2 && m.items[1][0x2E] == 36 && m.rec[0x79] == 1);
    // Training's new spell: first- and second-level magic-user spells not known
    m.rec[0x138] = 1;
    CHECK(magic::learnable(m, t, ids, 16) == 1 && ids[0] == 7);   // 5, 6 known now
    magic::learn(m, 7);
    CHECK(magic::learnable(m, t, ids, 16) == 0);
    // Cancelled
    m.items[0][0x3C] = 5 | 0x80;
    magic::cancel_scribes(m, sc);
    CHECK(!magic::scribing(m, sc) && m.items[0][0x3C] == 5);
    // Use: reading a scroll's spell takes it off; the last one takes the scroll
    CHECK(magic::scroll_list(m, t, sc, 0, ids, 3) == 2 && ids[0] == 5 && ids[1] == 7);
    CHECK(magic::scroll_list(m, t, sc, 1, ids, 3) == 0);                  // not a scroll
    CHECK(magic::reads_scroll(m, 100));                                   // a magic-user
    party::Character th{};
    CHECK(!magic::reads_scroll(th, 1));
    th.rec[0x109 + classes::Thief] = 10;
    CHECK(magic::reads_scroll(th, 75) && !magic::reads_scroll(th, 76));   // 3 times in 4
    magic::scroll_used(m, sc, 0, 7);
    CHECK(m.n_items == 2 && m.items[0][0x3E] == 0 && m.items[0][0x30] == 0xD2);
    magic::scroll_used(m, sc, 0, 5);
    CHECK(m.n_items == 1 && m.items[0][0x2E] == 36);
    // Magic items: a spell in the second effect byte, charges in the first
    uint8_t* wand = m.items[1];
    m.n_items = 2;
    memset(wand, 0, party::kItemSize);
    wand[0x2E] = 36; wand[0x3C] = 2; wand[0x3D] = 0x0F;
    CHECK(magic::usable(sc, wand) && magic::item_spell(wand) == 0x0F && !magic::usable(sc, m.items[0]));
    wand[0x3E] = 0x80;
    CHECK(!magic::usable(sc, wand));                                      // works while readied instead
    wand[0x3E] = 0;
    magic::used(m, 1);
    CHECK(m.n_items == 2 && wand[0x3C] == 1);
    wand[0x39] = 2;                                                       // a stack of two: one goes
    magic::used(m, 1);
    CHECK(m.n_items == 2 && wand[0x39] == 1 && wand[0x3C] == 1);
    magic::used(m, 1);
    CHECK(m.n_items == 1);                                                // the last charge
    // Worn while readied: 0x80 gives the effect in 0x3D, gone when put away
    {
        party::Character wc{};
        wc.n_items = 2;
        wc.items[0][0x3D] = 0x2A; wc.items[0][0x3E] = 0x80;
        CHECK(rules::worn(wc, 0, true) && wc.has_affect(0x2A) && wc.affects[0][1] == 0 && wc.affects[0][2] == 0);
        CHECK(rules::worn(wc, 0, true) && wc.n_affects == 1);           // not twice
        CHECK(rules::worn(wc, 0, false) && !wc.has_affect(0x2A));
        // 0x84: keyed to alignment 3, 2 points (0x23); the wrong alignment: put away, hurt
        wc.rec[0x11B] = 1; wc.rec[0x1A4] = 10; wc.rec[0x196] = 1;
        wc.items[1][0x3D] = 0x23; wc.items[1][0x3E] = 0x84; wc.items[1][0x34] = 1;
        CHECK(!rules::worn(wc, 1, true) && wc.items[1][0x34] == 0 && wc.hp() == 8);
        wc.rec[0x11B] = 3;
        wc.items[1][0x34] = 1;
        CHECK(rules::worn(wc, 1, true) && wc.hp() == 8);
    }
    uint8_t ever[party::kItemSize] = {};
    ever[0x3D] = 3;
    CHECK(!magic::use_charge(ever) && !magic::use_charge(ever));          // 0 charges: never runs out
}

// Casting outside combat: synthetic spells (made-up numbers in the games'
// 16-byte layout) and what each kind does to a made-up party
static void test_spells()
{
    static uint8_t ds[0x100];
    memset(ds, 0, sizeof ds);
    // spell: class, level, range, /lvl, lasts, /lvl, -, targets, -, -, affect, when
    auto sp = [&](int s, int lv, int lasts, int per, int targets, int affect) {
        uint8_t* e = ds + s * 16;
        e[0] = 0; e[1] = static_cast<uint8_t>(lv); e[4] = static_cast<uint8_t>(lasts); e[5] = static_cast<uint8_t>(per);
        e[7] = static_cast<uint8_t>(targets); e[10] = static_cast<uint8_t>(affect); e[11] = 2;
    };
    sp(1, 1, 6, 0, spells::kParty, 0x01);       // a party blessing
    sp(2, 1, 0, 0, spells::kMember, 0);         // wounds
    sp(3, 1, 0, 0, spells::kCombat, 0);         // for fights
    sp(4, 2, 0, 60, spells::kMember, 0x16);     // slow poison
    sp(5, 3, 0, 10, spells::kParty, 0x27);      // haste
    sp(6, 5, 0, 0, spells::kMember, 0);         // raise
    sp(7, 3, 0, 0, spells::kMember, 0);         // cure disease
    sp(8, 4, 0, 0, spells::kMember, 0);         // neutralize
    sp(9, 3, 0, 0, spells::kMember, 0);         // remove curse
    sp(10, 2, 2, 1, spells::kSelf, 0x1C);       // mirror images
    sp(11, 3, 0, 1, spells::kParty, 0x31);      // prayer
    classes::Layout l{};
    l.lo = 0; l.hi = 0x100; l.spells = 0; l.spell_count = 12;
    static classes::Tables t;
    CHECK(t.set(l, ds, sizeof ds));
    CHECK(spells::entry(t, 4).lasts_level == 60 && spells::entry(t, 3).targets == spells::kCombat);

    rules::CureFacts cf{};
    cf.blinded = 0x21; cf.poisoned = 0x37; cf.slow_poison = 0x16; cf.poison_damage = 0x0F; cf.animate_dead = 0x20;
    cf.curse = 0x24;
    spells::Facts f{2, 0x2A, {0x22, 0x2B, 0x32}, {{0, 0}, {0x2C, 0x1F}, {0x39, 0}}};
    static party::Party p;
    p = party::Party{};
    p.count = 3;
    for (int i = 0; i < 3; ++i) {
        party::Character& c = p.m[i];
        c.rec[0x109 + classes::Fighter] = 4;
        c.rec[0x78] = 20; c.rec[0x1A4] = 20; c.rec[0x196] = 1;
        c.rec[0x74] = 7; c.rec[0x18] = c.rec[0x19] = 10;
    }
    party::Character& me = p.m[0];
    me.rec[0x109 + classes::Fighter] = 0;
    me.rec[0x109 + classes::Cleric] = 3;            // a level 3 cleric casts
    CHECK(spells::power(me, t, 1) == 3 && spells::power(p.m[1], t, 1) == 6);
    CHECK(spells::lasts(t, 4, 3) == 180);
    create::Dice d(7);
    spells::Line out[16];
    auto cast = [&](int s, spells::Does does, int target, uint8_t n = 0, uint8_t sides = 0, uint8_t plus = 0) {
        const spells::CampSpell cs{static_cast<uint8_t>(s), does, n, sides, plus, does == spells::Does::Heal ? 0u : 0x1234u};
        return spells::cast(p, 0, target, cs, t, cf, f, d, out, 16);
    };
    // The blessing: everyone, the caster's level in its data; again: still one each
    CHECK(cast(1, spells::Does::Affect, -1) == 3 && out[2].who == 2 && out[2].what == spells::Said::Word);
    CHECK(cast(1, spells::Does::Affect, -1) == 3);
    for (int i = 0; i < 3; ++i) {
        const party::Character& c = p.m[i];
        CHECK(c.n_affects == 1 && c.affects[0][0] == 0x01 && c.affects[0][1] == 6 && c.affects[0][3] == 3);
    }
    // A word said only under a Game Fix (Death Knights' camp Blink - Blink's Words): the effect either way
    {
        spells::CampSpell cs{1, spells::Does::Affect, 0, 0, 0, 0x1234u, 0, 0, 0, rules::kFixKBlink};
        rules::set_fixes(false);
        CHECK(spells::cast(p, 0, -1, cs, t, cf, f, d, out, 16) == 0 && p.m[2].n_affects == 1);
        rules::set_fixes(true);
        CHECK(spells::cast(p, 0, -1, cs, t, cf, f, d, out, 16) == 3 && out[0].what == spells::Said::Word);
    }
    // Wounds: the unconscious wake; the dead aren't healed
    party::Character& b = p.m[1];
    b.rec[0x1A4] = 0; b.rec[0x195] = party::Unconscious; b.rec[0x196] = 0;
    CHECK(cast(2, spells::Does::Heal, 1, 1, 8, 0) == 1 && out[0].what == spells::Said::Partly);
    CHECK(b.hp() >= 1 && b.hp() <= 8 && b.health() == party::Okay && b.in_combat());
    CHECK(cast(2, spells::Does::Heal, 1, 3, 8, 20) == 1 && out[0].what == spells::Said::Fully && b.hp() == 20);
    b.rec[0x195] = party::Dead;
    CHECK(cast(2, spells::Does::Heal, 1, 1, 8, 0) == 0);
    // Raised: 1 HP - as the originals a point of Constitution; with Raising the
    // Dead none (Tom, 2026-11-17 / 11-27); an elf can't be
    rules::set_adnd(rules::kAdndAll & ~rules::kAdndRaise);
    CHECK(cast(6, spells::Does::Raise, 1) == 1 && out[0].what == spells::Said::Raised);
    CHECK(b.health() == party::Okay && b.hp() == 1 && b.rec[0x18] == 9 && b.rec[0x19] == 9 && b.in_combat());
    b.rec[0x195] = party::Dead;
    rules::set_adnd(rules::kAdndAll);
    CHECK(cast(6, spells::Does::Raise, 1) == 1 && b.health() == party::Okay && b.rec[0x18] == 9 && b.rec[0x19] == 9);
    // Resurrection (Darkness's handler): full hit points, no Constitution lost
    b.rec[0x195] = party::Dead;
    CHECK(cast(6, spells::Does::Resurrect, 1) == 1 && b.health() == party::Okay && b.hp() == 20 && b.rec[0x19] == 9);
    // PoolRad's camp Animate Dead (GAME.OVR 0x29087, its stand-up 0x2C753):
    // the dead get up at their most hit points, "gets back up", then animated
    {
        b.rec[0x195] = party::Dead; b.rec[0x1A4] = 0; b.rec[0x11A] = 0;
        const int n = cast(1, spells::Does::Animate, -1);   // (spell 1: the whole party, level 3)
        CHECK(n == 2 && out[0].who == 1 && out[0].what == spells::Said::GetsUp && out[1].what == spells::Said::Word);
        CHECK(b.health() == party::Animated && b.hp() == 20 && b.rec[0x11A] == 4);
        b.rec[0x195] = party::Okay; b.rec[0x11A] = 0; b.n_affects = 0;
    }
    p.m[2].rec[0x195] = party::Dead; p.m[2].rec[0x74] = 2;
    CHECK(cast(6, spells::Does::Raise, 2) == 0 && p.m[2].health() == party::Dead);
    p.m[2].rec[0x195] = party::Okay; p.m[2].rec[0x74] = 7;
    // Slow poison: only for the poisoned (1 HP at least, the poison's harm held 10 minutes)
    CHECK(cast(4, spells::Does::SlowPoison, 1) == 0);
    spells::add_affect(b, 0x37, 0, 0, false);
    b.rec[0x1A4] = 0;
    CHECK(cast(4, spells::Does::SlowPoison, 1) == 1 && b.hp() == 1);
    int i16 = spells::find_affect(b, 0x16), i0f = spells::find_affect(b, 0x0F);
    CHECK(i16 >= 0 && (b.affects[i16][1] | b.affects[i16][2] << 8) == 180 && b.affects[i16][3] == 0xFF && b.affects[i16][4] == 1);
    CHECK(i0f >= 0 && b.affects[i0f][1] == 10);
    // Neutralize: the poison and its slowing gone
    CHECK(cast(8, spells::Does::Neutralize, 1) == 1 && out[0].what == spells::Said::Unpoisoned);
    CHECK(spells::find_affect(b, 0x37) < 0 && spells::find_affect(b, 0x16) < 0 && spells::find_affect(b, 0x0F) < 0);
    CHECK(cast(8, spells::Does::Neutralize, 1) == 1 && out[0].what == spells::Said::Unaffected);
    // Haste: the caster's level of members (3; here 2 by making the caster level 2): slowed ones cured instead
    me.rec[0x109 + classes::Cleric] = 2;
    spells::add_affect(b, 0x2A, 5, 0, false);
    CHECK(cast(5, spells::Does::Haste, -1) == 2 && out[0].who == 1 && out[0].what == spells::Said::Cured &&
          out[1].who == 0 && out[1].what == spells::Said::Word);
    CHECK(spells::find_affect(me, 0x27) >= 0 && spells::find_affect(b, 0x27) < 0 && spells::find_affect(b, 0x2A) < 0 &&
          spells::find_affect(p.m[2], 0x27) < 0);
    me.rec[0x109 + classes::Cleric] = 3;
    // Cure disease: weakness and what goes with it
    spells::add_affect(b, 0x2B, 0, 0, false);
    spells::add_affect(b, 0x2C, 0, 0, false);
    spells::add_affect(b, 0x1F, 0, 0, false);
    CHECK(cast(7, spells::Does::CureDisease, 1) == 1 && out[0].what == spells::Said::Cured);
    CHECK(spells::find_affect(b, 0x2B) < 0 && spells::find_affect(b, 0x2C) < 0 && spells::find_affect(b, 0x1F) < 0);
    // Remove curse: the curse, else a cursed item comes off
    spells::add_affect(b, 0x24, 0, 0, false);
    CHECK(cast(9, spells::Does::RemoveCurse, 1) == 2 && out[1].what == spells::Said::Uncursed);
    b.n_items = 1; b.items[0][0x36] = 1; b.items[0][0x34] = 1;
    CHECK(cast(9, spells::Does::RemoveCurse, 1) == 1 && out[0].what == spells::Said::ItemUncursed && b.items[0][0x34] == 0);
    // Mirror images: 1d4 in the data's top half; prayer: the side and level
    CHECK(cast(10, spells::Does::Mirror, 2) == 1 && out[0].who == 0);
    const int im = spells::find_affect(me, 0x1C);
    CHECK(im >= 0 && (me.affects[im][3] & 15) == 3 && (me.affects[im][3] >> 4) >= 1 && (me.affects[im][3] >> 4) <= 4 &&
          me.affects[im][1] == 5);
    CHECK(cast(11, spells::Does::Prayer, -1) == 3 && p.m[2].affects[spells::find_affect(p.m[2], 0x31)][3] == 3);
    // Not in the engine yet: nothing
    const int before = me.n_affects;
    CHECK(cast(1, spells::Does::NotYet, -1) == 0 && me.n_affects == before);
    // Who can cast
    CHECK(spells::can_cast(me));
    me.rec[0x196] = 0;
    CHECK(!spells::can_cast(me));
    me.rec[0x196] = 1;

    // Fix: wounds (spell 2, level 1: 1d8) held by the cleric and her two
    // first-level slots; 4 hours + 2 x 15 minutes; the healing shared out
    for (int i = 0; i < 3; ++i) { p.m[i].rec[0x195] = party::Okay; p.m[i].rec[0x1A4] = 20; }
    const spells::CampSpell camp[2] = {{2, spells::Does::Heal, 1, 8, 0, 0}, {1, spells::Does::Affect, 0, 0, 0, 0}};
    CHECK(spells::hp_lost(p) == 0 && spells::fix_plan(p, t, camp, 2, d).minutes == 0);
    for (int k = 0; k < 84; ++k) me.rec[0x1E + k] = 0;
    me.rec[0x1E] = 2;                  // one held
    me.rec[0x1F] = 2 | 0x80;           // one being memorized (doesn't count)
    me.rec[0x12D] = 2;                 // two first-level cleric spells a day
    p.m[1].rec[0x1A4] = 2;             // 18 lost
    p.m[2].rec[0x1A4] = 10;            // 10 lost
    const spells::FixPlan fp = spells::fix_plan(p, t, camp, 2, d);
    CHECK(spells::hp_lost(p) == 28 && fp.minutes == 240 + 30 && fp.heal >= 3 && fp.heal <= 24);
    // Less lost than the healers can heal (27 a first-level healer): a shorter rest
    p.m[1].rec[0x1A4] = 10; p.m[2].rec[0x1A4] = 20;
    CHECK(spells::fix_plan(p, t, camp, 2, d).minutes == 270 / 2);
    // Shared in party order: 10 to the first who needs it, then the rest
    p.m[1].rec[0x1A4] = 2; p.m[2].rec[0x1A4] = 10;
    CHECK(spells::fix_heal(p, 21) == 0 && p.m[1].hp() == 20 && p.m[2].hp() == 13);
    CHECK(spells::fix_heal(p, 50) == 43 && p.m[2].hp() == 20);

    // Enlarge (spell 4's row here: one member, effect 0x16): a level 3
    // caster gives 18/51 - more than Str 10, so "is stronger" and the
    // effect; the stats then read 18/51. Reduce takes it away (unless saved)
    party::Character& e = p.m[1];
    e.n_affects = 0;
    e.rec[0x10] = e.rec[0x11] = 10; e.rec[0x1C] = e.rec[0x1D] = 0;
    e.rec[0x195] = party::Okay; e.rec[0x196] = 1;
    CHECK(spells::enlarge_data(3) == 52 && spells::enlarge_data(7) == 119 && spells::enlarge_data(12) == 1);
    CHECK(cast(4, spells::Does::Enlarge, 1) == 1 && out[0].what == spells::Said::Word && e.n_affects == 1 &&
          e.affects[0][3] == 52);
    rules::ItemFacts rf{};
    rf.enlarge_fx = 0x16;
    rules::stats(e, rf);
    CHECK(e.stat(0) == 18 && e.str00() == 51 && e.rec[0x10] == 10);
    CHECK(cast(4, spells::Does::Enlarge, 1) == 1 && out[0].what == spells::Said::Unaffected);   // no more than now
    f.enlarge = 0x16;
    e.rec[0xE3] = 30;                                 // no save but a 20
    const int red = cast(4, spells::Does::Reduce, 1);
    CHECK(red == 0 || (red == 1 && out[0].what == spells::Said::Word && e.n_affects == 0));
    // Friends: the caster's Charisma + 2d4 for the effect's time
    me.n_affects = 0;
    me.rec[0x1A] = me.rec[0x1B] = 12;
    CHECK(cast(4, spells::Does::Friends, -1) == 1 && out[0].who == 0 && me.n_affects == 1);
    rules::ItemFacts ff{};
    ff.friends_fx = 0x16;
    rules::stats(me, ff);
    CHECK(me.stat(5) >= 14 && me.stat(5) <= 20 && me.rec[0x1A] == 12);
    // Strength on a fighter: d8 on Str 10 (no word)
    e.n_affects = 0;
    e.rec[0x10] = e.rec[0x11] = 10;
    CHECK(cast(4, spells::Does::Strength, 1) == 0 && e.n_affects == 1 && e.affects[0][3] >= 101 &&
          e.affects[0][3] <= 108);
    rules::ItemFacts sf{};
    sf.strength_fx = 0x16;
    rules::stats(e, sf);
    CHECK(e.stat(0) == 10 + e.affects[0][3] - 100);
    // A girdle (readied, effect 0x80 + 5, strength 19) and a cursed stone (0x80 + 13: Str 3)
    e.n_affects = 0;
    e.n_items = 1;
    memset(e.items[0], 0, sizeof e.items[0]);
    e.items[0][0x34] = 1; e.items[0][0x3E] = 0x85; e.items[0][0x3D] = 1;
    rules::stats(e, sf);
    CHECK(e.stat(0) == 19);
    e.items[0][0x3E] = 0x8D;
    rules::stats(e, sf);
    CHECK(e.stat(0) == 3 && e.str00() == 0);
    e.n_items = 0;
    rules::stats(e, sf);
    CHECK(e.stat(0) == 10);
    // The giant strength potion (the caster): Str 21 when more than their own - "is stronger"
    f.giant = 0x52;
    f.timed[0] = spells::Facts::Timed{4, 1, 4, 4, 10};
    me.n_affects = 0;
    me.rec[0x10] = me.rec[0x11] = 12;
    CHECK(cast(4, spells::Does::GiantStrength, -1) == 1 && out[0].who == 0 && out[0].what == spells::Said::Word &&
          me.n_affects == 1 && me.affects[0][0] == 0x52 && me.affects[0][3] == 121 && me.affects[0][1] >= 50 &&
          me.affects[0][1] <= 80);
    rules::ItemFacts gf{};
    gf.giant_fx = 0x52;
    rules::stats(me, gf);
    CHECK(me.stat(0) == 21);
    me.n_affects = 0;
    me.rec[0x10] = me.rec[0x11] = 22;                // stronger already: the effect, nothing said, no change
    CHECK(cast(4, spells::Does::GiantStrength, -1) == 0 && me.n_affects == 1 && me.affects[0][3] == 122);
    rules::stats(me, gf);
    CHECK(me.stat(0) == 22);
    me.rec[0x10] = me.rec[0x11] = 10;
    me.n_affects = 0;
    f.timed[0] = spells::Facts::Timed{};
    // Fire Shield: hot - the shield and the zap, "is protected"; cold - nothing said
    f.hot = 0x32; f.cold = 0x36; f.zap = 0x0F;
    const spells::CampSpell fsh{10, spells::Does::FireShield, 0, 0, 0, 0x99};
    CHECK(spells::cast(p, 0, -1, fsh, t, cf, f, d, out, 16, 0, 1) == 1 && out[0].what == spells::Said::Word &&
          me.n_affects == 2 && me.affects[0][0] == 0x32 && me.affects[1][0] == 0x0F && me.affects[0][1] == 2 + 3);
    me.n_affects = 0;
    CHECK(spells::cast(p, 0, -1, fsh, t, cf, f, d, out, 16, 0, 2) == 0 && me.n_affects == 2 && me.affects[0][0] == 0x36);
    me.n_affects = 0;
    // Rolled times: the listed spells; the rest the table's
    f.timed[1] = spells::Facts::Timed{5, 5, 4, 0, 1};
    f.timed[2] = spells::Facts::Timed{6, 0, 0, 1440, 1};
    for (int i = 0; i < 20; ++i) {
        const int r = spells::lasts_rolled(t, 5, 3, f, d);
        CHECK(r >= 5 && r <= 20);
    }
    CHECK(spells::lasts_rolled(t, 6, 3, f, d) == 1440 && spells::lasts_rolled(t, 4, 3, f, d) == 180);
}

// Combat: a made-up open field, made-up placement tables (the games'
// layout), fighters with made-up records
static void test_combat()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;             // floor: cost 1, eye 1
    t.ground[0x01][0] = 0xFF; t.ground[0x01][1] = 1; t.ground[0x01][2] = 2;   // wall
    t.ground[0x1F][0] = 1; t.ground[0x1F][1] = 1;             // a body
    const uint8_t facing[4] = {7, 2, 3, 6};
    memcpy(t.facing, facing, 4);
    for (int f = 0; f < 4; ++f)
        for (int k = 0; k < 4; ++k) {
            t.formation[f][k] = static_cast<uint8_t>(f * 2);
            t.fallback[f][k] = static_cast<uint8_t>(((f + 2) & 3) * 2);
        }
    for (int i = 0; i < 8; ++i) { t.start_x[i] = 5; t.start_y[i] = 2; }
    for (int sh = 0; sh < 5; ++sh)
        for (int r = 0; r < 6; ++r) { t.shapes[sh][r][0] = 0; t.shapes[sh][r][1] = 10; }
    static combat::Battle b;
    fresh_battle(b);
    for (int y = 0; y < combat::kH; ++y)
        for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
    static uint8_t rec[8][party::kRecordSize];
    memset(rec, 0, sizeof rec);
    for (int i = 0; i < 7; ++i) {
        uint8_t* r = rec[i];
        r[0x196] = 1; r[0x197] = i >= 3; r[0xDE] = 1;
        r[0x78] = r[0x1A4] = 20;
        r[0x1A5] = 12;                                       // movement
        r[0x11C] = 2;                                        // an attack a round
        r[0x199] = 100;                                      // hits all but a 1
        r[0x19A] = 50; r[0x19B] = 48;                        // AC 10
        r[0x19E] = 1; r[0x1A0] = 6;                          // 1d6
        r[0x17] = 10;
        b.f[i].rec = r;
        b.f[i].member = i < 3 ? i : -1;
        b.f[i].monster = i < 3 ? -1 : i - 3;
    }
    b.n = 7;
    b.party_size = 3;
    combat::place(b, t, 2, 2, nullptr, nullptr);
    int on = 0, cells = 0;
    double px = 0, mx = 0;
    for (int i = 0; i < b.n; ++i)
        if (b.f[i].size) {
            ++on;
            (i < 3 ? px : mx) += b.f[i].x;
        }
    for (int y = 0; y < combat::kH; ++y)
        for (int x = 0; x < combat::kW; ++x)
            if (b.who[y][x]) ++cells;
    CHECK(on == 7 && cells == 7);
    CHECK(mx / 4 > px / 3);                                  // the enemies stand east of the party
    CHECK(b.f[0].facing == 2 && b.f[3].facing == 6);
    // Moving: 2 a straight step, 3 a diagonal one; others and edges block
    b.f[0].x = 10; b.f[0].y = 10; b.f[1].x = 11; b.f[1].y = 10;
    b.f[2].x = 0; b.f[2].y = 0;
    for (int i = 3; i < 7; ++i) { b.f[i].x = 20 + i; b.f[i].y = 10; }
    combat::occupancy(b);
    bool edge;
    int blocker;
    CHECK(combat::step_cost(b, t, 0, 0, &edge, &blocker) == 2 && combat::step_cost(b, t, 0, 1, &edge, &blocker) == 3);
    CHECK(combat::step_cost(b, t, 0, 2, &edge, &blocker) == 0xFF && blocker == 1);
    CHECK(combat::step_cost(b, t, 2, 7, &edge, &blocker) == 0xFF && edge);
    // Range and sight: 3 squares east = 3; a wall between hides
    int sq;
    CHECK(combat::path(b, t, 0, 13, 10, false, &sq) && sq == 6);
    CHECK(combat::path(b, t, 0, 12, 12, false, &sq) && sq == 6);          // 2 diagonal steps = 3 squares
    b.ground[10][12] = 0x01;
    CHECK(!combat::path(b, t, 0, 14, 10, false, &sq) && combat::path(b, t, 0, 14, 10, true, &sq));
    b.ground[10][12] = 0x37;
    CHECK(combat::direction(10, 10, 14, 10) == 2 && combat::direction(10, 10, 12, 8) == 1 &&
          combat::direction(10, 10, 10, 6) == 0 && combat::direction(10, 10, 11, 14) == 4);
    // Damage: 0 unconscious, below dying (bleeding), -10 dead
    CHECK(combat::damage(b, 4, 20) && b.f[4].status() == party::Unconscious && !b.f[4].up());
    CHECK(combat::damage(b, 5, 23) && b.f[5].status() == party::Dying && b.f[5].bleeding == 3);
    CHECK(combat::damage(b, 6, 30) && b.f[6].status() == party::Dead);
    CHECK(!combat::damage(b, 3, 5) && b.f[3].hp() == 15);
    // A party member down leaves a body
    CHECK(combat::damage(b, 2, 25) && b.ground[0][0] == 0x1F && b.f[2].size == 0);
    {
        // The games' own bodies (v0.273.1, Tom: Treasures' bodies drawn as a corner wall):
        // Darkness-type - 0x1F, a stoned one's 0x1E, a gone one's none, the overlay grounds
        // drawn over what they lie on; Secret's 0x1E / 0x1C (at the placing too)
        const combat::Facts* was = b.fx;
        combat::Facts dk{};
        dk.stone_body = 0x1E;
        dk.gone_no_body = true;
        dk.overlays = 0x3E;
        b.fx = &dk;
        CHECK(combat::is_body(b, 0x1F) && combat::is_body(b, 0x1E) && !combat::is_body(b, 0x1D) && !combat::is_body(b, 0));
        CHECK(combat::ground_drawn(b, 0, 0) == b.f[2].ground && b.f[2].ground != 0x1F);
        const uint8_t h = b.f[2].rec[0x195];
        b.f[2].rec[0x195] = party::Stoned;
        CHECK(combat::body_ground(b, b.f[2], false) == 0x1E && combat::body_ground(b, b.f[2], true) == 0x1F);
        b.f[2].rec[0x195] = party::Gone;
        CHECK(combat::body_ground(b, b.f[2], false) == 0);
        combat::Facts se{};
        se.body_ground = 0x1E;
        se.stone_body = 0x1C;
        se.stone_at_place = true;
        b.fx = &se;
        CHECK(combat::body_ground(b, b.f[2], true) == 0x1E && !combat::is_body(b, 0x1F) && combat::ground_drawn(b, 0, 0) == 0x1F);
        b.f[2].rec[0x195] = party::Stoned;
        CHECK(combat::body_ground(b, b.f[2], true) == 0x1C);
        b.f[2].rec[0x195] = h;
        b.fx = was;
    }
    // Bleeding: past 9 they're dead; the fight goes on while both sides stand
    b.f[2].bleeding = 9;
    CHECK(!combat::end_round(b) && b.f[2].status() == party::Dead && b.f[5].status() == party::Dying);
    CHECK(combat::anyone_dying(b) == false && combat::bandage(b) == -1);
    // Initiative: everyone standing acts; the next is the highest delay
    create::Dice d(3);
    combat::start_round(b, d);
    CHECK(b.f[0].delay >= 1 && b.f[0].moves == 24 && b.f[0].attacks[0] == 1 && b.f[4].delay == 0);
    const int first = combat::next(b, d);
    CHECK(first >= 0 && b.f[first].up());
    for (int i = 0; i < b.n; ++i)
        if (b.f[i].up()) CHECK(b.f[i].delay <= b.f[first].delay);
    // The monster's turn: next to member 1? No - it steps west toward them
    combat::Plan pl = combat::think(b, t, 3, d);
    CHECK(pl.act == combat::Act::Step && (pl.dir == 6 || pl.dir == 5 || pl.dir == 7));
    // Adjacent: it attacks
    b.f[3].x = 12; b.f[3].y = 10;
    combat::occupancy(b);
    pl = combat::think(b, t, 3, d);
    CHECK(pl.act == combat::Act::Attack && pl.target == 1);
    b.f[3].attacks[0] = 1;
    const combat::Attack at = combat::attack(b, 3, 1, nullptr, d);
    CHECK(at.n == 1 && b.f[3].attacks[0] == 0 && b.no_action == b.round + 15);
    if (at.any) CHECK(b.f[1].hp() < 20);
    // Attacks a round: 3 half attacks = 1, 2, 1, 2
    CHECK(combat::attacks_this_round(3, 0) == 1 && combat::attacks_this_round(3, 1) == 2 &&
          combat::attacks_this_round(2, 1) == 1);
    CHECK(combat::dex_reaction(17) == 2 && combat::dex_reaction(4) == -2 && combat::dex_reaction(10) == 0);
    // The end: the beaten monsters' experience (per HP x rolled HP + base) and coins
    rec[4][0x13E] = 5; rec[4][0x12C] = 10; rec[4][0x13C] = 20;   // 70
    rec[5][0xFB + 3 * 2] = 30;                                    // 30 gold
    const combat::Outcome o = combat::finish(b, nullptr);
    CHECK(o.result == combat::Won && o.exp == 70 && o.money[3] == 30);
    const int m[7] = {0, 0, 0, 400, 0, 1, 0};
    CHECK(combat::money_exp(m) == 400 + 250);
    const int m2[7] = {199, 19, 1, 0, 1, 0, 0};                   // each kind rounded down on its own: 0 + 0 + 0 + 5
    CHECK(combat::money_exp(m2) == 5);
    // Shared by those still in the fight (member 2 is dead: not counted, gets
    // none - the original's calc_battle_exp with sub_2D556's count of those
    // out of the fight or animated); a fighter with Str 16 gets 10% more
    rec[0][0x75] = 2; rec[0][0x11] = 16;
    const uint8_t dead_xp = rec[2][0x127];
    CHECK(combat::award(b, 1000) == 500);
    CHECK(rec[0][0x127] == (550 & 0xFF) && rec[0][0x128] == (550 >> 8) && rec[1][0x127] == (500 & 0xFF) &&
          rec[1][0x128] == (500 >> 8) && rec[2][0x127] == dead_xp);
    // Darkness: platinum worth 2 (its money platinum, gems, jewellery); a
    // share worked out but not given (its script place 0x1F)
    const int m3[7] = {0, 0, 0, 0, 10, 1, 1};
    CHECK(combat::money_exp(m3, 2) == 20 + 250 + 2200);
    CHECK(combat::award(b, 1000, false) == 500);
    CHECK(rec[0][0x127] == (550 & 0xFF) && rec[1][0x127] == (500 & 0xFF));
    // ---- Spells in fights (made-up spell lines in the games' layout)
    static uint8_t sds[0x100];
    memset(sds, 0, sizeof sds);
    auto sp = [&](int s2, int cls, int lv, int lasts, int aim, int on_save, int affect) {
        uint8_t* e = sds + s2 * 16;
        e[0] = static_cast<uint8_t>(cls); e[1] = static_cast<uint8_t>(lv); e[4] = static_cast<uint8_t>(lasts);
        e[6] = static_cast<uint8_t>(aim); e[8] = static_cast<uint8_t>(on_save); e[9] = 4;
        e[10] = static_cast<uint8_t>(affect); e[11] = 2;
    };
    sp(1, 2, 1, 0, 0x04, 0, 0);          // missiles: one target, no save
    sp(2, 2, 1, 5, 0x09, 0, 0x35);       // sleep: an area, the sleep effect
    sp(3, 0, 1, 0, 0x04, 0, 0);          // wounds cured
    sp(4, 0, 1, 2, 0x0A, 0, 0x01);       // a blessing for 2 rounds
    sp(5, 0, 1, 0, 0x04, 0, 0x77);       // Protection from Fire (Darkness's): the rangers' effect
    classes::Layout sl{};
    sl.lo = 0; sl.hi = 0x100; sl.spells = 0; sl.spell_count = 6;
    static classes::Tables st;
    CHECK(st.set(sl, sds, sizeof sds));
    static combat::Facts fx = {{0x33, 0x34, 0x35, 0x1F}, 0x01, 0x02, 0x31, 0x27, 0x2A, 0x19, 0x08, 0x09, 0x1C};
    static uint8_t mrec[4][party::kRecordSize];
    static uint8_t maff[4][8][party::kAffectSize];
    static int mnaff[4];
    memset(mrec, 0, sizeof mrec);
    memset(maff, 0, sizeof maff);
    static combat::Battle sb;
    fresh_battle(sb);
    sb.fx = &fx;
    for (int y = 0; y < combat::kH; ++y)
        for (int x = 0; x < combat::kW; ++x) sb.ground[y][x] = 0x37;
    for (int i = 0; i < 4; ++i) {
        uint8_t* r = mrec[i];
        r[0x196] = 1; r[0x197] = i >= 1; r[0xDE] = 1; r[0x78] = r[0x1A4] = 20; r[0xE5] = 1;
        r[0x1A5] = 12; r[0x11C] = 2; r[0x199] = 100; r[0x19A] = 50; r[0x19E] = 1; r[0x1A0] = 4;
        for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;              // never saves (but on a 20)
        mnaff[i] = 0;
        combat::Fighter& f = sb.f[i];
        f.rec = r; f.aff = maff[i]; f.n_aff = &mnaff[i]; f.max_aff = 8;
        f.member = i == 0 ? 0 : -1;
        f.x = 10 + i; f.y = 10; f.size = 1;
    }
    sb.n = 4;
    sb.party_size = 1;
    mrec[0][0x10E] = 3;                                              // the caster: a 3rd level magic-user
    combat::occupancy(sb);
    combat::SpellLine sline[16];
    int targets[4] = {1, 2, 3, 0};
    const combat::FightSpell mm{1, combat::SpellDoes::Damage, 0, 4, 0, 2, 8, 0};
    int n = combat::cast(sb, st, 0, 1, mm, targets, 1, d, sline, 16);
    CHECK(n == 1 && sline[0].did == combat::Did::Damage && sline[0].amount >= 4 && sline[0].amount <= 10 &&
          sb.f[1].hp() == 20 - sline[0].amount);
    // Sleep: 4d4 Hit Dice' worth (1 each here) - both fall asleep and can't act
    const combat::FightSpell sleep{2, combat::SpellDoes::Sleep, 0, 0, 0, 0, 0, 0x1234};
    n = combat::cast(sb, st, 0, 2, sleep, targets + 1, 2, d, sline, 16);
    CHECK(n == 2 && sline[0].did == combat::Did::Word && combat::helpless(sb, sb.f[2]) && combat::helpless(sb, sb.f[3]));
    combat::start_round(sb, d);
    CHECK(sb.f[2].delay == 0 && sb.f[3].delay == 0 && sb.f[0].delay > 0);
    // A helpless target: one cruel blow (to -5: dying)
    sb.f[0].attacks[0] = 1;
    const combat::Attack slay = combat::attack(sb, 0, 2, nullptr, d);
    CHECK(slay.slain && slay.down && sb.f[2].status() == party::Dying && sb.f[0].attacks[0] == 0);
    // Healing a dying fighter: unconscious with hit points
    const combat::FightSpell cure{3, combat::SpellDoes::Heal, 1, 8, 0, 0, 0, 0};
    n = combat::cast(sb, st, 0, 3, cure, targets + 1, 1, d, sline, 16);   // (fighter 2)
    (void)n;
    int two = 2;
    n = combat::cast(sb, st, 0, 3, cure, &two, 1, d, sline, 16);
    CHECK(n == 1 && sline[0].did == combat::Did::Healed && sb.f[2].status() == party::Unconscious && sb.f[2].hp() > 0);
    // Bless on the caster's side only, for 2 rounds
    const combat::FightSpell bless{4, combat::SpellDoes::Ours, 0, 0, 0, 0, 0, 0x1234};
    int all[4] = {0, 1, 2, 3};
    n = combat::cast(sb, st, 0, 4, bless, all, 4, d, sline, 16);
    CHECK(n == 1 && sline[0].who == 0 && sb.f[0].has(0x01) && !sb.f[1].has(0x01));
    combat::tick(sb);
    CHECK(sb.f[0].has(0x01));
    combat::tick(sb);
    CHECK(!sb.f[0].has(0x01));
    {
        // Protection from Fire (Darkness GAME.OVR 0x2EFEC): a ranger the row's effect for the caster's
        // level, anyone else Resist Fire's
        fx.mon.resist_fire = 0x14;
        mrec[1][0x109 + classes::Ranger] = 2;
        const combat::FightSpell pf{5, combat::SpellDoes::ProtFire, 0, 0, 0, 0, 0, 0x1234};
        int zero = 0, one = 1;
        combat::cast(sb, st, 0, 5, pf, &one, 1, d, sline, 16);
        combat::cast(sb, st, 0, 5, pf, &zero, 1, d, sline, 16);
        CHECK(sb.f[1].has(0x77) && !sb.f[1].has(0x14) && sb.f[0].has(0x14) && !sb.f[0].has(0x77));
        mrec[1][0x109 + classes::Ranger] = 0;
        fx.mon.resist_fire = 0;
    }
    // The area: fighters within 1 square of (11, 10)
    int in[8];
    CHECK(combat::in_area(sb, t, 11, 10, 1, in, 8) == 2);        // 0 and 1 (2 is down, 3 two squares off)
    // Turn undead: the weakest undead first; a positive value turns, 0 or less destroys
    mrec[1][0xE9] = 2; mrec[3][0xE9] = 1;
    mrec[3][0x196] = 1;
    memset(maff[3], 0, sizeof maff[3]); mnaff[3] = 0;
    t.turn[1 * 10 + 3] = 0xFF;                                     // type 1, a 3rd level cleric: destroyed (-1)
    t.turn[2 * 10 + 3] = 1;                                        // type 2: turned
    mrec[0][0x109] = 3;
    int turned[8];
    t.turn_known = false;                                          // (no table found: nothing turns - Secret's)
    CHECK(combat::turn_undead(sb, t, 0, d, turned, 8) == 0);
    sb.f[0].turned_undead = false;
    t.turn_known = true;
    n = combat::turn_undead(sb, t, 0, d, turned, 8);
    CHECK(n >= 1 && turned[0] == 1003 && sb.f[3].status() == party::Gone);
    if (n > 1) CHECK(turned[1] == 1 && sb.f[1].fleeing);
    // ---- A fresh line: the caster (party) at (10, 10), three enemies east
    memset(mrec, 0, sizeof mrec);
    memset(maff, 0, sizeof maff);
    for (int i = 0; i < 4; ++i) {
        uint8_t* r = mrec[i];
        r[0x196] = 1; r[0x197] = i >= 1; r[0xDE] = 1; r[0x78] = r[0x1A4] = 20; r[0xE5] = 1;
        r[0x1A5] = 12; r[0x19A] = 50;
        for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;
        mnaff[i] = 0;
        combat::Fighter& f = sb.f[i];
        f.fleeing = false;
        f.x = 10 + (i ? i + 1 : 0); f.y = 10; f.size = 1;
    }
    mrec[0][0x10E] = 5;
    combat::occupancy(sb);
    // A cone east from (10, 10) through (12, 10), 6 squares: the line takes
    // 12, 13, 14; one off the line only with a second ray (to the end a
    // square to the right: south); a wall cuts it short
    {
        int cn[8];
        CHECK(combat::cone(sb, t, 0, 12, 10, 6, 1, cn, 8) == 3);
        sb.f[3].x = 15; sb.f[3].y = 11;
        combat::occupancy(sb);
        CHECK(combat::cone(sb, t, 0, 12, 10, 6, 1, cn, 8) == 2);
        CHECK(combat::cone(sb, t, 0, 12, 10, 6, 2, cn, 8) == 3 && cn[2] == 3);
        sb.ground[10][13] = 0x01;
        CHECK(combat::cone(sb, t, 0, 12, 10, 6, 3, cn, 8) == 1 && cn[0] == 1);
        sb.ground[10][13] = 0x37;
        CHECK(combat::cone(sb, t, 0, 10, 10, 6, 3, cn, 8) == 0);          // no direction
        sb.f[3].x = 14; sb.f[3].y = 10;
        combat::occupancy(sb);
    }
    // A bolt from the first target on, away from the caster; a wall stops it
    int line[8];
    CHECK(combat::bolt_line(sb, t, 0, 12, 10, 7, line, 8) == 3 && line[0] == 1 && line[1] == 2 && line[2] == 3);
    sb.ground[10][14] = 0x01;
    sb.f[3].x = 15;
    combat::occupancy(sb);
    CHECK(combat::bolt_line(sb, t, 0, 12, 10, 7, line, 8) == 2);
    sb.ground[10][14] = 0x37;
    CHECK(combat::bolt_line(sb, t, 0, 10, 10, 7, line, 8) == 0);           // no direction
    // A bolt's damage: d6 a level (5), no save here
    sp(5, 2, 3, 0, 0x04, 0, 0);
    sp(6, 2, 2, 0, 0x04, 0, 0);
    sl.spell_count = 8;
    CHECK(st.set(sl, sds, sizeof sds));
    const combat::FightSpell bolt{5, combat::SpellDoes::Bolt, 0, 6, 0, 3, 4, 0};
    int three = 3;
    n = combat::cast(sb, st, 0, 5, bolt, &three, 1, d, sline, 16);
    CHECK(n >= 1 && sline[0].did == combat::Did::Damage && sline[0].amount >= 5 && sline[0].amount <= 30);
    mrec[3][0x1A4] = 20; mrec[3][0x195] = 0; sb.f[3].size = 1;
    combat::occupancy(sb);
    // A cloud: each in it chokes (helpless) or coughs (saved, Word2)
    const combat::FightSpell cloud{6, combat::SpellDoes::Cloud, 0, 0, 0, 0, 0, 0x1111, 0x2222};
    int two3[2] = {2, 3};
    n = combat::cast(sb, st, 0, 6, cloud, two3, 2, d, sline, 16);
    CHECK(n == 2);
    for (int k = 0; k < n; ++k) {
        const bool held = combat::helpless(sb, sb.f[sline[k].who]);
        CHECK((sline[k].did == combat::Did::Word && held) || (sline[k].did == combat::Did::Word2 && !held));
    }
    // Charm Person (spell 4's table entry: 2 rounds, no save): a person joins
    // the caster's side until it runs out; a large one is no person
    {
        fx.charm = 0x0B;
        const combat::FightSpell charm{4, combat::SpellDoes::Charm, 0, 0, 0, 0, 0, 0x3333, 0x4444};
        mrec[1][0x196] = 1; mrec[1][0x195] = 0; mrec[1][0x11A] = 0; mrec[1][0xDE] = 1; mnaff[1] = 0;
        mrec[2][0x196] = 1; mrec[2][0x195] = 0; mrec[2][0xDE] = 0x81; mnaff[2] = 0;
        int ch2[2] = {1, 2};
        n = combat::cast(sb, st, 0, 4, charm, ch2, 2, d, sline, 16);
        CHECK(n == 2 && sline[0].did == combat::Did::Word && sline[1].did == combat::Did::Word2);
        CHECK(sb.f[1].team() == 0 && sb.f[1].has(0x0B) && sb.f[2].team() == 1);
        combat::tick(sb);
        CHECK(sb.f[1].team() == 0);
        combat::tick(sb);
        CHECK(sb.f[1].team() == 1 && !sb.f[1].has(0x0B));
        mrec[2][0xDE] = 1;
        fx.charm = 0;
        // Fear (2 rounds): those failing their save flee until it's over
        fx.fear = 0x8E;
        const combat::FightSpell fear{4, combat::SpellDoes::Fear, 0, 0, 0, 0, 0, 0x5555};
        mnaff[1] = 0; sb.f[1].fleeing = false;
        int one = 1;
        n = combat::cast(sb, st, 0, 4, fear, &one, 1, d, sline, 16);
        CHECK(n == 1 && (sline[0].did == combat::Did::Word) == sb.f[1].fleeing);
        if (sb.f[1].fleeing) {
            CHECK(sb.f[1].has(0x8E));
            combat::tick(sb);
            combat::tick(sb);
            CHECK(!sb.f[1].fleeing && !sb.f[1].has(0x8E));
        }
        fx.fear = 0;
        // ---- spell_facts.md (v0.55.0)
        auto fresh = [&](int i) {
            mrec[i][0x196] = 1; mrec[i][0x195] = 0; mrec[i][0x1A4] = 20; mrec[i][0xE5] = 1; mrec[i][0x11A] = 0;
            mrec[i][0xDE] = 1; mnaff[i] = 0; sb.f[i].size = 1; sb.f[i].fleeing = false;
        };
        int one2 = 1;
        // Slay Living: slain (the skull, no words) or 2d8 + 1 when saved (saves need a 20 here)
        fresh(1);
        const combat::FightSpell slay{4, combat::SpellDoes::Slay, 2, 8, 1, 0, 8, 0x6666};
        n = combat::cast(sb, st, 0, 4, slay, &one2, 1, d, sline, 16);
        CHECK(n >= 1);
        if (sline[0].did == combat::Did::Word)
            CHECK(n == 2 && sline[1].did == combat::Did::Fallen && sb.f[1].status() == party::Dead && !sb.f[1].up());
        else
            CHECK(sline[0].did == combat::Did::Damage && sline[0].amount >= 3 && sline[0].amount <= 17);
        // Poison: poisoned and killed unless saved
        fresh(1);
        const combat::FightSpell poison{4, combat::SpellDoes::Kill, 0, 0, 0, 0, 0, 0x7777};
        n = combat::cast(sb, st, 0, 4, poison, &one2, 1, d, sline, 16);
        CHECK(n == 0 || (n == 2 && sline[0].did == combat::Did::Word && sline[1].did == combat::Did::Down &&
                         sb.f[1].status() == party::Dead));
        // Secret's (secret_facts_2.md 19): Slay Living leaves the unliving (flags 2's 8) alone
        fresh(1);
        sb.f[1].flags2 = 8;
        n = combat::cast(sb, st, 0, 4, slay, &one2, 1, d, sline, 16);
        CHECK(n == 1 && sline[0].did == combat::Did::Unaffected && sb.f[1].up());
        // The Death Spell: 2 x 4d20 points (8-160) by Hit Dice - a 1 HD one costs 2;
        // 9+ Hit Dice never; no save
        sb.f[1].flags2 = 0;
        fresh(1);
        fresh(2);
        mrec[2][0xE5] = 9;
        const combat::FightSpell death{4, combat::SpellDoes::DeathSpell, 0, 0, 0, 0, 8, 0x1212};
        int both[2] = {1, 2};
        n = combat::cast(sb, st, 0, 4, death, both, 2, d, sline, 16);
        CHECK(n == 2 && sline[0].did == combat::Did::Word && sline[0].who == 1 && sline[1].did == combat::Did::Fallen);
        CHECK(sb.f[1].status() == party::Dead && sb.f[2].up());
        // Disintegrate / Flesh to Stone: a save or dead / stoned
        fresh(1);
        const combat::FightSpell petrify{4, combat::SpellDoes::Petrify, 0, 0, 0, 0, 8, 0x1313};
        n = combat::cast(sb, st, 0, 4, petrify, &one2, 1, d, sline, 16);
        CHECK(n == 0 || (n == 2 && sline[0].did == combat::Did::Word && sb.f[1].status() == party::Stoned));
        // Stone to Flesh: the stoned back up with 1 HP
        if (n == 2) {
            const combat::FightSpell unstone{4, combat::SpellDoes::Unstone, 0, 0, 0, 0, 0, 0x1414};
            n = combat::cast(sb, st, 0, 4, unstone, &one2, 1, d, sline, 16);
            CHECK(n == 0 || (sb.f[1].status() == party::Okay && sb.f[1].hp() == 1));
        }
        // Power Word Stun: by the hit points left, its turns lost
        fresh(1);
        fx.sp.stun = static_cast<uint8_t>(spells::entry(st, 4).affect);
        const combat::FightSpell stun{4, combat::SpellDoes::Stun, 0, 0, 0, 0, 0, 0x1515};
        n = combat::cast(sb, st, 0, 4, stun, &one2, 1, d, sline, 16);
        CHECK(n == 1 && sline[0].did == combat::Did::Word);
        if (fx.sp.stun) CHECK(combat::stunned(sb, sb.f[1]));
        fx.sp.stun = 0;
        // Fumble: clumsy (its moves and attacks gone) or slowed, then clumsy again or unaffected
        fresh(1);
        fx.fumbling = 0x1B; fx.slow = 0x2A;
        sb.f[1].moves = 8; sb.f[1].attacks[0] = 1;
        const combat::FightSpell fumble{4, combat::SpellDoes::Fumble, 0, 0, 0, 0, 0, 0x8888, 0x9999};
        n = combat::cast(sb, st, 0, 4, fumble, &one2, 1, d, sline, 16);
        CHECK(n == 2 && (sline[0].did == combat::Did::Word || sline[0].did == combat::Did::Word2));
        CHECK(sb.f[1].has(0x1B) || sb.f[1].has(0x2A));
        if (sb.f[1].has(0x1B)) CHECK(combat::turn_effects(sb, 1) == combat::TurnFx::Fumbling && sb.f[1].moves == 0);
        // Entangle: nothing indoors; outdoors no moving (24 rounds)
        fresh(1);
        fx.entangle = 0x88;
        const combat::FightSpell ent{4, combat::SpellDoes::Entangle, 0, 0, 0, 0, 0, 0xAAAA};
        sb.indoors = true;
        CHECK(combat::cast(sb, st, 0, 4, ent, &one2, 1, d, sline, 16) == 0 && !sb.f[1].has(0x88));
        sb.indoors = false;
        n = combat::cast(sb, st, 0, 4, ent, &one2, 1, d, sline, 16);
        CHECK(n == 1 && (sline[0].did == combat::Did::Word) == sb.f[1].has(0x88));
        if (sb.f[1].has(0x88)) {
            combat::start_round(sb, d);
            CHECK(sb.f[1].moves == 0);
        }
        sb.indoors = true;
        // Sticks to Snakes: 6 Hit Dice smash them; else the turn goes while the snakes outnumber its attacks
        fresh(1);
        fx.sticks = 0x03;
        const combat::FightSpell sticks{4, combat::SpellDoes::Snakes, 0, 0, 0, 0, 0, 0xBBBB, 0xCCCC};
        mrec[1][0xE5] = 6;
        n = combat::cast(sb, st, 0, 4, sticks, &one2, 1, d, sline, 16);
        CHECK(n == 1 && sline[0].did == combat::Did::Word2 && !sb.f[1].has(0x03));
        mrec[1][0xE5] = 2;
        mrec[0][0x10E] = 5;
        n = combat::cast(sb, st, 0, 4, sticks, &one2, 1, d, sline, 16, 5);
        CHECK(n == 1 && sline[0].did == combat::Did::Word && sb.f[1].has(0x03));
        // (the original's handler: more snakes than its attacks - fewer by those; else gone; the turn lost either way)
        for (int k = 0; k < mnaff[1]; ++k)
            if (maff[1][k][0] == 0x03) maff[1][k][3] = 5;
        sb.f[1].attacks[0] = 1; sb.f[1].attacks[1] = 0;
        CHECK(combat::turn_effects(sb, 1) == combat::TurnFx::Snakes && sb.f[1].attacks[0] == 0);   // 5 > 1: 4 left
        sb.f[1].attacks[0] = 3;
        CHECK(combat::turn_effects(sb, 1) == combat::TurnFx::Snakes && sb.f[1].has(0x03));         // 4 > 3: 1 left
        sb.f[1].attacks[0] = 2;
        CHECK(combat::turn_effects(sb, 1) == combat::TurnFx::Snakes && !sb.f[1].has(0x03) &&
              sb.f[1].attacks[0] == 0);                                                          // 1 <= 2: gone, turn lost
        CHECK(combat::turn_effects(sb, 1) == combat::TurnFx::None);
        // Cast on one with as many attacks left as the snakes: none stay, its actions gone
        sb.f[1].attacks[0] = 5;
        n = combat::cast(sb, st, 0, 4, sticks, &one2, 1, d, sline, 16, 5);
        CHECK(n == 1 && sline[0].did == combat::Did::Word && !sb.f[1].has(0x03) && sb.f[1].attacks[0] == 0);
        // Silence: the silenced one and those next to it can't cast or use items this turn
        fresh(1); fresh(2);
        fx.silence = 0x15;
        mnaff[1] = 0;
        const combat::FightSpell sil{4, combat::SpellDoes::Affect, 0, 0, 0, 0, 0, 0xDDDD};
        (void)sil;
        uint8_t* a = maff[1][mnaff[1]++];
        memset(a, 0, party::kAffectSize);
        a[0] = 0x15; a[1] = 5;
        sb.f[1].can_use = sb.f[2].can_use = true;
        sb.f[2].x = sb.f[1].x + 1; sb.f[2].y = sb.f[1].y;
        CHECK(combat::turn_effects(sb, 2) == combat::TurnFx::Silenced && !sb.f[2].can_cast);
        sb.f[2].x = sb.f[1].x + 3;
        sb.f[2].can_use = true; sb.f[2].can_cast = true;
        CHECK(combat::turn_effects(sb, 2) == combat::TurnFx::None && sb.f[2].can_cast);
        combat::occupancy(sb);
        fx.fumbling = fx.entangle = fx.sticks = fx.silence = 0;
        fresh(1); fresh(2);
    }
    // The computer's spells: missiles (priority 7, reach 6, row byte 14 the
    // enemy - round 20: the originals' judge asks that byte) at the party member in reach
    sds[1 * 16 + 13] = 7; sds[1 * 16 + 2] = 6; sds[1 * 16 + 14] = 1;
    CHECK(st.set(sl, sds, sizeof sds));
    mrec[1][0x1E] = 1; mrec[1][0x10E] = 3;
    const combat::FightSpell table[2] = {mm, cure};
    int chosen[8], n_chosen = 0;
    CHECK(combat::choose_spell(sb, t, st, 1, table, 2, d, chosen, &n_chosen) == 1 && n_chosen == 1 && chosen[0] == 0);
    // Only a cure memorised and not hurt: nothing
    mrec[1][0x1E] = 3;
    CHECK(combat::choose_spell(sb, t, st, 1, table, 2, d, chosen, &n_chosen) == 0);
    // Morale: a monster (control 0x8A: 20%) badly hurt while its side is beaten flees,
    // unless the party is faster - then a clever one gives up
    mrec[2][0xF7] = 0x8A;
    sb.enemy_health = 10;
    sb.morale_base = 0;
    CHECK(combat::morale(sb, t, 2) == combat::Morale::Fight);
    mrec[2][0x1A4] = 5;
    CHECK(combat::morale(sb, t, 2) == combat::Morale::Flee);
    mrec[0][0x1A5] = 15; mrec[2][0x13] = 10;
    CHECK(combat::morale(sb, t, 2) == combat::Morale::Surrender);
    mrec[2][0x13] = 3;
    CHECK(combat::morale(sb, t, 2) == combat::Morale::Fight);
    mrec[2][0xF7] = 0x0A;                                                // party-controlled: never
    CHECK(combat::morale(sb, t, 2) == combat::Morale::Fight);
    // The computer's magic items: a readied wand of the missiles
    static items::Names inames;
    std::vector<uint8_t> itypes(2 + items::kTypes * 16, 0);
    dax::MemorySource isrc(itypes.data(), static_cast<uint32_t>(itypes.size()));
    CHECK(inames.read_types(isrc));
    static uint8_t mitems[3][items::kRecordSize];
    memset(mitems, 0, sizeof mitems);
    mitems[1][0x34] = 1; mitems[1][0x3C] = 5; mitems[1][0x3D] = 1;
    sb.f[1].items = mitems;
    sb.f[1].n_items = 2;
    CHECK(combat::choose_item(sb, t, st, 1, inames, table, 2, d, chosen, &n_chosen) == 1 && n_chosen == 1 &&
          chosen[0] == 0);
    mitems[1][0x34] = 0;                                                 // not readied: no
    CHECK(combat::choose_item(sb, t, st, 1, inames, table, 2, d, chosen, &n_chosen) == -1);
    // An item's spell at the item's level: 6 (a monster spell: the user's)
    CHECK(combat::power_of(mrec[1], st, 1, true) == 6 && combat::power_of(mrec[1], st, 1, false) == 3);
    // Missiles: a bow (type 41: range 10, arrows) with its arrows (73) readied;
    // a thrown axe (type 2: range 4, flag 0x10); a sling (type 47: range 8)
    itypes[2 + 41 * 16 + 12] = 10; itypes[2 + 41 * 16 + 14] = 0x0B;
    itypes[2 + 2 * 16 + 12] = 4; itypes[2 + 2 * 16 + 14] = 0x14;
    itypes[2 + 47 * 16 + 12] = 8; itypes[2 + 47 * 16 + 14] = 0x0A;
    itypes[2 + 73 * 16] = 10;           // (the arrows' own slot, as the games' tables: not the weapon's)
    dax::MemorySource isrc2(itypes.data(), static_cast<uint32_t>(itypes.size()));
    CHECK(inames.read_types(isrc2));
    sb.names = &inames;
    sb.arrow = 73;
    memset(mitems, 0, sizeof mitems);
    mitems[0][0x2E] = 41; mitems[0][0x34] = 1;
    mitems[1][0x2E] = 73; mitems[1][0x39] = 12;
    int ammo;
    CHECK(combat::missile(sb, sb.f[1], &ammo) == 0);                 // the arrows not readied
    mitems[1][0x34] = 1;
    CHECK(combat::missile(sb, sb.f[1], &ammo) == 9 && ammo == 1);
    mitems[0][0x2E] = 2;
    CHECK(combat::missile(sb, sb.f[1], &ammo) == 3 && ammo == 0);   // thrown: the axe goes
    mitems[0][0x2E] = 47;
    CHECK(combat::missile(sb, sb.f[1], &ammo) == 7 && ammo == -1);  // a sling: nothing goes
    // How shots look in flight: the sling's stone (2 pictures, sound 6)
    static const uint8_t pointed[6] = {9, 21, 100, 28, 31, 73}, spinning[3] = {2, 7, 14}, flask[2] = {85, 86},
                         sling[3] = {47, 98, 101};
    memcpy(fx.shot_pointed, pointed, 6); memcpy(fx.shot_spinning, spinning, 3);
    memcpy(fx.shot_flask, flask, 2); memcpy(fx.shot_sling, sling, 3);
    combat::Flight fl = combat::shot_flight(sb, sb.f[1], -1, 2);
    CHECK(fl.pic == 8 && fl.frames == 2 && fl.slot[0] == 0 && fl.slot[1] == 1 && fl.delay == 10 && fl.sound == 6);
    // (Darkness / Treasures - their second pointed type set: a sling's shot sounds 9)
    fx.shot_pointed2 = 0x4A;
    CHECK(combat::shot_flight(sb, sb.f[1], -1, 2).sound == 9);
    fx.shot_pointed2 = 0xFF;
    // a bow's arrow: one picture by direction (east: across; west: its attack
    // picture; south-west: the slant's attack picture mirrored), the whistle
    mitems[0][0x2E] = 41;
    fl = combat::shot_flight(sb, sb.f[1], 1, 2);
    CHECK(fl.pic == 2 && fl.frames == 1 && fl.slot[0] == 0 && fl.sound == 0x0C && fl.delay == 10);
    fl = combat::shot_flight(sb, sb.f[1], 1, 6);
    CHECK(fl.pic == 2 && fl.slot[0] == 1);
    fl = combat::shot_flight(sb, sb.f[1], 1, 4);
    CHECK(fl.pic == 0 && fl.slot[0] == 1);
    fl = combat::shot_flight(sb, sb.f[1], 1, 5);
    CHECK(fl.pic == 1 && fl.slot[0] == 3);
    fl = combat::shot_flight(sb, sb.f[1], 1, 7);
    CHECK(fl.pic == 1 && fl.slot[0] == 2);
    // a thrown axe spins (4 pictures); anything else flies as a rock
    mitems[0][0x2E] = 2;
    fl = combat::shot_flight(sb, sb.f[1], 0, 3);
    CHECK(fl.pic == 3 && fl.frames == 4 && fl.slot[1] == 2 && fl.slot[2] == 3 && fl.slot[3] == 1 && fl.sound == 9 &&
          fl.delay == 50);
    mitems[0][0x2E] = 5;
    fl = combat::shot_flight(sb, sb.f[1], 0, 3);
    CHECK(fl.pic == 7 && fl.frames == 2 && fl.delay == 20 && fl.sound == 9);
    mitems[0][0x2E] = 47;
    // The path: 8-pixel cells, a step short of the target; next door: 2 drawn
    combat::FlightPath fp;
    combat::flight_begin(fp, 2, 2, 5, 3);
    int nfp = 0, lx = 0, ly = 0;
    while (combat::flight_step(fp)) { ++nfp; lx = fp.x; ly = fp.y; }
    CHECK(nfp == 8 && lx == 14 && ly == 9);
    combat::flight_begin(fp, 2, 2, 3, 3);
    nfp = 0;
    while (combat::flight_step(fp)) ++nfp;
    CHECK(nfp == 2 && fp.x == 8 && fp.y == 8);
    combat::flight_begin(fp, 2, 2, 2, 2);
    CHECK(!combat::flight_step(fp));
    // The computer's weapon: a bow (2 hands, 1d6, 2 attacks) with readied
    // arrows rates 8, a long sword (1 hand, 1d8) 11 - the bow while no enemy
    // is next to them (over half the sword), the sword when one is
    {
        static uint8_t keep_items[3][items::kRecordSize], keep_rec[2][party::kRecordSize];
        memcpy(keep_items, mitems, sizeof mitems);
        memcpy(keep_rec, mrec, sizeof keep_rec);
        const int keep_n = sb.f[1].n_items, keep_x0 = sb.f[0].x, keep_x1 = sb.f[1].x, keep_y0 = sb.f[0].y,
                  keep_y1 = sb.f[1].y;
        auto ty = [&](int t, int slot, int hands, int dice, int sides, int attacks, int range, int flags) {
            uint8_t* q = &itypes[2 + t * 16];
            q[0] = (uint8_t)slot; q[1] = (uint8_t)hands; q[5] = (uint8_t)attacks; q[9] = (uint8_t)dice;
            q[10] = (uint8_t)sides; q[12] = (uint8_t)range; q[13] = 0xFF; q[14] = (uint8_t)flags;
        };
        ty(41, 0, 2, 1, 6, 2, 10, 0x0B);
        ty(36, 0, 1, 1, 8, 1, 0, 0x04);
        ty(73, 9, 0, 0, 0, 0, 0, 0);
        dax::MemorySource isrc3(itypes.data(), static_cast<uint32_t>(itypes.size()));
        CHECK(inames.read_types(isrc3));
        memset(mitems, 0, sizeof mitems);
        mitems[0][0x2E] = 41; mitems[0][0x34] = 1;
        mitems[1][0x2E] = 73; mitems[1][0x34] = 1; mitems[1][0x39] = 10;
        mitems[2][0x2E] = 36;
        sb.f[1].items = mitems;
        sb.f[1].n_items = 3;
        mrec[1][0x12B] = 0xFF; mrec[1][0x11E] = 1; mrec[1][0x120] = 2; mrec[1][0x185] = 2;
        mrec[1][0x195] = 0; mrec[1][0x196] = 1; mrec[0][0x196] = 1;
        CHECK(combat::weapon_rating(inames, mitems[0], 0) == 8 && combat::weapon_rating(inames, mitems[2], 0) == 11);
        sb.f[0].x = 10; sb.f[1].x = 12; sb.f[0].y = sb.f[1].y = 10;
        combat::occupancy(sb);
        CHECK(combat::choose_weapon(sb, 1) == combat::kKeep && !combat::missile_in_melee(sb, 1));
        sb.f[0].x = 11;
        combat::occupancy(sb);
        CHECK(combat::missile_in_melee(sb, 1) && combat::choose_weapon(sb, 1) == 2);
        mitems[0][0x36] = 1;                                             // a cursed bow stays
        CHECK(combat::choose_weapon(sb, 1) == combat::kKeep);
        mitems[0][0x36] = 0;
        sb.f[0].x = 10;
        combat::occupancy(sb);
        mitems[1][0x34] = 0;                                             // no arrows readied: the sword
        CHECK(combat::choose_weapon(sb, 1) == 2);
        mitems[0][0x34] = 0; mitems[2][0x34] = 1;                        // holding it: as it is
        CHECK(combat::choose_weapon(sb, 1) == combat::kKeep);
        mitems[1][0x34] = 1;                                             // arrows again: the bow
        CHECK(combat::choose_weapon(sb, 1) == 0);
        // Quick Actions' weapon (combat::quick_weapon, Tom 2026-11-25): the
        // most damage expected a round. Darts (thrown, 3 a round - half 6)
        // with an 18/00 Strength's +6 beat the bow (2 a round, 1d6); without
        // the Strength the bow; a flask of oil (thrown 2d6, 1 a round) only
        // with Items ticked, and never with Missile alone
        {
            ty(41, 0, 2, 1, 6, 4, 10, 0x0B);                            // (a bow: 4 half-attacks - 2 shots a round, every game's)
            ty(5, 0, 1, 1, 3, 6, 6, 0x10);
            ty(42, 0, 1, 2, 6, 2, 6, 0x10);
            ty(43, 0, 1, 0, 0, 2, 4, 0x1A);                             // (holy water: no dice of its own)
            dax::MemorySource isrc4(itypes.data(), static_cast<uint32_t>(itypes.size()));
            CHECK(inames.read_types(isrc4));
            inames.set_oil(42);
            static uint8_t qitems[5][items::kRecordSize];
            memcpy(qitems, mitems, sizeof mitems);
            qitems[0][0x34] = 1; qitems[1][0x34] = 1; qitems[2][0x34] = 0;   // the bow and arrows held, the sword not
            qitems[3][0x2E] = 5; qitems[3][0x39] = 10;                  // 10 darts
            qitems[4][0x2E] = 42; qitems[4][0x39] = 2;                  // 2 flasks of oil
            sb.f[1].items = qitems;
            sb.f[1].n_items = 5;
            static int str_bonus, bow_bonus;
            str_bonus = 6;
            bow_bonus = 0;
            sb.quick_fig = [](void*, int, int k, combat::Battle::QuickFig& q) {
                q = {};
                q.half = 2;
                if (k == 0) { q.dice = 1; q.sides = 6; q.bonus = bow_bonus; }
                if (k == 2) { q.dice = 1; q.sides = 8; q.bonus = str_bonus; }
                if (k == 3) { q.dice = 1; q.sides = 3; q.bonus = str_bonus; }
                if (k == 4) { q.dice = 2; q.sides = 6; }
                if (k == -1) { q.dice = 1; q.sides = 2; q.bonus = str_bonus; }
                return true;
            };
            sb.f[1].qa_own = true;
            sb.f[1].qa = quickacts::kMelee | quickacts::kMissile;
            CHECK(combat::choose_weapon(sb, 1) == 3);                   // the darts: 3 x 8 over the bow's 2 x 3.5
            str_bonus = 0;
            CHECK(combat::choose_weapon(sb, 1) == combat::kKeep);       // 3 x 2 under 2 x 3.5: the bow held stays
            str_bonus = 2;
            CHECK(combat::choose_weapon(sb, 1) == 3);                   // 3 x 4 over 2 x 3.5
            bow_bonus = 3;                                               // (a composite bow with Strength's +3: 2 x 6.5)
            CHECK(combat::choose_weapon(sb, 1) == combat::kKeep);
            // Holy water (Tom): thrown only at a foe it hurts - PoolRad's / Gateway's
            // undead (effect 0x75 - 1d6 + 1); at the rest it does nothing
            {
                static uint8_t hitems[2][items::kRecordSize];
                memset(hitems, 0, sizeof hitems);
                hitems[0][0x2E] = 43; hitems[0][0x39] = 3;
                hitems[1][0x2E] = 5; hitems[1][0x39] = 1; hitems[1][0x34] = 0;
                const auto keep_items = sb.f[1].items;
                const int keep_n = sb.f[1].n_items;
                sb.f[1].items = hitems;
                sb.f[1].n_items = 2;
                fx.gw.holy = 0x75;
                fx.gw.holy_water = 43;
                const int keep_str = str_bonus;
                str_bonus = 0;
                sb.quick_fig = [](void*, int, int k, combat::Battle::QuickFig& q) {
                    q = {};
                    if (k == 1) { q.dice = 1; q.sides = 3; }
                    return true;
                };
                sb.f[0].aff = maff[0];
                sb.f[0].n_aff = &mnaff[0];
                mnaff[0] = 0;
                CHECK(combat::choose_weapon(sb, 1) == 1);               // a goblin: the dart (holy water: just wet)
                maff[0][0][0] = 0x75;
                mnaff[0] = 1;
                CHECK(combat::choose_weapon(sb, 1) == 0);               // an undead: the holy water's 1d6 + 1
                mnaff[0] = 0;
                fx.gw.holy = 0;
                fx.gw.holy_water = 0;
                CHECK(combat::choose_weapon(sb, 1) == 1);               // (no such undead in the game: its own dice - none)
                sb.f[1].items = keep_items;
                sb.f[1].n_items = keep_n;
                str_bonus = keep_str;
                sb.quick_fig = [](void*, int, int k, combat::Battle::QuickFig& q) {
                    q = {};
                    q.half = 2;
                    if (k == 0) { q.dice = 1; q.sides = 6; q.bonus = bow_bonus; }
                    if (k == 2) { q.dice = 1; q.sides = 8; q.bonus = str_bonus; }
                    if (k == 3) { q.dice = 1; q.sides = 3; q.bonus = str_bonus; }
                    if (k == 4) { q.dice = 2; q.sides = 6; }
                    if (k == -1) { q.dice = 1; q.sides = 2; q.bonus = str_bonus; }
                    return true;
                };
            }
            qitems[0][0x34] = 0; qitems[1][0x34] = 0;                    // no bow, no arrows: darts
            CHECK(combat::choose_weapon(sb, 1) == 3);
            qitems[3][0x39] = 1;                                         // one dart left: oil? not without Items
            CHECK(combat::choose_weapon(sb, 1) == 3);
            sb.f[1].qa = quickacts::kMelee | quickacts::kMissile | quickacts::kItems;
            CHECK(combat::choose_weapon(sb, 1) == 4);                   // 2d6 once beats 1d3 once
            sb.f[1].qa = quickacts::kMelee | quickacts::kItems;         // Missile off: the oil still (an item)
            CHECK(combat::choose_weapon(sb, 1) == 4);
            sb.f[1].qa = quickacts::kMelee;                              // nothing to throw: the sword to go in with
            CHECK(combat::choose_weapon(sb, 1) == 2);
            sb.f[0].x = 11;                                              // a foe next to it: the sword's blows
            combat::occupancy(sb);
            sb.f[1].qa = quickacts::kMelee | quickacts::kMissile | quickacts::kItems;
            CHECK(combat::choose_weapon(sb, 1) == 2);
            // (a 1d6, to-hit 0, one attack: AC 21 only a 20 - 1 in 20 x 3.5; AC 10 rolls 10-20)
            CHECK(combat::expected_damage(combat::Battle::QuickFig{0, 1, 6, 0, 2}, 21, 0, 2, -1) == 17);
            CHECK(combat::expected_damage(combat::Battle::QuickFig{0, 1, 6, 0, 2}, 10, 0, 2, -1) == 192);
            CHECK(combat::expected_damage(combat::Battle::QuickFig{0, 1, 6, 0, 2}, 10, 0, 6, 1) == 192);   // (one shot left)
            sb.f[0].x = 10;
            combat::occupancy(sb);
            sb.quick_fig = nullptr;
            sb.f[1].qa_own = false;
            sb.f[1].qa = quickacts::kComputer;
            sb.f[1].items = mitems;
            sb.f[1].n_items = 3;
        }
        // Clouds: 2 x 2 from the square (a wall square stays as it is), the
        // fighters inside, gone after their rounds with the ground back
        t.ground[0x1E][0] = 1; t.ground[0x1E][1] = 1;
        sb.f[0].x = 10; sb.f[0].y = 10; sb.f[1].x = 11; sb.f[1].y = 11;
        combat::occupancy(sb);
        sb.ground[11][10] = 0x01;
        int inside[8];
        CHECK(combat::cloud_fighters(sb, 10, 10, inside, 8) == 2);
        CHECK(combat::lay_cloud(sb, t, 10, 10, 2) && sb.n_clouds == 1);
        CHECK(sb.ground[10][10] == 0x1E && sb.ground[10][11] == 0x1E && sb.ground[11][11] == 0x1E &&
              sb.ground[11][10] == 0x01);
        CHECK(combat::in_cloud(sb, 11, 10) && !combat::in_cloud(sb, 10, 11));
        // a second one over it remembers the floor, not the cloud
        CHECK(combat::lay_cloud(sb, t, 11, 10, 1) && sb.n_clouds == 2);
        CHECK(sb.clouds[1].ground[0] == 0x37);
        CHECK(combat::clouds_round(sb) == 1 && sb.n_clouds == 1);       // the second goes; the first stays cloud
        CHECK(sb.ground[10][11] == 0x1E && sb.ground[10][12] == 0x37 && sb.ground[11][12] == 0x37);
        CHECK(combat::clouds_round(sb) == 1 && sb.n_clouds == 0);
        CHECK(sb.ground[10][10] == 0x37 && sb.ground[10][11] == 0x37 && sb.ground[11][10] == 0x01);
        sb.ground[11][10] = 0x37;
        {
            // Spell Areas (2026-12-06): a 2 x 2 cloud's squares from the square aimed at - the originals'
            // east and south; Cloud Placement: away from the caster (here at 10,10, south-east of 9,9:
            // aimed at 9,9 the cloud is 9,9 10,9 9,10 10,10 either way; aimed at 12,12 from 10,10 the
            // caster is north-west - east and south too; a caster at 14,14 makes it 11-12 x 11-12)
            uint8_t xy[2 * 16];
            combat::ShapeAsk a;
            a.kind = combat::Shape::Cloud;
            const uint8_t enh_was = rules::enh(rules::kEnhCloudNear) ? rules::kEnhAll : 0;
            rules::set_enh(0);
            sb.f[0].x = 14; sb.f[0].y = 14;
            combat::occupancy(sb);
            int n2 = combat::shape_squares(sb, t, 0, a, 12, 12, xy, 16);
            CHECK(n2 == 4 && xy[0] == 12 && xy[1] == 12);
            bool far = false;
            for (int k = 0; k < n2; ++k) far = far || (xy[2 * k] == 13 && xy[2 * k + 1] == 13);
            CHECK(far);                                         // (the originals: 12-13 x 12-13)
            rules::set_enh(rules::kEnhCloudNear);
            n2 = combat::shape_squares(sb, t, 0, a, 12, 12, xy, 16);
            bool near = false, nfar = false;
            for (int k = 0; k < n2; ++k) {
                near = near || (xy[2 * k] == 11 && xy[2 * k + 1] == 11);
                nfar = nfar || (xy[2 * k] == 13 && xy[2 * k + 1] == 13);
            }
            CHECK(n2 == 4 && near && !nfar);                    // (away from the caster: 11-12 x 11-12)
            int cx = 12, cy = 12;
            combat::cloud_corner(sb, 0, &cx, &cy);
            CHECK(cx == 11 && cy == 11);
            sb.f[0].x = 12; sb.f[0].y = 16;                     // (straight south: the cloud goes north, east as ever)
            cx = 12; cy = 12;
            combat::cloud_corner(sb, 0, &cx, &cy);
            CHECK(cx == 12 && cy == 11);
            rules::set_enh(enh_was ? rules::kEnhAll : 0);
            sb.f[0].x = 10; sb.f[0].y = 10;
            combat::occupancy(sb);
            // the spiral: the centre, then N, NE, E, SE, S, SW, W, NW, then the next ring from its N
            CHECK(combat::spiral_key(0, 0) < combat::spiral_key(0, -1));
            CHECK(combat::spiral_key(0, -1) < combat::spiral_key(1, -1) && combat::spiral_key(1, -1) < combat::spiral_key(1, 0));
            CHECK(combat::spiral_key(1, 1) < combat::spiral_key(0, 1) && combat::spiral_key(-1, 0) < combat::spiral_key(-1, -1));
            CHECK(combat::spiral_key(-1, -1) < combat::spiral_key(0, -2) && combat::spiral_key(0, -2) < combat::spiral_key(1, -2));
        }
        // Cloudkill: 3 x 3 round the square; Hit Dice 4 dies, 7 is unaffected
        t.ground[0x1C][0] = 1; t.ground[0x1C][1] = 1;
        CHECK(combat::cloud_fighters(sb, 11, 11, inside, 8, true) == 2);
        CHECK(combat::lay_cloud(sb, t, 11, 11, 1, true));
        CHECK(sb.ground[10][10] == 0x1C && sb.ground[12][12] == 0x1C && combat::in_poison(sb, 11, 11) &&
              !combat::in_cloud(sb, 11, 11));
        {
            create::Dice dd(5);
            mrec[1][0xE5] = 7;
            CHECK(!combat::breathe_poison(sb, 1, dd) && sb.f[1].up());
            mrec[1][0xE5] = 4;
            CHECK(combat::breathe_poison(sb, 1, dd) && sb.f[1].status() == party::Dead);
            mrec[1][0x195] = 0; mrec[1][0x196] = 1; mrec[1][0x1A4] = 20; sb.f[1].size = 1;
        }
        CHECK(combat::clouds_round(sb) == 1 && sb.ground[10][10] == 0x37 && sb.ground[12][12] == 0x37);
        combat::occupancy(sb);
        // breathing it: a save or helpless
        {
            create::Dice dd(3);
            int word = 0, word2 = 0;
            for (int k = 0; k < 40; ++k) {
                mrec[1][0x196] = 1; mrec[1][0x195] = 0;
                if (sb.f[1].n_aff) *sb.f[1].n_aff = 0;
                const combat::Did r = combat::breathe_cloud(sb, 1, dd);
                if (r == combat::Did::Word) ++word;
                if (r == combat::Did::Word2) ++word2;
            }
            CHECK(word + word2 == 40);
        }
        memcpy(mitems, keep_items, sizeof mitems);
        memcpy(mrec, keep_rec, sizeof keep_rec);
        sb.f[1].n_items = keep_n;
        sb.f[0].x = keep_x0; sb.f[1].x = keep_x1; sb.f[0].y = keep_y0; sb.f[1].y = keep_y1;
        combat::occupancy(sb);
    }
    // The computer shoots at the party member 2 squares off (not next to it)
    sb.f[1].attacks[0] = 1;
    sb.f[1].delay = 1;
    sb.f[1].target = -1;
    mrec[1][0x195] = 0; mrec[0][0x195] = 0;
    sb.f[0].x = 10; sb.f[1].x = 12;
    combat::occupancy(sb);
    const combat::Plan shot = combat::think(sb, t, 1, d);
    CHECK(shot.act == combat::Act::Attack && shot.missile && shot.target == 0);
    // An unarmoured magic-user without a shot doesn't step forward: it guards
    {
        const uint8_t keep_t = mitems[0][0x2E], keep_mu = mrec[1][0x10E];
        mitems[0][0x2E] = 36;                                           // (a sword: no shot)
        mrec[1][0x10E] = 3;
        sb.f[1].x = 14;
        sb.f[1].moves = 12;
        combat::occupancy(sb);
        CHECK(combat::think(sb, t, 1, d).act == combat::Act::Guard);
        mrec[1][0x10E] = 0;
        CHECK(combat::think(sb, t, 1, d).act == combat::Act::Step);
        mitems[0][0x2E] = keep_t; mrec[1][0x10E] = keep_mu;
        sb.f[1].x = 12;
        combat::occupancy(sb);
    }
    // Sweeps, backstabs, free attacks: the party member at (10, 10), three
    // weak enemies (under 1 Hit Die) round them
    sb.ground[10][14] = 0x37;
    const int sx4[4] = {10, 11, 11, 10}, sy4[4] = {10, 10, 11, 11};
    for (int i = 0; i < 4; ++i) {
        mrec[i][0x195] = 0; mrec[i][0x196] = 1; mrec[i][0x1A4] = 20; mrec[i][0xE5] = 0;
        memset(maff[i], 0, sizeof maff[i]); mnaff[i] = 0;
        sb.f[i].x = sx4[i]; sb.f[i].y = sy4[i]; sb.f[i].size = 1;
        sb.f[i].received = sb.f[i].turns = 0; sb.f[i].delay = 0;
        sb.f[i].items = nullptr; sb.f[i].n_items = 0;
    }
    combat::occupancy(sb);
    int swept[8];
    sb.f[0].attacks[0] = 1;
    CHECK(combat::sweep(sb, 0, 1, swept, 8) == 0);                 // not a fighter
    mrec[0][0x10B] = 3;                                            // a 3rd level fighter
    mrec[0][0xDD] = 3;                                             // (its attack level, as the recalculation makes it)
    sb.f[0].swept = false;                                         // (no attack yet this round)
    CHECK(combat::sweep(sb, 0, 1, swept, 8) == 3 && swept[0] == 1);
    sb.f[0].attacks[0] = 1;
    combat::attack(sb, 0, 3, nullptr, d);                          // after any attack this round: no sweep
    CHECK(combat::sweep(sb, 0, 1, swept, 8) == 0);
    sb.f[0].swept = false;
    for (int i = 0; i < 4; ++i) {
        mrec[i][0x195] = 0; mrec[i][0x196] = 1; mrec[i][0x1A4] = 20;
        sb.f[i].x = sx4[i]; sb.f[i].y = sy4[i]; sb.f[i].size = 1;
        sb.f[i].received = sb.f[i].turns = 0;
    }
    combat::occupancy(sb);
    sb.f[0].attacks[0] = 3;
    CHECK(combat::sweep(sb, 0, 1, swept, 8) == 0);                 // as many attacks as the level
    sb.f[0].attacks[0] = 1;
    mrec[2][0xE5] = 2;                                             // one of them stronger
    CHECK(combat::sweep(sb, 0, 1, swept, 8) == 2);
    // A thief straight behind one that's had an attack already
    sb.f[1].facing = 2;                                            // facing east, away from the thief
    sb.f[1].received = 2;
    CHECK(!combat::can_backstab(sb, 0, 1, nullptr));
    mrec[0][0x10F] = 5;
    CHECK(combat::can_backstab(sb, 0, 1, nullptr));
    sb.f[1].facing = 6;
    CHECK(!combat::can_backstab(sb, 0, 1, nullptr));
    // The free attack: an enemy that has acted and been attacked hits only with them in its front
    sb.f[1].received = 1;
    sb.f[1].facing = 2;
    CHECK(!combat::free_attack_ok(sb, t, 1, 0));
    sb.f[1].facing = 7;                                            // north-west: the thief (west) is in front
    CHECK(combat::free_attack_ok(sb, t, 1, 0));
    sb.f[1].facing = 2;
    sb.f[1].delay = 3;                                             // not acted yet
    CHECK(combat::free_attack_ok(sb, t, 1, 0));
}

// Monster special abilities (monster_fx_facts.md), on made-up fighters
// Pool of Radiance's monster specials (poolrad_combat_facts.md 4): level
// drain, the mummy's disease and fear, paralysis, the stirge, the mantis,
// the tiger, silver and oil, the vampire's gaze and escape, lightning
// breath, the dragon's fear, its magic resistance, the rot's months
static void test_pool_monsters()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;
    static combat::Facts fx;
    fx = combat::Facts{};
    const uint8_t held[4] = {0x33, 0x34, 0x35, 0x1F};
    memcpy(fx.held, held, 4);
    fx.invisible = 0x19; fx.charm = 0x0B; fx.curse = 0x02;
    combat::MonFx& m = fx.mon;
    m.held_fast = 0x3A; m.paralyzed = 0x34; m.poisoned = 0x37; m.mr50 = 0x69;
    m.drain1 = 0x55; m.drain2 = 0x56; m.rot_touch = 0x57; m.rot_clock = 0x32; m.rot = 0x39; m.ghoul = 0x44;
    m.drider = 0x45; m.blood = 0x4C; m.sucking = 0x4B; m.bite_hold = 0x4D; m.holding = 0x4A; m.rake = 0x49;
    m.silver_only = 0x60; m.silver_half = 0x7B; m.silver_word = 0xB1; m.oil_bane = 0x7A; m.oil_flask = 0x56;
    m.charm_gaze = 0x54; m.lightning_breath = 0x58; m.gas_escape = 0x67; m.dragon_fear = 0x51;
    m.mummy_fear = 0x52; m.mr_low = 1;
    static uint8_t rec[6][party::kRecordSize];
    static uint8_t aff[6][combat::kMonsterAffects][party::kAffectSize];
    static int naff[6];
    static combat::Battle b;
    create::Dice d(23);
    // Fighters 0-2 the party, 3-5 monsters next to them; all hit but on a 1, never save but on a 20
    auto setup = [&]() {
        fresh_battle(b);
        b.fx = &fx;
        b.tables = &t;
        for (int y = 0; y < combat::kH; ++y)
            for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
        memset(rec, 0, sizeof rec);
        memset(aff, 0, sizeof aff);
        for (int i = 0; i < 6; ++i) {
            uint8_t* r = rec[i];
            r[0x196] = 1; r[0x197] = i >= 3; r[0xDE] = 1; r[0x78] = r[0x1A4] = 100; r[0xE5] = 1;
            r[0x1A5] = 12; r[0x11C] = 2; r[0x199] = 100; r[0x19A] = 50; r[0x19B] = 50;
            r[0x19E] = 1; r[0x1A0] = 1; r[0x1A2] = 9;              // 1d1 + 9 = 10
            for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;
            naff[i] = 0;
            combat::Fighter& f = b.f[i];
            f = combat::Fighter{};
            f.rec = r; f.aff = aff[i]; f.n_aff = &naff[i]; f.max_aff = combat::kMonsterAffects;
            f.member = i < 3 ? i : -1;
            f.monster = i < 3 ? -1 : i - 3;
            f.x = i < 3 ? 10 : 11; f.y = 10 + (i % 3) * 3; f.size = 1;
        }
        b.n = 6;
        b.party_size = 3;
        for (int k = 0; k < 8; ++k)
            for (int l = 2; l < 13; ++l) b.level_exp[k][l] = (k + 1) * 1000 * l;
        combat::occupancy(b);
    };
    auto give = [&](int i, uint8_t type, int data = 0xFF, int minutes = 0) {
        uint8_t* a = aff[i][naff[i]++];
        a[0] = type; a[1] = static_cast<uint8_t>(minutes); a[2] = static_cast<uint8_t>(minutes >> 8);
        a[3] = static_cast<uint8_t>(data);
    };
    auto find = [&](int i, uint8_t type) {
        for (int k = 0; k < naff[i]; ++k)
            if (aff[i][k][0] == type) return k;
        return -1;
    };
    auto has_ev = [](const combat::Attack& a, combat::Ev e) {
        for (int k = 0; k < a.n_ev; ++k)
            if (a.ev[k].ev == e) return true;
        return false;
    };
    auto hit_one = [&](int a, int c) {
        b.f[a].attacks[0] = 1;
        b.f[a].attacks[1] = 0;
        return combat::attack(b, a, c, nullptr, d);
    };
    auto exp_of = [&](int i) { return rec[i][0x127] | rec[i][0x128] << 8 | rec[i][0x129] << 16 | rec[i][0x12A] << 24; };
    // A wight's touch: a level off the fighter (5th -> 4th), its share of the
    // hit points (50 / 5), the experience 4th level needs, the highest level
    int tries = 0;
    for (; tries < 20; ++tries) {
        setup();
        give(3, m.drain1);
        rec[0][0x109 + 2] = 5; rec[0][0xE5] = 5; rec[0][0x78] = rec[0][0x1A4] = rec[0][0x12C] = 50;
        const combat::Attack at = hit_one(3, 0);
        if (!at.hits[0].hit) continue;
        CHECK(has_ev(at, combat::Ev::Drained));
        CHECK(rec[0][0x109 + 2] == 4 && rec[0][0xE5] == 4 && rec[0][0xE7] == 1 && rec[0][0xE8] == 10);
        CHECK(rec[0][0x78] == 40 && rec[0][0x12C] == 40 && rec[0][0x1A4] == 30);   // (the blow's 10 first)
        CHECK(exp_of(0) == 3 * 1000 * 4);
        break;
    }
    CHECK(tries < 20);
    // Two levels (a spectre's), a multi-class: the class whose level needs more experience goes
    setup();
    give(3, m.drain2);
    rec[0][0x109 + 2] = 3; rec[0][0x109 + 5] = 3; rec[0][0xE5] = 3;
    {
        combat::Event ev[8];
        int n = 0;
        combat::drain(b, 0, 2, ev, 8, &n);
        CHECK(n == 1 && ev[0].ev == combat::Ev::Drained && ev[0].amount == 2);
        CHECK(rec[0][0x109 + 5] == 2 && rec[0][0x109 + 2] == 2);   // (MU's 3rd level needs more: off first)
        CHECK(rec[0][0xE7] == 2 && rec[0][0xE5] == 2);
    }
    // First level: dead forever; the animated dead too
    setup();
    rec[0][0x109 + 2] = 1; rec[0][0xE5] = 1;
    {
        combat::Event ev[8];
        int n = 0;
        combat::drain(b, 0, 1, ev, 8, &n);
        CHECK(n == 2 && ev[1].ev == combat::Ev::DeadForever && b.f[0].status() == party::Gone && !b.f[0].up());
        CHECK(rec[0][0x78] == 0);
        setup();
        rec[1][0x195] = party::Animated;
        n = 0;
        combat::drain(b, 1, 1, ev, 8, &n);
        CHECK(b.f[1].status() == party::Gone && n == 2);
    }
    // The mummy's touch: diseased (no save), once; the rot's months d6
    setup();
    give(3, m.rot_touch);
    for (tries = 0; tries < 20 && find(0, m.rot) < 0; ++tries) hit_one(3, 0);
    CHECK(find(0, m.rot_clock) >= 0 && find(0, m.rot) >= 0);
    {
        const int k = find(0, m.rot);
        const int months = aff[0][k][3] >> 4;
        CHECK(months >= 1 && months <= 6 && (aff[0][k][3] & 0x0F) == 0x0F);
        CHECK((aff[0][k][1] | aff[0][k][2] << 8) == 43200);
        const int before = naff[0];
        hit_one(3, 0);
        CHECK(naff[0] == before);                 // (already diseased: nothing more)
    }
    // The ghoul: paralysis unless an elf (race 2)
    setup();
    give(3, m.ghoul);
    for (tries = 0; tries < 20 && find(0, m.paralyzed) < 0; ++tries) hit_one(3, 0);
    CHECK(find(0, m.paralyzed) >= 0 && aff[0][find(0, m.paralyzed)][1] == 63);
    setup();
    give(3, m.ghoul);
    rec[0][0x74] = 2;
    for (tries = 0; tries < 10; ++tries) hit_one(3, 0);
    CHECK(find(0, m.paralyzed) < 0);
    // The stirge: attached, its victim held; at its turn it drinks 1d4 and
    // its time / 16 (the blood it can hold) goes down by that
    setup();
    give(3, m.blood);
    for (tries = 0; tries < 20 && find(3, m.sucking) < 0; ++tries) hit_one(3, 0);
    CHECK(find(3, m.sucking) >= 0 && aff[3][find(3, m.sucking)][3] == 0 && find(0, m.held_fast) >= 0);
    {
        const int hp = b.f[0].hp();
        combat::Event ev[4];
        int bite = -2;
        const int n = combat::turn_holds(b, 3, d, ev, 4, &bite);
        CHECK(n >= 2 && ev[0].ev == combat::Ev::SucksBlood && ev[1].ev == combat::Ev::Damage && bite == -1);
        const int took = hp - b.f[0].hp();
        CHECK(took >= 1 && took <= 4 && ev[1].amount == took);
        const int k = find(3, m.sucking);
        CHECK(k >= 0 && (aff[3][k][1] | aff[3][k][2] << 8) == 0xCF - (took << 4));
        // Its victim down: it lets go at its next turn
        rec[0][0x196] = 0;
        combat::turn_holds(b, 3, d, ev, 4, &bite);
        CHECK(find(3, m.sucking) < 0 && find(0, m.held_fast) < 0);
    }
    // The mantis: holds one of Strength under 19 ("is held fast"), then
    // bites it with one 3d4 at its turns
    setup();
    give(3, m.bite_hold);
    rec[0][0x11] = 18;
    {
        combat::Attack at;
        for (tries = 0; tries < 20 && find(3, m.holding) < 0; ++tries) at = hit_one(3, 0);
        CHECK(find(3, m.holding) >= 0 && has_ev(at, combat::Ev::HeldFast) && find(0, m.held_fast) >= 0);
        combat::Event ev[4];
        int bite = -1;
        combat::turn_holds(b, 3, d, ev, 4, &bite);
        CHECK(bite == 0);
        b.f[3].attacks[0] = 2;
        const int hp = b.f[0].hp();
        const combat::Attack ba = combat::bite_attack(b, 3, 0, nullptr, d);
        CHECK(ba.n == 1 && (!ba.hits[0].hit || (hp - b.f[0].hp() >= 3 + 9 && hp - b.f[0].hp() <= 12 + 9)));
        CHECK(b.f[3].attacks[0] == 2 && rec[3][0x19E] == 1 && rec[3][0x1A0] == 1);   // (as they were)
    }
    setup();
    give(3, m.bite_hold);
    rec[0][0x11] = 19;
    for (tries = 0; tries < 10; ++tries) hit_one(3, 0);
    CHECK(find(3, m.holding) < 0);
    // The tiger: both claws hit - two rakes of 2d4 follow
    for (tries = 0; tries < 40; ++tries) {
        setup();
        give(3, m.rake);
        b.f[3].attacks[0] = 2;
        b.f[3].attacks[1] = 0;
        const combat::Attack at = combat::attack(b, 3, 0, nullptr, d);
        if (!(at.hits[0].hit && at.hits[1].hit)) {
            CHECK(!has_ev(at, combat::Ev::Rakes) && at.n == 2);
            continue;
        }
        CHECK(has_ev(at, combat::Ev::Rakes) && at.n == 4);
        for (int k = 2; k < 4; ++k) CHECK(!at.hits[k].hit || (at.hits[k].damage >= 2 && at.hits[k].damage <= 8));   // (slot 2's bonus: 0)
        CHECK(rec[3][0x19F] == 0 && rec[3][0x1A1] == 0);       // (slot 2's dice as they were)
        break;
    }
    CHECK(tries < 40);
    // The wight: bare hands (no weapon) do nothing; the wraith the same
    setup();
    give(3, m.silver_only);
    hit_one(0, 3);
    CHECK(b.f[3].hp() == 100);
    setup();
    give(3, m.silver_half);
    hit_one(0, 3);
    CHECK(b.f[3].hp() == 100);
    // The mummy burns: fire a point more a die
    setup();
    give(3, m.oil_bane);
    {
        combat::Harm h;
        h.kind = 1;
        h.dice = 5;
        bool dn = false;
        CHECK(combat::harm(b, 3, 20, h, d, &dn) == 25);
        h.kind = 4;
        CHECK(combat::harm(b, 3, 20, h, d, &dn) == 20);
    }
    // The vampire at 0 hit points: gaseous, away - not down
    setup();
    give(3, m.gas_escape);
    CHECK(combat::damage(b, 3, 150) && b.f[3].escaped && b.f[3].status() == party::Running && !b.f[3].up() &&
          b.f[3].size == 0);
    // Magic resistance, Pool's way: a 1st level caster always gets through 50% (the Magic Resistance fix off;
    // on, AD&D's 50 + 50: always resisted)
    setup();
    give(3, m.mr50);
    {
        combat::Harm h;
        h.level = 1;
        int resisted = 0;
        rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixMagicRes, false));
        for (int k = 0; k < 50; ++k) resisted += combat::resists(b, 3, fx.charm, h, d);
        CHECK(resisted == 0);
        rules::set_fixes_off(rules::FixSet{});
        create::Dice d3(9);
        int fixed = 0;
        for (int k = 0; k < 50; ++k) fixed += combat::resists(b, 3, fx.charm, h, d3);
        CHECK(fixed == 50);
        m.mr_low = 0;                               // (Curse's: 50 + 50 - always)
        resisted = 0;
        for (int k = 0; k < 50; ++k) resisted += combat::resists(b, 3, fx.charm, h, d);
        CHECK(resisted == 50);
        m.mr_low = 1;
    }
    // 15% against a 1st level caster: 15 - 50 a byte - always resisted in the original; the Magic Resistance
    // fix keeps it to 0 - 100: never (poolrad-decomp ovl12:2915)
    setup();
    create::Dice d2(77);
    m.mr15 = 0x6A;
    give(3, m.mr15);
    for (int on = 0; on < 2; ++on) {
        rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixMagicRes, on));
        combat::Harm h;
        h.level = 1;
        int resisted = 0;
        for (int k = 0; k < 400; ++k) resisted += combat::resists(b, 3, fx.charm, h, d2);
        // (the fix: AD&D's 15 + 5 x 10 = 65% - about 260 of 400)
        if (on) CHECK(resisted > 220 && resisted < 300);
        else CHECK(resisted == 400);
        rules::set_fixes_off(rules::FixSet{});
    }
    // A 15th level caster in a byte-sum game (Curse's way): 15 - 20 wraps to always resisted; the fix: never.
    // A signed game (Darkness): never, whatever the switch
    m.mr_low = 0;
    for (int sg = 0; sg < 2; ++sg)
        for (int on = 0; on < 2; ++on) {
            fx.mr_signed = sg;
            rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixMagicRes, on));
            combat::Harm h;
            h.level = 15;
            int resisted = 0;
            for (int k = 0; k < 50; ++k) resisted += combat::resists(b, 3, fx.charm, h, d2);
            CHECK(resisted == (on || sg ? 0 : 50));
        }
    fx.mr_signed = false;
    rules::set_fixes_off(rules::FixSet{});
    m.mr_low = 1;
    m.mr15 = 0;
    // The dragon's fear each round: Hit Dice 0-3 paralysed for the fight,
    // 4-5 cursed, 6 and up nothing (no saves made here)
    setup();
    give(3, m.dragon_fear);
    rec[0][0xE5] = 2; rec[1][0xE5] = 4; rec[2][0xE5] = 6;
    {
        combat::Event ev[16];
        const int n = combat::start_round(b, d, ev, 16);
        CHECK(find(0, m.paralyzed) >= 0 && aff[0][find(0, m.paralyzed)][1] == 0);
        CHECK(find(1, fx.curse) >= 0 && find(1, m.paralyzed) < 0);
        CHECK(find(2, m.paralyzed) < 0 && find(2, fx.curse) < 0);
        int said = 0;
        for (int k = 0; k < n; ++k) said += ev[k].ev == combat::Ev::FearParalyzed || ev[k].ev == combat::Ev::FearWeakened;
        CHECK(said == 2);
        CHECK(find(3, m.dragon_fear) >= 0);             // (every round)
    }
    // The mummy's: once a fight (every mummy's aura goes), d4 rounds
    setup();
    give(3, m.mummy_fear);
    give(4, m.mummy_fear);
    {
        combat::Event ev[16];
        combat::start_round(b, d, ev, 16);
        CHECK(find(3, m.mummy_fear) < 0 && find(4, m.mummy_fear) < 0);
        const int k = find(0, m.paralyzed);
        CHECK(k >= 0 && aff[0][k][1] >= 1 && aff[0][k][1] <= 4);
    }
    // The vampire's gaze: charmed (no saves here), on its side; the
    // dragon's breath: its maximum hit points, 3 a fight
    setup();
    give(3, m.charm_gaze);
    {
        combat::Event ev[24];
        bool ends = false;
        combat::special(b, t, 3, d, ev, 24, &ends);
        int charmed = -1;
        for (int i = 0; i < 3; ++i)
            if (find(i, fx.charm) >= 0) charmed = i;
        CHECK(charmed >= 0 && b.f[charmed].team() == 1 && (aff[charmed][find(charmed, fx.charm)][3] & 0x80));
    }
    setup();
    give(3, m.lightning_breath);
    rec[3][0x78] = 30;
    {
        combat::Event ev[24];
        bool ends = false;
        const int n = combat::special(b, t, 3, d, ev, 24, &ends);
        CHECK(ends && n > 0 && ev[0].ev == combat::Ev::Breathes);
        int hurt = 0;
        for (int i = 0; i < 3; ++i) hurt += b.f[i].hp() == 70;
        CHECK(hurt >= 1);
        CHECK(aff[3][find(3, m.lightning_breath)][3] == 0xFE);
        combat::special(b, t, 3, d, ev, 24, &ends);       // (round 0: always)
        combat::special(b, t, 3, d, ev, 24, &ends);
        CHECK(find(3, m.lightning_breath) < 0);          // three breaths
    }
    // The races by name: a dwarf +1 against an ORC (type 1, size 1); a
    // gnome -4 to be hit by a BUGBEAR; a dwarf -4 to be hit by a size 2
    // humanoid when the one it fights is named OGRE (hit rates over many tries)
    {
        static combat::Tables nt;
        nt = t;
        nt.by_name = true;
        const char* foes[20] = {"KOBOLD", "KOBOLD LEADER", "GOBLIN", "GOBLIN LEADER", "ORC", "ORC LEADER", "GOBLIN",
                                "GOBLIN LEADER", "HOBGOBLIN", "HOBGOBLIN CHIEF", "GAGOOL", "MACE", "OGRE", "OGRE LEADER",
                                "TROLL", "FIRE GIANT", "HILL GIANT", "", "", ""};
        for (int k = 0; k < 20; ++k) {
            nt.foe_names[k][0] = static_cast<uint8_t>(strlen(foes[k]));
            memcpy(&nt.foe_names[k][1], foes[k], strlen(foes[k]));
        }
        nt.dodge_names[0][0] = 7;
        memcpy(&nt.dodge_names[0][1], "BUGBEAR", 7);
        fx.race.dwarf_orc = 0x1A; fx.race.giants = 0x2F; fx.race.gnome_extra = 0x30;
        auto rate = [&](int a, int c, auto prep) {
            int hits = 0;
            for (int k = 0; k < 2000; ++k) {
                setup();
                b.tables = &nt;
                prep();
                rec[a][0x199] = 0;                    // hits on 11+ (AC 11), all else equal
                rec[c][0x19A] = rec[c][0x19B] = 11;
                rec[c][0x78] = rec[c][0x1A4] = 200;
                const combat::Attack at = hit_one(a, c);
                hits += at.hits[0].hit;
            }
            return hits;
        };
        auto name = [&](int i, const char* nm) {
            rec[i][0] = static_cast<uint8_t>(strlen(nm));
            memcpy(&rec[i][1], nm, strlen(nm));
        };
        const int plain = rate(0, 3, [&]() { name(3, "ORC"); rec[3][0x11A] = 1; });
        const int dwarf = rate(0, 3, [&]() { name(3, "ORC"); rec[3][0x11A] = 1; give(0, 0x1A); });
        const int not_type = rate(0, 3, [&]() { name(3, "ORC"); rec[3][0x11A] = 2; give(0, 0x1A); });
        CHECK(plain > 900 && plain < 1100 && dwarf > plain + 40 && not_type < dwarf - 40);
        const int bugbear = rate(3, 0, [&]() { name(3, "BUGBEAR"); rec[3][0x11A] = 1; give(0, 0x30); });
        CHECK(bugbear < plain - 250);
        rules::set_fixes_off(rules::with_fix(rules::FixSet{}, rules::kFixPGiants, false));
        const int ogre = rate(3, 0, [&]() {
            name(3, "OGRE"); rec[3][0x11A] = 1; rec[3][0xDE] = 2; give(0, 0x2F); b.f[0].target = 3; });
        const int ogre_no_target = rate(3, 0, [&]() {
            name(3, "OGRE"); rec[3][0x11A] = 1; rec[3][0xDE] = 2; give(0, 0x2F); b.f[0].target = -1; });
        CHECK(ogre < plain - 250 && ogre_no_target > plain - 120);
        // (the fix: the attacker's own name - an ORC of size 2 fighting an OGRE not penalised, an OGRE always)
        rules::set_fixes_off(rules::FixSet{});
        const int ogre_fixed = rate(3, 0, [&]() {
            name(3, "OGRE"); rec[3][0x11A] = 1; rec[3][0xDE] = 2; give(0, 0x2F); b.f[0].target = -1; });
        const int orc_vs_ogre = rate(3, 0, [&]() {
            name(3, "ORC"); rec[3][0x11A] = 1; rec[3][0xDE] = 2; give(0, 0x2F); b.f[0].target = 3; });
        CHECK(ogre_fixed < plain - 250 && orc_vs_ogre > plain - 120);
        fx.race = {};
    }
    // The rot's months outside fights: Charisma 2 less (3 at least), a month
    // less; none left - dies, gone
    {
        static party::Character ch;
        ch = party::Character{};
        ch.rec[0x1A] = ch.rec[0x1B] = 10;
        ch.rec[0x195] = party::Okay;
        ch.rec[0x196] = 1;
        ch.affects[0][0] = 0x39; ch.affects[0][1] = 10; ch.affects[0][3] = 0x2F;
        ch.n_affects = 1;
        rules::RotStep rs = rules::rot_clock(ch, 9, 0x39, 0x32);
        magic::tick_affects(ch, 9);
        CHECK(rs.rots == 0 && !rs.dies && ch.rec[0x1A] == 10);
        rs = rules::rot_clock(ch, 10, 0x39, 0x32);
        magic::tick_affects(ch, 10);
        CHECK(rs.rots == 1 && !rs.dies && ch.rec[0x1A] == 8 && ch.affects[0][3] == 0x1F);
        CHECK((ch.affects[0][1] | ch.affects[0][2] << 8) == 43191);     // (ran out a minute in: 9 of the next 30 days gone)
        rs = rules::rot_clock(ch, 43191, 0x39, 0x32);
        CHECK(rs.rots == 1 && rs.dies && ch.rec[0x1A] == 6 && ch.rec[0x195] == party::Gone && ch.n_affects == 0);
    }
}

// Pool's wilderness map (overland.h): reading it, the window, special
// squares by the area words, the healed land's colours, a step's rules
static void test_overland()
{
    const profile::Profile* pp = profile::find(games::Game::PoolOfRadiance, 65231, 68592);
    CHECK(pp && pp->overland && pp->variant.overland_area == 25);
    if (!pp || !pp->overland) return;
    const overland::Facts& f = *pp->overland;
    // A made-up data segment: the map grass (1), the sea (0x4E) along row
    // 35, river (0x66) at column 20, the specials' table, the colour maps
    static uint8_t ds[0x4000];
    memset(ds, 0, sizeof ds);
    for (int r = 0; r < overland::kH; ++r)
        for (int c = 0; c < overland::kW; ++c) ds[f.map + r * overland::kW + c] = r == 35 ? 0x4E : c == 20 ? 0x66 : 1;
    ds[f.columns] = 0; ds[f.columns + 1] = 13; ds[f.columns + 2] = 26;
    auto word = [&](uint16_t at, uint16_t v) { ds[at] = static_cast<uint8_t>(v); ds[at + 1] = static_cast<uint8_t>(v >> 8); };
    word(f.specials + 0, 10); word(f.specials + 2, 9); word(f.specials + 4, 240);         // (never)
    word(f.specials + 12, 12); word(f.specials + 14, 31); word(f.specials + 16, 2);       // 3rd: word 0x4C8C != 0xFF
    word(f.specials + 30, 33); word(f.specials + 32, 23); word(f.specials + 34, 157);     // 6th: always
    ds[f.heal[0]] = 0;                                                                     // frame 0 healed ...
    for (int k = 0; k < 16; ++k) ds[f.heal_map[0] + k] = static_cast<uint8_t>(k == 0 ? 1 : k);   // ... black -> blue
    static overland::Data d;
    CHECK(overland::read(d, f, [](void*, uint16_t at, uint8_t* out, size_t n) {
        if (at + n > sizeof ds) return false;
        memcpy(out, ds + at, n);
        return true;
    }, nullptr));
    CHECK(d.map[0] == 1 && d.cols[2] == 26 && d.spec[2][0] == 12 && d.spec[2][2] == 2);
    CHECK(overland::column(d, 1, 3) == 16);
    int x0, y0;
    overland::window(21, 16, &x0, &y0);
    CHECK(x0 == 19 && y0 == 14);
    overland::window(0, 0, &x0, &y0);
    CHECK(x0 == 0 && y0 == 0);
    overland::window(43, 35, &x0, &y0);
    CHECK(x0 == 39 && y0 == 31);
    static uint16_t words[0x8000];
    memset(words, 0, sizeof words);
    auto get = [](void*, uint16_t w) { return words[w]; };
    CHECK(overland::frame(d, f, 0, 0, get, nullptr) == 0);
    CHECK(overland::frame(d, f, 10, 9, get, nullptr) == 0);                // (never)
    CHECK(overland::frame(d, f, 12, 31, get, nullptr) == 1);               // word 0 != 0xFF
    words[0x4C8C] = 0xFF;
    CHECK(overland::frame(d, f, 12, 31, get, nullptr) == 0);
    CHECK(overland::frame(d, f, 33, 23, get, nullptr) == 156);             // always
    CHECK(overland::frame(d, f, 44, 0, get, nullptr) == -1);
    CHECK(overland::healed_colour(d, f, 0, 0) == 1 && overland::healed_colour(d, f, 5, 0) == 0);
    // Steps: grass moves; sea doesn't; the river until the land is healed;
    // the local column stays 0-15
    int x = 5, y = 10;
    CHECK(overland::step(d, f, 0, &x, &y, 0, false) == overland::Step::Moved && x == 5 && y == 9);
    x = 5; y = 34;
    CHECK(overland::step(d, f, 0, &x, &y, 4, false) == overland::Step::Blocked && y == 34);
    x = 6; y = 10;                                                          // area 26: column 13 + 6 = 19, east is 20
    CHECK(overland::step(d, f, 1, &x, &y, 2, false) == overland::Step::River && x == 6);
    CHECK(overland::step(d, f, 1, &x, &y, 2, true) == overland::Step::Moved && x == 7);
    x = 15; y = 10;
    CHECK(overland::step(d, f, 0, &x, &y, 2, false) == overland::Step::Moved && x == 15);   // (clamped: still a step)
    // The Companion's travel map (onto, step_refused): the squares as step()
    // takes them, the scripts' edges, the seams open
    CHECK(overland::onto(d, f, 5, 10, false) == overland::Step::Moved);
    CHECK(overland::onto(d, f, 5, 35, false) == overland::Step::Blocked);
    CHECK(overland::onto(d, f, 20, 10, false) == overland::Step::River && overland::onto(d, f, 20, 10, true) == overland::Step::Moved);
    CHECK(overland::onto(d, f, 5, 36, false) == overland::Step::Blocked && overland::onto(d, f, -1, 3, false) == overland::Step::Blocked);
    CHECK(overland::step_refused(d, f, 0, 5, 2, 0, false));          // (no step north from row 2)
    CHECK(!overland::step_refused(d, f, 0, 5, 3, 0, false));
    CHECK(overland::step_refused(d, f, 0, 2, 10, 6, false));         // (the first area's west edge)
    CHECK(!overland::step_refused(d, f, 1, 2, 10, 6, false));        // (a seam: into the area before)
    CHECK(!overland::step_refused(d, f, 0, 15, 10, 2, false));       // (a seam: into the next area)
    CHECK(overland::step_refused(d, f, 2, 15, 10, 2, false));        // (the last area's east edge)
    CHECK(overland::step_refused(d, f, 0, 5, 34, 4, false));         // (the sea)
    CHECK(overland::step_refused(d, f, 1, 6, 10, 2, false) && !overland::step_refused(d, f, 1, 6, 10, 2, true));
}

static void test_monster_fx()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;
    static combat::Facts fx;
    fx = combat::Facts{};
    const uint8_t held[4] = {0x33, 0x34, 0x35, 0x1F};
    memcpy(fx.held, held, 4);
    fx.invisible = 0x19; fx.charm = 0x0B; fx.prot_evil = 0x08; fx.prot_good = 0x09;
    combat::MonFx& m = fx.mon;
    m.poison = 0x40; m.engulf = 0x39; m.chill = 0x7B; m.stop_normal = 0x3C; m.half = 0x51;
    m.no_fire = 0x70; m.absorb_elec = 0x54; m.resist_cold = 0x0A; m.efreet = 0x71; m.mr50 = 0x69;
    m.charm_sleep = 0x6C; m.mind = 0x7D; m.regen_hit = 0x65; m.regen_wait = 0x3B; m.regen = 0x62;
    m.troll_death = 0x64; m.troll_up = 0x66; m.start_invisible = 0x8A; m.detect = 0x18;
    m.acid_breath = 0x5A; m.rays = 0x57; m.suffocate = 0x0D; m.held_fast = 0x3A; m.engulfing = 0x8B;
    m.paralyzed = 0x34; m.poisoned = 0x37; m.sleep = 0x35;
    static uint8_t rec[6][party::kRecordSize];
    static uint8_t aff[6][combat::kMonsterAffects][party::kAffectSize];
    static int naff[6];
    static combat::Battle b;
    create::Dice d(11);
    // Fighters 0-2 the party (west), 3-5 monsters; all hit but on a 1, never save but on a 20
    auto setup = [&]() {
        fresh_battle(b);
        b.fx = &fx;
        for (int y = 0; y < combat::kH; ++y)
            for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
        memset(rec, 0, sizeof rec);
        memset(aff, 0, sizeof aff);
        for (int i = 0; i < 6; ++i) {
            uint8_t* r = rec[i];
            r[0x196] = 1; r[0x197] = i >= 3; r[0xDE] = 1; r[0x78] = r[0x1A4] = 100; r[0xE5] = 1;
            r[0x1A5] = 12; r[0x11C] = 2; r[0x199] = 100; r[0x19A] = 50; r[0x19B] = 50;
            r[0x19E] = 1; r[0x1A0] = 1; r[0x1A2] = 9;              // 1d1 + 9 = 10
            for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;
            naff[i] = 0;
            combat::Fighter& f = b.f[i];
            f = combat::Fighter{};
            f.rec = r; f.aff = aff[i]; f.n_aff = &naff[i]; f.max_aff = combat::kMonsterAffects;
            f.member = i < 3 ? i : -1;
            f.monster = i < 3 ? -1 : i - 3;
            f.x = i < 3 ? 10 : 11 + (i - 3) * 4; f.y = 10 + (i < 3 ? i * 3 : 0); f.size = 1;
        }
        b.n = 6;
        b.party_size = 3;
        combat::occupancy(b);
    };
    auto give = [&](int i, uint8_t type, int data = 0xFF) {
        uint8_t* a = aff[i][naff[i]++];
        a[0] = type; a[3] = static_cast<uint8_t>(data);
    };
    auto has_ev = [](const combat::Attack& a, combat::Ev e) {
        for (int k = 0; k < a.n_ev; ++k)
            if (a.ev[k].ev == e) return true;
        return false;
    };
    // Only magic weapons hurt it: bare hands do nothing; half damage halves
    setup();
    give(3, m.stop_normal);
    b.f[0].attacks[0] = 1;
    combat::Attack at = combat::attack(b, 0, 3, nullptr, d);
    CHECK(b.f[3].hp() == 100);
    setup();
    give(3, m.half);
    b.f[0].attacks[0] = 1;
    at = combat::attack(b, 0, 3, nullptr, d);
    CHECK(!at.hits[0].hit || (at.hits[0].damage == 5 && b.f[3].hp() == 95));
    // A poisonous bite (attack 2): a save or killed; immune to poison: always saved
    setup();
    give(3, m.poison);
    rec[3][0x19F] = 1; rec[3][0x1A1] = 1;
    b.f[3].attacks[1] = 1;
    at = combat::attack(b, 3, 0, nullptr, d);
    CHECK(!at.hits[0].hit || (has_ev(at, combat::Ev::Poisoned) && at.down && b.f[0].status() == party::Dead));
    setup();
    give(3, m.poison);
    give(0, m.mind);
    b.f[3].attacks[1] = 1;
    at = combat::attack(b, 3, 0, nullptr, d);
    CHECK(!has_ev(at, combat::Ev::Poisoned) && b.f[0].up());
    // The chill touch: 2d8 more, cold; resist cold halves it
    setup();
    give(3, m.chill);
    b.f[3].attacks[0] = 1;
    at = combat::attack(b, 3, 0, nullptr, d);
    if (at.hits[0].hit) {
        CHECK(has_ev(at, combat::Ev::Damage) && at.ev[0].kind == 0x0A && at.ev[0].amount >= 2 && at.ev[0].amount <= 16);
        CHECK(b.f[0].hp() == 100 - 10 - at.ev[0].amount);
    }
    // Engulfing: both swings of attack 1 hit - held fast, suffocating; let go
    // when the mound's next turn begins; suffocated at 0 breaths
    setup();
    give(3, m.engulf);
    b.f[3].x = 11;
    b.f[3].attacks[0] = 2;
    combat::occupancy(b);
    at = combat::attack(b, 3, 0, nullptr, d);
    if (at.hits[0].hit && at.hits[1].hit) {
        CHECK(has_ev(at, combat::Ev::Engulfs) && b.f[0].has(m.held_fast) && b.f[0].has(m.suffocate) &&
              b.f[3].has(m.engulfing));
        combat::release_holds(b, 3);
        CHECK(!b.f[0].has(m.held_fast) && !b.f[0].has(m.suffocate) && !b.f[3].has(m.engulfing));
    }
    setup();
    give(0, m.suffocate, 1);
    CHECK(combat::turn_effects(b, 0) == combat::TurnFx::None && aff[0][0][3] == 0);
    CHECK(combat::turn_effects(b, 0) == combat::TurnFx::Suffocates && b.f[0].status() == party::Dead);
    // The damage routine: immune to fire, lightning heals 8, resist cold
    // halves, the efreet's -1 a die (at least the dice)
    setup();
    give(3, m.no_fire);
    give(4, m.absorb_elec);
    give(5, m.resist_cold);
    combat::Harm h;
    h.kind = 1;
    bool down = false, res = false;
    CHECK(combat::harm(b, 3, 30, h, d, &down, &res) == 0 && res && b.f[3].hp() == 100);
    h.kind = 4;
    CHECK(combat::harm(b, 4, 30, h, d, &down, &res) == 0 && b.f[4].hp() == 108);
    h.kind = 2;
    CHECK(combat::harm(b, 5, 30, h, d, &down) == 15 && b.f[5].hp() == 85);
    aff[3][0][0] = m.efreet;
    h.kind = 1;
    h.dice = 6;
    CHECK(combat::harm(b, 3, 20, h, d, &down) == 14 && combat::harm(b, 3, 7, h, d, &down) == 6);
    // Magic resistance: 50% by the caster's level (0: always), charm / sleep immunity
    setup();
    give(3, m.mr50);
    give(4, m.charm_sleep);
    combat::Harm sp;
    sp.level = 0;
    CHECK(combat::resists(b, 3, 0x01, sp, d) && !combat::resists(b, 3, 0, sp, d));
    CHECK(combat::resists(b, 4, m.sleep, sp, d) && !combat::resists(b, 4, 0x01, sp, d));
    // The troll: hurt, it regenerates 3 rounds later (3 a round); fallen to
    // a blow it gets up again with all its hit points; to fire it stays down
    setup();
    give(3, m.regen_hit);
    give(3, m.troll_death);
    b.f[0].attacks[0] = 1;
    b.f[3].x = 11;
    combat::occupancy(b);
    at = combat::attack(b, 0, 3, nullptr, d);
    if (at.hits[0].hit) {
        CHECK(b.f[3].has(m.regen_wait) && b.f[3].hp() == 90);
        combat::tick(b);
        combat::tick(b);
        CHECK(!b.f[3].has(m.regen));
        combat::tick(b);
        CHECK(b.f[3].has(m.regen) && b.f[3].hp() == 93);
    }
    combat::start_round(b, d);
    CHECK(combat::damage(b, 3, 200) && !b.f[3].up() && b.f[3].has(m.troll_up) && !b.f[3].has(m.regen));
    combat::Event ev[4];
    int rose = 0;
    for (int r = 0; r < 20 && !rose; ++r) rose = combat::tick(b, ev, 4);
    CHECK(rose == 1 && ev[0].ev == combat::Ev::StandsUp && b.f[3].up() && b.f[3].hp() == 100 && b.f[3].size == 1);
    h = combat::Harm{};
    h.kind = 1;
    CHECK(combat::harm(b, 3, 200, h, d, &down) == 200 && down && !b.f[3].has(m.troll_up));
    // Invisible from the start: hidden but from those who see the invisible
    setup();
    give(3, m.start_invisible);
    give(1, m.detect);
    combat::battle_start(b);
    CHECK(b.f[3].has(fx.invisible) && combat::hidden(b, 0, 3) && !combat::hidden(b, 1, 3));
    // Acid breath: down the line at one within 6 (the dragon's maximum hit
    // points, a save for half), 3 a fight - not with a friend on the line
    setup();
    give(3, m.acid_breath);
    rec[3][0x78] = 48;
    b.f[3].x = 14; b.f[3].y = 10;
    b.f[4].x = 30; b.f[5].x = 34;
    combat::occupancy(b);
    combat::Event out[16];
    bool ends = false;
    int n = combat::special(b, t, 3, d, out, 16, &ends);
    CHECK(n >= 3 && ends && out[0].ev == combat::Ev::BreathesAcid && out[1].ev == combat::Ev::Fly);
    CHECK(out[2].who == 0 && out[2].ev == combat::Ev::Damage && out[2].amount == 48 && b.f[0].hp() == 52);
    CHECK(aff[3][0][3] == 2);
    b.f[4].x = 12;                                              // a friend on the line: no breath
    b.f[1].x = b.f[2].x = 45;                                   // (the only one in reach: the one behind the friend)
    combat::occupancy(b);
    b.round = 1;
    n = combat::special(b, t, 3, d, out, 16, &ends);
    CHECK(n == 0 && !ends && aff[3][0][3] == 2);
    // The beholder's eyes: next to it, disintegrated (never saving), then the
    // next nearest; past 5 squares the spells (Fear, Slow, Sleep)
    setup();
    m.ray_spells[0] = 0x54; m.ray_spells[1] = 0x37; m.ray_spells[2] = 0x15;
    give(3, m.rays);
    b.f[3].x = 11;
    combat::occupancy(b);
    n = combat::special(b, t, 3, d, out, 16, &ends);
    CHECK(n >= 3 && out[0].ev == combat::Ev::RayDisintegrate && !ends);
    CHECK(b.f[0].status() == party::Gone && !b.f[0].up());
    int casts = 0;
    for (int k = 0; k < n; ++k) casts += out[k].ev == combat::Ev::Cast;
    CHECK(casts <= 3);
    // Faerie Fire on an invisible target (AD&D 1E Rules' Faerie Fire, 2026-12-11): with the rule the outline
    // takes the -4 away - the same rolls hit more often than without it (the originals' -4 and AC 2 worse)
    fx.faerie = 0x47;
    int hits_on = 0, hits_off = 0;
    for (int pass = 0; pass < 2; ++pass) {
        rules::set_adnd(pass == 0 ? rules::kAdndAll : rules::kAdndAll & ~rules::kAdndFaerie);
        create::Dice dd(77);
        for (int k = 0; k < 400; ++k) {
            setup();
            give(3, fx.invisible);
            give(3, fx.faerie);
            rec[0][0x199] = 40;     // (needs about 10 on the d20 against AC 50)
            b.f[0].attacks[0] = 1;
            const combat::Attack fa = combat::attack(b, 0, 3, nullptr, dd);
            (pass == 0 ? hits_on : hits_off) += fa.hits[0].hit;
        }
    }
    rules::set_adnd(rules::kAdndAll);
    fx.faerie = 0;
    printf("faerie fire: %d hits with the rule, %d without (of 400)\n", hits_on, hits_off);
    CHECK(hits_on >= hits_off + 40);
}

// The behaviour test's spell fixes (the original's rules, coab's facts), on made-up fighters:
// a dual-classed human's caster level, Slow, Bless next to an enemy, a fireball outdoors, Ray of
// Enfeeblement on blows
static void test_spell_rules()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;
    static combat::Facts fx;
    fx = combat::Facts{};
    fx.bless = 0x01; fx.haste = 0x27; fx.slow = 0x2A;
    fx.sp.enfeeble = 0x1D;
    static uint8_t rec[6][party::kRecordSize];
    static uint8_t aff[6][combat::kMonsterAffects][party::kAffectSize];
    static int naff[6];
    static combat::Battle b;
    create::Dice d(7);
    auto setup = [&]() {
        fresh_battle(b);
        b.fx = &fx;
        b.tables = &t;
        for (int y = 0; y < combat::kH; ++y)
            for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
        memset(rec, 0, sizeof rec);
        memset(aff, 0, sizeof aff);
        for (int i = 0; i < 6; ++i) {
            uint8_t* r = rec[i];
            r[0x196] = 1; r[0x197] = i >= 3; r[0xDE] = 1; r[0x78] = r[0x1A4] = 200; r[0xE5] = 1;
            r[0x199] = 100; r[0x19A] = r[0x19B] = 50;
            for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;
            naff[i] = 0;
            combat::Fighter& f = b.f[i];
            f = combat::Fighter{};
            f.rec = r; f.aff = aff[i]; f.n_aff = &naff[i]; f.max_aff = combat::kMonsterAffects;
            f.member = i < 3 ? i : -1;
            f.x = 10 + 3 * i; f.y = 10; f.size = 1;
        }
        b.n = 6;
        b.party_size = 3;
        combat::occupancy(b);
    };
    static uint8_t sds[0x60 * 16];
    memset(sds, 0, sizeof sds);
    auto sp = [&](int s2, int cls, int lasts, int per, int aim, int on_save, int affect) {
        uint8_t* e = sds + s2 * 16;
        e[0] = static_cast<uint8_t>(cls); e[1] = 3; e[4] = static_cast<uint8_t>(lasts); e[5] = static_cast<uint8_t>(per);
        e[6] = static_cast<uint8_t>(aim); e[8] = static_cast<uint8_t>(on_save); e[9] = 4;
        e[10] = static_cast<uint8_t>(affect); e[11] = 2;
    };
    sp(0x01, 0, 6, 0, 10, 0, 0x01);         // Bless
    sp(0x30, 2, 3, 1, 10, 0, 0x27);         // Haste
    sp(0x37, 2, 3, 1, 10, 0, 0x2A);         // Slow
    sp(0x2F, 2, 0, 0, 11, 2, 0);            // Fireball
    classes::Layout sl{};
    sl.lo = 0; sl.hi = sizeof sds; sl.spells = 0; sl.spell_count = 0x60;
    static classes::Tables st;
    CHECK(st.set(sl, sds, sizeof sds));
    combat::SpellLine out[16];
    // A human magic-user 6, once a 5th level cleric: casts the clerics' spells at 5 (the old levels count
    // once the new class has passed them), the magic-users' at 6
    {
        uint8_t r[party::kRecordSize] = {};
        r[0x74] = 7; r[0x10E] = 6; r[0x111] = 5; r[0xE6] = 5;
        CHECK(combat::power_of(r, st, 0x01, false) == 5 && combat::power_of(r, st, 0x30, false) == 6);
        r[0x10E] = 5;                                                // not past it yet: the old levels don't count
        CHECK(combat::power_of(r, st, 0x01, false) == 0);
    }
    // Slow: the other side, at most the caster's level of them; a hasted one's Haste cured instead ("is Cured")
    setup();
    rec[0][0x10E] = 2;
    aff[3][0][0] = 0x27; aff[3][0][1] = 5; naff[3] = 1;
    const combat::FightSpell slow{0x37, combat::SpellDoes::Slow, 0, 0, 0, 0, 0, 0xAAAA, 0xBBBB};
    int all[6] = {1, 3, 4, 5, 2, 0};
    int n = combat::cast(b, st, 0, 0x37, slow, all, 6, d, out, 16);
    CHECK(!b.f[3].has(0x27) && !b.f[3].has(0x2A) && b.f[4].has(0x2A) && !b.f[5].has(0x2A) && !b.f[1].has(0x2A));
    CHECK(n == 2 && out[0].who == 3 && out[0].did == combat::Did::Word2 && out[1].who == 4);
    // Haste: the caster's side; a slowed one cured instead
    setup();
    rec[0][0x10E] = 2;
    aff[1][0][0] = 0x2A; aff[1][0][1] = 5; naff[1] = 1;
    const combat::FightSpell haste{0x30, combat::SpellDoes::Haste, 0, 0, 0, 0, 0, 0xAAAA, 0xBBBB};
    n = combat::cast(b, st, 0, 0x30, haste, all, 6, d, out, 16);
    CHECK(!b.f[1].has(0x2A) && !b.f[1].has(0x27) && b.f[2].has(0x27) && !b.f[0].has(0x27) && !b.f[3].has(0x27));
    // Bless in a fight: not on one with an enemy next to it
    setup();
    rec[0][0x109] = 3;
    b.f[1].x = 30; b.f[3].x = 31;                                    // 1 next to the enemy 3
    combat::occupancy(b);
    const combat::FightSpell bless{0x01, combat::SpellDoes::Ours, 0, 0, 0, 0, 0, 0xAAAA};
    int ours[3] = {0, 1, 2};
    combat::cast(b, st, 0, 0x01, bless, ours, 3, d, out, 16);
    CHECK(b.f[0].has(0x01) && !b.f[1].has(0x01) && b.f[2].has(0x01));
    // A fireball outdoors: those within 2 squares of the square aimed at (indoors the targets given)
    for (int outdoors = 0; outdoors < 2; ++outdoors) {
        setup();
        b.indoors = !outdoors;
        rec[0][0x10E] = 3;
        b.f[3].x = 30; b.f[4].x = 32; b.f[5].x = 33;              // 0, 2 and 3 squares from (30, 10)
        combat::occupancy(b);
        b.aim_x = 30; b.aim_y = 10;
        const combat::FightSpell fb{0x2F, combat::SpellDoes::Damage, 0, 6, 0, 3, 9, 0};
        int area[3] = {3, 4, 5};
        combat::cast(b, st, 0, 0x2F, fb, area, 3, d, out, 16);
        CHECK(b.f[3].hp() < 200 && b.f[4].hp() < 200 && (b.f[5].hp() < 200) == !outdoors);
    }
    // Ray of Enfeeblement: its blows do damage - damage / 4
    setup();
    rec[0][0x19E] = 1; rec[0][0x1A0] = 1; rec[0][0x1A2] = 11;      // 1d1 + 11 = 12
    aff[0][0][0] = 0x1D; aff[0][0][1] = 5; naff[0] = 1;
    b.f[3].x = 11;
    combat::occupancy(b);
    b.f[0].attacks[0] = 1;
    const combat::Attack a = combat::attack(b, 0, 3, nullptr, d);
    CHECK(a.n == 1 && (!a.hits[0].hit || b.f[3].hp() == 200 - 9));
    // Poison (the spell) and a poisonous cloud: the dead carry the poisoned effect (data 0xFF)
    fx.mon.poisoned = 0x37;
    setup();
    sp(0x44, 0, 0, 0, 4, 1, 0);
    CHECK(st.set(sl, sds, sizeof sds));
    const combat::FightSpell poison{0x44, combat::SpellDoes::Kill, 0, 0, 0, 0, 0, 0xAAAA};
    int killed = 0;
    for (int i = 3; i <= 4; ++i) {                     // (each saves only on a 20)
        combat::cast(b, st, 0, 0x44, poison, &i, 1, d, out, 16);
        if (b.f[i].status() == party::Dead) {
            ++killed;
            CHECK(b.f[i].has(0x37));
        }
    }
    CHECK(killed > 0);
    rec[5][0xE5] = 3;
    CHECK(combat::breathe_poison(b, 5, d) && b.f[5].status() == party::Dead && b.f[5].has(0x37));
    // Prayer: its holder's +1 / -1 reach 6 squares (not one 30 away)
    fx.prayer = 0x31;
    setup();
    b.f[1].x = 40;
    combat::occupancy(b);
    aff[1][0][0] = 0x31; aff[1][0][1] = 5; aff[1][0][3] = 0x05; naff[1] = 1;     // the party's prayer, far away
    for (int k = 0; k < 5; ++k) rec[3][0xDF + k] = 12;
    combat::set_actor(b, 0);
    create::Dice d1(11), d2(11);                      // the same rolls both times
    int saved_far = 0, saved_near = 0;
    for (int k = 0; k < 200; ++k) saved_far += combat::saving_throw(b.f[3], 4, 0, d1);
    b.f[1].x = 14;                                    // 4 squares from the enemy 3 (at 19)
    combat::occupancy(b);
    for (int k = 0; k < 200; ++k) saved_near += combat::saving_throw(b.f[3], 4, 0, d2);
    CHECK(saved_near < saved_far);                    // (near: -1 on every save)
    fx.prayer = 0;
    fx.mon.poisoned = 0;
    // Cause Disease's course in a fight: the disease run out - weakness (60) and sickness (10), a step of
    // each at once (Str in use - 1, 1 HP), then every 60 / 10 rounds; at 1 HP helpless
    fx.sp.ill = 0x22; fx.sp.weak = 0x2B; fx.sp.sick = 0x2C; fx.held[3] = 0x1F;
    setup();
    rec[3][0x11] = 12; rec[3][0x1A4] = 50;
    aff[3][0][0] = 0x22; aff[3][0][1] = 1; aff[3][0][3] = 5; aff[3][0][4] = 1; naff[3] = 1;
    combat::Event tev[8];
    int ne = combat::tick(b, tev, 8);
    CHECK(!b.f[3].has(0x22) && b.f[3].has(0x2B) && b.f[3].has(0x2C) && rec[3][0x11] == 11 && b.f[3].hp() == 49 && ne == 2);
    for (int r = 0; r < 60; ++r) combat::tick(b, tev, 8);
    CHECK(b.f[3].hp() == 43 && rec[3][0x11] == 10);
    rec[3][0x1A4] = 1;
    for (int r = 0; r < 10; ++r) combat::tick(b, tev, 8);
    CHECK(b.f[3].hp() == 1 && b.f[3].has(0x1F));
    // ... and in camp (rules::disease_clock before the effects' minutes)
    {
        static party::Character pc;
        pc = party::Character{};
        pc.rec[0x11] = 14; pc.rec[0x1A4] = pc.rec[0x78] = 60;
        rules::CureFacts cf{};
        cf.ill = 0x22; cf.weak = 0x2B; cf.sick = 0x2C; cf.helpless = 0x1F;
        spells::add_affect(pc, 0x22, 30, 5, true);
        int weak = 0, hurt = 0;
        for (int k = 0; k < 30; ++k) {                // 150 minutes, 5 at a time
            const rules::DiseaseStep s = rules::disease_clock(pc, 5, cf);
            weak += s.weakened;
            hurt += s.hurt;
            magic::tick_affects(pc, 5);
        }
        CHECK(weak == 3 && hurt == 13 && pc.rec[0x11] == 11 && pc.hp() == 47);
        // one long step (a rest's): the same
        pc.rec[0x11] = 14; pc.rec[0x1A4] = 60; pc.n_affects = 0;
        spells::add_affect(pc, 0x22, 30, 5, true);
        const rules::DiseaseStep s1 = rules::disease_clock(pc, 150, cf);
        magic::tick_affects(pc, 150);
        CHECK(s1.weakened == 3 && s1.hurt == 13 && pc.has_affect(0x2B) && pc.has_affect(0x2C));
    }
    // Haste: a year older the first round of it ("ages"), not again
    fx.sp.ill = fx.sp.weak = fx.sp.sick = 0;
    setup();
    rec[1][0x76] = 20;
    aff[1][0][0] = 0x27; aff[1][0][1] = 10; aff[1][0][3] = 5; naff[1] = 1;
    combat::Event aev[8];
    CHECK(combat::start_round(b, d, aev, 8) == 1 && aev[0].ev == combat::Ev::Ages && aev[0].who == 1 && rec[1][0x76] == 21 &&
          aff[1][0][3] == 0x15);
    CHECK(combat::start_round(b, d, aev, 8) == 0 && rec[1][0x76] == 21);
}

// The second batch of fight spells (spell_facts.md 2), on made-up fighters
static void test_spells_batch2()
{
    static combat::Tables t;
    memset(&t, 0, sizeof t);
    t.ground[0x37][0] = 1; t.ground[0x37][1] = 1;
    static combat::Facts fx;
    fx = combat::Facts{};
    const uint8_t held[4] = {0x33, 0x34, 0x35, 0x1F};
    memcpy(fx.held, held, 4);
    fx.fear = 0x8E; fx.bestow = 0x24; fx.charm = 0x0B; fx.bless = 0x01;
    fx.sp = combat::SpellFx{0x0C, 0x23, 0x89, 0x04, 0x91, 0x32, 0x36, 0x8F};
    fx.mon.held_fast = 0x3A; fx.mon.hugging = 0x90;
    static uint8_t rec[4][party::kRecordSize];
    static uint8_t aff[4][combat::kMonsterAffects][party::kAffectSize];
    static uint8_t its[4][1][items::kRecordSize];
    static int naff[4];
    static combat::Battle b;
    create::Dice d(5);
    auto setup = [&]() {
        fresh_battle(b);
        b.fx = &fx;
        for (int y = 0; y < combat::kH; ++y)
            for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
        memset(rec, 0, sizeof rec);
        memset(aff, 0, sizeof aff);
        memset(its, 0, sizeof its);
        for (int i = 0; i < 4; ++i) {
            uint8_t* r = rec[i];
            r[0x196] = 1; r[0x197] = i >= 2; r[0xDE] = 1; r[0x78] = r[0x1A4] = 100; r[0xE5] = 1;
            r[0x1A5] = 12; r[0x11C] = 2; r[0x199] = 100; r[0x19A] = 50; r[0x19B] = 50;
            r[0x19E] = 1; r[0x1A0] = 1; r[0x1A2] = 9;
            r[0x11] = 12;
            for (int k = 0; k < 5; ++k) r[0xDF + k] = 30;
            naff[i] = 0;
            combat::Fighter& f = b.f[i];
            f = combat::Fighter{};
            f.rec = r; f.aff = aff[i]; f.n_aff = &naff[i]; f.max_aff = combat::kMonsterAffects;
            f.items = its[i]; f.n_items = 1;
            f.member = i < 2 ? i : -1;
            f.monster = i < 2 ? -1 : i - 2;
            f.x = 10 + i; f.y = 10; f.size = 1;
        }
        b.n = 4;
        b.party_size = 2;
        combat::occupancy(b);
    };
    static uint8_t sds[0x60 * 16];
    memset(sds, 0, sizeof sds);
    auto sp = [&](int s2, int lasts, int per, int aim, int on_save) {
        uint8_t* e = sds + s2 * 16;
        e[0] = 2; e[1] = 3; e[4] = static_cast<uint8_t>(lasts); e[5] = static_cast<uint8_t>(per);
        e[6] = static_cast<uint8_t>(aim); e[8] = static_cast<uint8_t>(on_save); e[9] = 4; e[11] = 2;
    };
    sp(0x0C, 0, 10, 4, 0);
    sp(0x0D, 0, 10, 4, 1);
    sp(0x2B, 0, 0, 4, 0);
    sp(0x52, 2, 1, 11, 1);
    sp(0x49, 0, 1, 0, 0);
    sp(0x55, 2, 1, 0, 0);
    sp(0x29, 0, 0, 9, 0);
    classes::Layout sl{};
    sl.lo = 0; sl.hi = sizeof sds; sl.spells = 0; sl.spell_count = 0x60;
    static classes::Tables st;
    CHECK(st.set(sl, sds, sizeof sds));
    combat::SpellLine out[16];
    int who[4] = {0, 1, 2, 3};
    // Enlarge (level 6: 18/00) on Strength 12; Reduce takes it (a failed save)
    setup();
    rec[0][0x10E] = 6;
    const combat::FightSpell enl{0x0C, combat::SpellDoes::Enlarge, 0, 0, 0, 0, 0, 1};
    int n = combat::cast(b, st, 0, 0x0C, enl, who + 1, 1, d, out, 16);
    CHECK(n == 1 && out[0].did == combat::Did::Word && b.f[1].has(0x0C) && aff[1][0][3] == 101 && aff[1][0][1] == 60);
    rec[1][0x11] = 18; rec[1][0x1C] = 100;
    n = combat::cast(b, st, 0, 0x0C, enl, who + 1, 1, d, out, 16);
    CHECK(n == 1 && out[0].did == combat::Did::Unaffected);
    const combat::FightSpell red{0x0D, combat::SpellDoes::Reduce, 0, 0, 0, 0, 0, 1};
    n = combat::cast(b, st, 0, 0x0D, red, who + 1, 1, d, out, 16);
    CHECK(n == 1 && !b.f[1].has(0x0C));
    // Remove Curse: the curse cured, else the cursed item off
    setup();
    aff[1][0][0] = 0x24; naff[1] = 1;
    its[1][0][0x36] = 1; its[1][0][0x34] = 1;
    const combat::FightSpell rc{0x2B, combat::SpellDoes::RemoveCurse, 0, 0, 0, 0, 0, 1, 2, 3};
    n = combat::cast(b, st, 0, 0x2B, rc, who + 1, 1, d, out, 16);
    CHECK(n == 2 && out[0].did == combat::Did::Word2 && out[1].did == combat::Did::Word && !b.f[1].has(0x24) &&
          its[1][0][0x34] == 1);
    n = combat::cast(b, st, 0, 0x2B, rc, who + 1, 1, d, out, 16);
    CHECK(n == 1 && out[0].did == combat::Did::Word3 && its[1][0][0x34] == 0 && its[1][0][0x36] == 1);
    // Confusion: confused for 2 + level rounds; its turns by d100
    setup();
    rec[0][0x10E] = 5;
    const combat::FightSpell cf{0x52, combat::SpellDoes::Confuse, 0, 0, 0, 0, 0, 1};
    n = combat::cast(b, st, 0, 0x52, cf, who + 2, 2, d, out, 16);
    CHECK(n >= 1 && b.f[2].has(0x23) == (out[0].did == combat::Did::Word));
    combat::start_round(b, d);
    int seen[9] = {};
    for (int r = 0; r < 60; ++r) {
        if (!b.f[2].has(0x23)) { aff[2][naff[2]][0] = 0x23; aff[2][naff[2]][1] = 9; ++naff[2]; }
        b.f[2].fleeing = false;
        rec[2][0x197] = 1;
        ++seen[static_cast<int>(combat::turn_effects(b, 2))];
        while (naff[2]) aff[2][--naff[2]][0] = 0;
    }
    CHECK(seen[static_cast<int>(combat::TurnFx::Confused)] > 0 && seen[static_cast<int>(combat::TurnFx::Berserk)] > 0 &&
          seen[static_cast<int>(combat::TurnFx::Enraged)] > 0 && seen[static_cast<int>(combat::TurnFx::RunsAway)] > 0);
    // Berserk: at the nearest (its own side's fighter 3? no - fighter 1 at 11), a round; then its side again
    setup();
    combat::start_round(b, d);
    aff[2][0][0] = 0x23; aff[2][0][1] = 9; naff[2] = 1;
    combat::TurnFx tf = combat::TurnFx::None;
    for (int r = 0; r < 200 && tf != combat::TurnFx::Berserk; ++r) {
        if (!b.f[2].has(0x23)) { aff[2][0][0] = 0x23; aff[2][0][1] = 9; naff[2] = 1; }
        b.f[2].fleeing = false;
        tf = combat::turn_effects(b, 2);
        if (tf != combat::TurnFx::Berserk) { naff[2] = 0; memset(aff[2], 0, sizeof aff[2]); }
    }
    CHECK(tf == combat::TurnFx::Berserk && b.f[2].has(0x89));
    combat::tick(b);
    CHECK(!b.f[2].has(0x89) && b.f[2].team() == 1);
    // Dispel Evil: the evil's attacks on the caster -7; its blow dispels them (they never save)
    setup();
    const combat::FightSpell de{0x49, combat::SpellDoes::DispelEvil, 0, 0, 0, 0, 0, 1};
    rec[0][0x10E] = 0; rec[0][0x109] = 9;
    n = combat::cast(b, st, 0, 0x49, de, who, 1, d, out, 16);
    CHECK(n == 1 && b.f[0].has(0x04) && b.f[0].has(0x91));
    rec[2][0x14B] = 1;
    b.f[0].x = 11; b.f[2].x = 12; b.f[1].x = 30;
    combat::occupancy(b);
    b.f[0].attacks[0] = 1;
    combat::Attack at = combat::attack(b, 0, 2, nullptr, d);
    CHECK(!at.hits[0].hit || (b.f[2].status() == party::Gone && at.down && !b.f[0].has(0x04)));
    // Fire shield: hot (said), the zap: one hitting it from next to it takes twice its blow
    setup();
    b.flame = 1;
    const combat::FightSpell fsh{0x55, combat::SpellDoes::FireShield, 0, 0, 0, 0, 0, 1};
    n = combat::cast(b, st, 0, 0x55, fsh, who, 1, d, out, 16);
    CHECK(n == 1 && b.f[0].has(0x32) && b.f[0].has(0x8F) && b.flame == 0);
    b.f[2].x = 11; b.f[1].x = 30;
    combat::occupancy(b);
    b.f[2].attacks[0] = 1;
    at = combat::attack(b, 2, 0, nullptr, d);
    CHECK(!at.hits[0].hit || (b.f[2].hp() == 80 && b.f[0].hp() == 90 && at.n_ev >= 2 && at.ev[0].ev == combat::Ev::Zapped));
    // Dispel Magic: a level 12 dispeller against level 1 effects (95%); the 0xFF ones stay
    setup();
    rec[0][0x10E] = 12;
    aff[3][0][0] = 0x01; aff[3][0][3] = 1;
    aff[3][1][0] = 0x40; aff[3][1][3] = 0xFF;
    naff[3] = 2;
    const combat::FightSpell dm{0x29, combat::SpellDoes::Dispel, 0, 0, 0, 0, 0, 1};
    n = combat::cast(b, st, 0, 0x29, dm, who + 3, 1, d, out, 16);
    CHECK(b.f[3].has(0x40) && (b.f[3].has(0x01) == (n == 0)));
    // Its clouds: the one next to the square aimed at ends as the round does
    CHECK(combat::lay_cloud(b, t, 20, 5, 1) && b.clouds[0].level == 1);
    b.clouds[0].rounds = 5;
    int cleared = 0;
    for (int r = 0; r < 5 && !cleared; ++r) { b.clouds[0].resisted = false; cleared = combat::dispel_clouds(b, 21, 5, 12, d); }
    CHECK(cleared == 1 && b.clouds[0].rounds == 1);
    // Dimension Door: to an empty square; a hug lets go
    setup();
    aff[0][0][0] = 0x3A; aff[0][0][3] = 0; naff[0] = 1;
    aff[3][0][0] = 0x90; aff[3][0][3] = 0; naff[3] = 1;
    CHECK(!combat::teleport(b, t, 0, 11, 10) && combat::teleport(b, t, 0, 20, 12));
    CHECK(b.f[0].x == 20 && b.who[12][20] == 1 && !b.f[0].has(0x3A) && !b.f[3].has(0x90));
    // Picking one by one: costs by size / Hit Dice; done with 2+ over the budget
    setup();
    rec[2][0xDE] = 1; rec[3][0xDE] = 4; rec[2][0xE5] = 3; rec[3][0xE5] = 1;
    CHECK(combat::pick_cost(b.f[2], true) == 1 && combat::pick_cost(b.f[3], true) == 4 &&
          combat::pick_cost(b.f[2], false) == 4 && combat::pick_cost(b.f[3], false) == 1);
    int two[2] = {2, 3};
    CHECK(!combat::picks_done(b, two, 1, 0, true) && combat::picks_done(b, two, 2, 4, true) &&
          !combat::picks_done(b, two, 2, 5, true));
    // Coughing: the rear AC 2 worse from any side (0x37 rear -> 0x35)
    fx.cough = 0x1E;
    aff[2][0][0] = 0x1E; naff[2] = 1;
    rec[2][0x19A] = 60; rec[2][0x19B] = 0x37;
    rec[0][0x199] = 0x35 - 2;                                   // hits AC 0x35 on a 2 or better... (d20 + 0x33)
    b.f[0].x = 11; b.f[2].x = 12; b.f[1].x = 30;
    combat::occupancy(b);
    int hits = 0;
    for (int r = 0; r < 40; ++r) {
        b.f[0].attacks[0] = 1;
        rec[2][0x1A4] = 100;
        hits += combat::attack(b, 0, 2, nullptr, d).any ? 1 : 0;
    }
    CHECK(hits > 30);                                           // (front AC 60 would need a 9)
    fx.cough = 0;
    // The original's bolt (curse_finish_facts.md 2.5): caster at x 10, row 10
    setup();
    t.ground[0x01][0] = 0xFF;
    for (int i = 1; i < 4; ++i) b.f[i].size = 0;
    b.f[0].x = 10; b.f[0].y = 10;
    b.indoors = true;
    combat::occupancy(b);
    int bh[16], nsg = 0;
    combat::BoltSeg sg[16];
    const bool was_fix = rules::all_fixes();
    rules::set_all(false);                                                         // the original's path
    int nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && nsg == 1 && sg[0].x1 == 20 && sg[0].y1 == 10);                 // open floor: 7 squares on
    b.ground[10][16] = 0x01;                                                         // a wall 6 squares out
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 1 && bh[0] == 0 && nsg >= 2 && sg[0].x1 == 16 && sg[1].x1 == 12);   // back: the caster hit
    b.indoors = false;                                                               // outdoors: no bounce
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && sg[nsg - 1].x1 == 20);
    // Game Fixes: exactly the range - 7 squares from the square aimed at,
    // every square passed counting (straight 2 half squares, slanted 3; a
    // square within range while half squares / 2 <= 7), the turn at a
    // wall's face free
    b.indoors = true;
    rules::set_all(true);
    b.ground[10][16] = 0x37;
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && nsg == 1 && sg[0].x1 == 20 && sg[0].y1 == 10);                 // straight: 14..20
    nh = combat::bolt_path(b, t, 0, 13, 13, 7, true, bh, 16, sg, &nsg, 16);         // slanted: 5 squares (15)
    CHECK(nh == 0 && nsg == 1 && sg[0].x1 == 18 && sg[0].y1 == 18);
    b.ground[10][16] = 0x01;                                                         // one bounce: 14, 15, then
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);         // 15 .. 11 - not the caster
    CHECK(nh == 0 && nsg == 2 && sg[0].x1 == 16 && sg[1].x0 == 16 && sg[1].x1 == 11);
    b.ground[10][12] = 0x01;                                                         // two walls: 14 15 | 15 14 13 |
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);         // 13 14 - ends at 14
    CHECK(nh == 0 && nsg == 3 && sg[1].x1 == 12 && sg[2].x1 == 14);
    b.ground[10][12] = 0x37;
    // One on the way, the wall behind it: hit going and again coming back
    b.f[1].x = 14; b.f[1].y = 10; b.f[1].size = 1;
    combat::occupancy(b);
    nh = combat::bolt_path(b, t, 0, 13, 10, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 2 && bh[0] == 1 && bh[1] == 1 && nsg == 4 && sg[3].x1 == 11);
    b.f[1].size = 0; b.f[1].x = 30;
    combat::occupancy(b);
    b.ground[10][16] = 0x37;
    // Slanted into a corner: aimed at (12, 8), on (13, 7) 3, (14, 6) 6,
    // turns at the wall (15, 5), back (14, 6) 9, (13, 7) 12, (12, 8) 15
    b.ground[5][15] = 0x01;
    nh = combat::bolt_path(b, t, 0, 12, 8, 7, true, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && nsg == 2 && sg[0].x1 == 15 && sg[0].y1 == 5 && sg[1].x1 == 12 && sg[1].y1 == 8);
    b.ground[5][15] = 0x37;
    // Two walls a square apart (the original bounces for ever there): the
    // square between passed 7 times (2 .. 14), then it ends - both ways
    b.f[0].x = 14;
    combat::occupancy(b);
    b.ground[10][10] = 0x01;
    b.ground[10][12] = 0x01;
    nh = combat::bolt_path(b, t, 0, 11, 10, 7, false, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && nsg == 8 && sg[nsg - 1].x1 == 11);
    rules::set_all(false);
    nh = combat::bolt_path(b, t, 0, 11, 10, 7, false, bh, 16, sg, &nsg, 16);
    CHECK(nh == 0 && nsg >= 1 && nsg <= 8);
    b.ground[10][10] = 0x37;
    b.ground[10][12] = 0x37;
    b.f[0].x = 10;
    combat::occupancy(b);
    rules::set_all(was_fix);
}

// Slow Poison, Spiritual Hammer, Animate Dead, Restoration
static void test_spells_batch3()
{
    static combat::Facts fx;
    fx = combat::Facts{};
    fx.mon.poisoned = 0x37; fx.mon.troll_up = 0x66;
    fx.sp.slow_poison = 0x16; fx.sp.poison_damage = 0x0F; fx.sp.hammer = 0x17; fx.sp.animated = 0x20;
    static uint8_t rec[3][party::kRecordSize];
    static uint8_t aff[3][combat::kMonsterAffects][party::kAffectSize];
    static int naff[3];
    static combat::Battle b;
    create::Dice d(9);
    fresh_battle(b);
    b.fx = &fx;
    for (int y = 0; y < combat::kH; ++y)
        for (int x = 0; x < combat::kW; ++x) b.ground[y][x] = 0x37;
    memset(rec, 0, sizeof rec);
    memset(aff, 0, sizeof aff);
    for (int i = 0; i < 3; ++i) {
        uint8_t* r = rec[i];
        r[0x196] = 1; r[0x197] = i == 2; r[0xDE] = 1; r[0x78] = r[0x1A4] = 20;
        naff[i] = 0;
        combat::Fighter& f = b.f[i];
        f = combat::Fighter{};
        f.rec = r; f.aff = aff[i]; f.n_aff = &naff[i]; f.max_aff = combat::kMonsterAffects;
        f.member = i < 2 ? i : -1;
        f.monster = i < 2 ? -1 : 0;
        f.x = 10 + i * 3; f.y = 10; f.size = 1;
    }
    b.n = 3;
    b.party_size = 2;
    combat::occupancy(b);
    static uint8_t sds[0x40 * 16];
    memset(sds, 0, sizeof sds);
    uint8_t* e = sds + 0x1A * 16;
    e[0] = 0; e[1] = 2; e[5] = 60; e[6] = 4; e[11] = 2;
    e = sds + 0x24 * 16;
    e[0] = 3; e[1] = 7; e[6] = 8; e[11] = 2;
    classes::Layout sl{};
    sl.lo = 0; sl.hi = sizeof sds; sl.spells = 0; sl.spell_count = 0x40;
    static classes::Tables st;
    CHECK(st.set(sl, sds, sizeof sds));
    combat::SpellLine out[16];
    // Slow Poison: the poisoned (dead) member gets back up with 1 hit point
    aff[1][0][0] = 0x37; aff[1][0][3] = 0xFF; naff[1] = 1;
    combat::damage(b, 1, 50);                                   // (off the field)
    rec[1][0x195] = party::Dead;
    CHECK(!b.f[1].up() && b.f[1].size == 0);
    rec[0][0x109] = 3;                                          // a 3rd level cleric
    int one = 1;
    const combat::FightSpell slow{0x1A, combat::SpellDoes::SlowPoison, 0, 0, 0, 0, 0, 1};
    int n = combat::cast(b, st, 0, 0x1A, slow, &one, 1, d, out, 16);
    CHECK(n == 2 && out[0].did == combat::Did::Word && out[1].did == combat::Did::Risen);
    CHECK(b.f[1].up() && b.f[1].hp() == 1 && b.f[1].size == 1 && b.f[1].has(0x16) && b.f[1].has(0x0F));
    // ... a hit point every 10 rounds (down to 1); run out while still poisoned: dies
    rec[1][0x1A4] = 5;
    combat::Event ev[4];
    for (int r = 0; r < 10; ++r) combat::tick(b, ev, 4);
    CHECK(b.f[1].hp() == 4 && b.f[1].has(0x0F));
    for (int k = 0; k < naff[1]; ++k)
        if (aff[1][k][0] == 0x16) { aff[1][k][1] = 2; aff[1][k][2] = 0; }
    combat::tick(b, ev, 4);
    n = combat::tick(b, ev, 4);
    CHECK(n == 1 && ev[0].ev == combat::Ev::DiesPoison && b.f[1].status() == party::Dead && !b.f[1].has(0x0F));
    // Animate Dead (by the monster): the dead member up on its side, animated
    rec[2][0x10E] = 0;
    int two = 2;
    const combat::FightSpell anim{0x24, combat::SpellDoes::Animate, 0, 0, 0, 0, 0, 1};
    rec[1][0xF7] = 0x00;
    n = combat::cast(b, st, 2, 0x24, anim, &two, 1, d, out, 16);
    CHECK(n == 2 && out[0].who == 1 && out[0].did == combat::Did::Risen && out[1].did == combat::Did::Word);
    CHECK(b.f[1].up() && b.f[1].team() == 1 && b.f[1].status() == party::Animated && b.f[1].hp() == 20 &&
          rec[1][0xF7] == 0xB3 && b.f[1].was_control == 0 && b.f[1].has(0x20) && aff[1][naff[1] - 1][3] >> 4 == 0);
    // Outside fights: the poison clock
    static party::Character ch;
    ch = party::Character{};
    rules::CureFacts cf{};
    cf.poisoned = 0x37; cf.slow_poison = 0x16; cf.poison_damage = 0x0F;
    ch.rec[0x1A4] = 10; ch.rec[0x195] = party::Okay;
    ch.affects[0][0] = 0x37; ch.affects[0][3] = 0xFF;
    ch.affects[1][0] = 0x16; ch.affects[1][1] = 120; ch.affects[1][3] = 0xFF;
    ch.affects[2][0] = 0x0F; ch.affects[2][1] = 10; ch.affects[2][3] = 0xFF;
    ch.n_affects = 3;
    CHECK(!rules::poison_clock(ch, 35, cf) && ch.rec[0x1A4] == 7);
    magic::tick_affects(ch, 35);
    CHECK(ch.n_affects == 3 && ch.affects[2][1] == 5 && ch.affects[1][1] == 85);
    CHECK(!rules::poison_clock(ch, 1, cf) && ch.rec[0x1A4] == 7);
    magic::tick_affects(ch, 1);
    CHECK(ch.affects[2][1] == 4);
    CHECK(!rules::poison_clock(ch, 4, cf) && ch.rec[0x1A4] == 6);
    magic::tick_affects(ch, 4);
    CHECK(ch.n_affects == 3 && ch.affects[2][1] == 10);
    CHECK(rules::poison_clock(ch, 200, cf) && ch.rec[0x195] == party::Dead && ch.n_affects == 1);
    // Secret / Darkness / Treasures: run out, the damage renews 0x1A instead (one
    // point, then none); with the fixes as the others
    {
        cf.poison_renew = 0x1A;
        for (int fx = 0; fx < 2; ++fx) {
            rules::set_all(fx == 1);
            ch = party::Character{};
            ch.rec[0x1A4] = 10; ch.rec[0x195] = party::Okay;
            ch.affects[0][0] = 0x37; ch.affects[0][3] = 0xFF;
            ch.affects[1][0] = 0x16; ch.affects[1][1] = 120; ch.affects[1][3] = 0xFF;
            ch.affects[2][0] = 0x0F; ch.affects[2][1] = 10; ch.affects[2][3] = 0xFF;
            ch.n_affects = 3;
            CHECK(!rules::poison_clock(ch, 35, cf) && ch.rec[0x1A4] == (fx ? 7 : 9));
            magic::tick_affects(ch, 35);
            CHECK(fx ? ch.n_affects == 3 && ch.affects[2][0] == 0x0F : ch.n_affects == 2);
        }
        rules::set_all(true);
        ch = party::Character{};
        ch.affects[0][0] = 0x37; ch.affects[1][0] = 0x16; ch.affects[1][1] = 120;
        ch.affects[2][0] = 0x0F; ch.affects[2][1] = 10; ch.n_affects = 3; ch.rec[0x1A4] = 10;
        rules::set_all(false);
        CHECK(!rules::poison_clock(ch, 12, cf) && ch.rec[0x1A4] == 9 && ch.affects[2][0] == 0x1A);
        magic::tick_affects(ch, 12);
        CHECK(ch.affects[2][1] == 8);
        cf.poison_renew = 0;
        rules::set_all(true);
    }
    // Constitution: the Girdle of the Dwarves rebuilds the hit points; 20+ heals
    {
        static party::Character gc;
        gc = party::Character{};
        rules::ItemFacts gf{};
        gf.con_regen_fx = 0x3E;
        for (int k = 0; k < 8; ++k) gf.max_hd[k] = 9;
        gc.rec[0x109 + 2] = 5;                               // a 5th level fighter
        gc.rec[0x195] = party::Okay;
        gc.rec[0x18] = gc.rec[0x19] = 18;
        gc.rec[0x12C] = 40;
        gc.rec[0x78] = 60;                                   // 40 + 5 x 4
        gc.rec[0x1A4] = 50;
        gc.items[0][0x3E] = 0x86;                            // code 6: Con +1, Cha -1
        gc.items[0][0x34] = 1;
        gc.n_items = 1;
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 19 && gc.rec[0x78] == 65 && gc.rec[0x1A4] == 55 && gc.n_affects == 0);
        gc.items[0][0x34] = 0;
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 18 && gc.rec[0x78] == 60 && gc.rec[0x1A4] == 50);
        // A PoolRad import (0xE6 = its hit dice, no former class): the original
        // counts no level - the hit points drop to the dice rolled (DOSBox);
        // Game Fixes' Imported Hit Points counts them all
        gc.rec[0xE5] = gc.rec[0xE6] = 5;
        gc.items[0][0x34] = 1;
        rules::set_fixes_off(1ull << rules::kFixImportHp);
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 19 && gc.rec[0x78] == 40 && gc.rec[0x1A4] == 30);
        rules::set_fixes_off(0);
        gc.items[0][0x34] = 0;
        gc.rec[0x19] = 18; gc.rec[0x78] = 60; gc.rec[0x1A4] = 50;
        rules::stats(gc, gf);
        gc.rec[0x78] = 60; gc.rec[0x1A4] = 50;
        gc.items[0][0x34] = 1;
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 19 && gc.rec[0x78] == 65 && gc.rec[0x1A4] == 55);
        gc.items[0][0x34] = 0;
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 18 && gc.rec[0x78] == 60 && gc.rec[0x1A4] == 50);
        gc.rec[0xE5] = gc.rec[0xE6] = 0;
        gc.rec[0x1A4] = 3;
        gc.rec[0x18] = gc.rec[0x19] = 19;
        gc.rec[0x78] = 65;
        gc.items[0][0x34] = 1;
        rules::stats(gc, gf);                                // 20: the healing effect, 60 at a time
        CHECK(gc.rec[0x19] == 20 && gc.rec[0x78] == 65 && gc.rec[0x1A4] == 3 && gc.n_affects == 1 &&
              gc.affects[0][0] == 0x3E && gc.affects[0][1] == 60);
        CHECK(rules::con_regen(gc, 130, gf) == 2 && gc.rec[0x1A4] == 5);
        magic::tick_affects(gc, 130);
        CHECK(gc.n_affects == 1 && gc.affects[0][1] == 50);
        CHECK(rules::con_regen(gc, 49, gf) == 0);
        magic::tick_affects(gc, 49);
        CHECK(gc.affects[0][1] == 1);
        gc.items[0][0x34] = 0;
        rules::stats(gc, gf);
        CHECK(gc.rec[0x19] == 19 && gc.n_affects == 0);
        // a ranger who hasn't changed class: a level more; a magic-user 16+: 2 a level
        gc = party::Character{};
        gc.rec[0x109 + 4] = 3;
        gc.rec[0x109 + 5] = 3;
        gc.rec[0x18] = gc.rec[0x19] = 16;
        gc.rec[0x12C] = 20;
        gc.rec[0x78] = 20;
        gc.rec[0x1A4] = 20;
        gc.items[0][0x3E] = 0x86;
        gc.items[0][0x34] = 1;
        gc.n_items = 1;
        rules::stats(gc, gf);                                // Con 17: ranger 4 x 3 = 12, magic-user 3 x 2 = 6 -> 18 / 2
        CHECK(gc.rec[0x19] == 17 && gc.rec[0x78] == 29 && gc.rec[0x1A4] == 29);
    }
    // Spiritual Hammer: in hand while the effect lasts
    static party::Character hc;
    hc = party::Character{};
    static items::Names nm;
    rules::ItemFacts itf{};
    itf.hammer_fx = 0x17; itf.hammer_type = 20; itf.hammer_word = 20; itf.hammer_word2 = 243;
    CHECK(!rules::keep_hammer(hc, nm, itf) && hc.n_items == 0);
    hc.affects[0][0] = 0x17; hc.n_affects = 1;
    CHECK(rules::keep_hammer(hc, nm, itf) && hc.n_items == 1 && hc.items[0][0x2E] == 20 && hc.items[0][0x34] == 1 &&
          hc.items[0][0x31] == 243 && hc.items[0][0x32] == 1);
    CHECK(!rules::keep_hammer(hc, nm, itf) && hc.n_items == 1);
    hc.n_affects = 0;
    CHECK(!rules::keep_hammer(hc, nm, itf) && hc.n_items == 0);
    // Restoration: the lost hit points shared by the lost levels back
    static party::Character rc;
    rc = party::Character{};
    rc.rec[0xE7] = 2; rc.rec[0xE8] = 10; rc.rec[0x78] = 20; rc.rec[0x1A4] = 15; rc.rec[0x12C] = 20;
    CHECK(create::restore(rc, st) && rc.rec[0xE7] == 1 && rc.rec[0xE8] == 5 && rc.rec[0x78] == 25 && rc.rec[0x1A4] == 20);
    rc.rec[0xE7] = 0;
    CHECK(!create::restore(rc, st));
    // Detect Magic: "* " before magic and cursed items' names
    uint8_t it[items::kRecordSize] = {};
    char nmout[48];
    nm.detect = true;
    it[0x32] = 1;
    nm.name(items::Item{it}, nmout, sizeof nmout);
    CHECK(nmout[0] == '*');                                      // (no words here: the space trimmed)
    it[0x32] = 0;
    it[0x33] = 0xFF;                                            // (-1: no star - the original tests it signed)
    nm.name(items::Item{it}, nmout, sizeof nmout);
    CHECK(nmout[0] != '*');
    it[0x36] = 1;
    nm.name(items::Item{it}, nmout, sizeof nmout);
    CHECK(nmout[0] == '*');                                      // (no words here: the space trimmed)
    nm.detect = false;
    // A Ring of Wizardry readied: magic-user levels 1-3 doubled
    rc.rec[0x137] = 2; rc.rec[0x138] = 1; rc.rec[0x139] = 0; rc.rec[0x13A] = 1;
    classes::wizardry(rc, st, true);
    CHECK(rc.rec[0x137] == 4 && rc.rec[0x138] == 2 && rc.rec[0x139] == 0 && rc.rec[0x13A] == 1);
}

// The box art's thumbnails: a JPEG at a quarter of its size from its
// blocks' low coefficients (progressive: the first scans; baseline), then
// scaled to fill a rectangle
struct ThumbOut {
    uint8_t px[(kThumbW / 4) * (kThumbH / 4) * 3];
    int     rows = 0;
    bool    in_order = true;
};
static void thumb_check(const uint8_t* data, size_t n, bool progressive)
{
    dax::MemorySource src(data, static_cast<uint32_t>(n));
    jthumb::Info in;
    CHECK(jthumb::probe(src, in) && in.width == kThumbW && in.height == kThumbH && in.progressive == progressive);
    static ThumbOut o;
    o = ThumbOut{};
    const bool ok = jthumb::decode(
        src,
        [](int y, const uint8_t* rgb, int w, void* ctx) {
            ThumbOut& t = *static_cast<ThumbOut*>(ctx);
            if (y != t.rows || w != kThumbW / 4) t.in_order = false;
            if (y < kThumbH / 4) memcpy(t.px + y * w * 3, rgb, static_cast<size_t>(w) * 3);
            ++t.rows;
            return true;
        },
        &o, &in);
    CHECK(ok && in.out_w == kThumbW / 4 && in.out_h == kThumbH / 4 && in.shape && o.in_order && o.rows == kThumbH / 4);
    // The luma close (its quarters come from the blocks' own coefficients);
    // the colours looser (the chroma is the blocks' averages, blended)
    long sum = 0, ysum = 0;
    for (size_t i = 0; i < sizeof o.px; ++i) sum += std::abs(static_cast<int>(o.px[i]) - kThumbQuarter[i]);
    for (size_t i = 0; i + 2 < sizeof o.px; i += 3) {
        const int ya = (77 * o.px[i] + 150 * o.px[i + 1] + 29 * o.px[i + 2]) >> 8;
        const int yb = (77 * kThumbQuarter[i] + 150 * kThumbQuarter[i + 1] + 29 * kThumbQuarter[i + 2]) >> 8;
        ysum += std::abs(ya - yb);
    }
    const double mean = static_cast<double>(sum) / sizeof o.px, ymean = static_cast<double>(ysum) * 3 / sizeof o.px;
    CHECK(ymean < 3.0 && mean < 15.0);
    if (!(ymean < 3.0 && mean < 15.0))
        printf("  thumb %s: luma %.2f, all %.2f\n", progressive ? "progressive" : "baseline", ymean, mean);
}

struct FitOut {
    int rows = 0, w = 0;
    bool flat = true, in_order = true;
};
static void test_thumb()
{
    thumb_check(kThumbProg, sizeof kThumbProg, true);
    thumb_check(kThumbBase, sizeof kThumbBase, false);
    // Not a JPEG
    const uint8_t junk[16] = {1, 2, 3};
    dax::MemorySource js(junk, sizeof junk);
    jthumb::Info ji;
    CHECK(!jthumb::probe(js, ji));
    // Fit: a flat picture stays flat, every row comes once, in order (up and down)
    for (int pass = 0; pass < 2; ++pass) {
        const int sw = 50, sh = 30, tw = pass ? 31 : 120, th = pass ? 11 : 90;
        static jthumb::Fit fit;
        static FitOut fo;
        fo = FitOut{};
        CHECK(fit.begin(sw, sh, tw, th,
                        [](int y, const uint8_t* rgb, int w, void* ctx) {
                            FitOut& f = *static_cast<FitOut*>(ctx);
                            if (y != f.rows) f.in_order = false;
                            ++f.rows;
                            f.w = w;
                            for (int i = 0; i < w; ++i)
                                if (rgb[i * 3] != 90 || rgb[i * 3 + 1] != 160 || rgb[i * 3 + 2] != 30) f.flat = false;
                            return true;
                        },
                        &fo));
        uint8_t line[50 * 3];
        for (int i = 0; i < sw; ++i) {
            line[i * 3] = 90;
            line[i * 3 + 1] = 160;
            line[i * 3 + 2] = 30;
        }
        for (int y = 0; y < sh; ++y) CHECK(fit.add(line));
        CHECK(fit.finish());
        CHECK(fo.rows == th && fo.w == tw && fo.flat && fo.in_order);
    }
}

// The Companion's Drained (Tom, 2026-11-10): a character drained before the
// session - as its game saved it - counts (synthetic records)
static void test_drained()
{
    // PoolRad: its lost levels at 0x74
    uint8_t pool[party::kPoolRecordSize] = {};
    party::Character pc;
    party::from_pool(pool, pc.rec);
    CHECK(!create::drained(pc));
    pool[0x74] = 1;
    party::from_pool(pool, pc.rec);
    CHECK(create::drained(pc));
    // Curse's own layout: 0xE7
    party::Character cc;
    cc.rec[0x109 + 2] = 5;
    CHECK(!create::drained(cc));
    cc.rec[0xE7] = 2;
    CHECK(create::drained(cc));
    // Darkness: a class below its best level (record 0x15F on)
    uint8_t dk[party::kDarknessRecordSize] = {};
    party::Character dc;
    party::from_darkness(dk, dc);
    CHECK(!create::drained(dc));
    dc.rec[0x109 + 2] = 7;
    dc.ext[party::kExtBestLevels + 2] = 7;
    CHECK(!create::drained(dc));
    dc.ext[party::kExtBestLevels + 2] = 9;
    CHECK(create::drained(dc));
    // (as Darkness saved it: the best levels at its record's 0x15F)
    dk[0x15F + 2] = 9;
    party::Character dc2;
    party::from_darkness(dk, dc2);
    CHECK(dc2.ext[party::kExtBestLevels + 2] == 9 && create::drained(dc2));
    // PoolRad's NPCs: 0xFF in the lost bytes (a monster record's filler -
    // Dirten, Tom 2026-11-11) is never Drained; with Game Fixes it counts
    // as none (the original's 255 levels without them)
    pool[0x74] = 0xFF;
    pool[0x75] = 0xFF;
    party::Character npc;
    party::from_pool(pool, npc.rec);
    CHECK(!create::drained(npc));
    npc.rec[0xE7] = 250;
    CHECK(!create::drained(npc));
    rules::set_all(true);
    CHECK(rules::lost_levels(0xFF) == 0 && rules::lost_levels(2) == 2);
    rules::set_all(false);
    CHECK(rules::lost_levels(0xFF) == 0xFF);
    rules::set_all(true);
}

// The Game Fixes' and the AD&D 1E Rules' switches (v0.209.0, Tom 2026-11-17:
// "each a switch"): the tables in their enums' order, names unique and
// short enough for a key, every entry some game's; each switch off alone
// turns off itself only; set_all / all_fixes
// VACE movies (vace.h; claude/vace_facts.md) on synthetic files: an ACF of
// colours, a rate, frames and a fade; a BMA of two chunks (a full frame,
// a frame changing a few pixels, an empty one) - the frames' pixels, the
// steps' times, the EGA pairs, the dissolve's order, a key ending it
struct VaceScreen : vace::Screen {
    uint8_t px[320 * 200] = {};
    uint8_t dac[256][3] = {};
    int song_n = -1, colours = 0;
    void put(int x, int y, uint8_t v) override { px[y * 320 + x] = v; }
    uint8_t get(int x, int y) const override { return px[y * 320 + x]; }
    void colour(int i, uint8_t r, uint8_t g, uint8_t b) override { dac[i][0] = r; dac[i][1] = g; dac[i][2] = b; ++colours; }
    void song(int n) override { song_n = n; }
};

static void acf_rec(Bytes& a, uint8_t type, std::initializer_list<uint8_t> args)
{
    a.push_back(static_cast<uint8_t>(2 + args.size()));
    a.push_back(type);
    for (uint8_t v : args) a.push_back(v);
}

// A chunk: its frames' bytes after the header (each starts with w, h)
static void bma_chunk(Bytes& b, const std::vector<Bytes>& frames)
{
    const uint32_t start = static_cast<uint32_t>(b.size());
    uint32_t size = 6 + 4 * static_cast<uint32_t>(frames.size());
    for (const Bytes& f : frames) size += static_cast<uint32_t>(f.size());
    for (int k = 0; k < 4; ++k) b.push_back(static_cast<uint8_t>(size >> (8 * k)));
    put16(b, static_cast<uint32_t>(frames.size()));
    uint32_t off = 6 + 4 * static_cast<uint32_t>(frames.size());
    for (const Bytes& f : frames) {
        for (int k = 0; k < 4; ++k) b.push_back(static_cast<uint8_t>(off >> (8 * k)));
        off += static_cast<uint32_t>(f.size());
    }
    for (const Bytes& f : frames) b.insert(b.end(), f.begin(), f.end());
    CHECK(b.size() - start == size);
}

static void test_vace()
{
    // Frame A: every line - x 0, 241 pixels of colour 5 (runs of 128 + 113),
    // then x 241 (flags 0x81: +256? no - bit 0 clear, last) 79 pixels: a
    // literal 3, 76 of colour 6
    Bytes fa;
    put16(fa, 320);
    put16(fa, 200);
    for (int y = 0; y < 200; ++y) {
        fa.push_back(static_cast<uint8_t>(y));
        fa.insert(fa.end(), {0, 0, 241, 4, 0xFF, 5, 0xE1, 5});
        fa.insert(fa.end(), {241, 0x80, 79, 6, 0x04, 7, 8, 9, 0x97, 6});
    }
    fa.push_back(0xFF);
    // Frame B: line 10 only, x 256 + 4 (flags 1 | 0x80), 2 pixels of colour 1
    Bytes fb;
    put16(fb, 320);
    put16(fb, 200);
    fb.insert(fb.end(), {10, 4, 0x81, 2, 2, 0x03, 1, 0xFF});
    Bytes fe;
    put16(fe, 320);
    put16(fe, 200);
    fe.push_back(0xFF);
    Bytes bma;
    bma_chunk(bma, {fa, fb});
    bma_chunk(bma, {fe});
    Bytes acf;
    acf_rec(acf, 8, {0, 1, '3', 'P', ' ', ' '});        // (the song "P3": high byte first)
    acf_rec(acf, 9, {});
    acf_rec(acf, 0, {1, 0});                            // (rate 1: 261 ticks)
    acf_rec(acf, 2, {63, 5, 0, 0});                     // (colour 5: red 63 - bytes red, index, blue, green)
    acf_rec(acf, 2, {0, 6, 42, 21});                    // (colour 6: blue 42, green 21)
    acf_rec(acf, 3, {});
    acf_rec(acf, 3, {});                                // (a rate-1 step after the first)
    acf_rec(acf, 0, {16, 0});                           // (rate 16: 16 ticks)
    acf_rec(acf, 3, {});
    acf_rec(acf, 0, {1, 0});
    acf_rec(acf, 11, {});
    acf_rec(acf, 1, {});
    dax::MemorySource src(bma.data(), static_cast<uint32_t>(bma.size()));
    static vace::Player p;
    static VaceScreen s;
    CHECK(vace::open(p, acf.data(), static_cast<uint32_t>(acf.size()), src, true, true));
    CHECK(p.chunks == 2 && p.frames[0] == 2 && p.frames[1] == 1);
    uint32_t next = 0;
    CHECK(vace::run(p, 1000, src, s, &next));
    CHECK(s.song_n == 3);
    CHECK(s.px[0] == 5 && s.px[240] == 5 && s.px[241] == 7 && s.px[243] == 9 && s.px[244] == 6 && s.px[319 + 199 * 320] == 6);
    CHECK(s.dac[5][0] == 63 && s.dac[6][1] == 21 && s.dac[6][2] == 42);
    CHECK(next == 1000 + 3584);                         // (261 x 13.731 ms)
    CHECK(vace::run(p, next - 1, src, s, &next) && s.px[10 * 320 + 260] == 6);
    CHECK(vace::run(p, next, src, s, &next) && s.px[10 * 320 + 260] == 1 && s.px[10 * 320 + 261] == 1 && s.px[10 * 320 + 262] == 6);
    CHECK(next == 4584 + 220);                          // (16 ticks: 219.7 ms)
    CHECK(vace::run(p, next, src, s, &next));           // (the empty frame: nothing drawn)
    CHECK(next == 4804 + 3584);                         // (the fade waits a rate-1 step)
    // The fade: 6 colours on screen (1, 5, 6, 7, 8, 9) - a retrace, then a
    // retrace before reading each of the 6 (places 0-5: bit 4 clear) - then
    // 63 steps (colour 5's red to colour 0's 0), a retrace each
    const uint32_t t0 = next;
    CHECK(vace::run(p, t0, src, s, &next) && p.fading == 1 && p.n_used == 6 && p.waits0 == 7 && p.steps == 63);
    CHECK(vace::run(p, t0 + 113, src, s, &next) && s.dac[5][0] == 63);   // (7 retraces, then the step's own)
    CHECK(vace::run(p, t0 + 115, src, s, &next) && s.dac[5][0] == 62);   // (the first step)
    CHECK(!vace::run(p, t0 + 2000, src, s, &next));     // (the fade done, the screen cleared, the end)
    CHECK(s.dac[5][0] == 0 && s.px[0] == 0 && s.px[64000 - 1] == 0 && s.song_n == 0);
    // No sound: 62 / rate ticks of 54.925 ms, no song
    CHECK(vace::open(p, acf.data(), static_cast<uint32_t>(acf.size()), src, true, false));
    s.song_n = -1;
    CHECK(vace::run(p, 0, src, s, &next) && s.song_n == -1 && next == 62 * 54925 / 1000 + 1);
    // The clock counts from the movie's start: a board up for days (ms near the wrap) times it the same
    CHECK(vace::open(p, acf.data(), static_cast<uint32_t>(acf.size()), src, true, true));
    CHECK(vace::run(p, 0xFFFFF000u, src, s, &next) && next == 0xFFFFF000u + 3584);
    CHECK(vace::run(p, next, src, s, &next) && next == 0xFFFFF000u + 3584 + 220);
    // A key: the end, the song stopped
    vace::stop(p, s);
    CHECK(!vace::run(p, next, src, s, &next));
    {
        // Keys (VACE [0x89E]): off at the start; a press while off is held and ends the movie at record 13
        // (INTRO: after its first picture); 14 turns them off again (FINAL: never on)
        Bytes ak;
        acf_rec(ak, 14, {});
        acf_rec(ak, 0, {1, 0});
        acf_rec(ak, 3, {});
        acf_rec(ak, 3, {});
        acf_rec(ak, 13, {});
        acf_rec(ak, 3, {});
        acf_rec(ak, 1, {});
        static vace::Player q;
        CHECK(vace::open(q, ak.data(), static_cast<uint32_t>(ak.size()), src, true, true));
        uint32_t nx = 0;
        CHECK(vace::run(q, 0, src, s, &nx) && !q.keys);
        CHECK(!vace::press(q));                            // (held: the movie goes on)
        CHECK(vace::run(q, nx - 1, src, s, &nx));
        CHECK(!vace::run(q, nx, src, s, &nx) && q.ended && q.fr == 0 && q.seq == 1);   // (the 2nd frame, then 13: the end)
        CHECK(vace::open(q, ak.data(), static_cast<uint32_t>(ak.size()), src, true, true));
        CHECK(vace::run(q, 0, src, s, &nx) && vace::run(q, nx, src, s, &nx) && q.keys);  // (no key: on past 13)
        CHECK(vace::press(q));                             // (now a key ends it at once)
    }
    // EGA: two colours a pixel (x + y even: the lower), the dissolve
    uint8_t pal[256][3] = {}, pr[256][2];
    pal[1][0] = 63; pal[1][1] = 63; pal[1][2] = 63;     // (white: 15 / 15)
    pal[2][0] = 42;                                     // (EGA red 4)
    pal[3][0] = 21; pal[3][1] = 21; pal[3][2] = 42;     // (8 and 9's average: 8 / 9)
    vace::ega_pairs(pal, pr);
    CHECK(pr[0][0] == 0 && pr[0][1] == 0);
    CHECK(pr[1][0] == 15 && pr[1][1] == 15);
    CHECK(pr[2][0] == 4 && pr[2][1] == 4);
    CHECK(pr[3][0] == 8 && pr[3][1] == 9);
    // The dissolve's register: 2^17 - 1 states, then back to 1; every
    // pixel of 320 x 200 once (with 0, 0 first)
    uint32_t st = 1, period = 0;
    static uint8_t hit[320 * 200];
    memset(hit, 0, sizeof hit);
    hit[0] = 1;
    int pixels = 1;
    do {
        st = vace::lfsr_next(st);
        ++period;
        const uint32_t x = st >> 8, y = st & 0xFF;
        if (x < 320 && y < 200 && !hit[y * 320 + x]) { hit[y * 320 + x] = 1; ++pixels; }
    } while (st != 1 && period < 200000);
    CHECK(period == 131071 && pixels == 64000);
    CHECK(vace::open(p, acf.data(), static_cast<uint32_t>(acf.size()), src, false, true));
    memset(s.px, 0, sizeof s.px);
    s.colours = 0;
    CHECK(vace::run(p, 0, src, s, &next));
    CHECK(s.colours == 0);                              // (EGA: no palette)
    CHECK(vace::run(p, 3584, src, s, &next) && vace::run(p, 3804, src, s, &next));
    CHECK(s.px[0] == 4 && s.px[1] == 4);                // (colour 5, red 63: EGA red 4 both - nearer than 12 + 4 with its spread)
    memset(s.px, 1, sizeof s.px);
    CHECK(vace::run(p, 3804 + 3584, src, s, &next) && p.fading == 2);
    int left = 0;
    for (int i = 0; i < 64000; ++i) left += s.px[i] != 0;
    CHECK(left == 64000 - 1066 && s.px[0] == 0);        // (the first batch: 64000 / 60 pixels, 0, 0 first)
    CHECK(!vace::run(p, 3804 + 3584 + 60 * 15, src, s, &next));
}

static void test_fix_switches()
{
    for (int k = 0; k < rules::kFixCount; ++k) {
        const rules::FixInfo& f = rules::fix_info(k);
        CHECK(f.id == k);
        CHECK(f.name && f.name[0] && strlen(f.name) <= 26);
        CHECK(f.help && strlen(f.help) > 20);
        CHECK(f.games != 0);
        for (int j = 0; j < k; ++j) CHECK(strcmp(f.name, rules::fix_info(j).name) != 0);
        rules::FixSet one;
        one.set(k, true);
        rules::set_fixes_off(one);
        for (int j = 0; j < rules::kFixCount; ++j) CHECK(rules::fix(static_cast<rules::Fix>(j)) == (j != k));
        CHECK(!rules::all_fixes());
    }
    uint16_t bits = 0;
    for (int k = 0; k < rules::kAdndCount; ++k) {
        const rules::AdndInfo& a = rules::adnd_info(k);
        CHECK(a.bit && !(a.bit & (a.bit - 1)) && !(bits & a.bit));
        bits = static_cast<uint16_t>(bits | a.bit);
        CHECK(a.name && a.name[0] && strlen(a.name) <= 26 && a.games && a.help);
        rules::set_adnd(static_cast<uint16_t>(rules::kAdndAll & ~a.bit));
        for (int j = 0; j < rules::kAdndCount; ++j) CHECK(rules::adnd(rules::adnd_info(j).bit) == (j != k));
    }
    CHECK(bits == rules::kAdndAll);
    rules::set_all(false);
    CHECK(!rules::all_fixes() && !rules::adnd(rules::kAdndThrown) && !rules::fix(rules::kFixSaves));
    rules::set_all(true);
    CHECK(rules::all_fixes() && rules::adnd(rules::kAdndAll) == true && rules::fixes_off() == 0);
}

// Scroll bundles (bundle.h): Secret's - made, added to, halved (the first
// half to the new item, one left = that scroll), a spell off the first scroll
// holding it, a used-up scroll out, the last two back to one scroll; saved as
// the bundle's record and its scrolls' (67 bytes) and read back; the weight
// (the original's weight word x count, Bundle Weight one a scroll), price,
// name; the Enhancement's marked bundles in a 63-byte file
static void secret_scroll(uint8_t* r, uint8_t a, uint8_t b, uint8_t c, int value)
{
    memset(r, 0, items::kRecordSize);
    r[0x2E] = 0x27;
    r[0x3C] = a;
    r[0x3D] = b;
    r[0x3E] = c;
    r[0x2F] = static_cast<uint8_t>(99 + (a != 0) + (b != 0) + (c != 0));     // "N Spells"
    r[0x31] = 39;
    r[0x32] = 1;
    r[0x37] = 1;
    r[0x3A] = static_cast<uint8_t>(value);
    r[0x3B] = static_cast<uint8_t>(value >> 8);
}
static void test_bundles()
{
    bundle::clear();
    bundle::configure(true, false);
    CHECK(bundle::on() && bundle::kind() == bundle::Kind::Secret);
    party::Character ch;
    secret_scroll(ch.items[0], 9, 10, 0, 300);
    secret_scroll(ch.items[1], 11, 0, 0, 200);
    secret_scroll(ch.items[2], 9, 0, 0, 100);
    ch.n_items = 3;
    uint8_t* b = ch.items[0];
    CHECK(bundle::make(b));
    CHECK(bundle::is(b) && b[0x2E] == 0x49 && b[0x31] == 0x4D && b[0x2F] == 0x27 && b[0x39] == 1 && b[0x3C] == 0);
    CHECK(bundle::count(b) == 1 && bundle::scroll(b, 0)[0x3C] == 9);
    CHECK(bundle::add(b, ch.items[1]) && bundle::add(b, ch.items[2]) && b[0x39] == 3);
    b[0x3A] = static_cast<uint8_t>(600 & 0xFF);
    b[0x3B] = static_cast<uint8_t>(600 >> 8);
    b[0x37] = 3;
    rules::remove_item(ch, 2);
    rules::remove_item(ch, 1);
    // The weight: 3 x 3 (the original's), 3 with Bundle Weight
    rules::set_fixes(false);
    CHECK(rules::carried_weight(b) == 9);
    rules::set_fixes(true);
    CHECK(rules::carried_weight(b) == 3);
    rules::ItemFacts f{};
    f.sell_secret = true;
    f.sell_keep = 0x49;
    CHECK(rules::sell_value(b, f) == 300);
    items::Names names;
    char nm[48];
    names.name(items::Item{b}, nm, sizeof nm);
    CHECK(strcmp(nm, "Bundle of 3 Scrolls") == 0);
    // Saved and read back: the bundle's record (no id, count 3), its scrolls
    uint8_t file[4 * party::kSecretItemSize];
    CHECK(bundle::file_records(b) == 4);
    bundle::file_record(b, file, party::kSecretItemSize);
    CHECK(file[0x08] == 0 && file[0x09] == 0 && file[0x39] == 3 && file[0x2E] == 0x49);
    for (int k = 0; k < 3; ++k) {
        memset(file + (k + 1) * party::kSecretItemSize, 0, party::kSecretItemSize);
        memcpy(file + (k + 1) * party::kSecretItemSize, bundle::scroll(b, k), items::kRecordSize);
    }
    party::Character back;
    dax::MemorySource src(file, sizeof file);
    party::read_items(src, back, party::kSecretItemSize);
    CHECK(back.n_items == 1 && bundle::is(back.items[0]) && bundle::count(back.items[0]) == 3);
    CHECK(bundle::id_of(back.items[0]) != bundle::id_of(b) && bundle::scroll(back.items[0], 1)[0x3C] == 11);
    // Another game reading Secret's files leaves the bundle out, its scrolls too (Darkness's import)
    bundle::configure(false, true);
    party::Character dk;
    party::read_items(src, dk, party::kSecretItemSize);
    CHECK(dk.n_items == 0);
    bundle::configure(true, false);
    // A spell off the first scroll with it: Sleep (9) from the first, then
    // the third's (used up - out); Halve the two left: one each
    CHECK(!bundle::remove_spell(b, 9, 0x2F, 100) && bundle::scroll(b, 0)[0x3C] == 0 && bundle::count(b) == 3);
    CHECK(!bundle::remove_spell(b, 9, 0x2F, 100) && bundle::count(b) == 2 && b[0x39] == 2);
    CHECK(b[0x37] == 3);                    // (the weight word as it was - the original's)
    CHECK(rules::halve(ch, 0) && ch.n_items == 2);
    CHECK(!bundle::is(ch.items[0]) && !bundle::is(ch.items[1]));
    CHECK(ch.items[1][0x3D] == 10 && ch.items[0][0x3C] == 11);      // (the first half the new item, after it)
    // A bundle of 5 halved: 2 go (a bundle), 3 stay
    secret_scroll(ch.items[0], 1, 0, 0, 10);
    CHECK(bundle::make(ch.items[0]));
    for (int k = 2; k <= 5; ++k) {
        uint8_t s5[items::kRecordSize];
        secret_scroll(s5, static_cast<uint8_t>(k), 0, 0, 10);
        CHECK(bundle::add(ch.items[0], s5));
    }
    ch.items[0][0x3A] = 50;
    ch.n_items = 1;
    CHECK(rules::halve(ch, 0) && ch.n_items == 2);
    CHECK(bundle::count(ch.items[0]) == 3 && bundle::count(ch.items[1]) == 2 && ch.items[1][0x39] == 2);
    CHECK(bundle::scroll(ch.items[1], 0)[0x3C] == 1 && bundle::scroll(ch.items[0], 0)[0x3C] == 3);
    CHECK(ch.items[0][0x3A] == 30 && ch.items[1][0x3A] == 20 && ch.items[0][0x30] == 3 && ch.items[1][0x30] == 2);
    // The last two scrolls' spells used: the bundle becomes the scroll left
    CHECK(bundle::remove_spell(ch.items[1], 1, 0x2F, 100));
    CHECK(!bundle::is(ch.items[1]) && ch.items[1][0x3C] == 2);
    // Join (GAME.OVR 0x29391): a sword stays, the scrolls go into the second
    // one's bundle in the list's order; value summed, count word and weight word
    {
        party::Character j;
        memset(j.items[0], 0, items::kRecordSize);
        j.items[0][0x2E] = 0x12;
        secret_scroll(j.items[1], 1, 0, 0, 100);
        secret_scroll(j.items[2], 2, 0, 0, 200);
        secret_scroll(j.items[3], 3, 4, 0, 300);
        j.n_items = 4;
        auto scr = [](const uint8_t* x, const void*) { return x[0x2E] == 0x27 || x[0x2E] == 0x28; };
        CHECK(rules::join_scrolls(j, 0, scr, nullptr) == rules::BundleJoin::None);
        CHECK(rules::join_scrolls(j, 2, scr, nullptr) == rules::BundleJoin::Joined);
        CHECK(j.n_items == 2 && bundle::is(j.items[1]) && j.items[1][0x39] == 3 && j.items[1][0x30] == 3);
        CHECK(j.items[1][0x37] == 3 && (j.items[1][0x3A] | j.items[1][0x3B] << 8) == 600);
        CHECK(bundle::scroll(j.items[1], 0)[0x3C] == 2 && bundle::scroll(j.items[1], 1)[0x3C] == 1 &&
              bundle::scroll(j.items[1], 2)[0x3C] == 3);
        CHECK(rules::join_scrolls(j, 1, scr, nullptr) == rules::BundleJoin::None);    // (nothing else)
        for (int k = 3; k < 10; ++k) CHECK(bundle::add(j.items[1], bundle::scroll(j.items[1], 0)));
        CHECK(rules::join_scrolls(j, 1, scr, nullptr) == rules::BundleJoin::Limit);
    }
    // The ring of fire resistance's damage (GAME.OVR 0x1266B): 2 a die off, at least 1 a die; the
    // original's byte turns a one-die 1 into 255 (Fire Ring Damage off)
    CHECK(combat::fire_ring_damage(10, 2) == 6 && combat::fire_ring_damage(5, 2) == 2);
    CHECK(combat::fire_ring_damage(1, 1) == 1);
    rules::set_fixes(false);
    CHECK(combat::fire_ring_damage(1, 1) == 255 && combat::fire_ring_damage(10, 2) == 6);
    rules::set_fixes(true);
    // Garbage: only what the party holds stays
    auto live = [](uint16_t id, void* ctx) {
        const party::Character* c = static_cast<const party::Character*>(ctx);
        for (int k = 0; k < c->n_items; ++k)
            if (bundle::stored(c->items[k]) && bundle::id_of(c->items[k]) == id) return true;
        return false;
    };
    bundle::gc(live, &ch);
    CHECK(bundle::count(ch.items[0]) == 3 && bundle::count(back.items[0]) == 0);
    // Parting with a bundle whose scroll is being scribed: no question (the
    // original's), with Bundle Scribe Warning asked; a plain scroll always asks
    {
        magic::Scrolls sc;
        sc.types[0] = 0x27;
        sc.types[1] = 0x28;
        bundle::scroll(ch.items[0], 1)[0x3C] |= 0x80;
        CHECK(magic::parting_asks(sc, ch.items[0]));
        rules::set_fixes(false);
        CHECK(!magic::parting_asks(sc, ch.items[0]));
        rules::set_fixes(true);
        uint8_t one[items::kRecordSize];
        secret_scroll(one, 0x89, 0, 0, 10);
        CHECK(magic::parting_asks(sc, one));
        one[0x3C] = 9;
        CHECK(!magic::parting_asks(sc, one));
    }
    // The Enhancement's: a marked first scroll, saved in 63-byte records; off - kept, not working
    bundle::clear();
    bundle::configure(false, rules::enh(rules::kEnhBundles));
    CHECK(bundle::on());
    uint8_t m[items::kRecordSize], s2[items::kRecordSize];
    secret_scroll(m, 5, 0, 0, 100);
    secret_scroll(s2, 6, 7, 0, 100);
    CHECK(bundle::make(m) && bundle::add(m, s2) && bundle::marked(m) && m[0x2E] == 0x27 && m[0x3C] == 0);
    CHECK(rules::carried_weight(m) == 2);
    names.name(items::Item{m}, nm, sizeof nm);
    CHECK(strcmp(nm, "Bundle of 2 Scrolls") == 0);
    uint8_t f63[3 * items::kRecordSize];
    bundle::file_record(m, f63, items::kRecordSize);
    memcpy(f63 + 63, bundle::scroll(m, 0), 63);
    memcpy(f63 + 126, bundle::scroll(m, 1), 63);
    party::Character mk;
    dax::MemorySource s63(f63, sizeof f63);
    party::read_items(s63, mk, items::kRecordSize);
    CHECK(mk.n_items == 1 && bundle::count(mk.items[0]) == 2);
    bundle::configure(false, false);
    CHECK(!bundle::is(mk.items[0]) && bundle::stored(mk.items[0]) && bundle::count(mk.items[0]) == 2);
    bundle::clear();
    bundle::configure(false, false);
}

// The level book (the AD&D 1E drain rule's memory): hit points a level, the
// drains a name, the latest one that fits taken first, other names untouched
static std::string g_lb;
static void test_levelbook()
{
    static const levelbook::Store st = {
        [](size_t* n) { char* b = static_cast<char*>(malloc(g_lb.size() + 1)); memcpy(b, g_lb.c_str(), g_lb.size() + 1); *n = g_lb.size(); return b; },
        [](const char* t, size_t n) { g_lb.assign(t, n); },
        [](const char* t, size_t n) { g_lb.append(t, n); }};
    CHECK(levelbook::hp("ANN", 0, 1) == -1);   // (no book)
    levelbook::set_store(&st);
    CHECK(levelbook::hp("ANN", 0, 1) == -1);
    levelbook::set_hp("ANN", 0, 1, 7);
    levelbook::set_hp("ANN", 0, 2, 5);
    levelbook::set_hp("ANN", 0, 2, 9);         // (rewritten, not added)
    levelbook::set_hp("BOB", 0, 2, 3);
    CHECK(levelbook::hp("ANN", 0, 1) == 7 && levelbook::hp("ANN", 0, 2) == 9 && levelbook::hp("BOB", 0, 2) == 3);
    levelbook::Drain d;
    d.cls = 0; d.level = 2; d.hp = 9;
    levelbook::push_drain("ANN", d);
    d.cls = 2; d.level = 5; d.hp = 4; d.former = true;
    levelbook::push_drain("ANN", d);
    d.cls = 1; d.level = 3; d.hp = 2; d.former = false;
    levelbook::push_drain("BOB", d);
    levelbook::Drain got;
    CHECK(levelbook::pop_drain("ANN", nullptr, nullptr, &got) && got.cls == 2 && got.level == 5 && got.hp == 4 && got.former);
    auto only_cls0 = [](const levelbook::Drain& x, void*) { return x.cls == 0; };
    CHECK(!levelbook::pop_drain("ANN", [](const levelbook::Drain& x, void*) { return x.cls == 7; }, nullptr, &got));
    CHECK(levelbook::pop_drain("ANN", only_cls0, nullptr, &got) && got.level == 2 && got.hp == 9 && !got.former);
    CHECK(!levelbook::pop_drain("ANN", nullptr, nullptr, &got));
    CHECK(levelbook::hp("ANN", 0, 2) == 9);    // (hit point lines stay)
    levelbook::clear_drains("BOB");
    CHECK(!levelbook::pop_drain("BOB", nullptr, nullptr, &got) && levelbook::hp("BOB", 0, 2) == 3);
    levelbook::set_store(nullptr);
}

#include "engine/cluebook.h"
#include "platform/file.h"
// The cluebooks' maps: a name tidied as the Companion shows it; the editions told apart by page count and shape
static void test_cluebook()
{
    char out[64];
    cluebook::tidy_name("J . NERAKA CITY & BASE", out, sizeof out);
    CHECK(strcmp(out, "Neraka City & Base") == 0);
    cluebook::tidy_name("L. THE CAVE OF THE BEHOLDER:", out, sizeof out);
    CHECK(strcmp(out, "The Cave of the Beholder") == 0);
    cluebook::tidy_name("TEMPLE OF BANE :", out, sizeof out);
    CHECK(strcmp(out, "Temple of Bane") == 0);
    CHECK(cluebook::find(games::Game::ChampionsOfKrynn, 32) != nullptr);
    CHECK(cluebook::find(games::Game::ChampionsOfKrynn, 31) == nullptr);
    CHECK(cluebook::find(games::Game::UnlimitedAdventures, 32) == nullptr);
    // (every map's grid over the squares its row draws: square, left to right and down the page; a map drawn in
    // pieces - Curse's Tilverton halves, its Sewers' strips - its rows in a row, within the map, never overlapping)
    for (int b = 0; b < cluebook::kBookCount; ++b)
        for (int i = 0; i < cluebook::kBooks[b].n; ++i) {
            const cluebook::Map& m = cluebook::kBooks[b].maps[i];
            CHECK(m.x0 < m.x1 && m.y0 < m.y1 && m.x1 <= m.w && m.y1 <= m.h);
            if (m.page == 0) {
                // (squares the book leaves blank, drawn by the engine: never a map's first row)
                CHECK(i > 0 && cluebook::kBooks[b].maps[i - 1].geo == m.geo &&
                      cluebook::kBooks[b].maps[i - 1].block == m.block);
                continue;
            }
            float x0, y0, x1, y1;
            cluebook::grid_point(m, m.x0, m.y0, &x0, &y0);
            cluebook::grid_point(m, m.x1, m.y1, &x1, &y1);
            CHECK(x0 >= -0.05f && x1 <= 1.05f && x1 > x0 && y1 > y0 && m.page >= 1);
            CHECK(m.x0 < m.x1 && m.y0 < m.y1 && m.x1 <= m.w && m.y1 <= m.h);
            for (int k = 0; k < i; ++k) {
                const cluebook::Map& o = cluebook::kBooks[b].maps[k];
                if (o.geo != m.geo || o.block != m.block) continue;
                CHECK(k == i - 1 || (cluebook::kBooks[b].maps[k + 1].geo == m.geo &&
                                     cluebook::kBooks[b].maps[k + 1].block == m.block));
                CHECK(!m.whole() && !o.whole());
                CHECK(m.x1 <= o.x0 || o.x1 <= m.x0 || m.y1 <= o.y0 || o.y1 <= m.y0);
            }
        }
    // (Developer Mode's fence: the folder and what is in it, any case; not a folder that only starts the same)
    snprintf(plat::write_fence, sizeof plat::write_fence, "%s", "/GOLDBOX/CURSE/SAVE");
    CHECK(plat::fenced("/GOLDBOX/CURSE/SAVE/SAVGAMA.DAT") && plat::fenced("/goldbox/curse/save") &&
          !plat::fenced("/GOLDBOX/CURSE/SAVES/X") && !plat::fenced("/GOLDBOX/_CYD/_DEV/SAVGAMA.DAT"));
    plat::write_fence[0] = 0;
    CHECK(!plat::fenced("/GOLDBOX/CURSE/SAVE/SAVGAMA.DAT"));
    // (a map laid out as the book draws it - Curse's Teshwave ruins, 24 x 15: its row the book's grid, each square on
    // it inside the grid, the rubbled room's Exit square - game 6,10 - at the book's 2,14 - Tom, 2026-11-30)
    for (int i = 0; i < cluebook::kLayoutCount; ++i) {
        const cluebook::Layout& l = cluebook::kLayouts[i];
        CHECK(cluebook::layout(l.game, l.geo, l.block) == &l);
        for (int s = 0; s < 256; ++s) {
            int u, v;
            if (cluebook::laid(l, s % 16, s / 16, &u, &v)) CHECK(u < l.w && v < l.h);
        }
    }
    {
        // (Champions' Flying Citadel, GEO3:96 - its book's drawings put at the game's places, Tom 2026-11-30: every
        // square the party can stand on in a row; the stairs' boxes the tower levels, the Wind Captain's Chamber)
        const cluebook::Book* bk = cluebook::find(games::Game::ChampionsOfKrynn, 32);
        CHECK(bk != nullptr);
        auto at = [&](int x, int y) -> const cluebook::Map* {
            for (int i = 0; bk && i < bk->n; ++i) {
                const cluebook::Map& m = bk->maps[i];
                if (m.geo == 3 && m.block == 96 && x >= m.x0 && x < m.x1 && y >= m.y0 && y < m.y1) return &m;
            }
            return nullptr;
        };
        int covered = 0;
        for (int s = 0; s < 256; ++s) covered += at(s % 16, s / 16) != nullptr;
        CHECK(covered == 252 && !at(0, 8) && !at(1, 8) && !at(0, 15) && !at(1, 15));
        CHECK(at(9, 9) && at(9, 9)->fix && strcmp(at(9, 9)->fix, "Flying Citadel, Tower Levels") == 0);
        CHECK(at(11, 11) && at(11, 11)->fix && strcmp(at(11, 11)->fix, "Flying Citadel, Wind Captain's Chamber") == 0);
        CHECK(at(14, 5) && at(14, 5)->page == 25 && strcmp(at(14, 5)->fix, "Second Citadel, 1st Sublevel") == 0);
        CHECK(at(5, 0) && at(5, 0)->page == 0);
    }
    {
        // (GOG Secret's and GOG Gateway's books - Tom, 2026-12-04: their own scans, no text layer - told apart from
        // the Steam books by their pages' shape and count; every row names its map, no keys read)
        const cluebook::Book* steam = cluebook::find(games::Game::SecretOfTheSilverBlades, 33, 1.2903f);
        const cluebook::Book* gog = cluebook::find(games::Game::SecretOfTheSilverBlades, 33, 1.3333f);
        // (GOG Secret - the original printed book - has Mine Level 1's map on Mine Level 3's page: no row for level 3)
        CHECK(steam && gog && steam != gog && steam->text && !gog->text && gog->n == steam->n - 1);
        const cluebook::Book* gw = cluebook::find(games::Game::GatewayToTheSavageFrontier, 31, 1.30f);
        CHECK(gw && !gw->text && gw->picture == 0 && gw->n == 20);
        for (const cluebook::Book* b : {gog, gw})
            for (int i = 0; b && i < b->n; ++i) CHECK(b->maps[i].fix != nullptr);
        CHECK(gw && strcmp(gw->maps[0].fix, "Yartar") == 0);
        // A 31-page book of 1-bit pictures, /Decode [1 0], each row padded to a byte (130 x 100: 17 bytes a row), all
        // ones - GOG Gateway's: its maps made, black where the picture is
        std::string pdf = "%PDF-1.4\n";
        std::vector<size_t> off(40, 0);
        auto obj = [&](int n, const std::string& body) {
            off[n] = pdf.size();
            pdf += std::to_string(n) + " 0 obj\n" + body + "\nendobj\n";
        };
        obj(1, "<</Type/Catalog/Pages 2 0 R>>");
        std::string kids;
        for (int k = 0; k < 31; ++k) kids += std::to_string(3 + k) + " 0 R ";
        obj(2, "<</Type/Pages/Kids[" + kids + "]/Count 31>>");
        for (int k = 0; k < 31; ++k)
            obj(3 + k, "<</Type/Page/Parent 2 0 R/MediaBox[0 0 130 100]/Resources<</XObject<</Im1 34 0 R>>>>>>");
        std::string z = "\x78\x01\x01";             // (zlib, one stored block: its length, its complement)
        const int len = 17 * 100;
        z += static_cast<char>(len & 0xFF);
        z += static_cast<char>(len >> 8);
        z += static_cast<char>(~len & 0xFF);
        z += static_cast<char>((~len >> 8) & 0xFF);
        z += std::string(len, '\xFF');
        z += std::string("\x00\x00\x00\x00", 4);
        off[34] = pdf.size();
        pdf += "34 0 obj\n<</Type/XObject/Subtype/Image/Width 130/Height 100/BitsPerComponent 1/ColorSpace/DeviceGray"
               "/Decode[1 0]/Filter/FlateDecode/Length " + std::to_string(z.size()) + ">>stream\n" + z + "\nendstream\nendobj\n";
        const size_t xref = pdf.size();
        pdf += "xref\n0 35\n0000000000 65535 f \n";
        for (int n = 1; n <= 34; ++n) {
            char e[24];
            snprintf(e, sizeof e, "%010zu 00000 n \n", off[n]);
            pdf += e;
        }
        pdf += "trailer\n<</Size 35/Root 1 0 R>>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
        struct Pics : cluebook::Sink {
            int n = 0, black = 0, names = 0, pages = 0, keys = 0;
            bool picture(const cluebook::Map&, int sq, int w, int h, const uint8_t* rgb) override
            {
                ++n;
                const size_t mid = (static_cast<size_t>(h / 2) * w + w / 2) * 3;     // (inside the grid)
                if (sq > 0 && rgb[mid] < 40) ++black;
                return true;
            }
            void name(const cluebook::Map&, const char* t) override { names += t[0] != 0; }
            void key_page(uint8_t, uint8_t, const uint8_t*, int page) override { pages += page >= 1 && page <= 31; }
            void key(uint8_t, uint8_t, const uint8_t*, const char*, const char*) override { ++keys; }
        } sink;
        dax::MemorySource ms(reinterpret_cast<const uint8_t*>(pdf.data()), pdf.size());
        CHECK(cluebook::make(ms, games::Game::GatewayToTheSavageFrontier, sink) == 20 && sink.n == 20 &&
              sink.black == 20 && sink.names == 20 && sink.pages == 21 && sink.keys == 0);   // (pages: a key page a key map - the Final Combat's too, no map)
    }
    {
        const cluebook::Layout* t = cluebook::layout(games::Game::CurseOfTheAzureBonds, 6, 69);
        int u = -1, v = -1;
        CHECK(t && t->w == 24 && t->h == 15 && cluebook::laid(*t, 6, 10, &u, &v) && u == 2 && v == 14);
        CHECK(!cluebook::layout(games::Game::CurseOfTheAzureBonds, 6, 68));
        CHECK(!(t && cluebook::laid(*t, 16, 0, &u, &v)));
    }
    {
        const cluebook::Book* curse = cluebook::find(games::Game::CurseOfTheAzureBonds, 27);
        int pieces = 0;
        for (int i = 0; curse && i < curse->n; ++i)
            if (curse->maps[i].geo == 2 && curse->maps[i].block == 3) ++pieces;
        CHECK(pieces == 3);     // (the Sewers' three strips)
    }
    {
        // (the Dark Queen's: GEO.GLB's maps, their own sizes - Luminari's 24 x 27, its levels in pieces; every map
        // 16 x 16 in the other books)
        const cluebook::Book* q = cluebook::find(games::Game::DarkQueenOfKrynn, 32);
        CHECK(q != nullptr);
        int lum = 0;
        for (int i = 0; q && i < q->n; ++i) {
            const cluebook::Map& m = q->maps[i];
            CHECK(m.geo == cluebook::kGlb);
            if (m.block == 22 && m.page) {
                ++lum;
                CHECK(m.w == 24 && m.h == 27);
            }
        }
        CHECK(lum >= 6);
        // (its keys: a section for each keyed map, every row's box a box, the rows of a section together)
        const cluebook::KeyBook* kb = nullptr;
        for (int i = 0; i < cluebook::kKeyBookCount; ++i)
            if (cluebook::kKeyBooks[i].game == games::Game::DarkQueenOfKrynn) kb = &cluebook::kKeyBooks[i];
        CHECK(kb != nullptr && kb->pages == 32 && kb->nkeys > 300);
        for (int i = 0; kb && i < kb->nmaps; ++i) {
            const cluebook::KeyMap& m = kb->maps[i];
            const bool whole = !m.rect[0] && !m.rect[1] && !m.rect[2] && !m.rect[3];
            CHECK(whole || (m.rect[0] < m.rect[2] && m.rect[1] < m.rect[3]));
        }
        for (int i = 0; kb && i < kb->nkeys; ++i) {
            const cluebook::Key& k = kb->keys[i];
            CHECK(k.box[0] < k.box[2] && k.box[1] < k.box[3] && k.page >= 1 && k.page <= 32 && k.label[0]);
            CHECK(i == 0 || kb->keys[i - 1].section <= k.section);
        }
    }
    {
        // (a key entry's words from its box: top to bottom, a line's hyphen joined, its number gone)
        pdf::TextLine l[4];
        const char* t[4] = {"3 An old woman and child are", "burying their rela-", "tives .", "outside the box"};
        const float ys[4] = {500, 488, 476, 300};
        for (int i = 0; i < 4; ++i) {
            l[i].text = t[i];
            l[i].len = static_cast<int>(strlen(t[i]));
            l[i].x = 100;
            l[i].x_end = 250;
            l[i].y = ys[i];
            l[i].size = 10;
        }
        std::swap(l[0], l[2]);      // (any order in)
        const float box[4] = {90, 470, 260, 515};
        char out[128];
        cluebook::box_text(l, 4, box, "3", out, sizeof out);
        CHECK(strcmp(out, "An old woman and child are burying their relatives.") == 0);
        // (Death Knights' numbers: "10 .", "6-8.", "1,", "X.")
        const char* nums[8][3] = {{"10 . The inn.", "10", "The inn."}, {"6-8. Undead.", "6-8", "Undead."},
                                  {"1, The gate.", "1", "The gate."}, {"X. After it.", "X", "After it."}, {"4E. The Auction.", "4", "The Auction."},
                                  {"I Barge shop.", "1", "Barge shop."}, {"4 The area.", "14", "The area."},
                                  {"1 This room.", "7", "This room."}};
        for (auto& nn : nums) {
            pdf::TextLine one = l[0];
            one.text = nn[0];
            one.len = static_cast<int>(strlen(nn[0]));
            one.y = 500;
            cluebook::box_text(&one, 1, box, nn[1], out, sizeof out);
            CHECK(strcmp(out, nn[2]) == 0);
        }
        for (int b = 0; b < cluebook::kBookCount; ++b)
            if (cluebook::kBooks[b].game != games::Game::DarkQueenOfKrynn)
                for (int i = 0; i < cluebook::kBooks[b].n; ++i) {
                    // (16 x 16 - but a map laid out as the book draws it: its layout's grid)
                    const cluebook::Map& m = cluebook::kBooks[b].maps[i];
                    const cluebook::Layout* l = cluebook::layout(cluebook::kBooks[b].game, m.geo, m.block);
                    // (Secret's big areas - the Crevasses, the Ruins, the Mines: the book's drawing by the game's
                    // counters, larger than any map - play::big_pos)
                    const bool big = cluebook::kBooks[b].game == games::Game::SecretOfTheSilverBlades && (m.w > 40 || m.h > 40);
                    CHECK(l ? m.w == l->w && m.h == l->h : big || (m.w == 16 && m.h == 16));
                }
    }
}

int main()
{
#ifdef CYD_TEST_HOOKS
    // (the toggle checks - tools/devkit/toggles_host.sh: FIXOFF / ADNDOFF / ENHOFF hex masks
    // hold those switches off whatever the tests set; the CHECKs that then fail are that switch's)
    rules::test::off_fix = rules::fix_mask(getenv("FIXOFF"));
    rules::test::off_adnd = static_cast<uint16_t>(getenv("ADNDOFF") ? strtoul(getenv("ADNDOFF"), nullptr, 16) : 0);
    rules::test::off_enh = static_cast<uint8_t>(getenv("ENHOFF") ? strtoul(getenv("ENHOFF"), nullptr, 16) : 0);
    if (!rules::test::off_fix.any() && !rules::test::off_adnd && !rules::test::off_enh)   // (it checks the switches themselves)
#endif
    test_fix_switches();
    test_bundles();
    test_levelbook();
    test_vace();
    test_pool_spell_fix();
    test_pool_rand_fix();
    test_pool_rand_fix(true);
    test_pool_damage_fix();
    test_drained();
    test_rle_known_bytes();
    test_cluebook();
    test_quickacts();
    test_heal_target();
    test_thumb();
    test_round_trip();
    test_bad_files();
    test_picture();
    test_sf_picture();
    test_anim();
    test_vga();
    test_dk_anim();
    test_dk_tables();
    test_chain_frame();
    test_dk_walls();
    test_font();
    test_games();
    test_exepack();
    test_layout();
    test_text();
    test_menu();
    test_printcalls();
    test_lightning();
    test_inflate();
    test_png();
    test_icon();
    test_ecl();
    test_ecl_vm();
    test_rune_word();
    test_vm_and();
    test_coin_fixes();
    test_vm_darkness();
    test_vm_knights_call();
    test_vm_events_facts();
    test_ecl_party();
    test_queen_damage();
    test_queen_target_hooks();
    test_treasure();
    test_treasure_pool();
    test_treasure_champions();
    test_sound();
    test_clips();
    test_journal();
    test_journal_view();
    test_journal_gbc();
    test_journal_typeset();
    test_pdf_std14();
    test_journal_fixes();
    test_icon_looks();
    test_gbc_icons();
    test_geo_view();
    test_party();
    test_items();
    test_item_piles();
    test_temple();
    test_magic();
    test_spells();
    test_combat();
    test_monster_fx();
    test_overland();
    test_pool_monsters();
    test_spells_batch2();
    test_spell_rules();
    test_spells_batch3();
    test_create();
    test_pool_rules();
    test_secret_rules();
    test_secret_items();
    test_pool_outdoors();
    test_pool_classes();
    test_class_rules();
    test_item_combat();
    test_log_pack();
    test_canvas4();
    test_canvas_bg();
    test_add_fighter();
    test_field_big_map();
    test_pool_items();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("test_dax: all checks passed\n");
    return 0;
}
