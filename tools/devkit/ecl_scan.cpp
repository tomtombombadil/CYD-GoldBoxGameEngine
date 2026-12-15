// Every script of a game's ECL<n>.DAX files decoded, its uses of an opcode listed (2026-12-15: where the
// PoolRad scripts' RANDOM 255 and DAMAGE without bit 7 - Script Dice / Script Damage Flags - occur, in every
// game). Build from the repo root:
//   g++ -std=c++17 -O1 -Isrc -o ecl_scan tools/devkit/ecl_scan.cpp src/engine/*.cpp
// Run: ecl_scan <game folder> <game number (games::Game)> <op hex> [op hex ...]
// Prints each use: the file, block, address, the operands (an immediate as #value, else code:word).
// AROUND=n: each use with the n instructions before and after it (any op).
// The Dark Queen: its ECL.GLB (in the folder given, e.g. DQK/DISK3) - every script id 0 - 4095 (code from its first
// byte; addresses from 0).
#include "engine/dax.h"
#include "engine/ecl.h"
#include "engine/hlib.h"
#include "engine/profile.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <strings.h>
#include <vector>

static std::vector<uint8_t> read_file(const std::string& p)
{
    std::vector<uint8_t> v;
    if (FILE* f = fopen(p.c_str(), "rb")) {
        fseek(f, 0, SEEK_END);
        v.resize(static_cast<size_t>(ftell(f)));
        fseek(f, 0, SEEK_SET);
        if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear();
        fclose(f);
    }
    return v;
}

int main(int argc, char** argv)
{
    if (argc < 4) {
        fprintf(stderr, "usage: %s <game folder> <game number> <op hex> [op hex ...]\n", argv[0]);
        return 2;
    }
    const std::string dir = argv[1];
    const profile::Profile* p = profile::first(static_cast<games::Game>(atoi(argv[2])));
    if (!p || !p->ecl_ops) {
        fprintf(stderr, "no script opcodes for game %s\n", argv[2]);
        return 2;
    }
    std::vector<int> want;
    for (int i = 3; i < argc; ++i) want.push_back(static_cast<int>(strtol(argv[i], nullptr, 16)));
    std::vector<std::string> names;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d))
            if (strncasecmp(e->d_name, "ECL", 3) == 0 && strcasestr(e->d_name, ".DAX")) names.push_back(e->d_name);
        closedir(d);
    }
    static dax::Index idx;
    int uses = 0, blocks = 0;
    const int around = getenv("AROUND") ? atoi(getenv("AROUND")) : 0;
    auto list = [&](const std::vector<ecl::Insn>& all, const char* file, int id, uint32_t base) {
        auto show = [&](const ecl::Insn& in, const char* mark) {
            printf("%s%s block %d at %04X op %02X:", mark, file, id, base + in.at, in.op);
            for (int k = 0; k < in.count && k < ecl::kMaxOps; ++k) {
                if (in.ops[k].immediate()) printf(" #%u", in.ops[k].low);
                else printf(" %X:%04X", in.ops[k].code, in.ops[k].word());
            }
            printf("\n");
        };
        for (size_t j = 0; j < all.size(); ++j)
            for (int w : want)
                if (all[j].op == w) {
                    ++uses;
                    for (int k = around; k > 0; --k)
                        if (j >= static_cast<size_t>(k)) show(all[j - k], "    ");
                    show(all[j], "");
                    for (int k = 1; k <= around && j + k < all.size(); ++k) show(all[j + k], "    ");
                }
    };
    auto decode_all = [&](const uint8_t* code, uint32_t len) {
        std::vector<ecl::Insn> all;
        for (uint32_t at = 0; at < len;) {
            ecl::Insn in;
            if (!ecl::decode(code, len, at, *p->ecl_ops, in) || in.next <= at) {
                ++at;
                continue;
            }
            all.push_back(in);
            at = in.next;
        }
        return all;
    };
    {
        const auto glb = read_file(dir + "/ECL.GLB");
        if (!glb.empty()) {
            dax::MemorySource src(glb.data(), static_cast<uint32_t>(glb.size()));
            for (int id = 0; id < 4096; ++id) {
                uint32_t pos, n;
                if (!hlib::find_entry(src, static_cast<uint16_t>(id), pos, n) || n == 0 || pos + n > glb.size()) continue;
                ++blocks;
                list(decode_all(glb.data() + pos, n), "ECL.GLB", id, 0);
            }
        }
    }
    for (const auto& n : names) {
        const auto data = read_file(dir + "/" + n);
        dax::MemorySource src(data.data(), static_cast<uint32_t>(data.size()));
        if (dax::read_index(src, idx) != dax::Status::Ok) continue;
        for (int i = 0; i < idx.count; ++i) {
            const dax::Entry& e = idx.entries[i];
            std::vector<uint8_t> raw(e.raw_size);
            if (dax::load_block(src, idx, e, raw.data()) != e.raw_size || raw.size() < 3) continue;
            ++blocks;
            list(decode_all(raw.data() + 2, static_cast<uint32_t>(raw.size() - 2)), n.c_str(), e.id, 0x8000);
        }
    }
    printf("== %d uses in %d blocks\n", uses, blocks);
    return 0;
}
