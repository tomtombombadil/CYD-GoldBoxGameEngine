// find_check <card folder>: what the scan's game search (game/game_find.h) makes of each folder of a pretend card,
// and the picture icon::find takes from the GOG Linux / Mac icon files if there (support/icon.png,
// Contents/Resources/app.icns) - a check for new install layouts (2026-12-06: GOG's Linux and Mac releases).
#include <cstdio>
#include <dirent.h>
#include <string>
#include "game/game_find.h"
#include "engine/icon.h"
#include "host.h"

uint32_t g_now = 0;     // (the PC platform's clock: the driver owns it)

int main(int argc, char** argv)
{
    if (argc < 2) return 1;
    pc::card_root() = argv[1];
    DIR* d = opendir(argv[1]);
    for (dirent* e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.' || game_find::passed_over(e->d_name)) continue;
        game_find::Found f;
        const auto l = game_find::look(e->d_name, f);
        printf("%s: %s, data %s, %d files, %s\n", e->d_name, l == game_find::Look::Game ? "game" : "no game", f.data_dir,
               f.files, games::title(f.game));
        for (const char* rel : {"support/icon.png", "Contents/Resources/app.icns"}) {
            const std::string p = std::string(argv[1]) + "/" + e->d_name + "/" + rel;
            FILE* fp = fopen(p.c_str(), "rb");
            if (!fp) continue;
            std::string b;
            char buf[65536];
            for (size_t n; (n = fread(buf, 1, sizeof buf, fp)) > 0;) b.append(buf, n);
            fclose(fp);
            dax::MemorySource s(reinterpret_cast<const uint8_t*>(b.data()), static_cast<uint32_t>(b.size()));
            icon::Found fo;
            const bool ok = icon::find(s, fo);
            printf("  %s: %s %d x %d%s\n", rel, ok ? "picture" : "NO picture", fo.w, fo.h, fo.png ? " png" : "");
        }
    }
    if (d) closedir(d);
    return 0;
}
