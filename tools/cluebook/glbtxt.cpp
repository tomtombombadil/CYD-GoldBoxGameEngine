// The Dark Queen's maps (GEO.GLB, an HLIB library) as text, for queen.py - geotxt.cpp's form for the DAX games.
// Build: g++ -std=c++17 -O2 -Isrc -o glbtxt tools/cluebook/glbtxt.cpp src/engine/*.cpp
// Run: glbtxt <GEO.GLB> > geo_QUEEN.txt
#include "engine/geo.h"
#include "engine/hlib.h"
#include <cstdio>
struct FileSrc : dax::ByteSource { FILE* f; uint32_t n;
    explicit FileSrc(const char* p) { f = fopen(p, "rb"); fseek(f, 0, SEEK_END); n = (uint32_t)ftell(f); }
    uint32_t size() const override { return n; }
    size_t read_at(uint32_t off, uint8_t* d, size_t l) override { fseek(f, off, SEEK_SET); return fread(d, 1, l, f); } };
// "B <file> <id> <plain> <w> <h>" then h*w lines (y major) of 12 numbers
int main(int argc, char** argv) {
    FileSrc src(argv[1]); hlib::Library lib;
    if (hlib::open(src, 0, src.n, lib) != hlib::Status::Ok) { fprintf(stderr, "not hlib\n"); return 1; }
    for (int i = lib.first_item(); i < lib.count; ++i) {
        const int id = hlib::id_of(src, lib, i); uint32_t pos, len;
        if (id < 0 || !hlib::entry(src, lib, i, pos, len)) continue;
        geo::Map m; if (!geo::load_hlib(src, pos, len, m)) continue;
        printf("B %s %d %u %d %d\n", argv[1], id, geo::plain_walls(m), m.w, m.h);
        for (int y = 0; y < m.h; ++y) for (int x = 0; x < m.w; ++x) { for (int d = 0; d < 8; d += 2) printf("%d %d %d ", geo::wall(m,x,y,d), geo::door(m,x,y,d), geo::passage(m,x,y,d)); printf("\n"); }
        geo::release(m);
    }
}
