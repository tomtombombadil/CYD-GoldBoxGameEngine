// hlcycles.cpp <file.TLB|GLB> ...: every picture library's colour entries that carry colour-cycling records
// (hlib.h Colours: cycles x 4 bytes after the RGB triples - DQK.EXE's palette cycler 0x18B6E: flags (bit 0 the
// way round), rate (72.8 Hz ticks a step), first entry, count). Prints file, picture id, part, first / count,
// then each record. Nothing of the game is kept.
// g++ -std=c++17 -O1 -Isrc -o hlcycles tools/devkit/tools/hlcycles.cpp src/engine/*.cpp
#include "engine/hlib.h"
#include <cstdio>
#include <vector>
static void colours_at(hlib::ByteSource& s, const char* fn, int id, int part, uint32_t pos, uint32_t len)
{
    hlib::Colours c;
    if (!hlib::read_colours(s, pos, len, c) || !c.cycles || !c.vga) return;
    printf("%s id %d part %d: entries %d+%d, %d cycles:", fn, id, part, c.first, c.count, c.cycles);
    for (int k = 0; k < c.cycles; ++k) {
        uint8_t r[4] = {};
        for (int j = 0; j < 4; ++j) {
            uint8_t b = 0;
            s.read_at(c.rgb_pos + 3u * c.count + 4u * k + j, &b, 1);
            r[j] = b;
        }
        printf(" [flags %02X rate %d first %d count %d]", r[0], r[1], r[2], r[3]);
    }
    printf("\n");
}
int main(int argc, char** argv)
{
    for (int a = 1; a < argc; ++a) {
        FILE* f = fopen(argv[a], "rb");
        if (!f) continue;
        std::vector<uint8_t> d;
        fseek(f, 0, 2); d.resize(ftell(f)); fseek(f, 0, 0);
        if (fread(d.data(), 1, d.size(), f) != d.size()) { fclose(f); continue; }
        fclose(f);
        dax::MemorySource src(d.data(), d.size());
        hlib::Library lib;
        if (hlib::open(src, 0, d.size(), lib) != hlib::Status::Ok) continue;
        for (int i = lib.first_item(); i < lib.count; ++i) {
            uint32_t pos, len;
            if (!hlib::entry(src, lib, i, pos, len)) continue;
            const int id = hlib::id_of(src, lib, i);
            if (!hlib::is_library(src, pos, len)) { colours_at(src, argv[a], id, -1, pos, len); continue; }
            hlib::Library sub;
            if (hlib::open(src, pos, len, sub) != hlib::Status::Ok) continue;
            for (int k = sub.first_item(); k < sub.count; ++k) {
                uint32_t pp, pl;
                if (hlib::entry(src, sub, k, pp, pl)) colours_at(src, argv[a], id, k, pp, pl);
            }
        }
    }
}
