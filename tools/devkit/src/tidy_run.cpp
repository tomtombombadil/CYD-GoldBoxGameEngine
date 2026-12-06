// tidy_run <folder standing for /GOLDBOX> [apply] - Clean Up Game Files
// (game/tidy.*) on the PC: the games found as the scans find them
// (game/game_find.h's look - the boards' and the ports' search),
// each one's removals listed ("Would remove ..." on a dry run), the
// Launcher folder's too, then the totals. For checking the rules on copies
// of the players' installs (scratch only - never game files in the repo).
// Build: g++ -std=c++17 -Itools/host -Isrc -o tidy_run tools/devkit/src/tidy_run.cpp
//        src/game/tidy.cpp src/engine/games.cpp tools/host/*.cpp src/engine/dax.cpp
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <strings.h>
#include <vector>

#include "game/game_find.h"
#include "game/tidy.h"
#include "host.h"
#include "platform/file.h"

namespace {

std::string card(const std::string& rel) { return std::string(games::kRootDir) + "/" + rel; }

void say(const char* line, void*) { printf("  %s\n", line); }

} // namespace

uint32_t g_now = 0;

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "tidy_run <card folder> [apply]\n");
        return 2;
    }
    pc::card_root() = argv[1];
    const bool apply = argc > 2 && strcmp(argv[2], "apply") == 0;
    std::vector<std::string> folders;
    {
        plat::File root = plat::open(games::kRootDir);
        for (plat::File d = root.openNextFile(); d; d = root.openNextFile()) {
            if (d.isDirectory()) folders.push_back(d.name());
            d.close();
        }
    }
    std::sort(folders.begin(), folders.end());
    tidy::Report all;
    for (const auto& f : folders) {
        if (strcasecmp(f.c_str(), "_CYD") == 0 || strcasecmp(f.c_str(), "Launcher") == 0 ||
            strcasecmp(f.c_str(), "GBC") == 0)
            continue;
        // (the scan's own search - game/game_find.h: GOG Mac .app bundles and all)
        game_find::Found fd;
        if (game_find::look(f.c_str(), fd) != game_find::Look::Game || fd.game == games::Game::Unknown) continue;
        const std::string data = fd.data_dir;
        printf("== %s (data %s)\n", f.c_str(), data.c_str());
        tidy::Report r;
        tidy::clean_game(f.c_str(), data.c_str(), apply, r, say, nullptr);
        printf("   %d files, %.1f MB, %d folders, %d left alone, %d failed\n", r.files, r.bytes / 1048576.0, r.folders,
               r.left, r.failed);
        all.files += r.files, all.bytes += r.bytes, all.folders += r.folders, all.left += r.left, all.failed += r.failed;
    }
    printf("== Launcher\n");
    tidy::Report r;
    tidy::clean_launcher(apply, r, say, nullptr);
    printf("   %d files, %.1f MB, %d folders\n", r.files, r.bytes / 1048576.0, r.folders);
    all.files += r.files, all.bytes += r.bytes, all.folders += r.folders;
    printf("TOTAL %s: %d files, %.1f MB, %d folders, %d left alone, %d failed\n", apply ? "removed" : "to remove",
           all.files, all.bytes / 1048576.0, all.folders, all.left, all.failed);
    return all.failed ? 1 : 0;
}
