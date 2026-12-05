// journal::recognise and journal::make on the PC: a journal PDF (a copy of a known scan saved again, pages added or
// taken out) recognised by its pictures, its JOURNAL.DAT made - to compare with the one the original makes (scratch
// only: entries are the journal's). Build: g++ -std=c++17 -O2 -Isrc -o recognise tools/journal/recognise.cpp
// src/engine/*.cpp; run: recognise <journal.pdf> "<the game's title>" <JOURNAL.DAT to write>
#include <cstdio>
#include <cstdlib>

#include "engine/journal.h"
#include "engine/pdf.h"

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
struct FileOut : journal::Output {
    FILE* f;
    bool write_at(uint32_t pos, const uint8_t* d, size_t n) override
    {
        return fseek(f, pos, SEEK_SET) == 0 && fwrite(d, 1, n, f) == n;
    }
};

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    FileSrc src(argv[1]);
    if (!src.f) return 2;
    static pdf::Doc doc;
    uint32_t* more = nullptr;
    const journal::Table* t = nullptr;
    int at[256] = {};
    if (pdf::open_large(src, doc, &more)) t = journal::find_table(src.size(), doc.id);
    free(more);
    if (t) {
        printf("known by its size and /ID: %s\n", t->name);
    } else {
        char why[400];
        t = journal::recognise(src, argv[2], at, why, sizeof why);
        if (!t) {
            printf("not recognised: %s\n", why);
            return 1;
        }
        printf("recognised: %s; pages", t->name);
        for (int p = 1; p < 256; ++p)
            if (at[p]) printf(" %d>%d", p, at[p]);
        printf("\n");
    }
    FileOut o;
    o.f = fopen(argv[3], "wb");
    bool any = false;
    for (int p = 1; p < 256; ++p) any = any || at[p];
    const bool ok = o.f && journal::make(src, *t, o, nullptr, nullptr, nullptr, any ? at : nullptr);
    if (o.f) fclose(o.f);
    printf("made: %s\n", ok ? "yes" : "NO");
    return ok ? 0 : 1;
}
