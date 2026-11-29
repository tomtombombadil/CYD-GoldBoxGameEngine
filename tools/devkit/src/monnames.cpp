// monnames <MONnCHA.DAX>: each block's number and the record's name (its first bytes, Pascal) - scratch
// checks of which monster a script loads. Build: g++ -std=c++17 -Isrc tools/devkit/src/monnames.cpp src/engine/dax.cpp
#include "engine/dax.h"
#include <cstdio>
#include <vector>
int main(int, char** a)
{
    FILE* f = fopen(a[1], "rb");
    if (!f) return 1;
    std::vector<uint8_t> v;
    int c;
    while ((c = fgetc(f)) != EOF) v.push_back(static_cast<uint8_t>(c));
    fclose(f);
    dax::MemorySource m(v.data(), static_cast<uint32_t>(v.size()));
    dax::Index idx;
    if (dax::read_index(m, idx) != dax::Status::Ok) return 2;
    for (int i = 0; i < idx.count; ++i) {
        const dax::Entry& e = idx.entries[i];
        std::vector<uint8_t> b(e.raw_size + 16);
        dax::load_block(m, idx, e, b.data());
        const int n = b[0] < 16 ? b[0] : 15;
        printf("%3d %.*s\n", e.id, n, reinterpret_cast<char*>(&b[1]));
    }
}
