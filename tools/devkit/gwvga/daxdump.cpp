// dump a DAX file's blocks raw: daxdump FILE OUTDIR
#include "engine/dax.h"
#include <cstdio>
#include <vector>
int main(int c, char** v) {
    FILE* f = fopen(v[1], "rb"); std::vector<uint8_t> b; int ch; while ((ch = fgetc(f)) >= 0) b.push_back(ch);
    dax::MemorySource s(b.data(), b.size()); dax::Index ix;
    if (dax::read_index(s, ix) != dax::Status::Ok) return 1;
    for (size_t i = 0; i < ix.count; ++i) { const dax::Entry& e = ix.entries[i];
        std::vector<uint8_t> o(e.raw_size + 16); uint32_t n = dax::load_block(s, ix, e, o.data());
        char p[512]; snprintf(p, sizeof p, "%s/%d.bin", v[2], e.id); FILE* w = fopen(p, "wb"); fwrite(o.data(), 1, n, w); fclose(w); }
}
