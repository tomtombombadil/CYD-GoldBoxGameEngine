// cluebook::make on the PC: a cluebook PDF's maps as the device makes them - each picture a PPM in <out dir>, the
// names on stdout. Build: g++ -std=c++17 -O2 -Isrc -o makemaps tools/cluebook/makemaps.cpp src/engine/*.cpp
// Run: makemaps <cluebook.pdf[,part 2.pdf ...]> <game number (games::Game)> <out dir> [the game's DAX folder - its GEO files, for the
// squares the book leaves blank]. The pictures are the book's: scratch only.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "engine/cluebook.h"
#include "engine/hlib.h"

struct FileSrc : dax::ByteSource {
    FILE* f;
    uint32_t n = 0;
    explicit FileSrc(const char* p)
    {
        f = fopen(p, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            n = static_cast<uint32_t>(ftell(f));
        }
    }
    uint32_t size() const override { return n; }
    size_t read_at(uint32_t off, uint8_t* d, size_t l) override
    {
        fseek(f, off, SEEK_SET);
        return fread(d, 1, l, f);
    }
};

struct Out : cluebook::Sink {
    std::string dir, game;
    bool map(uint8_t geo, uint8_t block, geo::Map& out) override
    {
        if (game.empty()) return false;
        if (geo == cluebook::kGlb) {      // (the Dark Queen's GEO.GLB, its map of that id)
            FileSrc s((game + "/GEO.GLB").c_str());
            uint32_t pos, n;
            return s.f && hlib::find_entry(s, block, pos, n) && geo::load_hlib(s, pos, n, out);
        }
        std::string p = game + (geo ? "/GEO" + std::to_string(geo) + ".DAX" : "/GEO.DAX");
        FileSrc s(p.c_str());
        if (!s.f) return false;
        dax::Index idx;
        return dax::read_index(s, idx) == dax::Status::Ok && geo::load(s, idx, block, out);
    }
    bool picture(const cluebook::Map& m, int square, int w, int h, const uint8_t* rgb) override
    {
        char p[512];
        snprintf(p, sizeof p, "%s/GEO%d_%d.ppm", dir.c_str(), m.geo, m.block);
        if (FILE* f = fopen(p, "wb")) {
            fprintf(f, "P6 %d %d 255\n", w, h);
            fwrite(rgb, 1, static_cast<size_t>(w) * h * 3, f);
            fclose(f);
        }
        printf("GEO%d.DAX:%d square %d, %d x %d\n", m.geo, m.block, square, w, h);
        return true;
    }
    void key(uint8_t geo, uint8_t block, const uint8_t r[4], const char* label, const char* text) override
    {
        printf("  key GEO%d:%d [%d %d %d %d] %s: %s\n", geo, block, r[0], r[1], r[2], r[3], label, text);
    }
    void key_page(uint8_t geo, uint8_t block, const uint8_t r[4], int page) override
    {
        printf("  key page GEO%d:%d [%d %d %d %d] %d\n", geo, block, r[0], r[1], r[2], r[3], page);
    }
    void note(const char* line) override { printf("  note %s\n", line); }
    void name(const cluebook::Map& m, const char* text) override
    {
        printf("  name %s (%d,%d - %d,%d)\n", text, m.x0, m.y0, m.x1, m.y1);
    }
};

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    // (a book in parts: its files with commas between, in order)
    std::vector<FileSrc*> srcs;
    std::vector<dax::ByteSource*> parts;
    for (std::string all = argv[1], rest = all;;) {
        const size_t c = rest.find(',');
        srcs.push_back(new FileSrc(rest.substr(0, c).c_str()));
        parts.push_back(srcs.back());
        if (c == std::string::npos) break;
        rest = rest.substr(c + 1);
    }
    Out o;
    o.dir = argv[3];
    if (argc > 4) o.game = argv[4];
    const int made = cluebook::make(parts.data(), static_cast<int>(parts.size()), static_cast<games::Game>(atoi(argv[2])), o);
    printf("made %d\n", made);
    for (FileSrc* s : srcs) {
        if (s->f) fclose(s->f);
        delete s;
    }
    return made > 0 ? 0 : 1;
}
