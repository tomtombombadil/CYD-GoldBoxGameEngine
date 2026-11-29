// Item records' readied codes (byte 0x3E = 0x80 + code, 0x3D its value) in a
// game's DAX files: every block read as 63-byte records, the ones with a code
// listed by file / block / record with type (0x2E), 0x3D, plus (0x32) - which
// codes a game's items use, for the passive table (items::passive). Nothing
// is written but numbers.
//   g++ -std=c++17 -O1 -Isrc -o itemcodes tools/devkit/src/itemcodes.cpp src/engine/dax.cpp
//   itemcodes <file.DAX> ...      (ITEMn.DAX, MONnITM.DAX, ITEMS ...)
#include <cstdio>
#include <vector>
#include "engine/dax.h"

namespace {
struct FileSource : dax::ByteSource {
    std::vector<uint8_t> d;
    size_t read_at(uint32_t pos, uint8_t* buf, size_t n) override
    {
        if (pos >= d.size()) return 0;
        if (pos + n > d.size()) n = d.size() - pos;
        for (size_t i = 0; i < n; ++i) buf[i] = d[pos + i];
        return n;
    }
    uint32_t size() const override { return static_cast<uint32_t>(d.size()); }
};
}

int main(int argc, char** argv)
{
    for (int a = 1; a < argc; ++a) {
        FILE* f = fopen(argv[a], "rb");
        if (!f) continue;
        FileSource src;
        int c;
        while ((c = fgetc(f)) != EOF) src.d.push_back(static_cast<uint8_t>(c));
        fclose(f);
        static dax::Index idx;
        if (dax::read_index(src, idx) != dax::Status::Ok) {
            // (a plain file of records - ITEMS)
            for (size_t k = 0; k + 63 <= src.d.size(); k += 63) {
                const uint8_t* r = &src.d[k];
                if (r[0x3E] >= 0x80)
                    printf("%s rec %zu code %d 3D %02X type %d plus %d\n", argv[a], k / 63, r[0x3E] & 0x7F, r[0x3D], r[0x2E],
                           static_cast<int8_t>(r[0x32]));
            }
            continue;
        }
        for (int e = 0; e < idx.count; ++e) {
            std::vector<uint8_t> b(idx.entries[e].raw_size + 16);
            const uint32_t n = dax::load_block(src, idx, idx.entries[e], b.data());
            for (uint32_t k = 0; k + 63 <= n; k += 63) {
                const uint8_t* r = &b[k];
                if (r[0x3E] >= 0x80 && r[0x2E] < 0x80)
                    printf("%s block %d rec %u code %d 3D %02X type %d plus %d\n", argv[a], idx.entries[e].id, k / 63,
                           r[0x3E] & 0x7F, r[0x3D], r[0x2E], static_cast<int8_t>(r[0x32]));
            }
        }
    }
    return 0;
}
