// Play Test simulator: runs src/game/play.cpp on the PC (the platform layer:
// tools/host) against a game folder (the player's own files, outside the
// repo), answers menus, takes canvas snapshots (out/*.ppm). Build from the repo root:
//   g++ -std=c++17 -O1 -g -Itools/host -Isrc -o playsim tools/playsim/sim.cpp src/engine/*.cpp tools/host/*.cpp
// Run: playsim <game folder> [moves: F L R B A K]; env: SAVE=A (load saved
// game A at the party menu first; otherwise BEGIN with no party; VIEW=n then
// views character n), AREA / BLOCK (start
// script), NEWGAME (a new game with save A's party), SETVAR=addr=value, CHOICES=digits, TYPE=text, TELE=x,y,dir,
// FINDLOCK, PAUSESHOT, ANIMSHOTS, MS (ms to settle), GAME=n (games::Game: 1 Pool). Fights: FINDMON lists
// the script's LOAD MONSTERs (RUNAT=that address FIGHT=1 runs the fight),
// FIGHTOPS, FORCESPELL=m:id,id (fighter m has those spells), FORCEWEAPON=m:type
// (fighter m's weapon becomes that type), FXSHOTS=n (snapshots of the pages'
// pictures in flight), PAGELOG (each fight page's lines), MONSWAP=area:id[:copies[:icon]]
// (the LOAD MONSTER at RUNAT loads that monster; its picture: CPIC block icon, else id). Needs an out/ folder.
// VGA=1: a VGA game (Darkness) in 256 colours, as on the boards with PSRAM (snapshots in its palette);
// SEARCH=1: Search on before the moves (Darkness's debug arena: a step asks "FIGHT HERE?").
#include "game/play.cpp"
#include "game/music_make.cpp"
#include "host.h"
#include "engine/rules.h"
#include <vector>
#include <map>
#include <string>
#include <execinfo.h>   // (DIEBT: backtrace)

// HEAPPROF=1 with tools/playsim/heapprof.cpp linked in: the heap by call site
void heapprof_mark(const char*) __attribute__((weak));
static void heap_mark(const char* label) { if (heapprof_mark) heapprof_mark(label); }
void heapprof_window_begin() __attribute__((weak));
void heapprof_window(size_t*, size_t*, size_t*) __attribute__((weak));

// The board's sound output, here: each sound rendered at once (SOUNDWAV=file
// keeps them all in one WAV to listen to; SOUNDLOG prints them)
static std::vector<uint8_t> g_wav;
static int g_sounds = 0;
static int g_acwho = -1;         // (ACMAX: the member whose blows ACROLLS prints)
#ifdef CYD_TEST_HOOKS
// ACROLLS=1: every to-hit roll made by or against member g_acwho - the attack's own log (the fight screen's put back
// after it): the attacker's to-hit byte (signed) and the target's AC bytes as stored, the roll, its modifiers and the
// number needed, and whether a damage roll followed (a hit)
static combat::RollLog g_acrolls;
static combat::RollLog* g_acsaved = nullptr;
static void ac_hook(const combat::Battle& b, int who, combat::TestAct act, int target, int extra)
{
    if (who < 0 || who >= b.n || target < 0 || target >= b.n) return;
    const bool mine = b.f[who].member == g_acwho, at_me = b.f[target].member == g_acwho;
    if (!mine && !at_me) return;
    if (act == combat::TestAct::Attack || act == combat::TestAct::FreeAttack) {
        g_acsaved = combat::g_rolls;
        g_acrolls.n = 0;
        combat::g_rolls = &g_acrolls;
        return;
    }
    if (act != combat::TestAct::AttackEnd || combat::g_rolls != &g_acrolls) return;
    combat::g_rolls = g_acsaved;
    for (int k = 0; k < g_acrolls.n; ++k) {
        const combat::Roll& r = g_acrolls.r[k];
        if (r.kind != combat::RollKind::Hit) continue;
        bool dmg = false;
        for (int j = k + 1; j < g_acrolls.n; ++j)
            if (g_acrolls.r[j].kind == combat::RollKind::Damage && g_acrolls.r[j].blow == r.blow) dmg = true;
        // (what the to-hit sum looks at, named: the attacker's / the target's effects, a missile weapon's range)
        std::string tags;
        if (b.fx) {
            const combat::Facts& fx = *b.fx;
            auto tag = [&](const combat::Fighter& f, uint8_t type, const char* nm) { if (type && f.has(type)) { tags += ' '; tags += nm; } };
            const combat::Fighter &at = b.f[who], &tg = b.f[target];
            tag(at, fx.bless, "at:bless"); tag(at, fx.curse, "at:curse"); tag(at, fx.dk.feared, "at:feared");
            tag(at, fx.blinded, "at:blind"); tag(at, fx.bestow, "at:bestow"); tag(at, fx.race.dwarf_orc, "at:dwarf");
            tag(at, fx.race.gnome_foe, "at:gnome"); tag(tg, fx.invisible, "tg:invisible"); tag(tg, fx.prot_evil, "tg:prot_evil");
            tag(tg, fx.prot_good, "tg:prot_good"); tag(tg, fx.items.displace, "tg:displace"); tag(tg, fx.mirror, "tg:mirror");
            tag(tg, fx.blinded, "tg:blind"); tag(tg, fx.dk.dancing, "tg:dancing"); tag(tg, fx.race.giants, "tg:giants");
            tag(tg, fx.faerie, "tg:faerie");
            if (fx.items.vs_undead && at.has(fx.items.vs_undead) && tg.rec[0x11A] == 4) tags += " at:vs_undead(+2)";
            if (fx.items.flame_tongue && at.has(fx.items.flame_tongue)) tags += " at:flame_tongue";
            if (fx.items.frost_brand && at.has(fx.items.frost_brand) && tg.rec[0x11A] == 8) tags += " at:frost_brand(+3)";
            if (fx.items.giant_slayer && at.has(fx.items.giant_slayer) && (tg.flags2 & 1)) tags += " at:giant_slayer(+1)";
            if (fx.items.dragon_slayer && at.has(fx.items.dragon_slayer) && tg.rec[0x11A] == 3) tags += " at:dragon_slayer(+2)";
            tags += " tgkind:" + std::to_string((int)tg.rec[0x11A]) + " side:" + std::to_string(at.team() ? b.to_hit_monsters : b.to_hit_party);
            for (int i = 0; i < b.n; ++i)
                if (fx.prayer && b.f[i].has(fx.prayer)) { tags += " prayer"; break; }
            if (play::names) {
                const int w = combat::weapon(at, *play::names);
                const int reach = w >= 0 ? play::names->type(at.items[w][0x2E]).range : 0;
                if (reach > 1) tags += " missile(range " + std::to_string(reach) + ")";
            }
        }
        printf("  ACROLL %s round %d: %d -> %d hitbyte %d acbyte %d rear %d | nat %d mod %d need %d -> %s%s\n",
               mine ? "BY" : "AT", (int)b.round, who, target, (int)(int8_t)(uint8_t)b.f[who].rec[0x199],
               (int)(uint8_t)b.f[target].rec[0x19A], (int)(uint8_t)b.f[target].rec[0x19B], (int)r.nat, (int)r.mod, (int)r.need,
               dmg ? "hit" : "miss", tags.c_str());
    }
    int sum = 0;
    for (int k = 0; k < g_acrolls.n; ++k)
        if (g_acrolls.r[k].kind == combat::RollKind::Damage) {
            const combat::Roll& r = g_acrolls.r[k];
            printf("  ACDMG %s: %d -> %d blow %d dice %d + %d = %d\n", mine ? "BY" : "AT", who, target, (int)r.blow, (int)r.nat,
                   (int)r.mod, r.nat + r.mod);
            sum += r.nat + r.mod > 0 ? r.nat + r.mod : 0;
        }
    if (sum) printf("  ACHP %d -> %d: hit points %d -> %d (lost %d, the rolls %d)\n", who, target, extra, b.f[target].hp(),
                    extra - b.f[target].hp(), sum);
}
#endif
// REALTIME=1: the output runs as the board's does - a filler kept and fed as the
// game clock goes on (rt_audio, each fight tick), audio_running() true while it
// sounds (or is held) - so a fight's pace with its sounds is the board's
static AudioFill g_rt_fill = nullptr;
static void* g_rt_ctx = nullptr;
static bool g_rt_held = false;
static uint32_t g_rt_at = 0;
extern uint32_t g_now;
static void rt_audio()
{
    if (!g_rt_fill) { g_rt_at = g_now; return; }
    uint8_t b[512];
    uint32_t n = (g_now - g_rt_at) * (uint32_t)kAudioHz / 1000;
    g_rt_at = g_now;
    bool more = true;
    while (n > 0 && more) { const int k = n > 512 ? 512 : (int)n; more = g_rt_fill(b, k, g_rt_ctx); n -= k; }
    if (!more && !g_rt_held) g_rt_fill = nullptr;
}
void audio_play(AudioFill fill, void* ctx)
{
    if (getenv("REALTIME")) { if (!g_rt_fill) { g_rt_fill = fill; g_rt_ctx = ctx; g_rt_at = g_now; } ++g_sounds; return; }
    ++g_sounds;
    uint8_t b[512];
    int k = 0;
    for (; k < 400 && fill(b, 512, ctx); ++k)
        if (getenv("SOUNDWAV")) g_wav.insert(g_wav.end(), b, b + 512);
    if (getenv("SOUNDLOG")) printf("  [audio] a sound: %d x 512 samples\n", k);
}
void audio_stop() {}
bool audio_running() { return g_rt_fill != nullptr; }
static bool g_held = false;             // (a fight's hold on the sound output: counted, nothing else)
void audio_hold(bool on, AudioFill f, void* ctx) { if (on != g_held && getenv("SOUNDLOG")) printf("  [audio] hold %s\n", on ? "on" : "off"); g_held = on;
    if (getenv("REALTIME")) { g_rt_held = on; if (on && f) { g_rt_fill = f; g_rt_ctx = ctx; g_rt_at = g_now; } } }
bool audio_held() { return g_held; }
void audio_prepare() {}
static void save_wav()
{
    const char* fn = getenv("SOUNDWAV");
    if (!fn || g_wav.empty()) return;
    FILE* o = fopen(fn, "wb");
    if (!o) return;
    const uint32_t len = (uint32_t)g_wav.size(), hz = kAudioHz;
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, o); };
    auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, o); };
    fwrite("RIFF", 1, 4, o); w32(36 + len); fwrite("WAVEfmt ", 1, 8, o); w32(16); w16(1); w16(1); w32(hz); w32(hz); w16(1); w16(8);
    fwrite("data", 1, 4, o); w32(len); fwrite(g_wav.data(), 1, len, o);
    fclose(o);
    printf("  %d sounds, %.1f s in %s\n", g_sounds, len / (double)hz, fn);
}
uint32_t g_now = 1000;
static std::vector<uint8_t> px(getenv("CANVAS8") ? 320 * 200 : 320 * 200 / 2);   // (exactly the canvas: ASan sees an overrun)
// (4 bits a pixel as on the board since v0.87.0; CANVAS8=1: a byte a pixel;
// VGA=1: a VGA game - Darkness - in 256 colours as on the boards with
// PSRAM, a byte a pixel with the game's palette - play::canvas_depth)
static pic::Canvas C{px.data(), 320, 200, static_cast<uint8_t>(getenv("CANVAS8") ? 8 : 4)};
static int shot_n = 0;
// MUSICLOG=1: play::music_now() printed whenever it changes (the Gold Box Companion's music packs - what a
// front end would play: the scene, the script block, a won fight)
static void music_watch()
{
    static bool on = getenv("MUSICLOG") != nullptr;
    static play::MusicNow last{};
    static bool first = true;
    if (!on) return;
    const play::MusicNow m = play::music_now();
    if (!first && m.scene == last.scene && m.area == last.area && m.block == last.block && m.fights_won == last.fights_won)
        return;
    static const char* kScene[] = {"none", "titles", "explore", "overland", "fight"};
    printf("  [music] %s area %d block %d won %u\n", kScene[static_cast<int>(m.scene)], m.area, m.block,
           static_cast<unsigned>(m.fights_won));
    last = m;
    first = false;
}
#ifdef CYD_TEST_HOOKS
// Dice told what to roll (the side-by-side play test: the original's
// random encounters made the same in the engine): DIEFIX=n:v,... - every
// die of n faces rolls v (0 .. n-1); the move "~n:v;" - the next one only
static std::vector<std::pair<int, int>> g_die_once, g_die_always;
static int die_fix(int n)
{
    static const bool dlog = getenv("DICELOG") != nullptr;     // DICELOG=1: every die's faces
    if (dlog) printf("  (die %d)\n", n);
    static const int bt_faces = getenv("DIEBT") ? atoi(getenv("DIEBT")) : -1;  // DIEBT=n: who rolls the dice of n faces
    if (n == bt_faces || bt_faces == 0) {
        void* st[8];
        const int k = backtrace(st, 8);
        printf("  (die %d from", n);
        for (int i = 1; i < k; ++i) printf(" %p", st[i]);
        printf(")\n");
    }
    for (size_t i = 0; i < g_die_once.size(); ++i)
        if (g_die_once[i].first == n) {
            const int v = g_die_once[i].second;
            g_die_once.erase(g_die_once.begin() + static_cast<long>(i));
            printf("  (die %d: %d, as told)\n", n, v);
            return v;
        }
    for (auto& f : g_die_always) if (f.first == n) return f.second;
    static const bool trace = getenv("DIETRACE") != nullptr;   // DIETRACE=1: dice nobody told (the auto differ)
    if (trace) printf("  (die %d: untold)\n", n);
    return -1;
}
#endif
#ifdef CYD_TEST_HOOKS
static void place_told(const combat::Battle& b)
{
    printf("  PLACED");
    for (int i = 0; i < b.n; ++i) printf(" %d,%d%s", b.f[i].x, b.f[i].y, b.f[i].size ? "" : "(0)");
    printf("\n  names");
    for (int i = 0; i < b.n; ++i) { char nm[16] = {}; b.f[i].rec.read(reinterpret_cast<uint8_t*>(nm), 1, 15); printf(" %.*s,", (int)(uint8_t)b.f[i].rec[0] < 15 ? (int)(uint8_t)b.f[i].rec[0] : 15, nm); }
    printf("\n  health"); for (int i = 0; i < b.party_size; ++i) printf(" %d/%d/%d", (int)b.f[i].rec[0x195], (int)b.f[i].rec[0x196], (int)b.f[i].rec[0x1A4]);
    printf("\n");
    if (FILE* ff = fopen("FIELD_ENGINE.BIN", "wb")) {
        fwrite(b.ground, 1, sizeof b.ground, ff);
        fclose(ff);
    }
}
#endif
static bool g_quiet = false;         // (moves between two '`': no snapshots)
// STATELOG=1 (the auto differ): with every snapshot the party's place and
// each member's record in Pool's / the game's own layout (hex)
static void state_log(const char* name)
{
    if (!getenv("STATELOG") || !play::pt || !play::d) return;
    printf("  STATE %s pos %d %d %d sel %d n %d screen %d anim %d\n", name, play::pos_x(), play::pos_y(), play::dir(),
           play::pt->selected, play::pt->count, (int)play::screen, play::anim_block);
    if (play::ground && play::ground->any_money())     // (the treasure's coins: Pool's DS 0x67F4 in the original)
        printf("  GROUND %d %d %d %d %d %d %d\n", play::ground->money[0], play::ground->money[1], play::ground->money[2],
               play::ground->money[3], play::ground->money[4], play::ground->money[5], play::ground->money[6]);
    for (int i = 0; i < play::pt->count; ++i) {
        uint8_t r[party::kPoolRecordSize];
        party::to_pool(play::pt->m[i], r);
        printf("  REC %d ", i);
        for (size_t k = 0; k < sizeof r; ++k) printf("%02X", r[k]);
        printf("\n");
    }
}
// COMPANION=1: with each snapshot the 480x320 Companion panel's Party and
// (in a fight) Battle views beside the canvas, and 320x240's battlefield
// page (game/companion.*; the text in the engine's Clear font at 6 px)
static void panel_shot(const char* name);
static const char* g_shot_dir = nullptr;   // (PAGESHOTS: a fight page's snapshot to pages/, outside the step numbering)
static void shot(const char* tag)
{
    if (g_quiet) return;
    char name[64];
    if (g_shot_dir) snprintf(name, sizeof name, "%s/%s.ppm", g_shot_dir, tag);
    else snprintf(name, sizeof name, "out/%02d_%s.ppm", shot_n++, tag);
    if (!g_shot_dir) state_log(name);
    FILE* f = fopen(name, "wb");
    if (!f) return;                     // no out/ folder: no snapshots
    fprintf(f, "P6 320 200 255\n");
    const int swap = play::fight_colours();      // the fight's colours: 0 and 8 swapped (2: 8 black)
    // LCD: what the board's screen would show - only the rows the game
    // marked as changed reach it (play::take_dirty, as the viewer does)
    static std::vector<uint8_t> lcd(320 * 200, 0);
    std::vector<uint8_t> all(320 * 200);
    for (int y = 0; y < 200; ++y) C.get_row(0, y, 320, all.data() + y * 320);
    if (getenv("LCD")) {
        int y0, y1;
        play::take_dirty(y0, y1);
        if (y1 > y0) memcpy(lcd.data() + y0 * 320, all.data() + y0 * 320, (size_t)(y1 - y0) * 320);
    }
    const pic::Rgb* vpal = nullptr;
    if (C.vga && play::palette(&vpal, true)) {
        if (getenv("IDXDUMP")) {        // IDXDUMP=1: the snapshot's palette indexes (<name>.idx) and its palette (.pal)
            std::string n(name);
            if (FILE* g = fopen((n + ".idx").c_str(), "wb")) { fwrite(all.data(), 1, all.size(), g); fclose(g); }
            if (FILE* g = fopen((n + ".pal").c_str(), "wb")) { for (int i = 0; i < 256; ++i) { fputc(vpal[i].r, g); fputc(vpal[i].g, g); fputc(vpal[i].b, g); } fclose(g); }
        }
        for (uint8_t v : (getenv("LCD") ? lcd : all)) { const pic::Rgb& c = vpal[v]; fputc(c.r, f); fputc(c.g, f); fputc(c.b, f); }
        fclose(f);
        if (getenv("COMPANION")) panel_shot(name);
        return;
    }
    // (the Dark Queen in 16 colours: its EGA palette registers - play::palette)
    const pic::Rgb* ega = play::palette(&vpal, true) ? vpal : pic::kEga;
    if (getenv("REGSLOG")) {        // REGSLOG=1: the 16 colours each snapshot is shown in
        printf("  regs %s:", name);
        for (int i = 0; i < 16; ++i) printf(" %02X%02X%02X", ega[i].r, ega[i].g, ega[i].b);
        printf("\n");
    }
    for (uint8_t v : (getenv("LCD") ? lcd : all)) { int k = v & 15; if (swap == 1 && (k == 0 || k == 8)) k ^= 8; else if (swap == 2 && k == 8) k = 0; else if (swap == 3 && k == 8) k = 1; const pic::Rgb& c = ega[k]; fputc(c.r, f); fputc(c.g, f); fputc(c.b, f); }
    fclose(f);
    if (getenv("COMPANION")) panel_shot(name);
}
#include "game/companion.cpp"
// The game screen value's colour as the board shows it (the fight's swap, a VGA palette)
static pic::Rgb sim_colour(int v)
{
    const pic::Rgb* vpal = nullptr;
    if (C.vga && play::palette(&vpal, true)) return vpal[v & 255];
    const int swap = play::fight_colours();
    int k = v & 15;
    if (swap == 1 && (k == 0 || k == 8)) k ^= 8;
    else if (swap == 2 && k == 8) k = 0;
    else if (swap == 3 && k == 8) k = 1;
    return pic::kEga[k];
}
struct SimPainter final : companion::Painter {
    int W, H;
    std::vector<uint8_t> px;
    SimPainter(int w, int h) : W(w), H(h), px((size_t)w * h * 3, 0) {}
    void dot(int x, int y, uint16_t c)
    {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        uint8_t* o = &px[((size_t)y * W + x) * 3];
        o[0] = (uint8_t)((c >> 11) << 3); o[1] = (uint8_t)(((c >> 5) & 63) << 2); o[2] = (uint8_t)((c & 31) << 3);
    }
    void fill(int x, int y, int w, int h, uint16_t c) override { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) dot(x + i, y + j, c); }
    void text(int x, int y, const char* s, uint16_t c) override
    {
        for (; *s; ++s, x += 6) {
            const int ch = (unsigned char)*s;
            const uint8_t* g = ch >= 'A' && ch <= 'Z' ? font::kClearUpper[ch - 'A'] : ch >= 'a' && ch <= 'z' ? font::kClearLower[ch - 'a']
                             : ch >= 32 && ch < 64 ? font::kClearText[ch - 32] : nullptr;
            if (!g) continue;
            for (int r = 0; r < 8; ++r) for (int i = 0; i < 6; ++i) if (g[r] >> (7 - (i * 8 + 3) / 6) & 1) dot(x + i, y + r, c);
        }
    }
    uint16_t colour(int v) override { const pic::Rgb c = sim_colour(v); return style::rgb(c.r, c.g, c.b); }
    void canvas(int x0)
    {
        std::vector<uint8_t> row(320);
        for (int y = 0; y < 200; ++y) {
            C.get_row(0, y, 320, row.data());
            for (int x = 0; x < 320; ++x) { const pic::Rgb c = sim_colour(row[x]); uint8_t* o = &px[((size_t)y * W + x0 + x) * 3]; o[0] = c.r; o[1] = c.g; o[2] = c.b; }
        }
    }
    void save(const char* name)
    {
        FILE* f = fopen(name, "wb");
        if (!f) return;
        fprintf(f, "P6 %d %d 255\n", W, H);
        fwrite(px.data(), 1, px.size(), f);
        fclose(f);
    }
};
static void panel_shot(const char* name)
{
    // (the members' classes: levels and the ready ones - "READY i lv... ready=bits")
    for (int i = 0; i < play::panel_members(); ++i) {
        play::PanelMember m;
        if (!play::panel_member(i, m)) continue;
        printf("  READY %d %s lv", i, m.name);
        for (int c = 0; c < 8; ++c) printf(" %d", m.lv[c]);
        printf(" exp %u ready=%02X health %d fx=%04X\n", (unsigned)play::pt->m[i].exp(), m.ready, m.health, m.fx);
    }
    std::string base(name);
    base.resize(base.size() - 4);
    SimPainter a(480, 200);
    a.canvas(0);
    a.fill(320, 0, 1, 200, style::kKeyEdge);
    companion::draw_party(a, {321, 0, 159, 200}, true);
    a.save((base + "_party.ppm").c_str());
    if (const char* pa = getenv("PARTYAREA")) {     // (PARTYAREA=w,h: the party view alone at that size - mockups)
        int pw = 0, ph = 0;
        if (sscanf(pa, "%d,%d", &pw, &ph) == 2 && pw > 0 && ph > 0 && pw <= 800 && ph <= 600) {
            SimPainter d(pw, ph);
            companion::draw_party(d, {0, 0, pw, ph}, true);
            d.save((base + "_partyarea.ppm").c_str());
        }
    }
    if (!play::fighting()) return;
    SimPainter b(480, 200);
    b.canvas(0);
    b.fill(320, 0, 1, 200, style::kKeyEdge);
    companion::draw_battle(b, {321, 0, 159, 200}, true);
    printf("  [companion] panel %d px a square", companion::battle_cell());
    b.save((base + "_battle.ppm").c_str());
    SimPainter c(320, 200);
    companion::draw_battle(c, {0, 0, 320, 200}, true, true);
    printf(", 320x240 page %d px\n", companion::battle_cell());
    c.save((base + "_page.ppm").c_str());
}
// ITEMOPS on the items screen: a digit picks list line n, a letter taps
// that menu word, @n taps party row n (Trade), '#' lists the items
static void item_ops(const char* ops)
{
    auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
    auto list = [&]() {
        const party::Character* ch = play::pt->sel();
        char n[20]; ch->name(n, 20);
        printf("  %s: %d items, gold worth %d, menu [%s%s]\n", n, ch->n_items, rules::gold_worth(*ch), play::menu.prompt, play::menu.s);
        if (play::screen == play::Screen::Items)
            for (int i = 0; i < ch->n_items; ++i) { char l[64]; play::list_line(i, l, 64); printf("    %d %s\n", i, l); }
    };
    list();
    for (const char* q = ops; *q; ++q) {
        if (*q == '#') list();
        else if (*q == '@') { ++q; play::tap(16, (4 + (*q - '0')) * 8 + 2, C); }
        else if (*q >= '0' && *q <= '9') { int n = *q - '0'; while (q[1] >= '0' && q[1] <= '9') n = n * 10 + (*++q - '0'); play::plist.index = n; }   // (a list line: 1 or 2 digits)
        else { tap_word(*q); printf("  after %c: screen %d menu [%s%s]\n", *q, (int)play::screen, play::menu.prompt, play::menu.s); }
        g_now += 5000; play::tick(g_now, C); music_watch();
    }
    shot("item_ops");
}
// Ops on any screen (CAMPRUN): letters tap menu words, digits pick a list
// line, %n taps party row n at column 17, &n taps text row n, =n; types a
// number, '#' prints the screen, '~' runs ticks for a minute of game time,
// '?' the selected one's memorized list, '!' everyone's HP and effects, -n sets member n to 1 HP,
// 'v' / '^' the cursor keys Down / Up, '[' gives the selected one a magic-user's scroll of 3 spells, ']' lists their items and spell book,
// '{' a readied potion of healing, '}' a readied wand of magic missiles, '(' a readied bow and 20 arrows,
// '|' the Quick Actions page opened, '<' / '>' the cursor keys Left / Right, ',' Select (each a snapshot qa<n>),
// '<' '>' Left / Right, ';' Select (play::nav), '*' Esc (play::back), 'Z' everyone's memorized spells forgotten, @X a tap on the menu word X (a digit too: "1st-color"); CAMPTICK=ms the time after
// each op (5000)
static void run_ops(const char* q)
{
    auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
    int n = 0;
    for (; *q; ++q) {
        if (*q == '#') {
            const party::Character& ch = *play::pt->sel();
            char nm[20]; ch.name(nm, 20);
            printf("  screen %d menu [%s%s] %s HP %d/%d\n", (int)play::screen, play::menu.prompt, play::menu.s, nm, ch.hp(), ch.hp_max());
            char t[16]; snprintf(t, 16, "ops%d", n++); shot(t);
        } else if (*q == '%') { ++q; play::tap(17 * 8 + 2, (4 + (*q - '0')) * 8 + 2, C); }
        else if (*q == '&') { ++q; int r = 0; while (*q >= '0' && *q <= '9') r = r * 10 + (*q++ - '0'); --q; play::tap(4 * 8 + 2, r * 8 + 2, C); }
        else if (*q == '=') { ++q; while (*q && *q != ';') play::input_key(*q++, C); play::input_key('\n', C); }
        else if (*q == '?') { const party::Character& ch = *play::pt->sel(); printf("  list:"); for (int i = 0; i < 84; ++i) if (ch.rec[0x1E + i]) printf(" %s%d", ch.rec[0x1E + i] & 0x80 ? "*" : "", ch.rec[0x1E + i] & 0x7F); printf("  (to learn %d)\n", ch.rec[0x72]); }
        else if (*q == '[') { party::Character& ch = *play::pt->sel(); uint8_t* it = ch.items[ch.n_items++]; memset(it, 0, 63); it[0x2E] = 0x3D; it[0x2F] = 0xD1; it[0x30] = 0xD4; it[0x3C] = 0x0C; it[0x3D] = 0x1E; it[0x3E] = 0x2F; it[0x37] = 1; }
        else if (*q == '{' || *q == '}') {      // a readied potion of healing (Cure Light Wounds) / a wand of 30 magic missiles
            party::Character& ch = *play::pt->sel(); uint8_t* it = ch.items[ch.n_items++]; memset(it, 0, 63);
            it[0x2E] = 0x47; it[0x37] = 1; it[0x34] = 1;
            if (*q == '{') { it[0x2F] = 0xB9; it[0x30] = 0xA7; it[0x31] = 0x40; it[0x3C] = 1; it[0x3D] = 0x03; }
            else { it[0x2F] = 0xCE; it[0x30] = 0xA7; it[0x31] = 0x45; it[0x3C] = 30; it[0x3D] = 0x0F; } }
        else if (*q == '(') {                   // a readied long bow and 20 arrows
            party::Character& ch = *play::pt->sel();
            uint8_t* it = ch.items[ch.n_items++]; memset(it, 0, 63); it[0x2E] = 41; it[0x34] = 1; it[0x37] = 10; it[0x2F] = 0x29;
            it = ch.items[ch.n_items++]; memset(it, 0, 63); it[0x2E] = 73; it[0x34] = 1; it[0x39] = 20; it[0x37] = 1; it[0x2F] = 0x49; }
        else if (*q == ']') { const party::Character& ch = *play::pt->sel(); printf("  items %d:", ch.n_items); for (int i = 0; i < ch.n_items; ++i) printf(" %02X(%02X %02X %02X w%02X)", ch.items[i][0x2E], ch.items[i][0x3C], ch.items[i][0x3D], ch.items[i][0x3E], ch.items[i][0x30]); printf("  book:"); for (int s2 = 1; s2 <= 100; ++s2) if (ch.rec[0x79 + s2 - 1]) printf(" %d", s2); printf("\n"); }
        else if (*q == '-') { ++q; play::pt->m[*q - '0'].rec[0x1A4] = 1; }
        else if (*q == '`') {                   // '`': the selected's first item cursed and readied, its curse effect too (a test)
            party::Character& ch = *play::pt->sel();
            if (ch.n_items) { ch.items[0][0x36] = 1; ch.items[0][0x34] = 1; }
            spells::add_affect(ch, play::d->prof->cures.curse, 1440, 0, false);
            printf("  cursed: item 0 %02X, effects %d\n", ch.n_items ? ch.items[0][0x2E] : 0, ch.n_affects); }
        else if (*q == '\\') {                  // '\\': the selected dead (a test)
            party::Character& ch = *play::pt->sel();
            ch.rec[0x195] = party::Dead; ch.rec[0x1A4] = 0;
            printf("  dead: Con %d/%d HP max %d\n", ch.rec[0x18], ch.rec[0x19], ch.hp_max()); }
        else if (*q == 'Z') {                   // 'Z': every member's memorized spells forgotten (a memorize check's start)
            for (int i = 0; i < play::pt->count; ++i) { memset(play::pt->m[i].rec + 0x1E, 0, 84); play::pt->m[i].rec[0x72] = 0; }
            printf("  memorized spells cleared\n"); }
        else if (*q == '!') { for (int i = 0; i < play::pt->count; ++i) { const party::Character& ch = play::pt->m[i]; char nm[20]; ch.name(nm, 20); printf("  %s HP %d/%d st %d fx:", nm, ch.hp(), ch.hp_max(), ch.health()); for (int k = 0; k < ch.n_affects; ++k) printf(" %02X/%d/%d", ch.affects[k][0], ch.affects[k][1] | ch.affects[k][2] << 8, ch.affects[k][3]); printf("\n"); } }
        else if (*q == '~') { for (int k = 0; k < 600; ++k) { g_now += 100; play::tick(g_now, C); music_watch(); } }
        // (the Quick tab's model: '|' quick_begin and each row's switches, ','
        // toggles row 0's next column - the tab itself is the engine's Game menu)
        else if (*q == '|' || *q == ',') {
            static int qa_k = 0;
            if (*q == '|') printf("  quick tab: %d rows\n", play::quick_begin());
            else printf("  quick toggle 0,%d: %s\n", qa_k, play::quick_toggle(0, qa_k++ % quickacts::kCols) ? "written" : "not written");
            for (int r = 0; r < play::qa_rows; ++r) { char nm[24]; play::quick_name(r, nm, sizeof nm); printf("    %-16s %s %02X\n", nm, play::quick_npc(r) ? "NPC" : "   ", play::quick_get(r)); }
            continue;
        }
        else if (*q == '"' && q[1]) { ++q; const bool ok = play::cheat_open(*q - '0', C); printf("  cheat %c: %s, screen %d, %d goods\n", *q, ok ? "open" : "not ready", (int)play::screen, play::ground ? play::goods_count() : -1); }     // ("n: the Cheats tab's 0 Healer, 1 Merchant, 2 Sanctuary)
        else if (*q == '$') printf("  clock %d %d %d %d %d (screen %d)\n", play::vm->get(0x4BC6), play::vm->get(0x4BC7), play::vm->get(0x4BC8), play::vm->get(0x4BC9), play::vm->get(0x4BCA), (int)play::screen);
        else if (*q == 'v' || *q == '^') {      // the cursor keys Down / Up (a list's highlight)
            play::nav(*q == 'v' ? play::Nav::Down : play::Nav::Up, C);
            printf("  %c: spell list sel %d top %d of %d\n", *q, play::sl.sel, play::sl.top, play::sl.n);
        }
        else if (*q >= '0' && *q <= '9') play::plist.index = *q - '0';
        else if (*q == '<' || *q == '>') play::nav(*q == '<' ? play::Nav::Left : play::Nav::Right, C);
        else if (*q == ';') { int x, y; if (play::nav_point(&x, &y)) play::tap(x, y, C); }    // (';' Select: a tap on the highlighted word / line)
        else if (*q == '*') play::back(C);
        else if (*q == '@' && q[1]) tap_word(*++q);     // (@X: the word X, digits too)
        else tap_word(*q);
        // (CAMPTICK=ms: the time between the ops - short: a message on the menu line still up)
        g_now += getenv("CAMPTICK") ? atoi(getenv("CAMPTICK")) : 5000; play::tick(g_now, C); music_watch();
    }
}
static std::string last_text;
static std::vector<int> choices; static size_t ci = 0;
static int next_choice(int dflt) { return ci < choices.size() ? choices[ci++] : dflt; }
// Runs until the game waits for the player: auto-answers with `choice`
// WINFIGHT=1: a play-through's cheat - every foe down whenever a fight is up (replays too; the fight's rules
// are the rule checks' business; the script's after-fight part runs). Not once the fight's results are up: its
// monsters' records are gone. Run between moves AND while the fight ticks (settle) - between moves only, the
// foes' first turns came first (the Dark Queen's cave: a fireball before the first token, two dead)
static void win_fight()
{
    if (!getenv("WINFIGHT") || !play::fg || play::screen != play::Screen::Fight || !play::ml ||
        play::fg->st == play::FSt::Results || play::fg->st == play::FSt::Destroyed || play::fg->st == play::FSt::NpcShare)
        return;
    for (int i = 0; i < play::fg->b.n; ++i) {
        combat::Fighter& f = play::fg->b.f[i];
        if (!f.size || !f.team()) continue;
        f.rec[0x1A4] = 0; f.rec[0x195] = 6; f.rec[0x196] = 0;
    }
}

static void settle(int choice = 0, int max_ms = 60000)
{
    for (int t = 0; t < max_ms; t += 20) {
        g_now += 20;
        play::tick(g_now, C); music_watch();
        win_fight();
        // MONSTATE=1: each fighter's square, status and HP as each round starts (and as the fight ends)
        static const bool monstate = getenv("MONSTATE") != nullptr;
        static int ms_round = -1;
        if (monstate && play::fg && play::ml && play::screen == play::Screen::Fight && play::fg->b.tables &&
            play::fg->st != play::FSt::Results && play::fg->st != play::FSt::Destroyed && play::fg->b.round != ms_round) {   // (the monsters' records go before the results)
            const auto& b = play::fg->b;
            ms_round = b.round;
            if (b.round == 0)       // (and the field once: # wall / obstacle, . floor, fighters by index 0-9 a-z)
                for (int y = 0; y < combat::kH; ++y) {
                    printf("  MS %2d ", y);
                    for (int x = 0; x < combat::kW; ++x) {
                        const int w = b.who[y][x];
                        const uint8_t* g = combat::tile(b, *b.tables, x, y);
                        char c = !b.ground[y][x] ? ' ' : (!g || g[0] == 0xFF) ? '#' : '.';
                        if (w) c = w - 1 < 10 ? static_cast<char>('0' + w - 1) : static_cast<char>('a' + (w - 11) % 26);
                        putchar(c);
                    }
                    printf("\n");
                }
            printf("  MONSTATE round %d:", b.round);
            for (int i = 0; i < b.n; ++i)
                if (b.f[i].size) printf(" %d@%d,%d s%d h%d", i, b.f[i].x, b.f[i].y, b.f[i].status(), (int)b.f[i].rec[0x1A4]);
            printf("\n");
        }
        static const bool pageshots = getenv("PAGESHOTS") != nullptr;   // PAGESHOTS=1: every fight page shown, to pages/ (the auto differ's frames)
        if (pageshots && play::fg) {
            static int last_at = -1, n = 0;
            if (play::fg->st == play::FSt::Pages && play::fg->at != last_at) {
                char t[24];
                snprintf(t, sizeof t, "page%04d", n++);
                g_shot_dir = "pages";
                shot(t);
                g_shot_dir = nullptr;
            }
            last_at = play::fg->st == play::FSt::Pages ? play::fg->at : -1;
        }
        { char jk; int jn; if (play::journal_request(&jk, &jn)) printf("  JOURNAL %c %d\n", jk, jn); }
        using namespace play;
        if (play::lk.on) {                // (Treasures' LUCK texts: a tap at each page's end)
            if (play::lk.prompt) { shot("luck"); play::tap(10, 10, C); }
            else if (play::rom.asking) { shot("ask"); play::tap((int)strlen(play::menu.prompt) * 8 + 2 + (getenv("ROMREJECT") ? play::menu.start[1] * 8 : 0), text::kMenuRow * 8 + 2, C); }
            continue;
        }
        if (play::screen == play::Screen::Finale) {     // (the Dark Queen's ending: a shot a second)
            if (t % 1000 == 0) shot("finale");
            continue;
        }
        if (play::screen == play::Screen::Movie) {      // (Darkness's ending movie: a shot a second; MOVIEKEY=ms a tap then)
            if (t % 1000 == 0) shot("movie");
            if (const char* mk = getenv("MOVIEKEY"))      // (MOVIEKEY=ms[,ms...]: a tap at each)
                for (const char* q = mk; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : nullptr)
                    if (t == atoi(q)) { play::tap(10, 10, C); printf("  movie tap at %d ms\n", t); }
            continue;
        }
        if (!waiting) return;
        const auto wt = vm->wait();
        // MANUAL=1 (the side-by-side tool): nothing answered - back to the
        // moves as soon as the game waits for the player
        if (getenv("MANUAL") && (page_prompt || play::input() != play::Input::None || wt == ecl::Wait::Menu ||
                                 wt == ecl::Wait::Who || wt == ecl::Wait::Key || (wt == ecl::Wait::ListMenu && list_wait))) {
            if (wt == ecl::Wait::Menu) { printf("  MENU prompt=%s:", vm->prompt()); for (int i = 0; i < vm->items(); ++i) printf(" [%s]", vm->item(i)); printf("\n"); }
            if (wt == ecl::Wait::ListMenu && list_wait) { printf("  LIST prompt=%s:", vm->prompt()); for (int i = 0; i < vm->items(); ++i) printf(" [%s]", vm->item(i)); printf("\n"); }
            if (play::input() != play::Input::None) printf("  INPUT WAIT %s\n", play::input() == play::Input::Number ? "number" : "text");
            return;
        }
        if (play::input() != play::Input::None) {
            // TYPE=a,b,c: one answer each time (the last one again after them)
            static int typed = 0;
            const char* all = getenv("TYPE") ? getenv("TYPE") : "42";
            const char* t = all;
            for (int k = 0; k < typed && strchr(t, ','); ++k) t = strchr(t, ',') + 1;
            ++typed;
            char ans[64];
            snprintf(ans, sizeof ans, "%.*s", (int)(strchr(t, ',') ? strchr(t, ',') - t : (long)strlen(t)), t);
            t = ans;
            printf("  INPUT %s: typing %s\n", play::input() == play::Input::Number ? "number" : "text", t);
            for (const char* q = t; *q; ++q) play::input_key(*q, C);
            shot("input");
            play::input_key('\n', C);
            continue;
        }
        if (wt == ecl::Wait::Print && (getenv("ALLTEXT") ? last_text != std::string(vm->text()) : !play::t_started && last_text != std::string(vm->text()) + std::to_string((long)play::w.row))) { last_text = std::string(vm->text()) + (getenv("ALLTEXT") ? std::string() : std::to_string((long)play::w.row)); printf("  TEXT%s: %s\n", vm->clear() ? " (clear)" : "", vm->text()); }
        if (wt == ecl::Wait::Pause && getenv("PAUSESHOT")) { static int last = -1; if (last != (int)play::vm->pc()) { last = play::vm->pc(); shot("pause"); } }
        if (page_prompt) { shot("page"); play::tap(10, 10, C); continue; }
        if (wt == ecl::Wait::Menu) {
            for (int k = 0; k < 20; ++k) { g_now += 20; play::tick(g_now, C); music_watch(); }
            if (play::anim_block >= 0 && getenv("ANIMSHOTS")) for (int k = 0; k < play::d->anim.frames; ++k) { play::anim_draw(k); char t[16]; snprintf(t, 16, "frame%d", k); shot(t); }
            printf("  [anim block=%d frames=%d frame=%d] ", play::anim_block, play::d->anim.frames, play::anim_frame); printf("  [cursor wanted=%d on=%d bigpic=%d cities=%d city=%d]\n", (int)play::cursor_wanted(), (int)play::cursor_on, play::bigpic, play::d->cities, play::vm->get(0x4CA1));
            printf("  MENU prompt=%s:", vm->prompt());
            for (int i = 0; i < vm->items(); ++i) printf(" [%s]", vm->item(i));
            int c = vm->items() > 1 ? next_choice(choice) : 0;
            printf(" -> %d\n", c);
            if (getenv("MENULINE")) printf("  menu line [%s%s] %d choices\n", menu.prompt, menu.s, menu.count);
            shot("menu");
            if (c >= vm->items()) c = 0;
            int col = 0;
            if (c < menu.count) col = text::word_col(menu, c);
            if (menu.count == 0) col = 0;
            play::tap(col * 8 + 2, text::kMenuRow * 8 + 2, C);
            continue;
        }
        if (wt == ecl::Wait::Who) {
            printf("  WHO [%s%s] -> %d\n", menu.prompt, menu.s, choice);
            shot("who");
            play::tap(17 * 8 + 2, (4 + choice) * 8 + 2, C);
            for (int i = 0; i < menu.count; ++i) if (text::key(menu, i) == 'S') play::tap(text::word_col(menu, i) * 8 + 2, text::kMenuRow * 8 + 2, C);
            continue;
        }
        if (wt == ecl::Wait::Key) { printf("  KEY (press enter)\n"); shot("key"); play::tap(10, 10, C); continue; }
        if (wt == ecl::Wait::ListMenu && list_wait) {
            printf("  LIST prompt=%s:", vm->prompt());
            for (int i = 0; i < vm->items(); ++i) printf(" [%s]", vm->item(i));
            int c = next_choice(choice);
            printf(" -> %d\n", c);
            shot("list");
            play::tap(12, (list_row0 + (c < vm->items() ? c : 0)) * 8 + 2, C);
        }
    }
    printf("  (still waiting)\n");
}

// (the save stopped at a script's wait: answered (EDITCHOICE, else the first word) until the cheats' place - EDITTEST,
// ACMAX)
static void ed_wait_ready()
{
    for (int k = 0; k < 30 && !play::edit_ready(); ++k) {
        if (getenv("EDITTRACE")) printf("  (edit wait: screen %d menu [%s%s])\n", (int)play::screen, play::menu.prompt, play::menu.s);
        // (a menu with Exit / Leave: that word - a treasure, the camp, a town; else the first)
        bool out = false;
        for (int i = 0; !getenv("EDITCHOICE") && i < play::menu.count && !out; ++i) {
            const char k = text::key(play::menu, i);
            if (k == 'N' && play::screen != play::Screen::Game) {     // (No: "go back to the treasure?" - leave it)
                int x, y;
                if (play::nav_point(&x, &y)) play::tap(text::word_col(play::menu, i) * 8 + 2, y, C);
                out = true;
            } else if (k == 'E' || k == 'L') {
                play::tap(text::word_col(play::menu, i) * 8 + 2, text::kMenuRow * 8 + 2, C);
                out = true;
            }
        }
        if (!out && play::menu.count == 1 && play::screen == play::Screen::Fight) {     // (a fight's last page)
            play::tap(text::word_col(play::menu, 0) * 8 + 2, text::kMenuRow * 8 + 2, C);
            out = true;
        }
        if (out)
            for (int t = 0; t < 100; ++t) { g_now += 20; play::tick(g_now, C); music_watch(); }
        else
            settle(getenv("EDITCHOICE") ? atoi(getenv("EDITCHOICE")) : 0, 3000);
    }
}

static void codedump()
{
    // CODEDUMP=from,count (hex vm address, decimal bytes): the loaded script's raw bytes - a table the script
    // reads by GET TABLE (the Dark Queen's overland map: 30 rows of 38 at 0xA97D)
    unsigned a0 = 0, n = 0;
    sscanf(getenv("CODEDUMP"), "%x,%u", &a0, &n);
    const auto& gs = play::d->gs;
    const uint8_t* c = ecl::code_of(gs);
    for (unsigned i = 0; i < n; ++i) {
        const unsigned at = a0 - 0x8000 + i;
        if (i % 38 == 0) printf("%s  %04X:", i ? "\n" : "", a0 + i);
        printf(" %02X", at < gs.code_len ? c[at] : 0);
    }
    printf("\n");
}
static void disasm()
{
    {
        // DISASM=from,to (hex, vm addresses): the loaded script's instructions
        unsigned a0 = 0, a1 = 0xFFFF;
        sscanf(getenv("DISASM"), "%x,%x", &a0, &a1);
        const auto& gs = play::d->gs;
        for (uint32_t at = 0; at < gs.code_len;) {
            ecl::Insn in;
            if (!ecl::decode(ecl::code_of(gs), gs.code_len, at, *play::d->prof->ecl_ops, in)) { ++at; continue; }
            const unsigned va = 0x8000 + in.at;
            if (va >= a0 && va <= a1) {
                printf("%04X op %02X:", va, in.op);
                uint32_t sp = in.at + 1;
                for (int k = 0; k < in.count && k < ecl::kMaxOps; ++k) {
                    printf(" %X:%04X", in.ops[k].code, in.ops[k].word());
                    if (in.ops[k].code == 0x80) {
                        // the packed string after it: 3 bytes = four 6-bit characters
                        while (sp + 1 < in.next && !(ecl::code_of(gs)[sp] == 0x80 && ecl::code_of(gs)[sp + 1] == in.ops[k].low)) ++sp;
                        const uint8_t* b = ecl::code_of(gs) + sp + 2;
                        printf(" \"");
                        uint32_t bits = 0; int nb = 0;
                        for (int i = 0; i < in.ops[k].low; ++i) {
                            bits = bits << 8 | b[i]; nb += 8;
                            while (nb >= 6) { int ch = bits >> (nb - 6) & 63; nb -= 6; if (ch == 0) continue; putchar(ch <= 26 ? 'A' + ch - 1 : ch); }
                        }
                        printf("\"");
                        sp += 2 + in.ops[k].low;
                    }
                }
                if (in.count > ecl::kMaxOps) {
                    // (a table longer than the decoder keeps: its bytes, to read the rest by hand)
                    printf(" RAW");
                    for (uint32_t q = in.at; q < in.next; ++q) printf(" %02X", ecl::code_of(gs)[q]);
                }
                printf("\n");
            }
            at = in.next;
        }
    }
}

static uint32_t world_hash()
{
    // (Darkness's background picture - its pointer and id - left out: a
    // fight drops it and the next 3D view reads it again)
    // (Gateway's big wall sets' far tiles: their contents, not where the
    // heap put them - a fight lets them go and reads them again)
    // (NOWH=1: no hash - an AREA / BLOCK start into another area's walls can leave the world's far tiles
    // pointing at another area's sets; 2026-11-29, Gateway's arena from save A)
    if (getenv("NOWH")) return 0;
    static view3d::World w;
    memcpy(static_cast<void*>(&w), &play::d->world, sizeof w);
    uint32_t h = 2166136261u;
    for (view3d::TileSet& ts : w.sets) {
        for (int i = 0; ts.extra && i < ts.extra_count * 32; ++i) h = (h ^ ts.extra[i / 32][i % 32]) * 16777619u;
        ts.extra = nullptr;
    }
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&w);
    const size_t skip0 = offsetof(view3d::World, back), skip1 = offsetof(view3d::World, back_id) + 1;
    for (size_t i = 0; i < sizeof(view3d::World); ++i)
        if (i < skip0 || i >= skip1) h = (h ^ p[i]) * 16777619u;
    return h;
}
static uint32_t w0 = 0;              // the 3D view's walls before the fight (RUNAT)
static void run_fight()
{

            // FIGHT: the fight played out - Quick for each party member on
            // their menu (FIGHT=m: their menu is left alone and snapshots
            // taken), the results and treasure tapped through
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
            shot("fight_start");
            heap_mark("fight start");
            if (getenv("FIGHTCHECK") && play::fg && play::fg->b.tables) {
                // FIGHTCHECK: can each party fighter walk to an enemy (walls only)? how many show?
                const combat::Battle& b = play::fg->b;
                int stuck = 0, shown = 0;
                for (int i = 0; i < b.party_size; ++i) {
                    const auto& f = b.f[i];
                    if (f.x >= b.vx && f.x < b.vx + 7 && f.y >= b.vy && f.y < b.vy + 7) ++shown;
                    static uint8_t seen[combat::kH][combat::kW];
                    memset(seen, 0, sizeof seen);
                    int qx[combat::kH * combat::kW], qy[combat::kH * combat::kW], h = 0, t = 0;
                    qx[t] = f.x; qy[t++] = f.y; seen[f.y][f.x] = 1;
                    bool found = false;
                    while (h < t && !found) {
                        const int x = qx[h], y = qy[h++];
                        for (int dd = 0; dd < 8 && !found; ++dd) {
                            const int nx = x + geo::dx(dd), ny = y + geo::dy(dd);
                            if (nx < 0 || ny < 0 || nx >= combat::kW || ny >= combat::kH || seen[ny][nx]) continue;
                            const int w = b.who[ny][nx];
                            if (w && w - 1 >= b.party_size) { found = true; break; }
                            const uint8_t* g = combat::tile(b, *b.tables, nx, ny);
                            if (!g || g[0] == 0xFF) continue;
                            seen[ny][nx] = 1; qx[t] = nx; qy[t++] = ny;
                        }
                    }
                    if (!found) { ++stuck; printf("  STUCK fighter %d at %d,%d (reach %d squares)\n", i, f.x, f.y, t); }
                }
                printf("  FIGHTCHECK at %d,%d %s: %d stuck, %d of %d party shown (view %d,%d)\n", play::pos_x(), play::pos_y(), geo::dir_name(play::dir()), stuck, shown, b.party_size, b.vx, b.vy);
                if (getenv("FIGHTCHECK")[0] == 'q') { play::close(); exit(0); }
            }
            play::log_pages = getenv("PAGELOG") != nullptr;
            if (getenv("GROUNDS") && play::fg) {        // GROUNDS: the field's ground values round the party
                const auto& b = play::fg->b;
                for (int t = 20; t < 25; ++t) printf("  tile %d: %02X %02X %02X\n", t, play::fg->tile[t] ? play::fg->tile[t][0] : 0xEE, play::fg->tile[t] ? play::fg->tile[t][100] : 0xEE, play::fg->tile[t] ? play::fg->tile[t][287] : 0xEE);
                for (int y = b.f[0].y - 4; y <= b.f[0].y + 4; ++y) {
                    for (int x = b.f[0].x - 8; x <= b.f[0].x + 8; ++x) printf("%3d", (x >= 0 && y >= 0 && x < combat::kW && y < combat::kH) ? b.ground[y][x] : -1);
                    printf("\n");
                }
            }
            if (play::fg) for (int i = 0; i < play::fg->b.n; ++i) { const auto& f = play::fg->b.f[i]; char nm[16] = {}; f.rec.read(reinterpret_cast<uint8_t*>(nm), 1, 15); printf("  fighter %d [%.15s] at %d,%d size %d icon %d px %p up %d rec141 %d 142 %d 144 %d hp %d/%d xp %d+%dx%d\n", i, nm, f.x, f.y, f.size, f.icon, (void*)play::fg->icon[f.icon].px[0], f.up(), (int)f.rec[0x141], (int)f.rec[0x142], (int)f.rec[0x144], (int)f.rec[0x1A4], (int)f.rec[0x78], (int)(f.rec[0x13C] | f.rec[0x13D] << 8), (int)f.rec[0x13E], (int)f.rec[0x12C]); }
            if (play::fg && getenv("RANGES"))     // RANGES=1: each of the party's ranges to each foe (Aim's "Range =")
                for (int i = 0; i < play::fg->b.party_size; ++i) {
                    printf("  ranges from %d:", i);
                    for (int k = play::fg->b.party_size; k < play::fg->b.n; ++k) {
                        int sq = -1;
                        combat::range(play::fg->b, play::fg->t, i, k, true, &sq);
                        printf(" %d", sq);
                    }
                    printf("\n");
                }
            int turns = 0, n = 0;
            const char* fops = getenv("FIGHTOPS");      // taps while the fight waits: letters, &rr rows; then Quick
            const uint32_t fight_t0 = g_now;            // (the fight's time on the game clock, at its results)
            const uint32_t ftick = getenv("FTICK") ? (uint32_t)atoi(getenv("FTICK")) : 50;     // (FTICK=ms: the fight's tick)
            for (int k = 0; k < 200000 && (play::screen == play::Screen::Fight || play::screen == play::Screen::SpellList || play::screen == play::Screen::Items || (play::fg && play::screen == play::Screen::View)); ++k) {
                g_now += ftick;
                rt_audio();
                play::tick(g_now, C); music_watch();
                if (!play::fg) continue;
                static int marked_round = -1;
                if (play::fg->b.round != marked_round && play::fg->b.round % 3 == 2) {
                    marked_round = play::fg->b.round;
                    char lab[32];
                    snprintf(lab, sizeof lab, "round %d", marked_round);
                    heap_mark(lab);
                }
                static bool speed_set = false;
                if (!speed_set && getenv("FSPEED")) {      // FSPEED=n: the fight's game speed (0 fastest)
                    speed_set = true;
                    play::vm->set(0x4BFC, (uint16_t)atoi(getenv("FSPEED")));
                }
                static bool sweep_set = false;
                if (!sweep_set && getenv("SWEEPSET")) {
                    // SWEEPSET=m:level: fighter m sweeps that many (attack level), every monster under 1 HD
                    sweep_set = true;
                    const int m = atoi(getenv("SWEEPSET")), lv = atoi(strchr(getenv("SWEEPSET"), ':') + 1);
                    play::fg->b.f[m].rec[0xDD] = (uint8_t)lv;
                    for (int i = play::fg->b.party_size; i < play::fg->b.n; ++i) play::fg->b.f[i].rec[0xE5] = 0;
                    printf("  fighter %d: sweeps %d\n", m, lv);
                }
                static bool forced_item = false;
                if (!forced_item && getenv("FORCEWEAPON")) {
                    // FORCEWEAPON=m:type: fighter m's readied weapon becomes that type (to try shots)
                    forced_item = true;
                    const int m = atoi(getenv("FORCEWEAPON")), ty = atoi(strchr(getenv("FORCEWEAPON"), ':') + 1);
                    combat::Fighter& f = play::fg->b.f[m];
                    int w = combat::weapon(f, *play::names);
                    if (w < 0 && f.member >= 0) {           // none: one is given
                        party::Character& ch = play::pt->m[f.member];
                        w = ch.n_items++;
                        memset(ch.items[w], 0, sizeof ch.items[w]);
                        ch.items[w][0x34] = 1;
                        f.items = ch.items;
                        f.n_items = ch.n_items;
                    }
                    if (w >= 0) { f.items[w][0x2E] = (uint8_t)ty; f.items[w][0x39] = 5; }
                    if (f.member >= 0) rules::recalc(play::pt->m[f.member], *play::names, play::d->facts);
                    combat::recount_attacks(play::fg->b, m);
                    printf("  fighter %d: attacks %d\n", m, f.attacks[0]);
                    printf("  fighter %d: weapon %d now type %d\n", m, w, ty);
                    if (play::fg->st == play::FSt::Menu) play::fight_menu(C);
                }
                static bool forced = false;
                if (!forced && getenv("FORCESPELL")) {
                    // FORCESPELL=m:id,id...: fighter m has those spells in memory (to try them)
                    forced = true;
                    const char* q = getenv("FORCESPELL");
                    const int m = atoi(q);
                    q = strchr(q, ':');
                    for (int k = 0; q && *q; ++k) { ++q; play::fg->b.f[m].rec[magic::kListAt + k] = (uint8_t)strtol(q, nullptr, 16); q = strchr(q, ','); }
                    play::fg->b.f[m].can_cast = true;
                    if (getenv("FORCEAI")) play::fg->b.f[m].rec[0xF7] |= 0x80;     // FORCEAI=1: the computer's (its spells too)
                    if (play::fg->st == play::FSt::Menu) play::fight_menu(C);
                    printf("  forced spells: fighter %d (of %d), list %02X %02X\n", m, play::fg->b.n, (unsigned)play::fg->b.f[m].rec[magic::kListAt], (unsigned)play::fg->b.f[m].rec[magic::kListAt + 1]);
                }
                if (play::input_mode != play::Input::None && getenv("FIGHTTYPE")) {
                    // FIGHTTYPE=text: typed (then Enter) when the fight asks for a number or a word
                    printf("  [typed %s]\n", getenv("FIGHTTYPE"));
                    for (const char* q = getenv("FIGHTTYPE"); *q; ++q) play::input_key(*q, C);
                    play::input_key('\n', C);
                    continue;
                }
                const bool asks = play::screen == play::Screen::SpellList || play::screen == play::Screen::Items ||
                                  (play::fg->st == play::FSt::Menu || play::fg->st == play::FSt::Aim || play::fg->st == play::FSt::DoneMenu ||
                                   (play::fg->st == play::FSt::Move && fops && (*fops == '>' || *fops == '.' || *fops == '!' || *fops == '#')));
                if (asks && fops && *fops == '>') {          // >d: the fight pad's direction d (0 N .. 7 NW)
                    printf("  [pad %c: %d]\n", fops[1], (int)play::fight_dir(fops[1] - '0', C));
                    fops += 2;
                    continue;
                }
                if (asks && fops && *fops == '.') {          // .: the pad's Select
                    printf("  [select: %d]\n", (int)play::fight_select(C));
                    ++fops;
                    continue;
                }
                if (asks && fops && *fops == '!') {          // !xxx,yyy: a tap on the canvas
                    int x = atoi(fops + 1), y = atoi(strchr(fops, ',') + 1);
                    play::tap(x, y, C);
                    printf("  [tap %d,%d: st %d cur %d]\n", x, y, (int)play::fg->st, play::fg->cur);
                    fops = strchr(fops, ',') + 1;
                    while (*fops >= '0' && *fops <= '9') ++fops;
                    continue;
                }
                if (asks && fops && *fops) {
                    if (*fops == '@') {             // @n: Quick the others until member n's menu
                        if (play::fg->st == play::FSt::Menu && play::fg->cur != fops[1] - '0') { tap_word('Q'); continue; }
                        fops += 2;
                        continue;
                    }
                    if (*fops == '&') { const int r = (fops[1] - '0') * 10 + (fops[2] - '0'); fops += 3; play::tap(4 * 8 + 2, r * 8 + 2, C); }
                    else if (*fops == '#') { ++fops; static int fo = 0; char t[16]; snprintf(t, 16, "fops%d", fo++); shot(t); printf("  [fight st %d screen %d cur %d items %d cast %d list %02X menu %s%s]\n", (int)play::fg->st, (int)play::screen, play::fg->cur, play::fg->cur >= 0 ? play::fg->b.f[play::fg->cur].n_items : -1, play::fg->cur >= 0 ? (int)play::fg->b.f[play::fg->cur].can_cast : -1, play::fg->cur >= 0 ? play::fg->b.f[play::fg->cur].rec[magic::kListAt] : 0, play::menu.prompt, play::menu.s); }
                    else { tap_word(*fops++); }
                    continue;
                }
                if (getenv("FXSHOTS") && play::fg->fx_on) {
                    static int fx_shots = 0;
                    if (fx_shots < atoi(getenv("FXSHOTS"))) { char t[16]; snprintf(t, 16, "fx%d", fx_shots++); shot(t); }
                    continue;
                }
                static int pages_shot = 0;
                static const int pages_max = getenv("FPAGEMAX") ? atoi(getenv("FPAGEMAX")) : 150;   // (FPAGEMAX=n: more of a long fight's pages)
                if (!getenv("REALTIME") && play::fg->st == play::FSt::Pages && pages_shot < pages_max && play::fg->until > g_now + 10) {
                    char t[16];
                    snprintf(t, 16, "fpage%d", pages_shot++);
                    shot(t);
                    g_now = play::fg->until;
                    // BODIES=1: each fallen member's square at this page (its ground, the ground drawn under
                    // it, in the 7 x 7 view or not) - to find the pages that show a body
                    if (getenv("BODIES")) {
                        const combat::Battle& b = play::fg->b;
                        for (int i = 0; i < b.n; ++i) {
                            const combat::Fighter& f = b.f[i];
                            if (f.member < 0 || f.size || f.x < 0 || f.x >= combat::kW || f.y < 0 || f.y >= combat::kH) continue;
                            const bool seen = f.x >= b.vx && f.x < b.vx + 7 && f.y >= b.vy && f.y < b.vy + 7;
                            printf("  BODY %s at %d,%d ground 0x%02X under 0x%02X%s %d,%d\n", t, f.x, f.y, b.ground[f.y][f.x],
                                   combat::ground_drawn(b, f.x, f.y), seen ? " (in view)" : "", f.x - b.vx, f.y - b.vy);
                        }
                        for (int k = 0; k < b.n_clouds; ++k)      // (and the clouds: their corner square)
                            printf("  CLOUD %s at %d,%d ground 0x%02X under 0x%02X %d,%d\n", t, b.clouds[k].x, b.clouds[k].y,
                                   b.ground[b.clouds[k].y][b.clouds[k].x], combat::ground_drawn(b, b.clouds[k].x, b.clouds[k].y),
                                   b.clouds[k].x - b.vx, b.clouds[k].y - b.vy);
                    }
                }
                if (play::fg->st == play::FSt::Aim) {
                    static int aims = 0;
                    if (aims++ < 3) { char t[16]; snprintf(t, 16, "faim%d", aims); shot(t); printf("  [aim: menu %s%s]\n", play::menu.prompt, play::menu.s); }
                    // (the aim opens on the fighter itself since v0.221.14: off it with Next, then Target -
                    // a whole round of Next with nothing to take: Exit)
                    static int nexts = 0;
                    const bool on_self = play::fg->ci >= 0 && play::fg->ci < play::fg->n_cand && play::fg->cand[play::fg->ci] == play::fg->cur;
                    if (nexts > play::fg->n_cand + 1) { nexts = 0; tap_word('E'); }
                    else if (on_self || !tap_word('T')) { ++nexts; if (!tap_word('N')) { nexts = 0; tap_word('E'); } }
                    else nexts = 0;
                    continue;
                }
                if (play::fg->st == play::FSt::OldAge) {     // (old age's sentences: a key each)
                    static int olds = 0;
                    char t[16];
                    snprintf(t, 16, "oldage%d", olds++);
                    shot(t);
                    printf("  [old age: a key]\n");
                    play::tap(2, 2, C);
                    continue;
                }
                if (play::fg->st == play::FSt::ContinueAsk) {
                    printf("  [Continue Battle: No]\n");
                    tap_word('N');
                    continue;
                }
                if (play::fg->st == play::FSt::Menu) {
                    if (n < 6) { char t[16]; snprintf(t, 16, "fmenu%d", n++); shot(t); }
                    ++turns;
                    if (!tap_word('Q') && tap_word('D')) tap_word('A');     // (Champions: Done's Auto)
                } else if (play::fg->st == play::FSt::More) {
                    play::tap(2, 2, C);                     // (the Dark Queen's full box: a key)
                } else if (play::fg->st == play::FSt::NpcShare) {
                    shot("npc_share");
                    play::tap(2, 2, C);
                } else if (play::fg->st == play::FSt::Results || play::fg->st == play::FSt::Destroyed) {
                    static bool told = false;
                    if (!told) { told = true; printf("  the 3D view's walls at the results: %s\n", world_hash() == w0 ? "as before" : "CHANGED"); }
                    shot("fight_results");
                    printf("  fight over: result %d, each %d xp, round %d, %u ms at speed %d\n", play::vm->get(0x7EC7), play::fg->share, play::fg->b.round,
                           g_now - fight_t0, play::vm->get(0x4BFC) & 0xFF);
                    for (int i = 0; i < play::pt->count; ++i) { char nm[20]; play::pt->m[i].name(nm, 20); printf("   %s HP %d/%d status %d xp %u", nm, play::pt->m[i].hp(), play::pt->m[i].hp_max(), play::pt->m[i].health(), play::pt->m[i].exp()); for (int k = 0; k < play::pt->m[i].n_items; ++k) if (play::pt->m[i].items[k][0x3D]) printf(" [item %d: %d x spell %02X]", k, play::pt->m[i].items[k][0x3C], play::pt->m[i].items[k][0x3D]); else printf(" [type %d x%d]", play::pt->m[i].items[k][0x2E], play::pt->m[i].items[k][0x39]); printf("\n"); }
                    play::tap(2, 2, C);
                }
            }
            printf("  the 3D view's walls after the fight: %s\n", world_hash() == w0 ? "as before" : "CHANGED");
            printf("  after the fight: screen %d menu [%s%s] ground %d items, gold %d\n", (int)play::screen, play::menu.prompt, play::menu.s, play::ground->n, play::ground->money[3]);
            if (play::fg) printf("  (the fight still open: state %d, round %d, fighter %d, wait %u ms)\n", (int)play::fg->st, play::fg->b.round, play::fg->cur, play::fg->until > g_now ? play::fg->until - g_now : 0u);
            if (getenv("GROUNDNAMES") && play::names)     // GROUNDNAMES=1: the treasure's items by name
                for (int k = 0; k < play::ground->n; ++k) {
                    char in[48];
                    play::names->name(items::Item{play::ground->item[k]}, in, sizeof in);
                    printf("    ground %d: %s\n", k, in);
                }
            shot("after_fight");
        }

static int pm_line_of(char k) { for (int i = 0; i < play::pm_lines; ++i) if (play::pm_key(play::pm_item[i]) == k) return i; return -1; }
// A party menu line tapped (Gateway: its "Pick Character Select Exit" then
// Select for the member selected)
static void pm_tap_line(char k)
{
    { int px_, py_; play::pm_line_point(pm_line_of(k), &px_, &py_); if (getenv("TAPLOG")) printf("  [taplog] %d %d party menu %c\n", px_, py_, k); play::tap(px_, py_, C); }
    if (strncmp(play::menu.prompt, "Pick Character", 14) == 0)
        for (int i = 0; i < play::menu.count; ++i)
            if (text::key(play::menu, i) == 'S') {
                int cx, cy;
                text::item_cell(play::menu, i, &cx, &cy);
                play::tap(cx * 8 + 2, cy * 8 + 2, C);
                break;
            }
}

// SHOPRUN / AFTERSHOP: shop / temple steps (see below)
static void shop_run(const char* ops)
{
    // SHOPRUN: letters tap menu words, digits pick a list line, %n taps
    // party row n (the shop's list at column 17), =n; types a number
    // and Enter, '#' shows the screen and menu, @rr taps row rr
    auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
    int n = 0;
    for (const char* q = ops; *q; ++q) {
        const party::Character& ch = *play::pt->sel();
        if (*q == '#') {
            char nm[20]; ch.name(nm, 20);
            printf("  screen %d temple %d menu [%s%s] %s HP %d/%d gold worth %d counter %d %d %d %d %d gems %d jewels %d items %d\n", (int)play::screen, (int)play::temple, play::menu.prompt, play::menu.s, nm, ch.hp(), ch.hp_max(), rules::gold_worth(ch), play::ground->money[0], play::ground->money[1], play::ground->money[2], play::ground->money[3], play::ground->money[4], ch.money(5), ch.money(6), ch.n_items);
            printf("   (waiting %d wait %d page_prompt %d state %d note %u then %d text [%s])\n", (int)play::waiting,
                   (int)play::vm->wait(), (int)play::page_prompt, (int)play::w.state, (unsigned)play::note_until, (int)play::then,
                   play::vm->wait() == ecl::Wait::Print ? play::vm->text() : "");
            char t[16]; snprintf(t, 16, "shoprun%d", n++); shot(t);
        } else if (*q == '%') { ++q; play::tap(17 * 8 + 2, (4 + (*q - '0')) * 8 + 2, C); }
        else if (*q == '^') { ++q; { int px_, py_; play::pm_line_point(pm_line_of(*q), &px_, &py_); play::tap(px_, py_, C); }; }   // a party menu line
        else if (*q == '*') { party::Character& w = *play::pt->sel(); w.rec[0x127] = 0x40; w.rec[0x128] = 0x42; w.rec[0x129] = 0x0F; }   // 1000000 xp (a test)
        else if (*q == '&') { party::Character& w = *play::pt->sel(); w.rec[0x127] = 0xA0; w.rec[0x128] = 0x86; w.rec[0x129] = 0x01; }   // 100000 xp (a test)
        else if (*q == '+') { party::Character& w = *play::pt->sel(); const uint32_t x = w.exp() + 1000000; for (int i = 0; i < 4; ++i) w.rec[0x127 + i] = (uint8_t)(x >> (8 * i)); }   // 1000000 xp more (a test)
        else if (*q == '?') { for (int k = 0; k < 8; ++k) printf(" %d", play::pt->sel()->level(k)); printf(" levels, xp %u, HP %d/%d\n", play::pt->sel()->exp(), play::pt->sel()->hp(), play::pt->sel()->hp_max()); }
        else if (*q == '!') { ++q; play::tap(16, (4 + (*q - '0')) * 8 + 2, C); }       // party menu: select row n
        else if (*q == '$') { party::Character& w = *play::pt->sel(); w.rec[0xFB + 10] = 3; w.rec[0xFB + 12] = 2; }   // 3 gems, 2 jewels (a test)
        else if (*q == '@') { int r = (q[1] - '0') * 10 + (q[2] - '0'); q += 2; play::tap(4 * 8 + 2, r * 8 + 2, C); }   // @rr taps text row rr
        else if (*q == '~') {
            // ~x: the selected character made x for a test - b blind, d dead, w wounded
            // (1 HP), s stoned, p poisoned, c cursed (the effect), i diseased, f full HP
            party::Character& w = *play::pt->sel();
            const rules::CureFacts& f = play::d->prof->cures;
            switch (*++q) {
            case 'b': spells::add_affect(w, f.blinded, 1440, 0, false); break;
            case 'd': w.rec[0x195] = party::Dead; w.rec[0x1A4] = 0; break;
            case 'w': w.rec[0x1A4] = 1; break;
            case 's': w.rec[0x195] = party::Stoned; break;
            case 'p': spells::add_affect(w, f.poisoned, 1440, 0, false); break;
            case 'c': spells::add_affect(w, f.curse, 1440, 0, false); break;
            case 'i': spells::add_affect(w, f.disease[1] ? f.disease[1] : f.disease[0], 1440, 0, false); break;
            case 'f': w.rec[0x1A4] = w.rec[0x78]; break;
            }
            printf("  test: %c - health %d HP %d/%d Con %d/%d effects %d\n", *q, w.health(), w.hp(), w.hp_max(), w.rec[0x18], w.rec[0x19], w.n_affects);
        }
        else if (*q == '=') { ++q; while (*q && *q != ';') play::input_key(*q++, C); play::input_key('\n', C); }
        else if (*q >= '0' && *q <= '9') play::plist.index = *q - '0';
        else tap_word(*q);
        g_now += 5000; play::tick(g_now, C); music_watch();
    }
}

// (TPSEED: after each move the original's call count - its draws since seed 0)
static void tp_note(const char* m)
{
    if (!create::g_tp_seed || !getenv("TPLOG")) return;
    uint32_t x = 0;
    long k = 0;
    while (x != *create::g_tp_seed && k < 5000000) { x = x * 0x08088405u + 1u; ++k; }
    printf("  TP after '%c': %08X call %ld\n", *m, *create::g_tp_seed, k);
}

// (TPSEED: the generator's seed after each move, as the differ's .mem files have it)
static const char* tp_text()
{
    static char b[24];
    b[0] = 0;
    if (create::g_tp_seed) snprintf(b, sizeof b, " | tp %08X", *create::g_tp_seed);
    return b;
}

int main(int argc, char** argv)
{
#ifdef CYD_TEST_HOOKS
    // ECLTRACE=1: every instruction's address and opcode on stdout (COMPAREs with their two values)
    if (getenv("ECLTRACE")) ecl::g_insn_hook = [](unsigned at, int op, unsigned a, unsigned b) {
        if (op == 3) printf("  [ecl] %04X COMPARE %u %u\n", at, a, b); else printf("  [ecl] %04X op %02X\n", at, op); };
#endif

    setvbuf(stdout, nullptr, _IOLBF, 0);       // (lines out at once: a hang or a crash keeps them)
    play::load_begins = getenv("LOADBEGINS") != nullptr;   // (Pool's load straight into the game: LOADBEGINS=1)
    if (getenv("NOFIXES")) {                        // NOFIXES=1: Game Fixes and the 1E Rules off (the originals' ways)
        rules::set_all(false);
        play::opts.item_fixes = false;              // (Play's start sets the rules from its options)
        play::opts.adnd = 0;
    }
    if (getenv("FIXOFFN")) {                        // FIXOFFN=a,b,...: those Game Fixes off (rules::Fix numbers), the rest as set
        rules::FixSet s = play::opts.fixes_off;
        for (const char* q = getenv("FIXOFFN"); q && *q;) {
            s.set(atoi(q), true);
            q = strchr(q, ',');
            if (q) ++q;
        }
        play::opts.fixes_off = s;
        rules::set_fixes_off(s);
    }
    if (getenv("PAGELOG")) play::log_pages = true;     // (every fight page's lines, any run)
    if (getenv("NOPORTRAIT")) play::opts.portrait = false;
    if (getenv("SIDEPANEL")) play::set_side_panel(true);       // SIDEPANEL=1: a Companion panel beside the game (480x320)     // NOPORTRAIT=1: Icon Portrait off (View as the original)
#ifdef CYD_TEST_HOOKS
    if (getenv("FIELDMAP")) combat::g_place_hook = place_told;     // (the squares as place() leaves them)
    if (getenv("DIEFIX")) for (const char* q = getenv("DIEFIX"); q && *q;) {
        int n = 0, v = 0;
        if (sscanf(q, "%d:%d", &n, &v) == 2) g_die_always.push_back({n, v});
        q = strchr(q, ',');
        if (q) ++q;
    }
    create::g_die_hook = die_fix;
#endif
    if (getenv("SEED")) play::rng = create::Dice(static_cast<uint32_t>(strtoul(getenv("SEED"), nullptr, 10)));   // SEED=n: the game's dice
    // SIZES: the fight's blocks' sizes
    if (getenv("SIZES")) printf("Making %zu MagicRules %zu Character %zu\n", sizeof(play::Making), sizeof(play::MagicRules), sizeof(party::Character));
    if (getenv("SIZES")) { printf("Fight %zu Battle %zu Page %zu Monster %zu Data %zu World %zu GameState %zu Party %zu Names %zu Ground %zu\n", sizeof(play::Fight), sizeof(combat::Battle), sizeof(play::Page), sizeof(combat::Monster), sizeof(play::Data), sizeof(view3d::World), sizeof(ecl::GameState), sizeof(party::Party), sizeof(items::Names), sizeof(*play::ground));
        printf("Fight: words %zu pages %zu icons %zu thrown %zu; Data: roster %zu guys %zu item words %zu; Battle fighters %zu (%zu each); Character %zu Vm %zu Making %zu\n",
               sizeof(((play::Fight*)0)->wbuf), sizeof(((play::Fight*)0)->page), sizeof(((play::Fight*)0)->icon), sizeof(((play::Fight*)0)->thrown),
               sizeof(((play::Data*)0)->roster), sizeof(play::Data::Guys), sizeof(((play::Data*)0)->iw),
               sizeof(((combat::Battle*)0)->f), sizeof(combat::Fighter), sizeof(party::Character), sizeof(ecl::Vm), sizeof(play::Making));
        return 0; }
    // argv[1]: the game folder on the PC; its parent stands for /GOLDBOX
    std::string host = argv[1];
    while (host.size() > 1 && host.back() == '/') host.pop_back();
    const size_t slash = host.rfind('/');
    pc::card_root() = slash == std::string::npos ? "." : host.substr(0, slash);
    const std::string folder = slash == std::string::npos ? host : host.substr(slash + 1);
    const char* dir = folder.c_str();
    // GAME=n: another game (games::Game's number: 1 Pool of Radiance)
    const games::Game game = getenv("GAME") ? (games::Game)atoi(getenv("GAME")) : games::Game::CurseOfTheAzureBonds;
    if (play::canvas_depth(game) == 8) {
        px.assign(320 * 200, 0);
        C.px = px.data();
        C.bpp = 8;
        C.vga = true;
    }
    // SOUNDMODE=2: the PC speaker's sounds (1 Tandy, the default); 4 with
    // SOUNDREC=<folder beside the game's> SOUNDRECGAME=<its number>: that
    // game's recordings lent (Settings' Darkness / Gateway / Treasures)
    if (getenv("SOUNDMODE"))
        play::set_sound(static_cast<uint8_t>(atoi(getenv("SOUNDMODE"))), 230, getenv("SOUNDREC"),
                        getenv("SOUNDRECGAME") ? (games::Game)atoi(getenv("SOUNDRECGAME")) : games::Game::Unknown);
    // MAKEMUSIC=1: the card scan's music step first (game/music_make: the
    // songs of the game's MUSIC.DAX rendered into CACHE's MUSIC<n>.WAV)
    if (getenv("MAKEMUSIC") && getenv("CACHE")) {
        const int bad = musicfiles::make(dir, getenv("CACHE"), profile::first(game), games::short_title(game), true,
                                         [](const char* l, bool, void*) { printf("  [scan] %s\n", l); }, nullptr);
        printf("  [scan] music: %d failed\n", bad);
    }
    if (getenv("PREPARE") && getenv("CACHE")) {      // PREPARE=1: the card scan's step for the game's files first
        bool made = false;
        const bool ok = play::prepare_game(dir, game, getenv("CACHE"), &made);
        printf("  PREPARE: %s%s, ready %d\n", ok ? "ok" : "failed", made ? " (made)" : "", (int)play::game_prepared(getenv("CACHE")));
    }
    const char* e = play::open(dir, game, C, getenv("CACHE"));
    if (e) { printf("open: %s\n", e); return 1; }
    if (getenv("RACELIMITS")) {                     // RACELIMITS=1: the game's race limits table - each race code's
        play::MagicRules* mr = nullptr;              // Str lo m/f, hi m/f, 18/xx m/f, then Int .. Cha lo hi
        if (!play::load_rules(mr)) { printf("  no rule tables\n"); return 1; }
        const classes::Tables& t = mr->tables;
        for (int race = 0; race <= 8; ++race) {
            const uint16_t lim = static_cast<uint16_t>(t.lay.stat_limits + t.race_row(race) * 16);
            printf("  race %d row %d: str %d/%d..%d/%d xx %d/%d", race, t.race_row(race), t.u8(lim), t.u8(lim + 1),
                   t.u8(lim + 2), t.u8(lim + 3), t.u8(lim + 4), t.u8(lim + 5));
            static const char* const kN[6] = {"", "int", "wis", "dex", "con", "cha"};
            for (int i = 1; i < 6; ++i) printf(" %s %d..%d", kN[i], t.u8(lim + 4 + i * 2), t.u8(lim + 5 + i * 2));
            printf("\n");
        }
        return 0;
    }
    if (getenv("CAMPWORDS")) { char cw[48]; play::camp_words(cw, sizeof cw); printf("  camp words [%s] -> [%s]\n", play::d->w_camp_menu, cw); return 0; }    // CAMPWORDS=1: the camp menu's words, read from the program
    // VMSEED=n: the scripts' random numbers from seed n (the board seeds them at every Play)
    if (getenv("VMSEED") && play::vm) play::vm->seed(static_cast<uint32_t>(strtoul(getenv("VMSEED"), nullptr, 10)));
    // TPSEED=n: every die from the original's Turbo Pascal generator, seed n
    // (the differ's DOS copy: 0 - fixseed.py), TPSKIP=k draws first (calls
    // the engine doesn't make); each "now" line then ends with the seed
    static uint32_t tp_seed = 0;
    if (getenv("TPSEED")) {
        tp_seed = static_cast<uint32_t>(strtoul(getenv("TPSEED"), nullptr, 0));
        create::g_tp_seed = &tp_seed;
        for (int k = getenv("TPSKIP") ? atoi(getenv("TPSKIP")) : 0; k > 0; --k) create::tp_random(1);
    }
    // NOGALLERY=1: the icon editor opens as the original's (the gallery comfort off)
    if (getenv("NOGALLERY")) { play::Options o = play::opts; o.gallery = false; play::set_options(o); }
    // (NOFIXES also as the game's own setting: Play's start sets the rules' switch from it)
    if (getenv("NOFIXES")) { play::Options o = play::opts; o.item_fixes = false; play::set_options(o); }
    // NOROLLS=1: fights without the rolls shown (the CYD_COMBAT_ROLLS comfort off)
    if (getenv("NOROLLS")) { play::Options o = play::opts; o.rolls = false; play::set_options(o); }
    // NOCAMPFIX=1: Pool's camp without Fix (the CYD_CAMP_FIX comfort off - the original's camp menu)
    if (getenv("NORACE") && !getenv("CREATE") && !getenv("TRAINTEST")) { play::Options o = play::opts; o.no_race_limits = true; play::set_options(o); }   // (any run: the Cheats' Disable Race Level Limits)
    if (getenv("NOCAMPFIX")) { play::Options o = play::opts; o.camp_fix = false; play::set_options(o); }
    // POOLCLASSES=1: Paladins and Rangers in Pool of Radiance (the Enhancement, off by default)
    if (getenv("POOLCLASSES")) { play::Options o = play::opts; o.pool_classes = true; play::set_options(o); }
    // SOUNDTEST=a-b: the game's own effects a to b, one after another, then out
    if (const char* st = getenv("SOUNDTEST")) {
        int a = 2, z = 14;
        sscanf(st, "%d-%d", &a, &z);
        for (int v = a; v <= z; ++v) {
            printf("SOUNDTEST %d\n", v);
            play::sound_test(v, true);
        }
        save_wav();
        return 0;
    }
    // INTROPLAY=1: Darkness's intro movie played to its end (INTROSHOTS=ms: a snapshot that often); else a tap ends it
    if (getenv("INTROPLAY")) {
        const int every = getenv("INTROSHOTS") ? atoi(getenv("INTROSHOTS")) : 0;
        int t = 0, next = 0;
        for (; t < 200000 && play::screen == play::Screen::Movie; t += 10) {
            g_now += 10;
            play::tick(g_now, C); music_watch();
            if (every && t >= next) { char nm[32]; snprintf(nm, sizeof nm, "intro_%06d", t); shot(nm); next += every; }
        }
        printf("intro: %d ms, then screen %d\n", t, (int)play::screen);
    }
    // The title sequence (v0.53.0): a tap through each step (TITLESHOTS:
    // a snapshot of each), then Play on the version line
    for (int guard = 0; (play::screen == play::Screen::Title || play::screen == play::Screen::Movie) && guard < 20; ++guard) {
        if (play::screen == play::Screen::Movie) {          // (Darkness's intro: a tap, held until its keys count)
            play::tap(2, 2, C);
            for (int t = 0; t < 120000 && play::screen == play::Screen::Movie; t += 50) { g_now += 50; play::tick(g_now, C); music_watch(); }
            continue;
        }
        if (play::title_run && play::title_run->prompt) {
            printf("title prompt [%s%s]\n", play::menu.prompt, play::menu.s);
            if (getenv("TITLESHOTS")) shot("title_prompt");
            int x = 0, y = 0;
            if (getenv("DEMO")) {
                // DEMO: the version line's Demo, then the demo runs by itself
                // until the title comes back (DEMOSHOTS: a snapshot every 3 s; DEMOSTOP=ms a tap then)
                for (int k = 0; k < play::menu.count; ++k)
                    if (text::key(play::menu, k) == 'D') play::tap(text::word_col(play::menu, k) * 8 + 2, text::kMenuRow * 8 + 2, C);
                int last_screen = -1, last_pc = -1;
                for (int t = 0; t < 600000 && play::screen != play::Screen::Title; t += 20) {
                    g_now += 20;
                    play::tick(g_now, C); music_watch();
                    if ((int)play::screen != last_screen) {
                        last_screen = (int)play::screen;
                        printf("  demo t=%d screen %d party %d\n", t, last_screen, play::pt->count);
                        for (int i = 0; getenv("PARTYDUMP") && i < play::pt->count; ++i) {      // (each member's items: bytes 0x2E-0x3E)
                            char nm[32];
                            play::pt->m[i].name(nm, sizeof nm);
                            printf("    %s: rec 19E-1A3", nm);
                            for (int b = 0x19E; b < 0x1A4; ++b) printf(" %02X", play::pt->m[i].rec[b]);
                            printf(" cls %02X ctl %02X quick %02X", play::pt->m[i].rec[0x12B], play::pt->m[i].rec[0xF7], play::pt->m[i].rec[0x198]);
                            if (play::names) for (int k = 0; k < play::pt->m[i].n_items; ++k) if (play::pt->m[i].items[k][0x34]) {
                                const auto& ti = play::names->type(play::pt->m[i].items[k][0x2E]);
                                printf(" [type %02X slot %d %dd%d+%d large %dd%d+%d]", play::pt->m[i].items[k][0x2E], ti.slot, ti.dice, ti.sides, ti.bonus, ti.dice_large, ti.sides_large, ti.bonus_large);
                            }
                            printf(" items");
                            for (int k = 0; k < play::pt->m[i].n_items; ++k) {
                                printf(" [");
                                for (int b = 0x2E; b < 0x3F; ++b) printf("%02X", play::pt->m[i].items[k][b]);
                                printf("]");
                            }
                            printf("\n");
                        }
                    }
                    if (play::vm && (int)play::vm->pc() != last_pc && play::screen == play::Screen::Game) { last_pc = (int)play::vm->pc(); }
                    if (getenv("DEMOFST") && play::fg) {        // DEMOFST=1: the fight's state as it changes
                        static int lst = -1, lcur = -2;
                        if ((int)play::fg->st != lst || play::fg->cur != lcur) {
                            lst = (int)play::fg->st;
                            lcur = play::fg->cur;
                            printf("  fst t=%d st %d cur %d menu [%s%s]\n", t, lst, lcur, play::menu.prompt, play::menu.s);
                        }
                    }
                    if (getenv("DEMOSHOTS") && t % 3000 == 0) shot("demo");
                    // DEMOSTOP=ms: the player taps then (the demo stops: features.h CYD_DEMO_TAP_STOPS)
                    if (getenv("DEMOSTOP") && t == atoi(getenv("DEMOSTOP"))) { printf("  tap at t=%d (screen %d)\n", t, (int)play::screen); play::tap(100, 100, C); }
                }
                printf("  demo over: screen %d party %d title %d\n", (int)play::screen, play::pt->count, play::title_run ? 1 : 0);
                if (play::title_run) shot("after_demo");
                return 0;
            }
            for (int k = 0; k < play::menu.count; ++k)
                if (text::key(play::menu, k) == 'P') { x = text::word_col(play::menu, k) * 8 + 2; y = text::kMenuRow * 8 + 2; }
            if (getenv("TAPLOG")) printf("  [taplog] %d %d title Play\n", x, y);
            play::tap(x, y, C);
            continue;
        }
        printf("title step %d (%d credit lines)\n", play::title_run ? play::title_run->step : -1, play::title_run ? play::title_run->n_credits : -1);
        if (getenv("TITLESHOTS")) { char t[24]; snprintf(t, sizeof t, "title_%d", play::title_run->step); shot(t); }
        if (getenv("TAPLOG")) printf("  [taplog] 2 2 title step\n");
        play::tap(2, 2, C);
    }
    // The party menu: tap its lines by their first letter
    auto pm_line = [](char k) { for (int i = 0; i < play::pm_lines; ++i) if (play::pm_key(play::pm_item[i]) == k) return i; return -1; };
    printf("party menu:");
    for (int i = 0; i < play::pm_lines; ++i) printf(" [%s]", play::d->item[play::pm_item[i]]);
    printf("\n  prompt [%s] heads [%s] [%s] save dir [%s]\n", play::d->choose, play::d->name_head, play::d->ac_hp_head, play::d->save_dir);
    shot("party_menu");
    if (getenv("HLTEST")) {
        // The tap highlight on a party menu line, then put back
        int y0, y1;
        int px_, py_; play::pm_line_point(pm_line('C'), &px_, &py_); const bool on = play::tap_highlight(px_, py_, C, &y0, &y1);
        printf("  highlight %d rows %d-%d\n", on, on ? y0 : 0, on ? y1 : 0);
        shot("hl_on");
        play::tap_highlight_end(C);
        shot("hl_off");
    }
    if (getenv("CREATE")) {
        // CREATE=race,sex,class,alignment (list positions), NAME=...; MAXHP=1 the Max Hit Points cheat
        if (getenv("MAXHP")) { play::Options o = play::opts; o.max_hp = true; play::set_options(o); }
        if (getenv("NORACE")) { play::Options o = play::opts; o.no_race_limits = true; play::set_options(o); }   // (the Cheats' Disable Race Level Limits)
        auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
        pm_tap_line('C');
        const char* q = getenv("CREATE");
        for (int stage = 0; stage < 5 && play::screen == play::Screen::CreatePick; ++stage) {
            printf("  pick:"); for (int i = 0; i < play::mk->n_opt; ++i) { char l[40]; play::pick_line(i + 1, l, 40); printf(" [%s]", l); } printf("\n");
            { char t[16]; snprintf(t, 16, "pick%d", stage); shot(t); }
            play::plist.index = 1 + atoi(q);
            while (*q && *q != ',') ++q; if (*q) ++q;
            // (Pool: no Select word - a tap on the list's line picks it)
            if (!tap_word('S')) play::tap((play::plist.col0 + 2) * 8 + 2, (play::plist.row0 + play::plist.index - play::plist.top) * 8 + 2, C);
        }
        for (int r = 0; r < 2; ++r) {
            const party::Character& ch = play::mk->ch;
            printf("  rolled: %d %d %d %d %d %d (18/%d) hp %d/%d lvls", ch.stat(0), ch.stat(1), ch.stat(2), ch.stat(3), ch.stat(4), ch.stat(5), ch.stat(6), ch.hp(), ch.hp_max());
            for (int k = 0; k < 8; ++k) printf(" %d", ch.level(k));
            printf(" age %d thac0 %d ac %d xp %u align %d\n", ch.age(), ch.thac0(), ch.ac(), ch.exp(), ch.alignment());
            shot("rolled");
            printf("  ask [%s%s] highlight %d\n", play::menu.prompt, play::menu.s, play::menu.selected);
            // (Curse: "Reroll stats?" Yes then No; Pool: "Keep this character?" No then Yes)
            const bool keepq = play::d->prof->create.keep_question;
            tap_word(r == 0 ? (keepq ? 'N' : 'Y') : (keepq ? 'Y' : 'N'));
        }
        printf("  input %d prompt [%s]\n", (int)play::input(), play::input_prompt);
        printf("  book:");                     // (the spells in its book: the classes' and a Krynn god's specials)
        for (int sp = 1; sp <= 126; ++sp) if (classes::in_book(play::mk->ch, sp)) printf(" %d", sp);
        printf("\n");
        shot("name");
        for (const char* n = getenv("NAME") ? getenv("NAME") : "TESTER"; *n; ++n) play::input_key(*n, C);
        play::input_key('\n', C);
        printf("  ask [%s]\n", play::menu.prompt);
        shot("named");
        if (play::screen == play::Screen::Portrait) {
            // Pool's portrait picker: the next head twice, a body, Keep
            printf("  portrait menu [%s]\n", play::menu.s);
            tap_word('H'); tap_word('H'); tap_word('B');
            shot("portrait");
            tap_word('K');
            printf("  head %d body %d, screen %d menu [%s%s]\n", play::mk->ch.rec[0x13F], play::mk->ch.rec[0x140], (int)play::screen, play::menu.prompt, play::menu.s);
            if (play::screen == play::Screen::Icon) tap_word('D');      // the gallery's Done: "Is this icon ok?"
        }
        if (play::screen == play::Screen::Icon) { shot("icon"); printf("  icon menu [%s%s]\n", play::menu.prompt, play::menu.s); }
        if (play::screen == play::Screen::Icon) tap_word('D');       // (Curse: the icon gallery's Done)
        shot("save_q");
        tap_word('Y');
        if (play::screen == play::Screen::YesNo) { printf("  ask [%s]\n", play::menu.prompt); tap_word('Y'); }
        // (Treasures: the magic-user's spells chosen before the save - the list's highlighted one Learned each time)
        for (int k = 0; k < 40 && play::screen == play::Screen::SpellList && play::sl.choosing; ++k) {
            printf("  choose: %d left of level %d\n", play::mu_pick.left, play::mu_pick.level);
            tap_word('L');
        }
        printf("  screen %d\n", (int)play::screen);
    }
    if (getenv("QCREATE")) {
        // The Dark Queen's form: QCREATE=race,law,good,sex,class[,god][,rerolls] (its own numbers: race 0-6,
        // law 1-3, good 1-2, class 0-16 - the knight 1; god: the list's line), NAME=...; the tap on each
        // choice's name, Done, the god, then rerolls, Done, the name, Save Yes
        int v[7] = {6, 1, 1, 0, 2, 0, 0};
        sscanf(getenv("QCREATE"), "%d,%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]);
        auto tap_menu = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { play::tap(text::word_col(play::menu, i) * 8 + 2, text::kMenuRow * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
        auto choice = [](int i) { int x, y; play::q_choice(i, &x, &y); play::tap(x + 14, y + 3, C); };
        pm_tap_line('C');
        printf("  screen %d (form %d)\n", (int)play::screen, (int)play::Screen::QForm);
        shot("qform0");
        choice(v[0]);
        choice(6 + v[1]);
        choice(9 + v[2]);
        choice(12 + v[3]);
        choice(v[4] < 7 ? 14 + v[4] : 13 + v[4]);
        printf("  form: race %d law %d good %d sex %d class %d\n", play::mk->q_race, play::mk->q_law, play::mk->q_good, play::mk->q_sex, play::mk->q_cls);
        shot("qform");
        tap_menu('D');
        if (play::screen == play::Screen::QGod) {
            printf("  gods:"); for (int k = 0; k < play::mk->q_n_gods; ++k) printf(" [%s]", play::mk->q_gods[play::mk->q_god_opt[k]]); printf("\n");
            play::tap(20, 16 + 8 * v[5] + 3, C);
            shot("qgod");
            tap_menu('S');
        }
        for (int r = 0; r <= v[6]; ++r) {
            const party::Character& ch = play::mk->ch;
            printf("  rolled: %d %d %d %d %d %d (18/%d) hp %d/%d lvls", ch.stat(0), ch.stat(1), ch.stat(2), ch.stat(3), ch.stat(4), ch.stat(5), ch.stat(6), ch.hp(), ch.hp_max());
            for (int k = 0; k < 8; ++k) printf(" %d", ch.level(k));
            printf(" age %d thac0 %d ac %d xp %u align %d god %d icon %d\n", ch.age(), ch.thac0(), ch.ac(), ch.exp(), ch.alignment(), ch.ext[party::kExtGod], ch.rec[0x142]);
            shot("qrolled");
            if (r < v[6]) tap_menu('R');
        }
        tap_menu('D');
        printf("  input %d prompt [%s]\n", (int)play::input(), play::input_prompt);
        for (const char* n = getenv("NAME") ? getenv("NAME") : "TESTER"; *n; ++n) play::input_key(*n, C);
        play::input_key('\n', C);
        if (play::screen == play::Screen::Icon) {
            // (its icon picker: Done)
            shot("qicon");
            printf("  icon picker [%s%s] icon %d\n", play::menu.prompt, play::menu.s, play::mk->ch.rec[0x142]);
            tap_menu('D');
            printf("  after Done: screen %d input %d\n", (int)play::screen, (int)play::input_mode);
        }
        printf("  ask [%s%s]\n", play::menu.prompt, play::menu.s);
        tap_menu('Y');
        if (play::screen == play::Screen::YesNo) { printf("  ask [%s]\n", play::menu.prompt); tap_menu('Y'); }
        printf("  screen %d\n", (int)play::screen);
    }
    if (getenv("ADDPOOL")) {
        // ADDPOOL=i,j...: Add Character -> Pool (POOLDIR: Pool's folder as /GOLDBOX/...; ADDFROM=C:
        // Curse's list instead), add those lines
        if (getenv("POOLDIR")) play::set_import_dir(getenv("POOLDIR"));
        auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
        pm_tap_line('A');
        printf("  add menu [%s%s]\n", play::menu.prompt, play::menu.s);
        tap_word(getenv("ADDFROM") ? getenv("ADDFROM")[0] : 'P');      // ADDFROM=C: Curse's list
        printf("  screen %d, %d to add\n", (int)play::screen, play::d->guys);
        for (int i = 0; i < play::d->guys; ++i) { char t[48]; play::list_line(i, t, sizeof t); printf("    %d [%s] src %d\n", i, t, play::d->gy->src[i]); }
        shot("pool_list");
        for (const char* q = getenv("ADDPOOL"); *q; ) {
            const int i = atoi(q);
            play::add_character(i, C);
            while (*q && *q != ',') ++q;
            if (*q) ++q;
        }
        for (int i = 0; i < play::pt->count; ++i) {
            const party::Character& m = play::pt->m[i];
            char n[20]; m.name(n, 20);
            printf("  %d: %-15s race %d class %d lv C%d F%d MU%d T%d xp %u HP %d/%d AC %d Str %d/%d Int %d Wis %d Dex %d Con %d Cha %d pp %d fx %d\n", i, n, m.race(), m.cls(), m.level(0), m.level(2), m.level(5), m.level(6), (unsigned)(m.rec[0x127] | m.rec[0x128] << 8 | m.rec[0x129] << 16), m.hp(), m.hp_max(), m.ac(), m.stat(0), m.str00(), m.stat(1), m.stat(2), m.stat(3), m.stat(4), m.stat(5), m.rec[0x103] | m.rec[0x104] << 8, m.n_affects);
        }
        play::screen = play::Screen::PartyMenu; play::draw_party_menu(C); shot("pool_party");
        return 0;
    }
    // BEGIN needs a party: saved game A (GOG's sample party) unless SAVE names another
    const char* save = getenv("SAVE") ? getenv("SAVE") : "A";
    // NEWGAME: a new game with save A's party (the game's state as at the
    // start - kept before the load and put back - as after Create / Add)
    static ecl::GameState fresh_gs;
    static uint16_t fresh_words[0x10000 - 0x4B00];
    if (getenv("NEWGAME")) {
        fresh_gs = play::d->gs;
        for (unsigned a = 0x4B00; a < 0x10000; ++a) fresh_words[a - 0x4B00] = play::vm->get((uint16_t)a);
    }
    if (getenv("POOLDIR")) play::set_import_dir(getenv("POOLDIR"));   // (the earlier game's folder for Add Character, as the board's library gives)
#ifdef CYD_TEST_HOOKS
    // (HEARD=1: every text as the script prints it - the games whose texts are printed without the pump seeing a Print wait: Treasures)
    if (getenv("HEARD")) play::g_text_hook = [](const char* t, bool clear) { if (t[0] && strcmp(t, "\n") != 0) printf("  TEXT%s: %s\n", clear ? " (clear)" : "", t); };
#endif
    if (!getenv("PARTYMENU")) {      // (PARTYMENU=1: no load - the moves start at the party menu)
        if (getenv("LOADFROM") && getenv("POOLDIR")) play::set_import_dir(getenv("POOLDIR"));
        pm_tap_line('L');
        if (play::load_where) {         // (Darkness: "Load from where?" - Pools; LOADFROM=S: Secret's, POOLDIR its folder)
            shot("load_where");
            const int w = getenv("LOADFROM") && *getenv("LOADFROM") == 'S' ? 1 : 0;
            if (getenv("TAPLOG")) printf("  [taplog] %d %d load from\n", text::word_col(play::menu, w) * 8 + 2, text::kMenuRow * 8 + 2);
            { int cx, cy; text::item_cell(play::menu, w, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); }   // (the Dark Queen's buttons: the item's own cell)
        }
        printf("  saves [%s] menu [%s%s]\n", play::pm_saves, play::menu.prompt, play::menu.s);
        if (!strchr(play::pm_saves, save[0])) {
            printf("  no saved game %c\n", save[0]);
            return 1;
        }
        const int k = (int)(strchr(play::pm_saves, save[0]) - play::pm_saves);
        if (getenv("TAPLOG")) printf("  [taplog] %d %d save %c\n", text::word_col(play::menu, k) * 8 + 2, text::kMenuRow * 8 + 2, save[0]);
        { int cx, cy; text::item_cell(play::menu, k, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); }
        for (int i = 0; i < play::pt->count; ++i) { char n[20]; play::pt->m[i].name(n, 20); printf("  %d: %-15s AC %d HP %d/%d race %d/%d class %d saves %d %d %d %d %d levels %d %d %d %d %d %d %d\n", i, n, play::pt->m[i].ac(), play::pt->m[i].hp(), play::pt->m[i].hp_max(), play::pt->m[i].race(), play::pt->m[i].ext[party::kExtRace], play::pt->m[i].cls(), play::pt->m[i].rec[0xDF], play::pt->m[i].rec[0xE0], play::pt->m[i].rec[0xE1], play::pt->m[i].rec[0xE2], play::pt->m[i].rec[0xE3], play::pt->m[i].rec[0x109], play::pt->m[i].rec[0x10A], play::pt->m[i].rec[0x10B], play::pt->m[i].rec[0x10C], play::pt->m[i].rec[0x10D], play::pt->m[i].rec[0x10E], play::pt->m[i].rec[0x10F]); }
        if (getenv("SAVECHECK")) {      // SAVECHECK: each member's saves as the class tables make them
            play::MagicRules* mr = nullptr;
            if (play::load_rules(mr))
                for (int i = 0; i < play::pt->count; ++i) {
                    party::Character* cc = new party::Character(play::pt->m[i]);
                    classes::class_bonuses(*cc, mr->tables);
                    printf("  tables: %d saves %d %d %d %d %d\n", i, cc->rec[0xDF], cc->rec[0xE0], cc->rec[0xE1], cc->rec[0xE2], cc->rec[0xE3]);
                    delete cc;
                }
            if (mr) for (int cls = 0; cls < 7; ++cls) { printf("  table class %d:", cls); for (int lv = 1; lv <= 12; ++lv) { printf(" ["); for (int k = 0; k < 5; ++k) printf("%d%s", mr->tables.save(cls, lv, k), k < 4 ? "," : ""); printf("]"); } printf("\n"); }
            delete mr;
        }
        if (getenv("RULECHECK")) {      // RULECHECK: each member's class values as the tables make them, against the record's
            play::MagicRules* mr = nullptr;
            if (getenv("NOFIXES")) rules::set_all(false);
            if (play::load_rules(mr))
                for (int i = 0; i < play::pt->count; ++i) {
                    const party::Character& o = play::pt->m[i];
                    party::Character* cc = new party::Character(o);
                    classes::class_bonuses(*cc, mr->tables);
                    char nm[20];
                    o.name(nm, sizeof nm);
                    std::string diffs;
                    auto cmp = [&](const char* what, int a, int b) {
                        if (a != b) { char t[64]; snprintf(t, sizeof t, " %s %d->%d", what, a, b); diffs += t; }
                    };
                    cmp("thac0", o.rec[0x73], cc->rec[0x73]);
                    for (int k = 0; k < 5; ++k) cmp("save", o.rec[0xDF + k], cc->rec[0xDF + k]);
                    for (int k = 0; k < 8; ++k) cmp("thief", o.rec[0xEA + k], cc->rec[0xEA + k]);
                    cmp("attacks", o.rec[0x11C], cc->rec[0x11C]);
                    cmp("classflags", o.rec[0x12B], cc->rec[0x12B]);
                    for (int k = 0; k < 3; ++k)
                        for (int lv = 1; lv <= 9; ++lv) cmp(k == 0 ? "clslot" : k == 1 ? "drslot" : "muslot", classes::slots(o, k, lv), classes::slots(*cc, k, lv));
                    for (int sp = 1; sp <= 126; ++sp) { char bw[16]; snprintf(bw, sizeof bw, "book%d", sp); cmp(bw, classes::in_book(o, sp), classes::in_book(*cc, sp)); }
                    printf("  rules %d %s:%s\n", i, nm, diffs.empty() ? " all the same" : diffs.c_str());
                    for (int cls = 0; cls < 8; ++cls)
                        if (o.level(cls) > 0) printf("    class %d level %d: next at %d (has %u)\n", cls, o.level(cls), (int)mr->tables.exp_needed(cls, o.level(cls), &o), (unsigned)o.exp());
                    delete cc;
                }
            delete mr;
        }
        printf("party menu:");
        for (int i = 0; i < play::pm_lines; ++i) printf(" [%s]", play::d->item[play::pm_item[i]]);
        printf("\n");
        shot("party_loaded");
        if (getenv("ROSTER")) {
            // Remove the selected character (MATHEW.GUY), Add them back, Drop -> No
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
            pm_tap_line('R');
            if (play::screen == play::Screen::YesNo) { printf("  ask [%s]\n", play::menu.prompt); tap_word('Y'); }
            printf("  removed: party %d\n", play::pt->count);
            shot("removed");
            pm_tap_line('A');
            printf("  add menu [%s%s]\n", play::menu.prompt, play::menu.s);
            tap_word('C');
            printf("  %d to add; menu [%s%s]\n", play::d->guys, play::menu.prompt, play::menu.s);
            shot("add_list");
            tap_word('A');
            printf("  added: party %d\n", play::pt->count);
            shot("added");
            tap_word('E');
            pm_tap_line('D');
            printf("  ask [%s] [%s]\n", play::menu.prompt, play::menu.s);
            tap_word('N');
            shot("not_dropped");
            g_now += 5000; play::tick(g_now, C); music_watch();
        }
        if (getenv("ADDGUY")) {
            // ADDGUY=NAME: the selected member (the first) removed, NAME (a made
            // character, e.g. CREATE's) added from the Curse list
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
            pm_tap_line('R');
            if (play::screen == play::Screen::YesNo) tap_word('Y');
            pm_tap_line('A');
            if (play::screen != play::Screen::AddList) tap_word(getenv("ADDGUYFROM") ? getenv("ADDGUYFROM")[0] : play::hl() ? 'T' : play::darkness_files() ? 'P' : 'C');   // (Darkness: Pools; Dark Queen: Tdqk; ADDGUYFROM=P: Curse's Pool list)
            for (int i = 0; i < play::d->guys; ++i) {
                char t[48]; play::list_line(i, t, sizeof t);
                if (getenv("ADDLIST")) printf("    add list %d [%s]\n", i, t);
                if (strstr(t, getenv("ADDGUY"))) { play::add_character(i, C); printf("  added [%s] party %d screen %d note [%s]\n", t, play::pt->count, (int)play::screen, play::note_until ? play::menu.prompt : ""); break; }
            }
            tap_word('E');
            for (int i = 0; i < play::pt->count; ++i) { char n[20]; play::pt->m[i].name(n, 20); printf("  %d: %-15s attacks byte %d\n", i, n, play::pt->m[i].rec[0x11C]); }
        }
        if (getenv("PAPER") && play::pt->count) {
            // PAPER=n: the first character's first item made Treasures' lucky
            // paper n (LUCK 50 + n), readied
            uint8_t* it = play::pt->m[getenv("WHO") ? atoi(getenv("WHO")) : 0].items[0];
            it[0x3D] = (uint8_t)atoi(getenv("PAPER"));
            it[0x3E] = 0x0E;
            it[0x2F] = 126;
            it[0x34] = 1;
        }
        if (getenv("ITEMOPS")) {
            // ITEMOPS: the selected character's items: a digit picks list line n,
            // a letter taps that menu word, @n taps party row n (Trade), '#' lists
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
            play::tap(16, (4 + (getenv("WHO") ? atoi(getenv("WHO")) : 0)) * 8 + 2, C);
            pm_tap_line('V');
            tap_word('I');
            item_ops(getenv("ITEMOPS"));
        }
        if (getenv("NAVOPS")) {
            // NAVOPS at the party menu: u d l r the cursor keys, s Select (a tap at
            // nav_point), # a snapshot; prints the screen and menu after each
            for (const char* q = getenv("NAVOPS"); *q; ++q) {
                int x = 0, y = 0;
                switch (*q) {
                case 'u': play::nav(play::Nav::Up, C); break;
                case 'd': play::nav(play::Nav::Down, C); break;
                case 'l': play::nav(play::Nav::Left, C); break;
                case 'r': play::nav(play::Nav::Right, C); break;
                case 's': if (play::nav_point(&x, &y)) { printf("  select at %d,%d\n", x, y); play::tap(x, y, C); } break;
                case '#': shot("nav"); continue;
                }
                printf("  %c: screen %d pm_sel %d plist %d sel char %d menu [%s%s] sel %d\n", *q, (int)play::screen, play::pm_sel, play::plist.index, play::pt->selected, play::menu.prompt, play::menu.s, play::menu.selected);
            }
        }
        if (getenv("MODOPS")) {
            // MODOPS: Modify Character (a training hall's party menu, 0x7EA8
            // set) for character WHO, then u d l r s # as NAVOPS
            play::vm->set(0x7EA8, 0xFF);
            play::pt->selected = getenv("WHO") ? atoi(getenv("WHO")) : 0;
            play::start_modify(C);
            printf("  modify: screen %d menu [%s%s] sel %d\n", (int)play::screen, play::menu.prompt, play::menu.s, play::menu.selected);
            for (const char* q = getenv("MODOPS"); *q; ++q) {
                int x = 0, y = 0;
                switch (*q) {
                case 'u': play::nav(play::Nav::Up, C); break;
                case 'd': play::nav(play::Nav::Down, C); break;
                case 'l': play::nav(play::Nav::Left, C); break;
                case 'r': play::nav(play::Nav::Right, C); break;
                case 's': if (play::nav_point(&x, &y)) { printf("  select at %d,%d\n", x, y); play::tap(x, y, C); } break;
                case '#': shot("modify"); continue;
                }
                printf("  %c: screen %d item %d on menu %d menu [%s%s] sel %d\n", *q, (int)play::screen, play::mod_item, (int)play::mod_menu, play::menu.prompt, play::menu.s, play::menu.selected);
            }
        }
        if (getenv("ICONKEYS")) {
            // ICONKEYS: the icon editor (Alter -> Icon) for character WHO, then
            // these keys as the menu's letters (# a snapshot, x Esc)
            const int who = getenv("WHO") ? atoi(getenv("WHO")) : 0;
            play::pt->selected = who;
            play::start_icon(C, play::Screen::Alter);
            shot("icon");
            for (const char* q = getenv("ICONKEYS"); *q; ++q) {
                if (*q == '#') { shot("icon"); continue; }
                if (*q == '@' && q[1]) {
                    // @X: a tap on the menu line's word X (the gallery's words)
                    ++q;
                    for (int i = 0; i < play::menu.count; ++i)
                        if (text::key(play::menu, i) == *q) {
                            int cx, cy;
                            text::item_cell(play::menu, i, &cx, &cy);
                            play::tap(cx * 8 + 2, cy * 8 + 2, C);
                            break;
                        }
                } else if (*q == 'x') play::back(C);
                else play::icon_key(*q, C);
                const uint8_t* r = play::pt->m[who].rec;
                printf("  %c: screen %d level %d menu [%s%s] head %d body %d size %d col %02X %02X %02X %02X %02X %02X\n", *q, (int)play::screen, play::ie ? play::ie->level : -1, play::menu.prompt, play::menu.s, r[0x141], r[0x142], r[0x144], r[0x145], r[0x146], r[0x147], r[0x148], r[0x149], r[0x14A]);
            }
        }
        if (getenv("CHANGE")) {
            // CHANGE=n: Human Change for character WHO where training is offered: list line n
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
            const int who = getenv("WHO") ? atoi(getenv("WHO")) : 0;
            play::tap(16, (4 + who) * 8 + 2, C);
            play::vm->set(0x7EA8, 0xFF);
            play::draw_party_menu(C);
            party::Character& ch = play::pt->m[who];
            char nm[20]; ch.name(nm, 20);
            printf("  %s: class %d levels F%d MU%d C%d, Str %d Int %d Wis %d\n", nm, ch.cls(), ch.level(2), ch.level(5), ch.level(0), ch.stat(0), ch.stat(1), ch.stat(2));
            if (pm_line('H') < 0) printf("  no Human Change on the menu\n");
            else {
                pm_tap_line('H');
                printf("  screen %d, %d choices, menu [%s%s]\n", (int)play::screen, play::mk ? play::mk->n_opt : -1, play::menu.prompt, play::menu.s);
                shot("change_list");
                if (play::mk) { play::plist.index = atoi(getenv("CHANGE")); tap_word('S'); }
                printf("  now: class %d levels F%d MU%d C%d old F%d exp %u; menu [%s%s]\n", ch.cls(), ch.level(2), ch.level(5), ch.level(0), ch.old_level(2), ch.exp(), play::menu.prompt, play::menu.s);
                shot("changed");
            }
        }
        if (getenv("MODIFYOPS")) {
            // MODIFYOPS on character WHO (MODFRESH=1 first makes them "as made":
            // 25000 xp): < > down / up, u d the item above / below, digits tap
            // stat n, h the hit points, n the name (twice: the keyboard; TYPE
            // then types it), K / E Keep / Exit, # a snapshot
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
            const int who = getenv("WHO") ? atoi(getenv("WHO")) : 0;
            play::tap(16, (4 + who) * 8 + 2, C);
            party::Character& ch = play::pt->m[who];
            if (getenv("MODFRESH")) { ch.rec[0x127] = 0xA8; ch.rec[0x128] = 0x61; ch.rec[0x129] = 0; ch.rec[0x12A] = 0; ch.rec[0xE6] = 0; }
            if (getenv("MODFRESH") && play::gateway()) { ch.rec[0x127] = 0xB8; ch.rec[0x128] = 0x0B; }   // (Gateway: 3,000)
            if (getenv("MODFRESH") && play::darkness_files()) { ch.rec[0x127] = 0x61; ch.rec[0x128] = 0xE3; ch.rec[0x129] = 0x16; }   // (Darkness: 1,500,001)
            if (getenv("MODFRESH") && play::krynn()) { ch.rec[0x127] = 0xD1; ch.rec[0x128] = 0x07; }   // (Champions: 2,001)
            auto show = [&](const char* tag) { char n[20]; ch.name(n, 20); printf("  %s: %s Str %d/%d Int %d Wis %d Dex %d Con %d Cha %d HP %d/%d AC %d screen %d menu [%s%s]\n", tag, n, ch.stat(0), ch.str00(), ch.stat(1), ch.stat(2), ch.stat(3), ch.stat(4), ch.stat(5), ch.hp(), ch.hp_max(), ch.ac(), (int)play::screen, play::menu.prompt, play::menu.s); };
            show("before");
            pm_tap_line('M');
            show("modify");
            for (const char* q = getenv("MODIFYOPS"); *q; ++q) {
                switch (*q) {
                case '<': play::act(play::Act::StepLeft, C); break;
                case '>': play::act(play::Act::StepRight, C); break;
                case 'u': play::act(play::Act::Forward, C); break;
                case 'd': play::act(play::Act::TurnAround, C); break;
                case 'h': if (play::secret_files() || play::darkness_files() || play::gateway() || play::krynn()) play::tap(31 * 8 + 2, 3 * 8 + 2, C); else play::tap(2 * 8 + 2, 18 * 8 + 2, C); break;
                case 'A': case 'S': tap_word(*q); break;          // (Secret's Add / Subtract)
                case 'n': play::tap(2 * 8 + 2, 1 * 8 + 2, C);
                    if (play::input_mode != play::Input::None && getenv("TYPE")) { for (const char* t = getenv("TYPE"); *t; ++t) play::input_key(*t, C); play::input_key('\n', C); }
                    break;
                case '#': shot("modify"); show("#"); break;
                case 'K': case 'E': tap_word(*q); break;
                default: if (*q >= '0' && *q <= '5') play::tap(2 * 8 + 2, ((play::secret_files() || play::darkness_files() || play::gateway() || play::krynn() ? 9 : 7) + *q - '0') * 8 + 2, C); break;
                }
            }
            // (Treasures' Keep: the magic-user's spells chosen again - the highlighted one Learned each time)
            for (int k = 0; k < 40 && play::screen == play::Screen::SpellList && play::sl.choosing; ++k) {
                printf("  choose: %d left of level %d\n", play::mu_pick.left, play::mu_pick.level);
                tap_word('L');
            }
            printf("  book:");
            for (int sp = 1; sp <= 126; ++sp) if (classes::in_book(ch, sp)) printf(" %d", sp);
            printf("\n");
            show("after");
            shot("modify_end");
        }
        if (getenv("RECALCCHECK"))
            // RECALCCHECK=1: each member's record against the same worked out
            // again (rules::recalc) - the saved figures are the original's
            for (int i = 0; i < play::pt->count; ++i) {
                party::Character ch = play::pt->m[i];
                rules::recalc(ch, *play::names, play::d->facts);
                char nm[20];
                ch.name(nm, sizeof nm);
                printf("  recalc %s:", nm);
                for (int b = 0; b < party::kRecordSize; ++b)
                    if (ch.rec[b] != play::pt->m[i].rec[b]) printf(" %03X %d->%d", b, play::pt->m[i].rec[b], ch.rec[b]);
                printf("\n");
            }
        if (getenv("SETXP"))
            // SETXP=n: every member's experience n (training's checks)
            for (int i = 0; i < play::pt->count; ++i) {
                const uint32_t v = static_cast<uint32_t>(strtoul(getenv("SETXP"), nullptr, 0));
                for (int b = 0; b < 4; ++b) play::pt->m[i].rec[0x127 + b] = static_cast<uint8_t>(v >> (8 * b));
            }
        // VMSET=addr=value,...: script words set (hex address, decimal value) after the load - a
        // play-through's cheat past a fight it can't win by Quick (the place's flags, counters)
        for (const char* q = getenv("VMSET"); q && *q;) {
            unsigned a, v;
            if (sscanf(q, "%x=%u", &a, &v) == 2) play::vm->set((uint16_t)a, (uint16_t)v);
            q = strchr(q, ',');
            if (q) ++q;
        }
        // MEMSET=m:id,id,...;m:...: member m's memorized spells replaced by these (hex ids) - a
        // play-through's stand-in for picking them again after every fight (the camp's Memorize
        // was played through by hand)
        for (const char* q = getenv("MEMSET"); q && *q;) {
            int m = atoi(q);
            const char* c = strchr(q, ':');
            if (!c || m < 0 || m >= play::pt->count) break;
            uint8_t* r = play::pt->m[m].rec;
            for (int k = 0; k < 84; ++k) r[magic::kListAt + k] = 0;
            int k = 0;
            for (++c; *c && *c != ';'; ) {
                char* e;
                const long v = strtol(c, &e, 16);
                if (e == c) break;
                if (k < 84) r[magic::kListAt + k++] = static_cast<uint8_t>(v);
                c = *e == ',' ? e + 1 : e;
            }
            q = *c == ';' ? c + 1 : c;
        }
        if (getenv("SETMONEY")) {
            // SETMONEY=coin:n[,coin:n...]: every member's coins of that kind n (0 copper ... 3 gold, 4 platinum; a
            // play-through's cheat)
            for (const char* q = getenv("SETMONEY"); q && *q;) {
                int coin = 3, v = 0;
                if (sscanf(q, "%d:%d", &coin, &v) != 2) break;
                for (int i = 0; i < play::pt->count && coin >= 0 && coin < 7; ++i) {
                    play::pt->m[i].rec[0xFB + coin * 2] = static_cast<uint8_t>(v);
                    play::pt->m[i].rec[0xFC + coin * 2] = static_cast<uint8_t>(v >> 8);
                }
                q = strchr(q, ',');
                if (q) ++q;
            }
        }
        if (getenv("SETHP")) {
            // SETHP=n: every member's hit points and their highest n (to 255; a play-through's cheat, as Modify Character)
            const int v = atoi(getenv("SETHP"));
            for (int i = 0; i < play::pt->count; ++i) play::pt->m[i].rec[0x78] = play::pt->m[i].rec[0x1A4] = static_cast<uint8_t>(v);
        }
        if (getenv("QUITTEST")) {
            // QUITTEST=keys: at the party menu, each key in turn - '.' = Esc, a
            // digit: a party row, a capital: the party menu's line (elsewhere
            // the shown menu's word), small: the shown menu's word (the Exit
            // to DOS questions, Save which game, Pick Character's Select);
            // the state after each
            auto tap_w = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
            if (getenv("HALL")) { play::vm->set(0x7EA8, strtol(getenv("HALL"), nullptr, 0)); play::tap(16, 4 * 8 + 2, C); }   // (HALL=mask: a training hall's party menu)
            if (getenv("PMSEL")) play::tap(16, (4 + atoi(getenv("PMSEL"))) * 8 + 2, C);
            shot("quit_start");
            for (const char* q = getenv("QUITTEST"); *q; ++q) {
                if (*q == '.') play::back(C);
                else if (*q >= '0' && *q <= '9') play::tap(16, (4 + (*q - '0')) * 8 + 2, C);   // (a party row)
                else if (play::screen == play::Screen::PartyMenu && *q >= 'A' && *q <= 'Z') pm_tap_line(*q);
                else if (!tap_w(*q >= 'a' ? *q - 32 : *q)) printf("  (no %c in [%s%s])\n", *q, play::menu.prompt, play::menu.s);
                settle();
                const bool ex = play::exit_requested();
                printf("  quittest %c: screen %d [%s%s] sel %d%s\n", *q, (int)play::screen, play::menu.prompt, play::menu.s,
                       play::menu.selected, ex ? " EXIT" : "");
                char nm[16];
                snprintf(nm, sizeof nm, "quit%d", (int)(q - getenv("QUITTEST")));
                shot(nm);
                if (ex) break;
            }
        }
        if (getenv("KNIGHT")) {
            // KNIGHT=n: a training hall's party menu (0x7EA8 set), character n,
            // the Krynn games' Knight Change; KNIGHTYES=1 then takes Change
            // (PMKEY=T: Train Character instead; HALL=mask the hall's classes)
            play::vm->set(0x7EA8, getenv("HALL") ? strtol(getenv("HALL"), nullptr, 0) : 0xFF);
            play::tap(16, (4 + atoi(getenv("KNIGHT"))) * 8 + 2, C);
            pm_tap_line(getenv("PMKEY") ? getenv("PMKEY")[0] : 'K');
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); return false; };
            shot("knight");
            printf("  knight menu [%s%s]\n", play::menu.prompt, play::menu.s);
            if (getenv("KNIGHTYES")) {
                tap_word(getenv("KNIGHTYES")[0] == '1' ? 'C' : getenv("KNIGHTYES")[0]);
                settle();
                if (getenv("KNIGHTYES2")) { tap_word(getenv("KNIGHTYES2")[0]); settle(); }
                shot("knight_end");
                for (int i = 0; i < play::pt->count; ++i)
                    printf("  %d: order %d knight level %d exp %d hp %d/%d thac0 %d levels %d %d %d %d %d %d %d %d\n", i,
                           play::pt->m[i].ext[party::kExtKnight], play::pt->m[i].level(classes::Monk),
                           (int)play::pt->m[i].exp(), play::pt->m[i].hp(), play::pt->m[i].hp_max(),
                           play::pt->m[i].thac0(), play::pt->m[i].level(0), play::pt->m[i].level(1),
                           play::pt->m[i].level(2), play::pt->m[i].level(3), play::pt->m[i].level(4),
                           play::pt->m[i].level(5), play::pt->m[i].level(6), play::pt->m[i].level(7));
            }
        }
        if (getenv("VIEW")) {
            // Select a character (tap their line), View Character, back
            play::tap(16, (4 + atoi(getenv("VIEW"))) * 8 + 2, C);
            pm_tap_line('V');
            shot("view");
            // VIEWTAPS=n: n taps on the portrait box (portrait / icon / action)
            for (int k = 0; k < (getenv("VIEWTAPS") ? atoi(getenv("VIEWTAPS")) : 0); ++k) {
                play::tap(33 * 8, 6 * 8, C);
                shot("view_box");
            }
            // VIEWOPS: View's menu (v0.107.0) - letters tap that menu word, digits a
            // party / list line (row 4 + n, a list's row 2 + n with '+'), =123; types a
            // number, # a snapshot
            if (const char* q = getenv("VIEWOPS")) {
                auto vtap = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { play::tap(text::word_col(play::menu, i) * 8 + 2, text::kMenuRow * 8 + 2, C); return; } printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s); };
                for (; *q; ++q) {
                    if (*q == '#') { shot("viewop"); continue; }
                    if (*q == '=') { ++q; while (*q && *q != ';') play::input_key(*q++, C); play::input_key('\n', C); if (!*q) break; continue; }
                    if (*q == '+') { ++q; play::tap(3 * 8, (2 + *q - '0') * 8 + 2, C); continue; }
                    if (*q >= '0' && *q <= '7') play::tap(16, (4 + *q - '0') * 8 + 2, C);
                    else vtap(*q);
                    for (int t = 0; t < 40; ++t) { g_now += 50; play::tick(g_now, C); music_watch(); }
                    printf("  [viewop %c: screen %d menu %s%s]\n", *q, (int)play::screen, play::menu.prompt, play::menu.s);
                }
            }
            play::tap(2, text::kMenuRow * 8 + 2, C);
            shot("view_back");
        }
    }
    if (getenv("NEWGAME")) {
        const uint16_t n = play::vm->get(0x7F3E);
        play::d->gs = fresh_gs;
        for (unsigned a = 0x4B00; a < 0x10000; ++a) play::vm->set((uint16_t)a, fresh_words[a - 0x4B00]);
        play::vm->set(0x7F3E, n);
        play::d->loaded = false;
        printf("  new game: area %d script %d\n", play::d->gs.game_area, play::d->gs.script);
    }
    if (getenv("ADDGUYS") && play::screen == play::Screen::PartyMenu) {
        // ADDGUYS=NAME,NAME...: each made character (e.g. CREATE's) added from the
        // game's own list, none removed (tools/devkit/make_saves.sh's test parties);
        // with PARTYMENU=1 it then BEGINs
        auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
        pm_tap_line('A');
        if (play::screen != play::Screen::AddList) {
            printf("  add from [%s%s]\n", play::menu.prompt, play::menu.s);
            // (the game's own list: ADDFROM=key, else the menu's first word - its own game)
            if (getenv("ADDFROM")) tap_word(getenv("ADDFROM")[0]);
            else if (play::menu.count) tap_word(text::key(play::menu, 0));
        }
        printf("  add list: %d characters (screen %d)\n", play::d->guys, (int)play::screen);
        for (const char* q = getenv("ADDGUYS"); *q;) {
            std::string nm;
            while (*q && *q != ',') nm += *q++;
            if (*q) ++q;
            for (int i = 0; i < play::d->guys; ++i) {
                char t[48];
                play::list_line(i, t, sizeof t);
                if (strstr(t, nm.c_str())) { play::add_character(i, C); printf("  added [%s] party %d\n", t, play::pt->count); break; }
            }
        }
        tap_word('E');
        if (getenv("PARTYMENU") && play::pt->count) pm_tap_line('B');
    }
    // CLEARSAVE=X: the loaded party's memorized spells forgotten, then Save
    // Current Game to slot X from the party menu, and out (a memorize
    // check's start, for the original and the engine alike)
    if (getenv("CLEARSAVE") && play::screen == play::Screen::PartyMenu) {
        for (int i = 0; i < play::pt->count; ++i) { memset(play::pt->m[i].rec + 0x1E, 0, 84); play::pt->m[i].rec[0x72] = 0; }
        pm_tap_line('S');
        settle(0, 3000);
        for (int i = 0; i < play::menu.count; ++i)
            if (text::key(play::menu, i) == getenv("CLEARSAVE")[0]) {
                int cx, cy;
                text::item_cell(play::menu, i, &cx, &cy);
                play::tap(cx * 8 + 2, cy * 8 + 2, C);
                break;
            }
        settle(0, 3000);
        printf("  memorized cleared, saved to %c: screen %d\n", getenv("CLEARSAVE")[0], (int)play::screen);
        return 0;
    }
    if (play::screen == play::Screen::PartyMenu && !getenv("PARTYMENU") && !getenv("NOBEGIN")) pm_tap_line('B');
    if (getenv("AREA")) {
        // Start somewhere else: as a script would (SAVE area; NEWECL block)
        play::d->gs.game_area = (uint8_t)atoi(getenv("AREA"));
        play::vm->set(0x7F12, play::d->gs.game_area);
        play::d->gs.script = (uint8_t)atoi(getenv("BLOCK"));
        play::waiting = false;
        if (getenv("SETVAR"))           // (a list: addr=value,addr=value ...)
            for (const char* q = getenv("SETVAR"); q && *q;) {
                unsigned a, v;
                if (sscanf(q, "%x=%u", &a, &v) == 2) play::vm->set((uint16_t)a, (uint16_t)v);
                q = strchr(q, ',');
                if (q) ++q;
            }
        play::host->load_script(play::d->gs.script, play::d->gs.code, &play::d->gs.code_len);
        play::vm->init_script();
        // (DISASMNOW=1: the block as loaded, before its first entry runs - a block that hands straight back,
        // as Darkness's message blocks 76 / 77 / 84 / 85, is shown itself)
        if (getenv("DISASM") && getenv("DISASMNOW")) disasm();
        play::run_entry(4, play::Then::NewFirst);
    }
    if (getenv("DISASM") && getenv("AREA") && !getenv("DISASMNOW")) disasm();
    if (getenv("CHOICES")) for (const char* q = getenv("CHOICES"); *q; ++q) if (*q >= '0' && *q <= '9') choices.push_back(*q - '0');
    settle(0, getenv("MS") ? atoi(getenv("MS")) : 60000);
    if (getenv("CHEATHURT"))        // CHEATHURT=1: everyone at 1 hit point first (the Healer's / Sanctuary's checks)
        for (int i = 0; i < play::pt->count; ++i) play::pt->m[i].rec[0x1A4] = 1;
    if (getenv("CHEAT")) {          // CHEAT=n: the Cheats tab's 0 Healer, 1 Merchant, 2 Sanctuary (then CAMPRUN's ops)
        bool ok = play::cheat_open(atoi(getenv("CHEAT")), C);
        if (!ok && getenv("CHEATFORCE")) {      // (CHEATFORCE=1: opened wherever the start stopped - a script's wait, the Dark Queen's town)
            printf("  (cheat not ready: screen %d waiting %d wait %d 4BE6 %d walking %d)\n", (int)play::screen, (int)play::waiting,
                   (int)play::vm->wait(), play::vm->get(0x4BE6), (int)play::walking());
            play::vm->set(0x4BE6, 0);         // (a town's word that keeps the cheats off - test only)
            ok = play::cheat_open(atoi(getenv("CHEAT")), C);
        }
        settle(0, 3000);
        printf("  cheat %s: %s, screen %d menu [%s%s], %d goods\n", getenv("CHEAT"), ok ? "open" : "not ready",
               (int)play::screen, play::menu.prompt, play::menu.s, play::ground ? play::goods_count() : -1);
        for (int i = 0; getenv("GOODSLOG") && play::ground && i < play::goods_count(); ++i) {     // GOODSLOG=1: each good, its price
            const uint8_t* it = play::goods(i);
            char nm[48];
            play::names->name(items::Item{it}, nm, sizeof nm);
            printf("  good %2d: %-30s type %3d plus %d value %d price %d\n", i, nm, it[0x2E], (int8_t)it[0x35],
                   items::Item{it}.value(), rules::price(it, play::vm->get(0x7F6D) & 0xFF));
        }
        shot("cheat");
    }
    if (getenv("TRAINTEST")) {      // TRAINTEST=n: the Cheats tab's Trainer (TRAINKEEP=1: on the experience they have) - each member given the experience
        // for its next level, trained n times (gold, levels, hit points printed); MAXHP=1 the Max Hit
        // Points cheat; MODTEST=1 Modify on each member (hit points and stats pushed up / down, then Exit)
        if (getenv("MAXHP")) { play::Options o = play::opts; o.max_hp = true; play::set_options(o); }
        if (getenv("NORACE")) { play::Options o = play::opts; o.no_race_limits = true; play::set_options(o); }   // (the Cheats' Disable Race Level Limits)
        bool ok = play::cheat_open(3, C);
        if (!ok && getenv("TRAINFORCE")) {      // (TRAINFORCE=1: opened wherever the start stopped - a script's wait)
            play::waiting = false;
            play::then = play::Then::Idle;
            play::screen = play::Screen::Game;
            play::cheat_trainer(C);
            ok = true;
        }
        printf("  trainer: %s, screen %d, hall word %d\n", ok ? "open" : "not ready", (int)play::screen, play::vm->get(0x7EA8));
        if (ok) {
            bool on[play::Data::kItems];
            play::pm_flags(on);
            printf("  trainer's menu:");
            for (int i = 0; i < play::d->items; ++i) if (on[i]) printf(" [%s]", play::d->item[i]);
            printf("\n");
        }
        shot("trainer");
        const int times = atoi(getenv("TRAINTEST"));
        if (getenv("TRAINBOOKLIST") && ok) {  // (TRAINBOOKLIST=18,9,...: every magic-user's book only these - a new Treasures character's chosen book)
            if (!play::trainer) play::load_rules(play::trainer);
            for (int i = 0; play::trainer && i < play::pt->count; ++i)
                if (play::pt->m[i].level(classes::MagicUser) > 0) {
                    for (int s2 = 1; s2 <= 126; ++s2)
                        if (play::trainer->tables.spell_class(s2) == 2 && classes::in_book(play::pt->m[i], s2)) {
                            if (s2 <= 100) play::pt->m[i].rec[0x79 + s2 - 1] = 0;
                            else if (s2 <= 117) play::pt->m[i].ext[party::kExtBook + s2 - 101] = 0;
                            else play::pt->m[i].ext[party::kExtBook2 + s2 - 118] = 0;
                        }
                    for (const char* q2 = getenv("TRAINBOOKLIST"); *q2; ) { classes::to_book(play::pt->m[i], atoi(q2)); while (*q2 && *q2 != ',') ++q2; if (*q2) ++q2; }
                }
        }
        if (getenv("TRAINBOOK") && ok) {      // (TRAINBOOK=n: every magic-user's book given every magic-user spell of levels 1 - n first - a new Darkness / Treasures character's book)
            if (!play::trainer) play::load_rules(play::trainer);
            for (int i = 0; play::trainer && i < play::pt->count; ++i)
                if (play::pt->m[i].level(classes::MagicUser) > 0)
                    for (int s2 = 1; s2 < play::trainer->tables.lay.spell_count && s2 <= 126; ++s2)
                        if (play::trainer->tables.spell_class(s2) == 2 && play::trainer->tables.spell_level(s2) <= atoi(getenv("TRAINBOOK"))) classes::to_book(play::pt->m[i], s2);
        }
        for (int i = 0; ok && i < play::pt->count; ++i) {
            party::Character& ch = play::pt->m[i];
            char nm[20];
            ch.name(nm, sizeof nm);
            for (int n = 0; n < times; ++n) {
                play::pt->selected = i;
                // (the experience for the next level of every class held)
                uint32_t need = 0;
                if (!play::trainer) play::load_rules(play::trainer);
                for (int k = 0; play::trainer && k < classes::kClasses; ++k)
                    if (ch.level(k) > 0) {
                        const uint32_t e = (uint32_t)play::trainer->tables.exp_needed(k, ch.level(k), &ch);
                        if (e > need && e < 0x7FFFFFF) need = e;
                    }
                if (!getenv("TRAINKEEP") && ch.exp() < need) for (int b = 0; b < 4; ++b) ch.rec[0x127 + b] = (uint8_t)(need >> (8 * b));
                printf("  exp before %u ready %02X needs", (unsigned)ch.exp(), play::trainer ? create::ready_classes(ch, play::trainer->tables) : 0);
                for (int k = 0; play::trainer && k < classes::kClasses; ++k) if (ch.level(k) > 0) printf(" c%d L%d:%d,%d", k, ch.level(k), (int)play::trainer->tables.exp_needed(k, ch.level(k), &ch), (int)play::trainer->tables.exp_needed(k, ch.level(k) + 1, &ch));
                printf("\n");
                const int hp0 = ch.hp_max(), hr0 = ch.rec[0x12C];
                const uint32_t g0 = rules::gold_worth(ch, play::pool_files());
                int lv0[classes::kClasses];
                for (int k = 0; k < classes::kClasses; ++k) lv0[k] = ch.level(k);
                play::pm_picked = true;
                play::pm_choose_key('T', C);
                const bool asked = play::screen == play::Screen::YesNo && play::ask == play::Ask::Train;
                const char* note = play::menu.prompt;
                char said[64];
                snprintf(said, sizeof said, "%s", note);
                { char tg[24]; snprintf(tg, sizeof tg, "train_ask%d", i); shot(tg); }
                if (asked) play::yes_no_key('Y', C);
                const bool learning = play::screen == play::Screen::SpellList;
                if (learning) { shot("train_learn"); play::learn_tap('L', C); }      // (the list's own first spell - sl.sel 0 is a level's heading)
                if (getenv("TRAINSLOTS")) {      // (TRAINSLOTS=1: the magic-user's slots a spell level and the book's count after each training)
                    int book = 0;
                    for (int s2 = 1; s2 < 128; ++s2) book += classes::in_book(ch, s2) ? 1 : 0;
                    printf("  slots");
                    for (int lv = 1; lv <= 9; ++lv) printf(" %d", classes::slots(ch, 2, lv));
                    printf("  cleric");
                    for (int lv = 1; lv <= 7; ++lv) printf(" %d", classes::slots(ch, 0, lv));
                    printf("  book %d\n", book);
                }
                printf("  %-15s exp %u ready %02X con %2d:", nm, (unsigned)ch.exp(), play::trainer ? create::ready_classes(ch, play::trainer->tables) : 0, ch.rec[0x11 + 2 * (4)]);
                for (int k = 0; k < classes::kClasses; ++k)
                    if (ch.level(k) > 0) printf(" c%d %d->%d", k, lv0[k], ch.level(k));
                printf("  hp max %d->%d (+%d) rolled %d->%d gold %u->%u%s%s [%s]\n", hp0, ch.hp_max(), ch.hp_max() - hp0,
                       hr0, ch.rec[0x12C], (unsigned)g0, (unsigned)rules::gold_worth(ch, play::pool_files()),
                       asked ? "" : " (no question)", learning ? " (spell learned)" : "", said);
                if (!asked) break;
            }
        }
        if (getenv("MODTEST"))
            for (int i = 0; ok && i < play::pt->count; ++i) {
                party::Character& ch = play::pt->m[i];
                play::pt->selected = i;
                const party::Character was = ch;
                play::pm_picked = true;
                play::pm_choose_key('M', C);
                char nm[20];
                ch.name(nm, sizeof nm);
                if (play::screen != play::Screen::Modify) { printf("  modify %s: not opened [%s]\n", nm, play::menu.prompt); continue; }
                if (getenv("MODMAX")) {
                    // MODMAX=1: every stat, then the hit points, to Modify's top (the game's bounds), kept -
                    // a play-through's party made strong by the Trainer's Modify
                    for (int s2 = 0; s2 < 7; ++s2) {
                        play::mod_item = s2;
                        for (int k = 0; k < 140; ++k) play::modify_step(1, C);
                    }
                    play::mod_item = 6;
                    for (int k = 0; k < 300; ++k) play::modify_step(1, C);
                    play::end_modify(C, true);
                    printf("  modmax %-15s hp %d stats", nm, ch.hp_max());
                    for (int s2 = 0; s2 < 6; ++s2) printf(" %d", ch.rec[0x10 + 2 * s2]);
                    printf(" (18/%d)\n", ch.rec[0x1D]);
                    continue;
                }
                play::mod_item = 6;
                for (int k = 0; k < 300; ++k) play::modify_step(1, C);
                const int hi = ch.hp_max();
                for (int k = 0; k < 300; ++k) play::modify_step(-1, C);
                const int lo = ch.hp_max();
                printf("  modify %-15s hp %d..%d (was %d)  stats", nm, lo, hi, was.hp_max());
                for (int s2 = 0; s2 < 6; ++s2) {
                    play::mod_item = s2;
                    for (int k = 0; k < 40; ++k) play::modify_step(1, C);
                    const int up = ch.rec[0x11 + 2 * (s2)], ex = ch.rec[0x11 + 2 * (6)];
                    for (int k = 0; k < 140; ++k) play::modify_step(-1, C);
                    printf(" %d..%d%s", ch.rec[0x11 + 2 * (s2)], up, s2 == 0 && ex ? "/xx" : "");
                }
                play::end_modify(C, false);
                printf("  exit: %s\n", memcmp(was.rec, ch.rec, sizeof was.rec) ? "CHANGED" : "as it was");
            }
        play::pm_picked = false;
        play::pm_choose_key('B', C);
        settle(0, 3000);
        printf("  trainer left: screen %d, hall word %d, cheat %d\n", (int)play::screen, play::vm->get(0x7EA8), (int)play::cheat);
        shot("trained");
    }
    if (getenv("CAMPRUN")) run_ops(getenv("CAMPRUN"));
    shot("start");
    if (getenv("PICTURE")) {            // PICTURE=id: the event picture shown, each of its animation's frames a snapshot
        // (the monsters' pictures switch on - game word 0x4BFF bit 2 - where the game has one: Treasures)
        play::vm->set(0x4BFF, static_cast<uint16_t>(play::vm->get(0x4BFF) | 2));
        play::host->picture(atoi(getenv("PICTURE")), 0xFF);
        // PICCYCLE=ms: that long of the picture's colour cycling (its palette's entries named before and after)
        if (getenv("PICCYCLE")) {
            const pic::Rgb* pal = nullptr;
            play::palette(&pal, true);
            const pic::Rgb before = pal ? pal[184] : pic::Rgb{};
            // (the tick as the game's wait runs it - each 10 ms of the time asked)
            const uint32_t t0 = plat::now_ms();
            for (int ms = 0; ms <= atoi(getenv("PICCYCLE")); ms += 10) play::vga_cycle_tick(t0 + ms);
            play::palette(&pal, true);
            const pic::Rgb after = pal ? pal[184] : pic::Rgb{};
            printf("  colour 184: %d,%d,%d -> %d,%d,%d (palette %s, pic shown %d)\n", before.r, before.g, before.b,
                   after.r, after.g, after.b, pal ? "yes" : "none", (int)play::pic_shown);
        }
        printf("  picture %s: anim block %d frames %d\n", getenv("PICTURE"), play::anim_block, play::d->anim.frames);
        for (int k = 0; play::anim_block >= 0 && k < play::d->anim.frames; ++k) { play::anim_draw(k); char t[16]; snprintf(t, 16, "frame%d", k); shot(t); }
        shot("picture");
    }
    if (getenv("SPRITESHOT")) {         // SPRITESHOT=id:distance - a monster's sprite on the view, a snapshot
        int id = 0, dist = 0;
        sscanf(getenv("SPRITESHOT"), "%d:%d", &id, &dist);
        play::host->sprite(id, dist);
        shot("sprite");
    }
    if (getenv("NAVGAME")) {
        // NAVGAME on the game screen: as NAVOPS (u d l r s #), the game going on between
        for (const char* q = getenv("NAVGAME"); *q; ++q) {
            int x = 0, y = 0;
            switch (*q) {
            case 'u': play::nav(play::Nav::Up, C); break;
            case 'd': play::nav(play::Nav::Down, C); break;
            case 'l': play::nav(play::Nav::Left, C); break;
            case 'r': play::nav(play::Nav::Right, C); break;
            case 's': if (play::nav_point(&x, &y)) { printf("  select at %d,%d\n", x, y); play::tap(x, y, C); } break;
            case '#': shot("navgame"); continue;
            }
            settle(0, 3000);
            printf("  %c: screen %d waiting %d wait %d list_sel %d menu [%s%s] sel %d member %d\n", *q, (int)play::screen, (int)play::waiting, (int)play::vm->wait(), play::list_sel, play::menu.prompt, play::menu.s, play::menu.selected, play::pt ? play::pt->selected : -1);
        }
    }
    if (getenv("FINDMON")) {
        // LOAD MONSTER (0x0B) with three plain numbers in the script: where (for RUNAT)
        auto b = [](unsigned a) { return play::vm->get((uint16_t)a) & 0xFF; };
        for (unsigned a = 0x8000; a < 0x8000 + 0x1F00; ++a)
            if (b(a) == 0x0B && b(a + 1) == 0 && b(a + 3) == 0 && b(a + 5) == 0 && b(a + 4) >= 1 && b(a + 4) <= 12)
                printf("  LOAD MONSTER at %04X: id %u, %u copies, icon %u\n", a, b(a + 2), b(a + 4), b(a + 6));
    }
    // POKE=addr=value,...: script memory words (hex address, decimal value) before the moves - a
    // map's own state the TELE alone doesn't set (Secret's mines: 4C6B, which of a level's two halves)
    for (const char* q = getenv("POKE"); q && *q;) {
        unsigned a, v;
        if (sscanf(q, "%x=%u", &a, &v) == 2) play::vm->set((uint16_t)a, (uint16_t)v);
        q = strchr(q, ',');
        if (q) ++q;
    }
    if (getenv("PEEK")) for (const char* q = getenv("PEEK"); q && *q;) {      // PEEK=addr,addr: script memory words
        const unsigned a = (unsigned)strtol(q, nullptr, 16);
        printf("  PEEK %04X = %04X\n", a, play::vm->get((uint16_t)a));
        q = strchr(q, ',');
        if (q) ++q;
    }
    if (getenv("DISASM") && !getenv("AREA")) disasm();
    if (getenv("CODEDUMP")) codedump();
    // GBYTES=off=value,...: the game block's bytes (hex offsets) before the
    // moves; GNAME=off:NAME,...: a name there (Treasures' romance)
    for (const char* q = getenv("GBYTES"); q && *q;) {
        unsigned o, v;
        if (sscanf(q, "%x=%u", &o, &v) == 2 && o < sizeof play::d->gs.area1) play::d->gs.area1[o] = (uint8_t)v;
        q = strchr(q, ',');
        if (q) ++q;
    }
    for (const char* q = getenv("GNAME"); q && *q;) {
        unsigned o;
        char nm[20] = {};
        if (sscanf(q, "%x:%19[^,]", &o, nm) == 2 && o + 16 < sizeof play::d->gs.area1) {
            memset(play::d->gs.area1 + o, 0, 16);
            memcpy(play::d->gs.area1 + o, nm, strlen(nm));
        }
        q = strchr(q, ',');
        if (q) ++q;
    }
    if (getenv("MAPFLAGS")) {           // MAPFLAGS=1: each square's flags & 0x7F (the scripts' event number, [C04F])
        printf("  MAPFLAGS map %dx%d\n", play::d->map.w, play::d->map.h);
        for (int y = 0; y < play::d->map.h; ++y) {
            printf("  %2d:", y);
            for (int x = 0; x < play::d->map.w; ++x) printf(" %2X", geo::flags(play::d->map, x, y) & 0x7F);
            printf("\n");
        }
    }
    if (getenv("MAPWALLS")) {           // MAPWALLS=1: the map in ASCII - each side's passage (' ' open, | - wall,
                                        // L locked, S secret / barred), the party's square '@'
        printf("  MAPWALLS map %dx%d\n", play::d->map.w, play::d->map.h);
        auto side = [](int pg, char wall) { return pg == 1 ? ' ' : pg == 2 ? 'L' : pg >= 3 ? 'S' : wall; };
        for (int y = 0; y < play::d->map.h; ++y) {
            std::string top = "    ", mid = "  ";
            char yy[4];
            snprintf(yy, sizeof yy, "%2d", y);
            mid = std::string(yy);
            for (int x = 0; x < play::d->map.w; ++x) {
                top += "+";
                top += side(geo::passage(play::d->map, x, y, 0), '-');
                mid += side(geo::passage(play::d->map, x, y, 6), '|');
                mid += (x == play::pos_x() && y == play::pos_y()) ? '@' : (geo::flags(play::d->map, x, y) & 0x7F) ? '*' : '.';
            }
            printf("  %s\n  %s\n", top.c_str(), mid.c_str());
        }
    }
    if (getenv("ITEMTYPES") && play::names) {   // ITEMTYPES=1: the game's weapon types (range over 1 or melee)
        for (int t = 0; t < 256; ++t) {
            const items::TypeInfo& ti = play::names->type(t);
            if (ti.slot != items::kSlotWeapon) continue;
            printf("  TYPE %3d %-18s %dd%d+%d large %dd%d+%d range %d attacks %d hands %d flags %02X\n", t,
                   "", ti.dice, ti.sides, ti.bonus, ti.dice_large, ti.sides_large, ti.bonus_large,
                   ti.range, ti.attacks, ti.hands, ti.flags);
        }
    }
    if (getenv("MAPRAW")) {             // MAPRAW=file: the map's w, h, 6 header bytes and four planes as loaded
        const geo::Map& m = play::d->map;
        if (FILE* f = fopen(getenv("MAPRAW"), "wb")) {
            fputc(m.w, f); fputc(m.h, f);
            fwrite(m.head, 1, 6, f);
            for (int k = 0; k < 4; ++k) fwrite(m.pl(k), 1, static_cast<size_t>(m.w * m.h), f);
            fclose(f);
        }
    }
    if (getenv("MAPONEWAY")) {          // MAPONEWAY=1: every side whose passage differs from its neighbour's
                                        // facing side (with each one's wall type and door state)
        const geo::Map& m = play::d->map;
        int n = 0;
        for (int y = 0; y < m.h; ++y)
            for (int x = 0; x < m.w; ++x)
                for (int d = 0; d < 8; d += 2) {
                    const int nx = x + (d == 2 ? 1 : d == 6 ? -1 : 0), ny = y + (d == 4 ? 1 : d == 0 ? -1 : 0);
                    if (!m.on(nx, ny) || d >= 4) continue;
                    const int a = geo::passage(m, x, y, d), b = geo::passage(m, nx, ny, d ^ 4);
                    if ((a == 1) == (b == 1)) continue;
                    ++n;
                    printf("  ONEWAY %d,%d side %d: pass %d (wall %X door %d) | %d,%d side %d: pass %d (wall %X door %d)\n", x, y,
                           d, a, geo::wall(m, x, y, d), geo::door(m, x, y, d), nx, ny, d ^ 4, b, geo::wall(m, nx, ny, d ^ 4),
                           geo::door(m, nx, ny, d ^ 4));
                }
        printf("  ONEWAY count %d\n", n);
    }
    if (getenv("MAPTYPES")) {           // MAPTYPES=d: each square's wall type on side d (0 N, 2 E, 4 S, 6 W)
        const int dd = atoi(getenv("MAPTYPES"));
        printf("  MAPTYPES side %d\n", dd);
        for (int y = 0; y < play::d->map.h; ++y) {
            printf("  %2d:", y);
            for (int x = 0; x < play::d->map.w; ++x) printf(" %2X", geo::wall(play::d->map, x, y, dd));
            printf("\n");
        }
    }
    if (getenv("MAPDOORS")) {           // MAPDOORS=d: each square's door state (0 solid, 1 open, 2 locked, 3) on side d
        const int dd = atoi(getenv("MAPDOORS"));
        printf("  MAPDOORS side %d\n", dd);
        for (int y = 0; y < play::d->map.h; ++y) {
            printf("  %2d:", y);
            for (int x = 0; x < play::d->map.w; ++x) printf(" %2X", geo::door(play::d->map, x, y, dd));
            printf("\n");
        }
    }
    if (getenv("MAPSIDES")) {
        // MAPSIDES=1: each square's four sides as wall type . door (N E S W), for checking the map's door / secret marks
        const geo::Map& mp = play::d->map;
        printf("  MAPSIDES block %d (n e s w: type.door)\n", play::d->gs.script);
        for (int y = 0; y < mp.h; ++y) {
            printf("  %2d:", y);
            for (int x = 0; x < mp.w; ++x) {
                printf(" ");
                for (int dd = 0; dd < 8; dd += 2) printf("%X%d", geo::wall(mp, x, y, dd), geo::door(mp, x, y, dd));
                printf("/%02X", geo::flags(mp, x, y));
            }
            printf("\n");
        }
    }
    if (getenv("TELE")) { int x, y, dd; sscanf(getenv("TELE"), "%d,%d,%d", &x, &y, &dd); play::d->gs.x = x; play::d->gs.y = y; play::d->gs.dir = dd; play::after_move_redraw(); }
    if (getenv("TELE0")) { int x, y, dd; sscanf(getenv("TELE0"), "%d,%d,%d", &x, &y, &dd); play::d->gs.x = x; play::d->gs.y = y; play::d->gs.dir = dd; play::after_move_redraw(); }
    // SETEXP=m:exp,...: member m's experience (the Companion's ready classes)
    for (const char* q = getenv("SETEXP"); q && *q;) {
        int m;
        unsigned long xp;
        if (sscanf(q, "%d:%lu", &m, &xp) == 2 && m >= 0 && m < play::pt->count)
            for (int i = 0; i < 4; ++i) play::pt->m[m].rec[0x127 + i] = (uint8_t)(xp >> (8 * i));
        q = strchr(q, ',');
        if (q) ++q;
    }
    // LEARN=m:id,id;m:id...: member m's spell book gains these spells (hex ids) - a play-through's
    // stand-in for the spells a magic-user picks at each training
    for (const char* q = getenv("LEARN"); q && *q;) {
        const int m = atoi(q);
        const char* c = strchr(q, ':');
        if (!c || m < 0 || m >= play::pt->count) break;
        for (++c; *c && *c != ';';) {
            char* e;
            const long v = strtol(c, &e, 16);
            if (e == c) break;
            magic::learn(play::pt->m[m], static_cast<int>(v));
            c = *e == ',' ? e + 1 : e;
        }
        q = strchr(q, ';');
        if (q) ++q;
    }
    // GIVE=m:i,i;m:i...: member m gets records i of ITEMS_BIN (sweep testchars' 63-byte item records,
    // identified, not readied) - a play-through's stand-in for loot it should have taken
    if (const char* gq = getenv("GIVE")) {
        std::vector<uint8_t> bin;
        if (FILE* f = fopen(getenv("ITEMS_BIN") ? getenv("ITEMS_BIN") : "", "rb")) {
            uint8_t b[63];
            while (fread(b, 1, 63, f) == 63) bin.insert(bin.end(), b, b + 63);
            fclose(f);
        }
        // (GIVEFRESH=1: each member named in GIVE gives up everything first)
        if (getenv("GIVEFRESH"))
            for (const char* q = gq; q && *q;) {
                const int m = atoi(q);
                if (m >= 0 && m < play::pt->count) play::pt->m[m].n_items = 0;
                q = strchr(q, ';');
                if (q) ++q;
            }
        for (const char* q = gq; q && *q;) {
            const int m = atoi(q);
            const char* c = strchr(q, ':');
            if (!c || m < 0 || m >= play::pt->count) break;
            for (++c; *c && *c != ';';) {
                char* e;
                const long v = strtol(c, &e, 10);
                if (e == c) break;
                party::Character& ch = play::pt->m[m];
                if ((v + 1) * 63 <= (long)bin.size() && ch.n_items < party::kMaxItems) {
                    uint8_t* it = ch.items[ch.n_items++];
                    memcpy(it, bin.data() + v * 63, 63);
                    it[0x34] = 0; it[0x35] = 0;
                } else printf("  (GIVE %d:%ld: no record or no room)\n", m, v);
                c = *e == ',' ? e + 1 : e;
            }
            q = strchr(q, ';');
            if (q) ++q;
        }
    }
    // SETAGE=m:age,...: member m that old; AGEUP=n: the clock's years make
    // everyone n older (Darkness / Treasures - old age at the next fight's end)
    for (const char* q = getenv("SETAGE"); q && *q;) {
        int m, age;
        if (sscanf(q, "%d:%d", &m, &age) == 2 && m >= 0 && m < play::pt->count) {
            play::pt->m[m].rec[0x76] = (uint8_t)age;
            play::pt->m[m].rec[0x77] = (uint8_t)(age >> 8);
        }
        q = strchr(q, ',');
        if (q) ++q;
    }
    if (getenv("AGEUP")) play::host->age_party(atoi(getenv("AGEUP")));
    if (getenv("QASPELLS")) {
        // QASPELLS=1: the Quick tab's Spells ticked for the player's own characters (the
        // originals' Magic On) - a Quick fight's casters cast (with RUNAT or the moves' fights)
        play::quick_begin();
        for (int r = 0; r < play::qa_rows; ++r)
            if (!play::quick_npc(r) && !(play::quick_get(r) & quickacts::kSpells)) play::quick_toggle(r, 2);
        printf("  Quick Spells ticked: %d rows\n", play::qa_rows);
    }
    if (getenv("ACMAX")) {
        // ACMAX=1 (Tom, 2026-12-08: "review the armor class and to hit system ... the cheats ... above-18 stats ...
        // magical weapons ... not exceeding some internal limit and rolling over"): member WHO made as strong as the
        // Character Editor allows - no limits, every number at its storage's most (stats 25, levels to the last),
        // the best armour / shield / weapon / rings / cloaks found by name (ACITEMS=word,word...), each plus raised
        // as far as the editor goes, all readied; Stacked AC Bonuses on (ACSTACK=0: off). ACMIN=1: every plus
        // lowered instead (the worst). Prints the record's AC, rear AC, THAC0, damage bonus and their bytes; a fight
        // after it (RUNAT, FIGHT, FIGHTCHECK) - ACROLLS=1 prints every to-hit roll by or against WHO.
        const int m = getenv("WHO") ? atoi(getenv("WHO")) : 0;
        { play::Options o = play::opts; o.stacked_ac = !getenv("ACSTACK") || atoi(getenv("ACSTACK")) != 0; play::set_options(o); }
        ed_wait_ready();
        printf("  ACMAX ready %d begin %d\n", (int)play::edit_ready(), (int)play::edit_begin());
        play::edit_set_limits(false);
        const bool worst = getenv("ACMIN") != nullptr;
        if (!worst)
            for (int pass = 0; pass < 2; ++pass)
                for (int f = 0; f < play::edit_fields(m); ++f) {
                    play::EditField e;
                    if (!play::edit_field(m, f, e) || e.kind != play::EditKind::Number) continue;
                    if (strstr(e.label, "Age")) continue;
                    play::edit_set(m, f, (int32_t)e.hi);
                }
        else
            for (int f = 0; f < play::edit_fields(m); ++f) {
                play::EditField e;
                if (!play::edit_field(m, f, e) || e.kind != play::EditKind::Number) continue;
                if (strstr(e.label, "Str") || strstr(e.label, "Dex")) play::edit_set(m, f, (int32_t)e.lo);
            }
        char why[96];
        // (what the member carries put away, so the slots are free)
        for (int k = 0; k < play::edit_items(m); ++k) {
            play::EditItem it;
            if (play::edit_item(m, k, it) && it.readied) play::edit_item_act(m, k, play::ItemAct::Ready, why, sizeof why);
        }
        const int all = play::edit_catalogue(false);
        static char want_buf[512];
        if (getenv("ACITEMS")) { snprintf(want_buf, sizeof want_buf, "%s", getenv("ACITEMS")); for (char* q = want_buf; *q; ++q) if (*q == '_') *q = ' '; }
        const char* want = getenv("ACITEMS") ? want_buf
                         : "Plate Mail,Shield,Long Sword,Ring of Protection,Ring of Protection,Cloak of Protection,Cloak of Displacement,Bracers";
        char list[512];
        snprintf(list, sizeof list, "%s", want);
        int used_ring = -1;
        for (char* w = strtok(list, ","); w; w = strtok(nullptr, ",")) {
            int pick = -1;
            for (int k = 0; k < all && pick < 0; ++k) {
                char nm[48];
                play::edit_catalogue_name(k, nm, sizeof nm);
                if (!strstr(nm, w)) continue;
                if (strstr(w, "Ring") && k == used_ring) continue;      // (a second ring: another record if there is one)
                pick = k;
            }
            if (pick < 0 && strstr(w, "Ring")) pick = used_ring;
            if (pick < 0) { printf("  ACMAX no [%s] in the catalogue\n", w); continue; }
            if (strstr(w, "Ring")) used_ring = pick;
            char nm[48];
            play::edit_catalogue_name(pick, nm, sizeof nm);
            if (!play::edit_catalogue_add(m, pick, why, sizeof why)) { printf("  ACMAX add [%s]: %s\n", nm, why); continue; }
            const int k = play::edit_items(m) - 1;
            int steps = 0;
            while (steps < 30 && play::edit_item_act(m, k, worst ? play::ItemAct::PlusDown : play::ItemAct::PlusUp, why, sizeof why)) ++steps;
            const bool ok = play::edit_item_act(m, k, play::ItemAct::Ready, why, sizeof why);
            play::EditItem it;
            play::edit_item(m, k, it);
            printf("  ACMAX [%s] -> [%s] plus steps %d readied %d%s%s\n", nm, it.name, steps, (int)it.readied, ok ? "" : " - ", ok ? "" : why);
        }
        play::edit_end(true);
        const party::Character& c = play::pt->m[m];
        char n[20]; c.name(n, 20);
        printf("  ACMAX %s: str %d/%d dex %d con %d levels", n, c.rec[0x11], c.rec[0x1C], c.rec[0x17], c.rec[0x19]);
        for (int k = 0; k < 8; ++k) printf(" %d", c.level(k));
        printf("\n  ACMAX %s: AC %d (byte %d) rear byte %d, THAC0 %d (byte %d, signed %d), damage bonus %d (byte %d), dice %dd%d\n",
               n, c.ac(), c.rec[0x19A], c.rec[0x19B], c.thac0(), c.rec[0x199], (int)(int8_t)c.rec[0x199], c.damage_bonus(),
               c.rec[0x1A2], c.rec[0x19E], c.rec[0x1A0]);
        for (int k = 0; k < c.n_items; ++k) {
            const items::Item it{c.items[k]};
            if (!it.readied()) continue;
            const items::TypeInfo& t = play::names->type(it.type());
            printf("    readied type %3d slot %d ac 0x%02X plus %+d flags 0x%02X\n", it.type(), t.slot, t.ac, it.plus(), t.flags);
        }
        g_acwho = m;
#ifdef CYD_TEST_HOOKS
        if (getenv("ACROLLS")) combat::g_act_hook = ac_hook;
#endif
    }
    if (getenv("RUNAT")) {
        // Run the script from an address (e.g. a shop), then BUY=n,n,...
        // buys those goods for character 0, READY=i readies their item i
        unsigned a; sscanf(getenv("RUNAT"), "%x", &a);
        // (SETVAR without AREA: here; RUNSET=addr=value,... here either way -
        // after the block's start cleared its variables)
        const char* runset = getenv("RUNSET") ? getenv("RUNSET") : !getenv("AREA") ? getenv("SETVAR") : nullptr;
        if (runset)
            for (const char* q = runset; q && *q;) {
                unsigned sa, v;
                if (sscanf(q, "%x=%u", &sa, &v) == 2) play::vm->set((uint16_t)sa, (uint16_t)v);
                q = strchr(q, ',');
                if (q) ++q;
            }
        if (getenv("MONSWAP")) {
            // MONSWAP=area:id[:copies[:icon]]: the LOAD MONSTER there loads that monster (MON<area>) instead
            unsigned area = 0, id = 0, copies = 0, icon = 0;
            sscanf(getenv("MONSWAP"), "%u:%u:%u:%u", &area, &id, &copies, &icon);
            play::d->gs.game_area = (uint8_t)area;
            play::vm->set((uint16_t)(a + 2), (uint16_t)id);
            if (copies) play::vm->set((uint16_t)(a + 4), (uint16_t)copies);
            play::vm->set((uint16_t)(a + 6), (uint16_t)(icon ? icon : id));
            printf("  monster swapped: MON%u #%u\n", area, id);
        }
        if (getenv("WINPATCH")) {
            // WINPATCH[=n]: PROGRAM 8 (n) written at RUNAT (the ending from where the party stands;
            // the Dark Queen's PROGRAM 1 - its picture show)
            play::vm->set((uint16_t)a, 0x38);
            play::vm->set((uint16_t)(a + 1), 0);
            play::vm->set((uint16_t)(a + 2), atoi(getenv("WINPATCH")) > 0 ? atoi(getenv("WINPATCH")) : 8);
        }
        play::then = play::Then::Idle;
        w0 = world_hash();
        play::handle(play::vm->run((uint16_t)a));
        settle(0, play::screen == play::Screen::Finale || play::screen == play::Screen::Movie ? 45000 : 5000);
        printf("  screen %d, %d goods, menu [%s]\n", (int)play::screen, play::ground->n, play::menu.s);
        if (play::screen == play::Screen::Won) {
            // The game won (RUNAT at a PROGRAM 8): a tap every 2 s, a snapshot before each
            int n = 0;
            for (int t = 0; t < 120000 && play::screen == play::Screen::Won; t += 20) {
                g_now += 20;
                play::tick(g_now, C); music_watch();
                if (t % 2000 == 1980) {
                    char nm[24];
                    snprintf(nm, sizeof nm, "won_%d", n++);
                    shot(nm);
                    play::tap(100, 100, C);
                }
            }
            printf("  after the ending: screen %d, party %d, hp %d/%d, 0x7EA8 %04X, 0x4CFD %04X\n", (int)play::screen,
                   play::pt->count, play::pt->count ? play::pt->m[0].rec[0x1A4] : 0, play::pt->count ? play::pt->m[0].rec[0x78] : 0,
                   play::vm->get(0x7EA8), play::vm->get(0x4CFD));
            shot("won_after");
        }
        if (play::screen == play::Screen::Fight && getenv("FIGHT")) run_fight();
        // TAPS=n: n taps first (a treasure's result screen before its menu)
        for (int k = 0; getenv("TAPS") && k < atoi(getenv("TAPS")); ++k) {
            play::tap(100, 100, C);
            g_now += 3000;
            play::tick(g_now, C); music_watch();
        }
        if ((play::screen == play::Screen::Shop || play::screen == play::Screen::PartyMenu) && getenv("SHOPRUN")) {
            shop_run(getenv("SHOPRUN"));
        } else if (play::screen == play::Screen::Shop) {
            shot("shop");
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
            tap_word('B');
            shot("buy_list");
            if (getenv("BUY")) for (const char* q = getenv("BUY"); *q; ) { int n = atoi(q); play::plist.index = n; tap_word('B'); g_now += 5000; play::tick(g_now, C); music_watch(); while (*q && *q != ',') ++q; if (*q) ++q; }
            shot("bought");
            tap_word('E');
            tap_word('V');
            shot("view");
            if (tap_word('I')) {
                if (getenv("READY")) for (const char* q = getenv("READY"); *q; ) { play::plist.index = atoi(q); tap_word('R'); g_now += 5000; play::tick(g_now, C); music_watch(); while (*q && *q != ',') ++q; if (*q) ++q; }
                shot("items");
                if (getenv("SHOPOPS")) item_ops(getenv("SHOPOPS"));
                tap_word('E');
                shot("view2");
            }
            play::tap(2, 2, C);
            tap_word('E');
            settle(0, 5000);
            shot("after_shop");

            const party::Character& ch = play::pt->m[0];
            char n[20]; ch.name(n, 20);
            printf("  %s: AC %d THAC0 %d %dd%d%+d items %d gold worth %d\n", n, ch.ac(), ch.thac0(), ch.dice(), ch.dice_sides(), ch.damage_bonus(), ch.n_items, rules::gold_worth(ch));
            if (getenv("GAMEOPS")) {
                // View -> Items from the exploring screen, then item ops
                play::pt->selected = 0;
                tap_word('V');
                tap_word('I');
                item_ops(getenv("GAMEOPS"));
            }
        }
    }
    if (getenv("FINDLOCK")) for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x) for (int dd = 0; dd < 8; dd += 2) if (geo::passage(play::d->map, x, y, dd) >= 2) printf("locked %d,%d,%d\n", x, y, dd);
    if (getenv("SEARCH")) play::vm->set(0x7ECA, play::vm->get(0x7ECA) | 1);     // SEARCH=1: Search on before the moves
    // AREA1POKE=off=v,...: game block bytes (gs.area1) set before the moves (hex offsets)
    for (const char* q = getenv("AREA1POKE"); q && *q;) {
        unsigned at, v;
        if (sscanf(q, "%x=%u", &at, &v) == 2 && at < sizeof play::d->gs.area1) play::d->gs.area1[at] = (uint8_t)v;
        q = strchr(q, ',');
        if (q) ++q;
    }
    // AUTOTOK=n: after the moves, up to n more chosen by the playsim as the
    // differ's walker does (texts '.', a one-word menu '.', an encounter's
    // Combat '/C' with AUTOFIGHT=1, a fighter's Quick '/Q', the after-fight
    // screens '/E'), stopping back at the exploring menu or a choice of
    // several; "AUTOTOKENS <all moves>" at the end (mkwalk.py STEPWISE)
    static std::string mv_buf;
    mv_buf.reserve(1 << 16);
    mv_buf = argc > 2 ? argv[2] : "FFFF";
    const char* moves = mv_buf.c_str();
    int auto_left = getenv("AUTOTOK") ? atoi(getenv("AUTOTOK")) : 0;
    auto auto_next = [&](const char* at) -> bool {
        if (auto_left <= 0 || mv_buf.size() + 4 >= mv_buf.capacity()) return false;
        --auto_left;
        const ecl::Wait w = play::vm->wait();
        auto has = [&](char k) {
            for (int i = 0; i < play::menu.count; ++i)
                if (text::key(play::menu, i) == k) return true;
            return false;
        };
        static int auto_take = 0;
        const int scr = (int)play::screen;
        {   // (SCRLOG=1: each change of the engine's screen as the auto tokens go - 2026-11-27, a fight's menu waited
            // under the party menu's screen number)
            static int last_scr = -1;
            if (getenv("SCRLOG") && scr != last_scr) printf("  SCRLOG %d -> %d (menu [%s])\n", last_scr, scr, play::menu.s);
            last_scr = scr;
        }
        const char* t = nullptr;
        if (scr == 24 || scr == 0) auto_take = 0;
        static int auto_money = 0;
        if (scr == 24 || scr == 0) auto_money = 0;
        bool money_left = false;
        if (play::ground) for (int m = 0; m < 7; ++m) money_left = money_left || play::ground->money[m] > 0;
        if (scr != 24 && getenv("AUTOHEAL") && play::pt)       // (AUTOHEAL=1: between fights everyone is up at full hit points - a play-through's cheat for places with no camp)
            for (int i = 0; i < play::pt->count; ++i) {
                auto& r = play::pt->m[i].rec;
                r[0x1A4] = r[0x78]; r[0x195] = 0; r[0x196] = 1;
            }
        if (getenv("AUTOSTOPSCRIPT") && play::d->gs.script == atoi(getenv("AUTOSTOPSCRIPT")) && scr != 24) { auto_left = 0; return false; }   // (AUTOSTOPSCRIPT=n: the run ends as script n is reached - SAVENOW then saves there)
        if (scr == 1) { auto_left = 0; return false; }     // (the party menu: all dead)
        if (scr == 24 && has('Q') && getenv("FIGHTSTOP")) { auto_left = 0; return false; }   // (FIGHTSTOP=1: a fight is the player's)
        bool maze_walk = false;         // (AUTOMAZE=d: a fight with no enemy left on the field - Gateway's maze fights - the member whose turn it is walks off it that way, 0 north ... 6 west)
        static char maze_tok[3] = "}0";
        if (scr == 24 && getenv("AUTOMAZE")) {
            play::PanelField pf;
            int foes = 0;
            if (play::panel_field(pf))
                for (int i = 0; i < pf.n; ++i) {
                    play::PanelDot dot;
                    if (play::panel_dot(i, dot) && dot.enemy && !dot.dead) ++foes;
                }
            maze_tok[1] = getenv("AUTOMAZE")[0];
            maze_walk = foes == 0 && play::fg && play::fg->st != play::FSt::MazeMore && (play::fight_pad() || has('Q'));
        }
        if (scr == 24 && getenv("AUTOMAZE") && play::fg && play::fg->st == play::FSt::MazeMore) play::quick_off(C, false);   // ("All enemies destroyed. (more)": the party off Quick, to walk)
        // (the way off the field for the one whose turn it is: the shortest walk, straight steps, to a free square of the wanted edge, then off it)
        auto maze_step = [&](int want) -> int {
            const combat::Battle& b = play::fg->b;
            if (play::fg->cur < 0) return want;
            const combat::Fighter& f = b.f[play::fg->cur];
            static int16_t from[combat::kH][combat::kW];
            for (auto& r : from) for (auto& v : r) v = -1;
            auto open_sq = [&](int x, int y) {
                if (x < 0 || y < 0 || x >= combat::kW || y >= combat::kH || !b.ground[y][x]) return false;
                const uint8_t* g = combat::tile(b, *b.tables, x, y);
                return g && g[0] != 0xFF && (b.who[y][x] == 0 || (x == f.x && y == f.y));
            };
            auto is_edge = [&](int x, int y) { return want == 0 ? y == 0 : want == 2 ? x == combat::kW - 1 : want == 4 ? y == combat::kH - 1 : x == 0; };
            if (is_edge(f.x, f.y)) return want;
            static int16_t qx[combat::kW * combat::kH], qy[combat::kW * combat::kH];
            int qh = 0, qt = 0;
            qx[qt] = f.x; qy[qt++] = f.y; from[f.y][f.x] = 8;
            while (qh < qt) {
                const int x = qx[qh], y = qy[qh++];
                if (is_edge(x, y)) {
                    int cx = x, cy = y, dir = want;
                    while (from[cy][cx] != 8) { dir = from[cy][cx]; cx -= combat::dx(dir); cy -= combat::dy(dir); }
                    return dir;
                }
                for (int dir = 0; dir < 8; dir += 2) {
                    const int nx = x + combat::dx(dir), ny = y + combat::dy(dir);
                    if (!open_sq(nx, ny) || from[ny][nx] >= 0) continue;
                    from[ny][nx] = static_cast<int16_t>(dir);
                    qx[qt] = static_cast<int16_t>(nx); qy[qt++] = static_cast<int16_t>(ny);
                }
            }
            return -1;                  // (no way now: someone stands in it)
        };
        static bool maze_shown = false;
        static bool maze_blocked = false;
        if (scr != 24) maze_shown = false;
        if (maze_walk && !play::fight_pad() && !maze_shown && has('M')) { maze_shown = true; t = "[/M"; }   // (the field once, as the walk starts)
        else if (maze_walk && play::fight_pad()) {
            const int dir = maze_step(maze_tok[1] - '0');
            if (dir < 0) { t = "{"; maze_blocked = true; }      // (blocked: the move ended, then Guard)
            else { maze_tok[1] = static_cast<char>('0' + dir); t = maze_tok; }
        } else if (maze_walk) { t = has('M') && !maze_blocked ? "/M" : "/G"; maze_blocked = false; }    // (no moves left: Guard - not Quick, the walk goes on next round)
        else if (scr == 24) t = has('A') && has('S') && has('E') && !has('M') && (!has('Q') || has('D')) && !(has('U') && has('V')) ? "/A" : has('Q') ? "/Q" : has('Y') && has('N') && getenv("AUTOFIGHT") ? "/N" :
                                     has('D') && (has('M') || (has('V') && has('C'))) ? "/D" : ".";   // (Champions: no Quick - Done, then its Guard Delay Quit Auto's Auto; its Quit (Q) ends the turn - a Delay (D) tells that menu from a menu with Quick; Use and View: a fighter's own menu without Move - out of moves, Treasures - Quick, not Aim)   // ("Continue Battle": No)
        // (AUTOMONEY=1: before AUTOTAKE the treasure's money - gems, jewelry, coins - Take - Money, each line the
        // most there is, by the selected member)
        else if (scr == 5 && has('T') && has('V') && getenv("AUTOMONEY") && money_left && !auto_money) {
            // (the lightest member takes it - coins weigh, and a heavy taker was refused the items after)
            static char tm[16];
            int best = 0;
            for (int i = 1; i < play::pt->count && i < 6; ++i)
                if (play::pt->m[i].hp() > 0 && play::pt->m[i].encumbrance() < play::pt->m[best].encumbrance()) best = i;
            snprintf(tm, sizeof tm, "%%%d/T/M", best);
            t = tm; auto_money = 1;
        }
        else if (scr == 16 && getenv("AUTOMONEY") && auto_money && strstr(play::menu.prompt, "coin")) {
            // (a refused amount - Overloaded - leaves the ground's money as it was: smaller amounts, then the
            // next line; a dozen tries in all, then Exit for good - the rest stays on the ground)
            static long last_sum = -1; static int step_ = 0, line_ = 0, tries = 0;
            static const char* const amounts[] = {"/S=65000;", "/S=2000;", "/S=500;", "/S=100;", "/S=20;"};
            long sum = 0; int kinds = 0;
            for (int m = 0; m < 7; ++m) { sum += play::ground->money[m]; kinds += play::ground->money[m] > 0; }
            if (auto_money == 1) { last_sum = -1; step_ = 0; line_ = 0; tries = 0; auto_money = 2; }
            else if (sum == last_sum) ++step_;
            else step_ = 0;
            last_sum = sum;
            if (auto_money == 3 || !money_left || !has('S') || ++tries > 14) { auto_money = 3; t = "/E"; }
            else if (step_ >= 5) { step_ = 0; last_sum = -1; t = ++line_ < kinds ? "v" : (auto_money = 3, "/E"); }
            else t = amounts[step_];
        }
        else if (scr == 5 && has('T') && has('V') && getenv("AUTOTAKE") && !auto_take) {
            // (the taker: of the first six, the one with the fewest items, then the lightest - a full or
            // OverLoaded member is refused every Take; TAKER=n names one)
            static char tk[96];
            int best = 0;
            for (int i = 1; i < play::pt->count && i < 6; ++i) {
                const party::Character& a = play::pt->m[i]; const party::Character& b0 = play::pt->m[best];
                // (the lightest with room for items: coins weigh - Champions' Sir Lebaum's treasure was refused a
                // kender carrying the party's steel, 2026-11-23)
                const bool a_room = a.n_items < 14, b_room = b0.n_items < 14;
                if (a.hp() > 0 && ((a_room && !b_room) || (a_room == b_room && a.encumbrance() < b0.encumbrance()))) best = i;
            }
            if (getenv("TAKER")) best = atoi(getenv("TAKER"));
            snprintf(tk, sizeof tk, "%%%d%s", best, getenv("AUTOTAKE"));
            t = tk; auto_take = 1;
        }   // (AUTOTAKE=tokens: once at each treasure menu, e.g. /T/I/T/T/T/T - the selected member takes the items)
        else if (scr == 25 && play::screen == play::Screen::Loot && getenv("AUTOLOOT") && play::ground && play::ground->n > 0 && has('T')) {
            // AUTOLOOT=1: down the treasure's list, the magic items taken (a plus or a spell in the
            // record - what a player learns from Detect Magic or the shop's price), the rest left
            static int last_n = -1, tries = 0;
            const int n = play::ground->n, i = play::plist.index;
            const items::Item it{play::ground->item[n - 1 - i]};
            bool magic = it.plus() != 0 || it.r[0x3C] || it.r[0x3D] || it.r[0x3E];
            if (n != last_n) { last_n = n; tries = 0; }
            char nm[48];
            play::names->name(it, nm, sizeof nm);
            // (a ring / wand / potion ... is never plain, whatever its record's plus says: Treasures'
            // Ring of Cold Resistance was left behind by the test above - the PortMaster session, 2026-11-20)
            for (const char* w : {"Ring", "Wand", "Potion", "Scroll", "Bracers", "Cloak", "Necklace", "Gauntlets", "Boots",
                                  "Girdle", "Helm", "Rod", "rod", "Staff", "Dust", "Stone", "Gem", "Jewel", "Amulet", "Robe"})
                if (strstr(nm, w)) magic = true;
            if (!it.plus() && !it.r[0x3C] && !it.r[0x3D] && !it.r[0x3E] && (!strcmp(nm, "Helm") || !strcmp(nm, "Robe"))) magic = false;   // (plain by name and record: left)
            if (magic && tries < 1) {
                printf("  LOOT take: %s (plus %d, %02X %02X %02X)\n", nm, it.plus(), it.r[0x3C], it.r[0x3D], it.r[0x3E]);
                ++tries;
                t = "/T";
            } else if (i < n - 1) { if (!magic && getenv("LOOTLOG")) printf("  LOOT leave: %s\n", nm); tries = 0; t = "v"; }
            else { if (!magic && getenv("LOOTLOG")) printf("  LOOT leave: %s\n", nm); last_n = -1; t = "/E"; }
        }
        // (items still on the ground after AUTOTAKE's taker was refused: the auto run stops at the treasure menu -
        // the kit's takeall goes member by member; an Exit here had left Sir Lebaum's treasure, 2026-11-23)
        // (TAKELEAVE=1: Exit instead - a walk that must go on leaves what the taker was refused; the Treasures kit)
        else if (scr == 5 && getenv("AUTOTAKE") && auto_take && play::ground && play::ground->n > 0 && has('T') && has('V') &&
                 !getenv("TAKELEAVE")) t = nullptr;
        else if (scr == 5 || scr == 16 || scr == 25) t = has('E') ? "/E" : ".";
        else if (play::screen == play::Screen::Won) t = ".";      // (an ending's pages: a key each)
        else if (scr == 11 && getenv("AUTOFIGHT") && has('Y') && has('N')) t = "/N";     // ("There is still treasure left ...": No)
        else if (w == ecl::Wait::Print || w == ecl::Wait::Key || w == ecl::Wait::Pause) t = ".";
        else if (w == ecl::Wait::Menu && play::menu.count <= 1) t = ".";
        else if (w == ecl::Wait::Menu && getenv("AUTOFIGHT") && atoi(getenv("AUTOFIGHT")) != 2 && has('C') && has('F')) t = "/C";   // (AUTOFIGHT=2: not at an encounter menu)
        else if (w == ecl::Wait::Combat || w == ecl::Wait::Treasure) t = ".";
        if (!t) { auto_left = 0; return false; }
        const size_t off = static_cast<size_t>(at - mv_buf.c_str());
        mv_buf += t;
        (void)off;
        printf("  AUTOTOKENS %s\n", mv_buf.c_str());
        return true;
    };
    if (getenv("EDITTEST")) {
        // EDITTEST=1 (the Character Editor, play_edit.inc): member WHO's fields with their bounds, game limits
        // then none; a few steps and sets; the catalogue (all / magic), its first magic item added and readied.
        // EDITSET=f:v,... typed sets; EDITNAME=x; EDITKEEP=0: undone at the end
        const int m = getenv("WHO") ? atoi(getenv("WHO")) : 0;
        ed_wait_ready();
        if (!play::edit_ready())
            printf("  (editor not ready: screen %d waiting %d wait %d walking %d camping %d menu [%s%s])\n", (int)play::screen,
                   (int)play::waiting, play::vm ? (int)play::vm->wait() : -1, (int)play::walking(), (int)play::camping,
                   play::menu.prompt, play::menu.s);
        printf("  EDIT ready %d begin %d\n", (int)play::edit_ready(), (int)play::edit_begin());
        // EDITREC=off=v,...: member WHO's record bytes set first (hex offset, decimal value) - an in-use stat apart from
        // its own, as a spell or an item leaves it
        for (const char* q = getenv("EDITREC"); q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : nullptr)
            if (m < play::pt->count) play::pt->m[m].rec[strtol(q, nullptr, 16)] = (uint8_t)atoi(strchr(q, '=') + 1);
        auto dump = [&](const char* what) {
            printf("  EDIT %s limits, member %d:\n", what, m);
            for (int f = 0; f < play::edit_fields(m); ++f) {
                play::EditField e;
                if (play::edit_field(m, f, e))
                    printf("    %2d %-16s %-12s value %ld bounds %ld..%ld%s%s%s\n", f, e.label, e.shown, (long)e.value, (long)e.lo,
                           (long)e.hi, e.kind == play::EditKind::Choice ? " (choice)" : e.big ? " (typed)" : "",
                           e.can_down ? " -" : "", e.can_up ? " +" : "");
            }
        };
        dump("game");
        for (int k = 0; k < 3; ++k) printf("  EDIT Strength up: %d\n", (int)play::edit_step(m, 0, 1));
        if (const char* q = getenv("EDITSET"))
            for (; q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : nullptr) {
                const int f = atoi(q);
                const long v = atol(strchr(q, ':') + 1);
                printf("  EDIT set %d to %ld: %d\n", f, v, (int)play::edit_set(m, f, (int32_t)v));
            }
        if (getenv("EDITNAME")) printf("  EDIT name: %d\n", (int)play::edit_set_name(m, getenv("EDITNAME")));
        dump("game (after)");
        play::edit_set_limits(false);
        dump("no");
        if (const char* mx = getenv("EDITMAX")) {
            // EDITMAX=v: with no limits, every number of members EDITWHO (default: m) set to v (0: its storage's most);
            // EDITMAXSKIP=label,label leaves those fields as they are
            const long want = atol(mx);
            const int m0 = getenv("EDITALL") ? 0 : m, m1 = getenv("EDITALL") ? play::edit_members() : m + 1;
            for (int mm = m0; mm < m1; ++mm)
                for (int pass = 0; pass < 2; ++pass)        // (twice: the most hit points first raises what Hit Points may be)
                    for (int f = 0; f < play::edit_fields(mm); ++f) {
                        play::EditField e;
                        if (!play::edit_field(mm, f, e) || e.kind != play::EditKind::Number) continue;
                        if (getenv("EDITMAXSKIP") && strstr(getenv("EDITMAXSKIP"), e.label)) continue;
                        const long v = want <= 0 || want > e.hi ? e.hi : want;
                        play::edit_set(mm, f, (int32_t)v);
                    }
            dump("no (after EDITMAX)");
        }
        play::edit_set_limits(true);
        const int all = play::edit_catalogue(false), magic = play::edit_catalogue(true);
        printf("  EDIT catalogue: %d items, %d magic\n", all, magic);
        for (int k = 0; k < magic && (k < 6 || getenv("EDITLISTALL")); ++k) { char nm[48]; play::edit_catalogue_name(k, nm, sizeof nm); printf("    magic %d [%s]\n", k, nm); }
        printf("  EDIT find 'S': %d\n", play::edit_catalogue_find('S'));
        char why[64];
        // EDITUNREADY=k: item k put away first (Ready again on a readied item)
        if (getenv("EDITUNREADY"))
            printf("  EDIT put away %d: %d [%s]\n", atoi(getenv("EDITUNREADY")),
                   (int)play::edit_item_act(m, atoi(getenv("EDITUNREADY")), play::ItemAct::Ready, why, sizeof why), why);
        // EDITADD=n[,n...]: those magic items added and readied, one after another
        for (const char* q = getenv("EDITADD") ? getenv("EDITADD") : "0"; q; q = strchr(q, ',') ? strchr(q, ',') + 1 : nullptr) {
            const int add = atoi(q);
            printf("  EDIT add magic %d: %d [%s]\n", add, (int)play::edit_catalogue_add(m, add, why, sizeof why), why);
            const int last = play::edit_items(m) - 1;
            printf("  EDIT ready it: %d [%s]\n", (int)play::edit_item_act(m, last, play::ItemAct::Ready, why, sizeof why), why);
        }
        // EDITTYPES=1: the item types whose magic bonus is their armour class (the editor's bonus rule) - slot, ac
        if (getenv("EDITTYPES"))
            for (int ty = 0; ty < 256; ++ty) {
                const items::TypeInfo& ti = play::names->type(ty);
                if (ti.ac > 0x7F && ti.slot != items::kSlotArmour && ti.slot != 1)
                    printf("  EDIT type %d slot %d ac %02X\n", ty, ti.slot, ti.ac);
            }
        // EDITPLUS=k (-1: the last item): its magic bonus up twice and down once, the name after each
        if (getenv("EDITPLUS")) {
            const int k = atoi(getenv("EDITPLUS")) < 0 ? play::edit_items(m) - 1 : atoi(getenv("EDITPLUS"));
            const play::ItemAct acts[] = {play::ItemAct::PlusUp, play::ItemAct::PlusUp, play::ItemAct::PlusDown};
            play::EditItem it;
            if (play::edit_item(m, k, it)) printf("  EDIT plus: item %d [%s] bonus offered %d\n", k, it.name, (int)it.bonus);
            for (play::ItemAct a : acts) {
                why[0] = 0;
                const bool ok = play::edit_item_act(m, k, a, why, sizeof why);
                play::edit_item(m, k, it);
                printf("  EDIT plus %s: %d [%s] -> [%s] plus %d\n", a == play::ItemAct::PlusUp ? "up" : "down", (int)ok, why, it.name, it.plus);
            }
        }
        for (int k = 0; k < play::edit_items(m); ++k) {
            play::EditItem it;
            if (play::edit_item(m, k, it)) printf("    item %d %s%s%s x%d [%s]\n", k, it.readied ? "R" : "-", it.cursed ? "C" : "-", it.unknown ? "?" : "-", it.count, it.name);
        }
        for (int k = 0; k < play::edit_effects(m); ++k) { char nm[40]; play::edit_effect_name(m, k, nm, sizeof nm); printf("    effect %d [%s]\n", k, nm); }
        {
            // (the spells: the book, the ones to learn - one learnt when there's one)
            int sp = -1;
            for (int k = 0; k < play::edit_members(); ++k) {
                printf("  EDIT spells of %d: %d known, %d to learn\n", k, play::edit_spells(k, true), play::edit_spells(k, false));
                if (sp < 0 && play::edit_spells(k, false) > 0) sp = k;
            }
            char nm[40];
            if (sp >= 0 && play::edit_spell_name(sp, false, 0, nm, sizeof nm)) {
                printf("    learn [%s]: %d\n", nm, (int)play::edit_spell_learn(sp, 0));
                printf("  EDIT spells of %d now: %d known, %d to learn\n", sp, play::edit_spells(sp, true), play::edit_spells(sp, false));
            }
        }
        play::edit_end(!getenv("EDITKEEP") || atoi(getenv("EDITKEEP")) != 0);
        { char n[20]; play::pt->m[m].name(n, 20); printf("  EDIT after: %s hp %d/%d xp %u ac %d thac0 %d\n", n, play::pt->m[m].hp(), play::pt->m[m].hp_max(), play::pt->m[m].exp(), play::pt->m[m].ac(), play::pt->m[m].thac0()); }
    }
    if (getenv("FIGHTALL"))
        for (int i = 0; i < play::pt->count; ++i) {
            const party::Character& m = play::pt->m[i];
            char nm[20]; m.name(nm, 20);
            printf("   before: %-15s AC %d HP %d/%d effects", nm, m.ac(), m.hp(), m.hp_max());
            for (int k = 0; k < m.n_items; ++k) printf(" [t%d r%d +%d]", m.items[k][0x2E], m.items[k][0x34], (int8_t)m.items[k][0x35]);
            printf(" dex %d/%d ac0x19A %d", m.stat(3), m.stat_now(3), m.rec[0x19A]);
            for (int k = 0; k < m.n_affects; ++k) printf(" %02X", m.affects[k][0]);
            printf("\n");
        }
    // BIGWALK=x,y (Tom, 2026-12-04: Secret's big areas - the Crevasses, the Ruins of Old Verdigris, the Mines - for the
    // cluebook's maps of them): the party walks a few 16 x 16 blocks of corridor pieces while the scripts count its
    // place in the area (0x4CFD / 0x4CFE, wrapping at 100). From the start (the counters set to x, y; -1 kept), every
    // place reached is tried in each direction - the game state copied back before each step (GameState is plain
    // data), fights off (dev_options) - and each step's result printed: "CELL x y tile tx ty" for a place first
    // reached, "STEP x y dir -> nx ny" when the counters moved, "WALL x y dir" when not, "LEAVE x y dir script s"
    // when the step left for another script block. BIGMAX=n: places at most (default 20000).
    // BIGFOLLOW=n (Tom, 2026-12-04: "walk the maps in game"): n real steps by the left hand on the wall from where the
    // party is - nothing put back between steps, as a player walks - each place printed (the counters, the square, the
    // words that pick the teleports); with BIGMAPLOAD / BIGTILE / BIGSET / BIGWALK's start as BIGWALK takes them
    if (const char* bf = getenv("BIGFOLLOW")) {
        play::dev_resume();
        play::dev_options(true, false);
        if (getenv("BIGMAPLOAD")) play::host->load_map(atoi(getenv("BIGMAPLOAD")));
        if (const char* bt = getenv("BIGTILE")) {
            int tx = 0, ty = 0;
            sscanf(bt, "%d,%d", &tx, &ty);
            play::d->gs.x = (uint8_t)tx;
            play::d->gs.y = (uint8_t)ty;
        }
        if (const char* bs = getenv("BIGSET"))
            for (const char* q = bs; *q;) {
                unsigned a = 0, v = 0;
                int n = 0;
                if (sscanf(q, "%x=%x%n", &a, &v, &n) != 2) break;
                play::vm->set((uint16_t)a, (uint16_t)v);
                q += n;
                if (*q == ',') ++q;
            }
        int sx = -1, sy = -1;
        if (getenv("BIGWALK")) sscanf(getenv("BIGWALK"), "%d,%d", &sx, &sy);
        if (sx >= 0) play::vm->set(0x4CFD, (uint16_t)sx);
        if (sy >= 0) play::vm->set(0x4CFE, (uint16_t)sy);
        play::after_move_redraw();
        auto clear = [&] {
            for (int k = 0; k < 12 && (play::waiting || play::vm->wait() != ecl::Wait::None || play::then != play::Then::Idle); ++k) {
                play::tap(0, 0, C);
                settle(0, 2000);
                const auto w = play::vm->wait();
                if (w == ecl::Wait::Menu || w == ecl::Wait::ListMenu) play::vm->answer(play::vm->items() - 1);
                else if (w == ecl::Wait::Number) play::vm->answer(0);
                else if (w == ecl::Wait::String) play::vm->answer_string("");
                else if (w != ecl::Wait::None) play::vm->resume();
                play::waiting = false;
                settle(0, 2000);
            }
        };
        const int script0 = play::d->gs.script;
        int dir = getenv("BIGDIR") ? atoi(getenv("BIGDIR")) & 6 : play::d->gs.dir & 6;     // (BIGDIR: the facing to start with)
        for (int i = 0, n = atoi(bf); i < n; ++i) {
            bool moved = false;
            // (BIGHAND=r: the right hand on the wall - right, ahead, left, back)
            static const int kLeft[4] = {6, 0, 2, 4}, kRight[4] = {2, 0, 6, 4};
            const int* turns = getenv("BIGHAND") && getenv("BIGHAND")[0] == 'r' ? kRight : kLeft;
            for (int ti = 0; ti < 4; ++ti) {
                const int t = turns[ti];
                const int nd = (dir + t) & 6;
                const int ox = play::vm->get(0x4CFD), oy = play::vm->get(0x4CFE), otx = play::d->gs.x, oty = play::d->gs.y;
                play::d->gs.dir = (uint8_t)nd;
                play::after_move_redraw();
                play::act(play::Act::Forward, C);
                settle(0, 5000);
                clear();
                if (play::d->gs.script != script0) {
                    printf("FOLLOW leave to script %d\n", (int)play::d->gs.script);
                    return 0;
                }
                if (play::vm->get(0x4CFD) != ox || play::vm->get(0x4CFE) != oy || play::d->gs.x != otx || play::d->gs.y != oty) {
                    dir = nd;
                    moved = true;
                    break;
                }
            }
            printf("FOLLOW %d %d tile %d %d dir %d facing %d mapdir %d 4C69 %X 4C6B %X 4C05 %X%s\n", (int)play::vm->get(0x4CFD),
                   (int)play::vm->get(0x4CFE), play::d->gs.x, play::d->gs.y, dir, play::d->gs.dir, play::map_dir(), play::vm->get(0x4C69), play::vm->get(0x4C6B),
                   play::vm->get(0x4C05), moved ? "" : " stuck");
            if (!moved) break;
        }
        if (getenv("SAVENOW")) {
            play::dev_end();
            printf("FOLLOW saved (%c): %s at %d,%d tile %d,%d\n", getenv("SAVENOW")[0],
                   play::save_game(getenv("SAVENOW")[0]) ? "ok" : "failed", (int)play::vm->get(0x4CFD),
                   (int)play::vm->get(0x4CFE), play::d->gs.x, play::d->gs.y);
        }
        return 0;
    }
    // BIGPATH=0220...: real steps that way (0 N, 2 E, 4 S, 6 W), the big area's place (play::big_pos) after each - the
    // lap counted as the party crosses x 99 <-> 0
    if (const char* bp = getenv("BIGPATH")) {
        play::dev_resume();
        play::dev_options(true, false);
        for (const char* q = bp; *q; ++q) {
            play::d->gs.dir = (uint8_t)(*q - '0');
            play::after_move_redraw();
            play::act(play::Act::Forward, C);
            settle(0, 5000);
            for (int k = 0; k < 6 && (play::waiting || play::then != play::Then::Idle); ++k) {
                play::tap(0, 0, C);
                settle(0, 2000);
            }
            int u = 0, v = 0, w = 0;
            bool known = false;
            const bool in = play::big_pos(&u, &v, &w, &known);
            printf("PATH %c counters %d,%d big %d u %d v %d known %d square %d,%d facing %d\n", *q, (int)play::vm->get(0x4CFD),
                   (int)play::vm->get(0x4CFE), (int)in, u, v, (int)known, play::d->gs.x, play::d->gs.y, play::d->gs.dir);
        }
        if (getenv("SAVENOW")) play::dev_end();         // (the fence off: the save allowed)
        if (getenv("SAVENOW"))
            printf("PATH saved (%c): %s\n", getenv("SAVENOW")[0], play::save_game(getenv("SAVENOW")[0]) ? "ok" : "failed");
        return 0;
    }
    if (getenv("BIGWALK")) {
        int sx = -1, sy = -1;
        sscanf(getenv("BIGWALK"), "%d,%d", &sx, &sy);
        const int bigmax = getenv("BIGMAX") ? atoi(getenv("BIGMAX")) : 20000;
        play::dev_resume();             // (Developer Mode on - its No Random Encounters - without its save)
        play::dev_options(true, false);
        if (sx >= 0) play::vm->set(0x4CFD, (uint16_t)sx);
        if (sy >= 0) play::vm->set(0x4CFE, (uint16_t)sy);
        // BIGMAPLOAD=block: the area's map loaded first (the Mines' scripts 49 / 50 use the map script 51 loaded)
        if (getenv("BIGMAPLOAD")) play::host->load_map(atoi(getenv("BIGMAPLOAD")));
        // BIGTILE=x,y: the party's square on the area's map first (the Mines' wheel lift - the counters 50,50 on every
        // level)
        if (const char* bt = getenv("BIGTILE")) {
            int tx = 0, ty = 0;
            sscanf(bt, "%d,%d", &tx, &ty);
            play::d->gs.x = (uint8_t)tx;
            play::d->gs.y = (uint8_t)ty;
            play::after_move_redraw();
        }
        // BIGSET=4CA5=FF,4CA6=FF: words set first (the area's encounters marked done - a fight Developer Mode turns
        // away leaves the party held: the Crevasses' Remorhaz)
        if (const char* bs = getenv("BIGSET"))
            for (const char* q = bs; *q;) {
                unsigned a = 0, v = 0;
                int n = 0;
                if (sscanf(q, "%x=%x%n", &a, &v, &n) != 2) break;
                play::vm->set((uint16_t)a, (uint16_t)v);
                q += n;
                if (*q == ',') ++q;
            }
        if (getenv("BIGSET")) printf("BIGSET done: 4C05 %X 4C69 %X 4C6B %X\n", play::vm->get(0x4C05), play::vm->get(0x4C69), play::vm->get(0x4C6B));
        int dumped = -1;
        auto dump = [&] {
            if (play::d->map_block == dumped) return;
            dumped = play::d->map_block;
            const auto& gm = play::d->map;
            printf("MAP block %d %d x %d\n", dumped, gm.w, gm.h);
            for (int y = 0; y < gm.h; ++y)
                for (int x = 0; x < gm.w; ++x)
                    printf("SQ %d %d f %02X  %d/%d %d/%d %d/%d %d/%d\n", x, y, geo::flags(gm, x, y), geo::wall(gm, x, y, 0),
                           geo::passage(gm, x, y, 0), geo::wall(gm, x, y, 2), geo::passage(gm, x, y, 2), geo::wall(gm, x, y, 4),
                           geo::passage(gm, x, y, 4), geo::wall(gm, x, y, 6), geo::passage(gm, x, y, 6));
        };
        const size_t gsz = sizeof(ecl::GameState);
        std::map<std::pair<int, int>, size_t> seen;
        std::vector<std::vector<uint8_t>> snaps;
        std::vector<std::pair<int, int>> order;
        // BIGKEY=4C05,4C6B: words that make a place another (the Crevasses' teleport tables follow them; the Mines'
        // level 0x4C69): x + 1000 * their low four bits together
        std::vector<uint16_t> bigkey;
        if (const char* bk = getenv("BIGKEY"))
            for (const char* q = bk; *q;) {
                unsigned a = 0;
                int n = 0;
                if (sscanf(q, "%x%n", &a, &n) != 1) break;
                bigkey.push_back((uint16_t)a);
                q += n;
                if (*q == ',') ++q;
            }
        auto here = [&] {
            int st = 0;
            for (uint16_t w : bigkey) st = st * 16 + (play::vm->get(w) & 15);
            return std::make_pair((int)play::vm->get(0x4CFD) + 1000 * st, (int)play::vm->get(0x4CFE));
        };
        auto keep = [&](std::pair<int, int> k) {
            dump();
            std::vector<uint8_t> b(gsz);
            memcpy(b.data(), &play::d->gs, gsz);
            seen[k] = snaps.size();
            snaps.push_back(std::move(b));
            order.push_back(k);
            {
                const auto& gm = play::d->map;
                const int tx = play::d->gs.x, ty = play::d->gs.y;
                printf("WALLS blk %d %d %d  N %d/%d E %d/%d S %d/%d W %d/%d\n", play::d->map_block, tx, ty, geo::wall(gm, tx, ty, 0), geo::passage(gm, tx, ty, 0),
                       geo::wall(gm, tx, ty, 2), geo::passage(gm, tx, ty, 2), geo::wall(gm, tx, ty, 4), geo::passage(gm, tx, ty, 4),
                       geo::wall(gm, tx, ty, 6), geo::passage(gm, tx, ty, 6));
            }
            printf("CELL %d %d tile %d %d code %02X C04E %X dir %d 4C05 %X 4C6B %X 4C01 %X\n", k.first, k.second,
                   play::d->gs.x, play::d->gs.y, (unsigned)play::vm->get(0xC04F), (unsigned)play::vm->get(0xC04E),
                   play::d->gs.dir, (unsigned)play::vm->get(0x4C05), (unsigned)play::vm->get(0x4C6B),
                   (unsigned)play::vm->get(0x4C01));
        };
        // (whatever the step left waiting - a note, a text, an encounter's menu, a fight Developer Mode turned away -
        // answered so the next step can go: taps, then the machine's own resume / last answer)
        auto clear = [&] {
            for (int k = 0; k < 6 && !play::waiting && play::vm->wait() == ecl::Wait::None &&
                            play::then != play::Then::Idle && play::screen == play::Screen::Game; ++k) {
                play::tap(0, 0, C);
                settle(0, 2000);
            }
            for (int k = 0; k < 12 && (play::waiting || play::vm->wait() != ecl::Wait::None); ++k) {
                play::tap(2, 2, C);
                settle(0, 2000);
                const auto w = play::vm->wait();
                if (w == ecl::Wait::None) break;
                if (w == ecl::Wait::Menu || w == ecl::Wait::ListMenu) play::vm->answer(play::vm->items() - 1);
                else if (w == ecl::Wait::Number) play::vm->answer(0);
                else if (w == ecl::Wait::String) play::vm->answer_string("");
                else play::vm->resume();
                play::waiting = false;
                settle(0, 2000);
            }
        };
        clear();
        const int script0 = play::d->gs.script;
        const geo::Map map0 = play::d->map;         // (the area's map: a step that left the area loaded another)
        const int block0 = play::d->map_block;
        keep(here());
        for (size_t i = 0; i < order.size() && order.size() < (size_t)bigmax; ++i) {
            const auto at = order[i];
            for (int dd = 0; dd < 8; dd += 2) {
                memcpy(&play::d->gs, snaps[seen[at]].data(), gsz);
                // (the script machine idle again: an encounter's menu or a text left from the step that reached
                // this place isn't in the copy)
                play::vm->init_script(true);     // (the block's own words 0x4C00- kept: the Mines' 0x4C05)
                play::waiting = false;
                play::then = play::Then::Idle;      // (a "Press button" the step that reached here left)
                play::screen = play::Screen::Game;
                play::d->gs.dir = dd;
                play::after_move_redraw();
                const bool ok = play::act(play::Act::Forward, C);
                settle(0, 5000);
                clear();
                if (play::d->gs.script != script0) {
                    printf("LEAVE %d %d %d script %d\n", at.first, at.second, dd, (int)play::d->gs.script);
                    // (back to the area's own block: its script and map as they were)
                    memcpy(&play::d->gs, snaps[seen[at]].data(), gsz);
                    play::host->load_script(play::d->gs.script, play::d->gs.code, &play::d->gs.code_len);
                    play::d->map = map0;
                    play::d->map_block = block0;
                    play::vm->init_script(true);
                    continue;
                }
                const auto to = here();
                if (!ok || to == at) {
                    printf("WALL %d %d %d   (ok %d waiting %d wait %d screen %d tile %d,%d [%s])\n", at.first, at.second, dd, (int)ok,
                           (int)play::waiting, (int)play::vm->wait(), (int)play::screen, play::d->gs.x, play::d->gs.y,
                           play::vm->wait() == ecl::Wait::Print ? play::vm->text() : play::menu.s);
                    continue;
                }
                printf("STEP %d %d %d -> %d %d\n", at.first, at.second, dd, to.first, to.second);
                // BIGBOX=x0,y0,x1,y1: places outside not walked on (an area with no wrap - the Ruins - runs off its
                // drawing for ever somewhere)
                if (const char* bb = getenv("BIGBOX")) {
                    int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
                    sscanf(bb, "%d,%d,%d,%d", &bx0, &by0, &bx1, &by1);
                    const int tx = to.first % 1000, ty = to.second;
                    if (tx < bx0 || ty < by0 || tx > bx1 || ty > by1) continue;
                }
                if (!seen.count(to)) keep(to);
            }
        }
        printf("BIGWALK done: %zu places\n", order.size());
        return 0;
    }
    const char* yes_skip_from = nullptr;    // (#NAME;yes~no~: the no part skipped when found)
    const char* yes_skip_to = nullptr;
    for (const char* m = moves; *m || auto_next(m); tp_note(m), ++m) {
        win_fight();
        if (getenv("FELL") && play::fg && play::screen == play::Screen::Fight && play::ml && play::fg->b.fx &&
            play::fg->b.crystal_ok && play::fg->b.crystal_who < 0 &&
            play::fg->st != play::FSt::Results && play::fg->st != play::FSt::Destroyed && play::fg->st != play::FSt::NpcShare) {
            // FELL=k (Treasures' alliance fights; 0 Zhentil, 1 Hosttower, 2 Kraken): the first villain of
            // that kind takes a killing blow through combat::damage - a play-through's way to choose which
            // crystal is won (the choice of target is the fight menus' business, checked elsewhere)
            const int k = atoi(getenv("FELL")) % 3;
            const uint8_t aff = play::fg->b.fx->mon.crystal[k];
            for (int i = 0; aff && i < play::fg->b.n; ++i) {
                combat::Fighter& f = play::fg->b.f[i];
                if (!f.size || !f.team() || !f.up() || !f.has(aff)) continue;
                printf("  FELL: villain kind %d (fighter %d) struck down\n", k, i);
                combat::damage(play::fg->b, i, 30000);
                break;
            }
        }
        if (*m == '~') {
            if (m == yes_skip_from) { m = yes_skip_to; yes_skip_from = nullptr; }
            continue;
        }
        if (*m == 'M') {
            // "M": the area's squares - event byte (flags) and the open sides N E S W
            for (int y = 0; y < play::d->map.h; ++y) {
                printf("  y%2d", y);
                for (int x = 0; x < play::d->map.w; ++x)
                    printf(" %02X:%d%d%d%d", geo::flags(play::d->map, x, y), geo::passage(play::d->map, x, y, 0) != 0,
                           geo::passage(play::d->map, x, y, 2) != 0, geo::passage(play::d->map, x, y, 4) != 0,
                           geo::passage(play::d->map, x, y, 6) != 0);
                printf("\n");
            }
            continue;
        }
        if (*m == '/' && m[1]) {
            // "/X": tap the menu line's word with key X (Encamp, its words ...)
            const char k = *++m;
            bool hit = false;
            for (int i = 0; i < play::menu.count && !hit; ++i)
                if (text::key(play::menu, i) == k) {
                    int cx, cy;
                    text::item_cell(play::menu, i, &cx, &cy);
                    play::tap(cx * 8 + 2, cy * 8 + 2, C);
                    hit = true;
                }
            if (!hit) printf("  (no %c in [%s%s])\n", k, play::menu.prompt, play::menu.s);
            settle();
            { char t[16]; snprintf(t, sizeof t, "word_%c", k); shot(t); }
            continue;
        }
        if (*m == '`') { g_quiet = !g_quiet; continue; }
        if (*m == '%') {
            // "%": the map's stairs / portal sides (play::map_portal - each side's step that lands elsewhere)
            int n = 0;
            for (int y = 0; y < play::d->map.h; ++y)
                for (int x = 0; x < play::d->map.w; ++x)
                    for (int dd = 0; dd < 8; dd += 2) {
                        int tx = 0, ty = 0, said = 0;
                        if (play::map_portal(x, y, dd, &tx, &ty, &said)) {
                            printf("  PORTAL %d,%d %c -> %d,%d said %d\n", x, y, "NESW"[dd / 2], tx, ty, said);
                            ++n;
                        }
                    }
            printf("  PORTALS %d\n", n);
            continue;
        }
        if (*m == '\'' && getenv("RESEED")) {    // (' : the dice from here on as SEED=RESEED - a later fight tried on other rolls)
            play::rng = create::Dice(static_cast<uint32_t>(strtoul(getenv("RESEED"), nullptr, 10))); continue; }
        if (*m == '=' && play::input() != play::Input::None) {
            // "=TEXT;": typed at a script's question (INPUT STRING / NUMBER) - MANUAL runs wait there
            for (++m; *m && *m != ';'; ++m) play::input_key(*m, C);
            play::input_key('\n', C);
            if (!*m) break;
            continue;
        }
        if (*m == '#' && m[1]) {
            // "#NAME;": in a fight's aim, the Next word until the aimed fighter's name starts with NAME
            // (a play-through's "focus on that one": the board's own Next / Target words)
            ++m;
            std::string want;
            while (*m && *m != ';') want += *m++;
            if (!*m) --m;
            auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
            bool found = false;
            for (int k = 0; play::fg && k < 80 && !found; ++k) {
                const int n = play::fg->n_cand ? play::fg->n_cand : 0;
                if (!n) break;
                const combat::Fighter& f = play::fg->b.f[play::fg->cand[play::fg->ci]];
                const int nl = f.rec[0] < 15 ? f.rec[0] : 15;
                std::string nm;
                for (int q = 0; q < nl; ++q) nm += static_cast<char>(f.rec[1 + q]);
                // ("#@k;": fighter k itself - the field's FIG numbers)
                if (want[0] == '@' ? play::fg->cand[play::fg->ci] == atoi(want.c_str() + 1) : nm.compare(0, want.size(), want) == 0) { found = true; break; }
                if (!tap_word('N')) break;
                settle();
            }
            printf("  aim %s: %s\n", want.c_str(), found ? "on it" : "not found");
            // "#NAME;yes~no~": the tokens before the first ~ when found, those between the ~s when not
            if (m[1] && std::strchr(m + 1, '~')) {
                const char* t1 = std::strchr(m + 1, '~');
                const char* t2 = std::strchr(t1 + 1, '~');
                if (!t2) t2 = t1 + std::strlen(t1) - 1;
                if (found) { yes_skip_from = t1; yes_skip_to = t2; }
                else m = t1;                // the no part runs on from after the first ~
            }
            continue;
        }
        if (*m == '"' && m[1]) {        // "\"n": the Cheats tab's 0 Healer, 1 Merchant, 2 Sanctuary; then CAMPRUN2's ops
            ++m;
            const bool ok = play::cheat_open(*m - '0', C);
            settle(0, 3000);
            printf("  cheat %c: %s, screen %d menu [%s%s], %d goods\n", *m, ok ? "open" : "not ready", (int)play::screen,
                   play::menu.prompt, play::menu.s, play::ground ? play::goods_count() : -1);
            for (int i = 0; getenv("GOODSLOG") && play::ground && i < play::goods_count(); ++i) {     // (GOODSLOG=1: each good)
                const uint8_t* it = play::goods(i);
                char nm[48];
                play::names->name(items::Item{it}, nm, sizeof nm);
                printf("  good %2d: %-30s type %3d plus %d price %d\n", i, nm, it[0x2E], (int8_t)it[0x35],
                       rules::price(it, play::vm->get(0x7F6D) & 0xFF));
            }
            shot("cheat");
            if (getenv("CAMPRUN2")) run_ops(getenv("CAMPRUN2"));
            continue;
        }
        if (*m == '}' && m[1] >= '0' && m[1] <= '7') {   // "}d": a fight's direction key (0 north ... 7 north-west)
            const bool ok = play::fight_dir(*++m - '0', C);
            settle();
            printf("  fight dir %c: %s\n", *m, ok ? "ok" : "not now");
            continue;
        }
        if (*m == '{') {                // "{": a fight's Select (the move ends / Target)
            const bool ok = play::fight_select(C);
            settle();
            printf("  fight select: %s\n", ok ? "ok" : "not now");
            continue;
        }
        if (*m == '[') {                // "[": the fight's field and fighters now (party 0-5, monsters a-z)
            // (only while the fight runs: its results free the monsters' records)
            if (play::fg) {
                const auto& b = play::fg->b;
                printf("  FIELDNOW (view %d,%d)\n", b.vx, b.vy);
                for (int y = 0; y < combat::kH; ++y) {
                    printf("  %2d ", y);
                    for (int x = 0; x < combat::kW; ++x) {
                        const int w = b.who[y][x];
                        const uint8_t* g = combat::tile(b, *b.tables, x, y);
                        char ch = !b.ground[y][x] ? ' ' : (!g || g[0] == 0xFF) ? '#' : '.';
                        if (w) ch = w - 1 < b.party_size ? static_cast<char>('0' + w - 1) : static_cast<char>('a' + (w - 1 - b.party_size) % 26);
                        putchar(ch);
                    }
                    printf("\n");
                }
                for (int i = 0; i < b.n; ++i) {
                    // (through the Companion's panel_dot: the monsters' records are freed at the fight's results)
                    play::PanelDot pd{};
                    if (!play::panel_dot(i, pd)) continue;
                    printf("  FIG %d %c %s at %d,%d team %d hp %d\n", i, i < b.party_size ? '0' + i : 'a' + (i - b.party_size) % 26,
                           pd.name, pd.x, pd.y, (int)b.f[i].team(), (int)pd.hp);
                }
            }
            continue;
        }
        if (*m == '?') {                // "?": the screen, the menu line, what the script waits for
            printf("  ? screen %d menu [%s|%s] wait %d text [%s] selected %d word %d\n", (int)play::screen, play::menu.prompt,
                   play::menu.s, (int)play::vm->wait(), play::vm->wait() == ecl::Wait::Print ? play::vm->text() : "",
                   play::pt ? play::pt->selected : -1, play::menu.selected);      // (word: the menu's highlighted word)
            if (play::fg && play::fg->cur >= 0 && play::fg->cur < play::fg->b.n &&
                (play::screen == play::Screen::Fight || play::screen == play::Screen::SpellList ||
                 play::screen == play::Screen::Items)) {     // (a fight: whose turn; its records freed after it)
                play::PanelDot pd{};
                if (play::panel_dot(play::fg->cur, pd)) printf("  ? turn %s (fight state %d, moves %d)\n", pd.name, (int)play::fg->st, play::fg->b.f[play::fg->cur].moves);
            }
            continue;
        }
#ifdef CYD_TEST_HOOKS
        if (*m == '$') {                // "$": the told dice not rolled yet dropped (the auto differ: a step's end)
            if (!g_die_once.empty()) {
                printf("  DICE LEFT");
                for (auto& d : g_die_once) printf(" %d:%d", d.first, d.second);
                printf("\n");
            }
            g_die_once.clear();
            continue;
        }
        if (*m == '~') {                // "~n:v;": the next die of n faces rolls v
            int n = 0, v = 0;
            if (sscanf(m + 1, "%d:%d", &n, &v) == 2) g_die_once.push_back({n, v});
            while (m[1] && *m != ';') ++m;
            continue;
        }
#endif
        if (*m == '_') {                // "_": a second of ticks, a snapshot
            for (int t = 0; t < 50; ++t) {
                g_now += 20;
                play::tick(g_now, C); music_watch();
                // (ALLTEXT: the texts the ticks bring too - a rest's interruption and its camp script, 2026-11-27)
                static std::string tick_text;
                if (getenv("ALLTEXT") && play::vm && play::vm->wait() == ecl::Wait::Print && tick_text != play::vm->text()) {
                    tick_text = play::vm->text();
                    printf("  TEXT%s: %s\n", play::vm->clear() ? " (clear)" : "", play::vm->text());
                }
            }
            shot("after_time");
            continue;
        }
        if (*m == '*') {                // "*x,y;": a tap at canvas pixel x, y (a menu word: the screenshots' saves)
            int x = 0, y = 0;
            if (sscanf(m + 1, "%d,%d", &x, &y) == 2) play::tap(x, y, C);
            while (m[1] && *m != ';') ++m;
            settle();
            shot("after_tap");
            continue;
        }
        if (*m == '|' && m[1]) {
            // "|X": the party menu's line with key X
            pm_tap_line(*++m);
            settle();
            { char t[16]; snprintf(t, sizeof t, "word_%c", *m); shot(t); }
            continue;
        }
        if (*m == '.' || *m == ',' || *m == '@' || *m == '%' || *m == '=' || *m == '^' || *m == 'v' || *m == '!') {
            // ".": a tap (a key: the text's page, Return); ",": settle only;
            // "@n": list line n tapped; "%n": party row n; "=text;": typed + Enter;
            // "^" / "v": the cursor keys Up / Down, "!": Select
            if (*m == '.') play::tap(2, 2, C);
            else if (*m == '@' && m[1]) { ++m; play::tap(12, (play::list_row0 + (*m - '0')) * 8 + 2, C); }
            else if (*m == '%' && m[1]) { ++m; play::tap(17 * 8 + 2, (4 + (*m - '0')) * 8 + 2, C); }
            else if (*m == '=') { ++m; while (*m && *m != ';') play::input_key(*m++, C); play::input_key('\n', C); if (!*m) --m; }
            else if (*m == '^') play::nav(play::Nav::Up, C);
            else if (*m == 'v') play::nav(play::Nav::Down, C);
            else if (*m == '!') { int x = 0, y = 0; if (play::nav_point(&x, &y)) play::tap(x, y, C); }
            settle();
            { char t[16]; snprintf(t, sizeof t, "after_%s", *m == '.' ? "tap" : "wait"); shot(t); }
            static bool field_shown = false;
            if (getenv("FIELDMAP") && !field_shown && play::fg && play::screen == play::Screen::Fight) {
                // FIELDMAP=1: the whole field once at the fight's start (# a wall / obstacle,
                // . floor, digits / letters the fighters: party 0-5, monsters a-z)
                field_shown = true;
                const auto& b = play::fg->b;
                printf("  FIELD (view %d,%d)\n", b.vx, b.vy);
                for (int y = 0; y < combat::kH; ++y) {
                    printf("  %2d ", y);
                    for (int x = 0; x < combat::kW; ++x) {
                        const int w = b.who[y][x];
                        const uint8_t* g = combat::tile(b, *b.tables, x, y);
                        char c = !b.ground[y][x] ? ' ' : (!g || g[0] == 0xFF) ? '#' : '.';
                        if (w) c = w - 1 < b.party_size ? static_cast<char>('0' + w - 1) : static_cast<char>('a' + (w - 1 - b.party_size) % 26);
                        putchar(c);
                    }
                    printf("\n");
                }
                for (int i = 0; i < b.n; ++i) printf("  at %d,%d fighter %d facing %d\n", b.f[i].x, b.f[i].y, i, b.f[i].facing);
            }
            char l1[48], l2[48]; play::describe(l1, l2, 48);
            printf("   now %d,%d %s | %s | %s | sel %d%s\n", play::pos_x(), play::pos_y(), geo::dir_name(play::dir()), l1, l2, play::pt ? play::pt->selected : -1, tp_text());
            if (getenv("GROUNDLOG") && play::ground) printf("   ground %d items\n", play::ground->n);   // (GROUNDLOG=1: the item list after each token)
            continue;
        }
        play::Act a = play::Act::Forward;
        switch (*m) {
        case 'F': a = play::Act::Forward; break;
        case 'L': a = play::Act::TurnLeft; break;
        case 'R': a = play::Act::TurnRight; break;
        case 'B': a = play::Act::TurnAround; break;
        case 'A': a = play::Act::Area; break;
        case 'K': a = play::Act::Look; break;
        case '<': a = play::Act::StepLeft; break;        // (side-steps; Pool's wilderness: west / east)
        case '>': a = play::Act::StepRight; break;
        }
        printf("   open N%d E%d S%d W%d\n", geo::passage(play::d->map, play::pos_x(), play::pos_y(), 0), geo::passage(play::d->map, play::pos_x(), play::pos_y(), 2), geo::passage(play::d->map, play::pos_x(), play::pos_y(), 4), geo::passage(play::d->map, play::pos_x(), play::pos_y(), 6));
        const bool ok = play::act(a, C);
        printf("%c -> %s at %d,%d %s  then=%d waiting=%d\n", *m, ok ? "ok" : "refused", play::pos_x(), play::pos_y(),
               geo::dir_name(play::dir()), (int)play::then, (int)play::waiting);
        if (getenv("WALKTICKS")) {
            // WALKTICKS: ticks (20 ms each) while the step finishes quietly (the map can stay up)
            int k = 0;
            const bool pend = play::walk_pending();
            while (play::walk_pending() && k < 500) { g_now += 20; play::tick(g_now, C); music_watch(); ++k; }
            printf("   pending %d after the step\n", (int)pend);
            printf("   walking %d after %d ticks (then %d waiting %d screen %d)\n", (int)play::walking(), k, (int)play::then,
                   (int)play::waiting, (int)play::screen);
            printf("   wait kind %d menu [%s%s] page_prompt %d\n", (int)play::vm->wait(), play::menu.prompt, play::menu.s, (int)play::page_prompt);
        }
        if (play::then == play::Then::Door) {
            // DOOR=letters: the "Locked." menu's choices to tap in turn (B, P, K, E); else a key (Exit)
            printf("  LOCKED [%s%s]\n", play::menu.prompt, play::menu.s);
            const char* dk = getenv("DOOR");
            static int dn = 0;
            const char k = dk && dk[dn] ? dk[dn++] : 0;
            int hit = -1;
            for (int i = 0; k && i < play::menu.count; ++i) if (text::key(play::menu, i) == k) hit = i;
            if (hit >= 0) { play::tap(text::word_col(play::menu, hit) * 8 + 2, text::kMenuRow * 8 + 2, C); printf("  door %c -> at %d,%d\n", k, play::pos_x(), play::pos_y()); }
            else if (!getenv("MANUAL")) play::act(play::Act::Forward, C);     // (MANUAL: the menu waits)
        }
        settle();
        if (play::screen == play::Screen::Fight && getenv("FIGHTALL")) {
            // FIGHTALL=1: a fight met on the way is fought (Quick for all), its
            // treasure left (Exit, No), and the moves go on
            run_fight();
            for (int g = 0; g < 4 && play::screen != play::Screen::Game; ++g) {
                for (char want : {'E', 'N'})
                    for (int i = 0; i < play::menu.count; ++i)
                        if (text::key(play::menu, i) == want) {
                            int cx, cy;
                            text::item_cell(play::menu, i, &cx, &cy);
                            play::tap(cx * 8 + 2, cy * 8 + 2, C);
                            break;
                        }
                settle();
            }
            printf("  after the fight on the way: screen %d menu [%s%s] wait %d waiting %d menu_on %d text [%s]\n", (int)play::screen, play::menu.prompt, play::menu.s, (int)play::vm->wait(), (int)play::waiting, (int)play::menu_on, play::vm->wait() == ecl::Wait::Print ? play::vm->text() : "");
            settle();
            shot("fightall");
            printf("  settled: wait %d waiting %d state %d list_wait %d page_prompt %d note %u then %d\n", (int)play::vm->wait(), (int)play::waiting, (int)play::w.state, (int)play::list_wait, (int)play::page_prompt, (unsigned)play::note_until, (int)play::then);
            // (the text after it read: a tap a page)
            for (int g = 0; g < 8 && play::waiting && play::vm->wait() == ecl::Wait::Print && play::screen == play::Screen::Game; ++g) {
                play::tap(2, 2, C);
                settle();
            }
            for (int i = 0; i < play::pt->count; ++i) {
                const party::Character& m = play::pt->m[i];
                char nm[20]; m.name(nm, 20);
                printf("   %-15s AC %d HP %d/%d effects", nm, m.ac(), m.hp(), m.hp_max());
            for (int k = 0; k < m.n_items; ++k) printf(" [t%d r%d +%d]", m.items[k][0x2E], m.items[k][0x34], (int8_t)m.items[k][0x35]);
            printf(" dex %d/%d ac0x19A %d", m.stat(3), m.stat_now(3), m.rec[0x19A]);
                for (int k = 0; k < m.n_affects; ++k) printf(" %02X", m.affects[k][0]);
                printf("\n");
            }
        }
        { char t[16]; snprintf(t, sizeof t, "after_%c", *m); shot(t); }
#ifdef CYD_TEST_HOOKS
        // DIEDROP=1: dice told before a move and not rolled by it are dropped
        // (a step that runs a square's own script rolls no wandering die)
        if (getenv("DIEDROP") && !g_die_once.empty()) {
            printf("  (%d told dice dropped)\n", (int)g_die_once.size());
            g_die_once.clear();
        }
#endif
        char l1[48], l2[48]; play::describe(l1, l2, 48);
        printf("   now %d,%d %s | %s | %s | sel %d%s\n", play::pos_x(), play::pos_y(), geo::dir_name(play::dir()), l1, l2, play::pt ? play::pt->selected : -1, tp_text());
        if (getenv("GROUNDLOG") && play::ground) printf("   ground %d items\n", play::ground->n);
        if (play::q_overland())      // (the Dark Queen's overland: its square, the whole map's, the picture)
            printf("   overland %d,%d (map %d,%d) picture %d clock %d %d %d %d %d\n", play::vm->get(0x25), play::vm->get(0x26),
                   play::vm->get(0x111), play::vm->get(0x112), play::vm->get(0x3E), play::vm->get(0x4BC6),
                   play::vm->get(0x4BC7), play::vm->get(0x4BC8), play::vm->get(0x4BC9), play::vm->get(0x4BCA));
    }
    if (play::screen == play::Screen::Fight && getenv("FIGHT")) run_fight();
    if (getenv("TEXIT")) {
        // TEXIT: the treasure's Exit after the fight, then a snapshot (the screen it goes back to)
        for (char want : {'E', 'N'}) {
            for (int i = 0; i < play::menu.count; ++i)
                if (text::key(play::menu, i) == want) {
                    int cx, cy;
                    text::item_cell(play::menu, i, &cx, &cy);
                    play::tap(cx * 8 + 2, cy * 8 + 2, C);
                    break;
                }
            settle();
        }
        printf("  after the treasure: screen %d menu [%s%s]\n", (int)play::screen, play::menu.prompt, play::menu.s);
        shot("after_treasure");
    }
    // AFTERSHOP: SHOPRUN's steps once the moves are done (a shop or temple walked into)
    if (getenv("AFTERSHOP")) shop_run(getenv("AFTERSHOP"));
    // SCREENMEM=a,b,...: each screen opened where the run stands (heapprof
    // linked): the heap at its highest while it opens and the biggest block
    // it asked for, then the heap once it's left (Back until the game's
    // screen). trainer, train (WHO given the next level's experience),
    // modify, change, knight (each from the Trainer's party menu), create,
    // magic, rest, alter, icon, merchant, healer
    if (getenv("SCREENMEM") && heapprof_window) {
        char list[256];
        snprintf(list, sizeof list, "%s", getenv("SCREENMEM"));
        const int who = getenv("WHO") ? atoi(getenv("WHO")) : 0;
        for (char* nm = strtok(list, ","); nm; nm = strtok(nullptr, ",")) {
            size_t now0, hi, big;
            heapprof_window(&now0, &hi, &big);
            heapprof_window_begin();
            const std::string n = nm;
            const bool via_trainer = n == "trainer" || n == "train" || n == "modify" || n == "change" || n == "knight";
            bool ok = true;
            // (SMFORCE=1: where the start stopped - a script's wait or a town's
            // menu - taken as the exploring screen, as TRAINFORCE)
            auto force = [&]() {
                if (!getenv("SMFORCE") || play::cheats_ready()) return;
                play::waiting = false;
                play::then = play::Then::Idle;
                play::screen = play::Screen::Game;
                play::camping = false;
            };
            if (via_trainer || n == "merchant" || n == "healer" || n == "create" || n == "qmodify") force();
            if (via_trainer) ok = play::cheat_open(3, C);
            if (ok && play::pt && play::pt->count) play::pt->selected = who < play::pt->count ? who : 0;
            if (!ok) ;
            else if (n == "train") {
                party::Character& ch = play::pt->m[play::pt->selected];
                if (!play::trainer) play::load_rules(play::trainer);
                uint32_t need = 0;
                for (int k = 0; play::trainer && k < classes::kClasses; ++k)
                    if (ch.level(k) > 0) {
                        const uint32_t e = (uint32_t)play::trainer->tables.exp_needed(k, ch.level(k), &ch);
                        if (e > need && e < 0x7FFFFFF) need = e;
                    }
                if (ch.exp() < need) for (int b = 0; b < 4; ++b) ch.rec[0x127 + b] = (uint8_t)(need >> (8 * b));
                play::train_character(C);
            } else if (n == "modify") play::start_modify(C);
            else if (n == "change") play::start_change(C);
            else if (n == "knight") play::start_knight(C);
            else if (n == "create" || n == "qmodify") {
                // (qmodify: the Dark Queen's creation, then its Modify - two rule blocks at once)
                if (play::screen != play::Screen::PartyMenu) ok = play::cheat_open(3, C);
                if (ok) play::start_create(C);
                if (ok && n == "qmodify") play::start_modify_new(C);
            }
            else if (n == "magic" || n == "rest" || n == "alter" || n == "icon") {
                play::open_camp(C);
                if (n == "magic") play::open_magic(C);
                else if (n == "rest") play::open_rest(C, false);
                else if (n == "alter") play::open_alter(C);
                else play::start_icon(C, play::Screen::Alter);
            } else if (n == "loadmagic") ok = play::load_magic();     // (the magic tables kept, as after a cast)
            else if (n == "merchant") ok = play::cheat_open(1, C);
            else if (n == "healer") ok = play::cheat_open(0, C);
            for (int t = 0; t < 40; ++t) { g_now += 50; play::tick(g_now, C); music_watch(); }
            size_t now1, hi1, big1;
            heapprof_window(&now1, &hi1, &big1);
            printf("  screenmem %-8s %s: before %6.1f KB, highest %6.1f KB, biggest block %5.1f KB, open %6.1f KB; screen %d [%s%s]%s\n",
                   nm, ok ? "open" : "NOT READY", now0 / 1024.0, hi1 / 1024.0, big1 / 1024.0, now1 / 1024.0,
                   (int)play::screen, play::menu.prompt, play::menu.s, play::note_until ? " (a note)" : "");
            for (int k = 0; k < 8 && play::screen != play::Screen::Game; ++k) {
                if (play::screen == play::Screen::PartyMenu && play::cheat != play::Cheat::None) play::cheat_end(C);
                else play::back(C);
                for (int t = 0; t < 20; ++t) { g_now += 50; play::tick(g_now, C); music_watch(); }
            }
            size_t now2;
            heapprof_window(&now2, &hi, &big);
            printf("  screenmem %-8s left: %6.1f KB, screen %d\n", nm, now2 / 1024.0, (int)play::screen);
        }
    }
    if (getenv("ITEMNAMES") && play::names)     // ITEMNAMES=1: each member's items by name
        for (int i = 0; i < play::pt->count; ++i) {
            char nm[32];
            play::pt->m[i].name(nm, sizeof nm);
            printf("  member %d %s items:", i, nm);
            for (int k = 0; k < play::pt->m[i].n_items; ++k) {
                char in[64];
                play::names->name(items::Item{play::pt->m[i].items[k]}, in, sizeof in);
                printf(" [%s]", in);
            }
            printf("\n");
        }
    if (getenv("PARTYDUMP"))            // PARTYDUMP=1: each member's memorized spells (record 0x1E on)
        for (int i = 0; i < play::pt->count; ++i) {
            char nm[32];
            play::pt->m[i].name(nm, sizeof nm);
            printf("  member %d %s mem:", i, nm);
            for (int k = 0; k < 84; ++k) if (play::pt->m[i].rec[magic::kListAt + k]) printf(" %02X@%d", play::pt->m[i].rec[magic::kListAt + k], k);
            printf("\n");
        }
    if (getenv("ITEMDUMP") && play::d) {    // (the rule facts' highest hit dice a class, Constitution's rebuild)
        printf("  max_hd");
        for (int k = 0; k < 8; ++k) printf(" %d", play::d->facts.max_hd[k]);
        printf("\n");
    }
    if (getenv("ITEMDUMP") && play::names)   // ITEMDUMP=1: each member's AC, HP, coins and items (* = readied)
        for (int i = 0; i < play::pt->count; ++i) {
            const party::Character& ch = play::pt->m[i];
            char nm[32];
            ch.name(nm, sizeof nm);
            printf("  member %d %s AC %d HP %d/%d THAC0 %d exp %u enc %d coins", i, nm, ch.ac(), ch.hp(), ch.hp_max(), ch.thac0(), (unsigned)ch.exp(), ch.encumbrance());
            for (int c = 0; c < 7; ++c) printf(" %d", ch.money(c));
            printf(" stats");
            for (int k = 0; k < 6; ++k) printf(" %d/%d", ch.stat(k), ch.stat_now(k));
            printf(" fx");
            for (int k = 0; k < ch.n_affects; ++k) printf(" %02X", ch.affects[k][0]);
            printf("\n");
            for (int k = 0; k < ch.n_items; ++k) {
                char in[48];
                play::names->name(items::Item{ch.items[k]}, in, sizeof in);
                const items::Item it{ch.items[k]};
                if (atoi(getenv("ITEMDUMP")) > 1)     // ITEMDUMP=2: the name's three words too
                    printf("    %c %s   [type %d: 3 '%s' 2 '%s' 1 '%s' hidden %d plus %d]\n", ch.items[k][0x34] ? '*' : ' ', in, it.type(),
                           play::names->word(it.word(3)), play::names->word(it.word(2)), play::names->word(it.word(1)), it.hidden(),
                           (int)ch.items[k][0x32]);
                else
                    printf("    %c %s\n", ch.items[k][0x34] ? '*' : ' ', in);
            }
        }
    if (getenv("RECSET"))               // RECSET=m:off=v,...: party member m's record bytes (hex) before SAVESLOT
        for (const char* q = getenv("RECSET"); q && *q;) {
            unsigned m, off, v;
            if (sscanf(q, "%u:%x=%x", &m, &off, &v) == 3 && m < (unsigned)play::pt->count) play::pt->m[m].rec[off] = (uint8_t)v;
            q = strchr(q, ',');
            if (q) ++q;
        }
    if (getenv("SAVESLOT")) {
        // Encamp, Save to that slot
        auto tap_word = [](char k) { for (int i = 0; i < play::menu.count; ++i) if (text::key(play::menu, i) == k) { int cx, cy; text::item_cell(play::menu, i, &cx, &cy); play::tap(cx * 8 + 2, cy * 8 + 2, C); return true; } return false; };
        tap_word('E');
        shot("camp");
        tap_word('S');
        printf("  save menu [%s%s]\n", play::menu.prompt, play::menu.s);
        tap_word(getenv("SAVESLOT")[0]);
        shot("saved");
        tap_word('E');
        printf("  saved at %d,%d %s script %d\n", play::pos_x(), play::pos_y(), geo::dir_name(play::dir()), play::vm->get(0x4BF2));
    }
    if (getenv("MOVEMODE")) {
        // MOVEMODE: the exploring menu's Move tapped (Secret / Darkness / Gateway's move mode)
        for (int i = 0; i < play::menu.count; ++i)
            if (text::key(play::menu, i) == 'M') {
                int cx, cy;
                text::item_cell(play::menu, i, &cx, &cy);
                play::tap(cx * 8 + 2, cy * 8 + 2, C);
                break;
            }
        printf("  move mode %d menu [%s%s]\n", (int)play::moving, play::menu.prompt, play::menu.s);
        shot("moving");
    }
    if (getenv("COINLOG") && play::pt) {
        // COINLOG=1: each member's coins (copper ... jewellery), the carried weight, the counter's
        for (int i = 0; i < play::pt->count; ++i) {
            const party::Character& ch = play::pt->m[i];
            char nm[20];
            ch.name(nm, sizeof nm);
            printf("  coins %-16s %d %d %d %d %d gems %d jewels %d weight %d\n", nm, ch.money(0), ch.money(1),
                   ch.money(2), ch.money(3), ch.money(4), ch.money(5), ch.money(6), ch.encumbrance());
        }
        if (play::ground)
            printf("  counter %d %d %d %d %d\n", play::ground->money[0], play::ground->money[1], play::ground->money[2],
                   play::ground->money[3], play::ground->money[4]);
    }
    if (getenv("MAKENPC") && play::pt) {
        // MAKENPC=k: party member k made an NPC (control byte 0x80 on, morale
        // 50) - with SAVENOW a test save with an NPC (the Quick tab's
        // pictures: tools/devkit/qemu_shots.sh); scratch only
        const int k = atoi(getenv("MAKENPC"));
        if (k >= 0 && k < play::pt->count) play::pt->m[k].rec[0xF7] = static_cast<uint8_t>(0x80 | 50);
        printf("  member %d made an NPC\n", k);
    }
    if (getenv("OVPATH") && play::pool_overland() && play::ov_load()) {
        // OVPATH=[a:]x,y: the shortest walk on PoolRad's overland (overland::
        // step - healed or not as now - and the scripts' edges and seams,
        // poolrad_overland_facts.md 7.1) from where the party is to x,y of
        // wilderness a (0-2 = areas 25-27; this one when not given), as moves
        // (F north, B south, < west, > east); OVAVOID=a:x,y;a:x,y... squares
        // not to cross (other places on the way)
        int ta = play::ov_area(), tx = 0, ty = 0;
        const char* o = getenv("OVPATH");
        if (strchr(o, ':')) sscanf(o, "%d:%d,%d", &ta, &tx, &ty);
        else sscanf(o, "%d,%d", &tx, &ty);
        const overland::Facts& of = *play::d->prof->overland;
        const bool healed = play::vm->get(of.healed) != 0;
        auto key = [](int a, int x, int y) { return (a * 16 + (x & 15)) * 64 + (y & 63); };
        static int from[3 * 16 * 64];
        static bool avoid[3 * 16 * 64];
        for (int& v : from) v = -1;
        for (bool& v : avoid) v = false;
        for (const char* q = getenv("OVAVOID"); q && *q;) {
            int a, x, y;
            if (sscanf(q, "%d:%d,%d", &a, &x, &y) == 3) avoid[key(a, x, y)] = true;
            q = strchr(q, ';');
            if (q) ++q;
        }
        const int sa = play::ov_area(), sx = play::vm->get(0x4BC3) & 0xFF, sy = play::vm->get(0x4BC4) & 0xFF;
        struct S { int a, x, y; };
        std::vector<S> q{{sa, sx, sy}};
        from[key(sa, sx, sy)] = 1 << 30;
        const char mv[4] = {'F', '>', 'B', '<'};
        const int goal = key(ta, tx, ty);
        for (size_t k = 0; k < q.size() && from[goal] < 0; ++k)
            for (int dir = 0; dir < 4; ++dir) {
                int a = q[k].a, x = q[k].x, y = q[k].y;
                if (dir == 0 && y <= 2) continue;
                if (dir == 3 && x <= 2) { if (a == 0) continue; --a; x = 14; }
                else if (dir == 1 && x >= 15) { if (a == 2) continue; ++a; x = 3; }
                else if (overland::step(*play::d->ov, of, a, &x, &y, dir * 2, healed) != overland::Step::Moved) continue;
                const int kk = key(a, x, y);
                if (from[kk] >= 0 || (avoid[kk] && kk != goal)) continue;
                from[kk] = k * 4 + dir;
                q.push_back({a, x, y});
            }
        std::string path;
        for (int kk = goal; from[kk] >= 0 && from[kk] != 1 << 30;) {
            path.insert(path.begin(), mv[from[kk] % 4]);
            const S& p = q[from[kk] / 4];
            kk = key(p.a, p.x, p.y);
        }
        printf("  OVPATH %d:%d,%d -> %d:%d,%d: %s\n", sa, sx, sy, ta, tx, ty, from[goal] < 0 ? "no way" : path.c_str());
    }
    if (getenv("SECRETCHECK") && play::d && play::d->map.loaded) {
        // SECRETCHECK=1: the secret doors' dry runs leave the game as it was - the game state's bytes, every
        // member's record and the party's selection compared before / after (play::map_secret, all sides)
        ecl::GameState* before = ecl::new_game_state(play::d->gs.code_cap);
        std::vector<uint8_t> recs;
        for (int i = 0; i < play::pt->count; ++i) recs.insert(recs.end(), play::pt->m[i].rec, play::pt->m[i].rec + party::kRecordSize);
        const size_t gsz = offsetof(ecl::GameState, code) + play::d->gs.code_cap;
        memcpy(before, &play::d->gs, gsz);
        const int sel = play::pt->selected;
        int n = 0;
        for (int y = 0; y < geo::kSize; ++y)
            for (int x = 0; x < geo::kSize; ++x)
                for (int dd = 0; dd < 8; dd += 2) n += play::map_secret(x, y, dd);
        std::vector<uint8_t> recs2;
        for (int i = 0; i < play::pt->count; ++i) recs2.insert(recs2.end(), play::pt->m[i].rec, play::pt->m[i].rec + party::kRecordSize);
        const bool same = !memcmp(before, &play::d->gs, gsz) && recs == recs2 && sel == play::pt->selected;
        printf("  SECRETCHECK %d secret doors, state %s\n", n, same ? "unchanged" : "CHANGED");
        if (!same)
            for (size_t i = 0; i < gsz; ++i)
                if (reinterpret_cast<uint8_t*>(before)[i] != reinterpret_cast<uint8_t*>(&play::d->gs)[i]) {
                    printf("  SECRETCHECK first changed byte at gs+%zu\n", i);
                    break;
                }
        ecl::free_game_state(before);
    }
    if (getenv("MAPASCII")) {
        // MAPASCII=1: the Companion's map as play::map() gives it (walls: | and -, places: P, the party: @
        // facing ^ > v <) - PoolRad's wilderness its travel map (2026-11-22)
        const geo::Map* m = play::map();
        if (!m) printf("  MAPASCII: no map\n");
        else {
            {
                // (the secret doors the Companion map marks: play::map_secret)
                const uint16_t plain = geo::plain_walls(*m);
                printf("  MAPASCII secret doors:");
                for (int y = 0; y < geo::kSize; ++y)
                    for (int x = 0; x < geo::kSize; ++x)
                        for (int dd = 0; dd < 8; dd += 2)
                            if (geo::door(*m, x, y, dd) == 1 && (plain >> geo::wall(*m, x, y, dd) & 1) && play::map_secret(x, y, dd))
                                printf(" %d,%d%c", x, y, "NESW"[dd / 2]);
                printf("\n");
            }
            printf("  MAPASCII at %d,%d dir %d (game %d,%d) map %p\n", play::pos_x(), play::pos_y(), play::dir(), play::vm ? play::vm->get(0x4BC3) & 0xFF : -1, play::vm ? play::vm->get(0x4BC4) & 0xFF : -1, (const void*)m);
            for (int y = 0; y < geo::kSize; ++y) {
                std::string top = "  ", mid = "  ";
                for (int x = 0; x < geo::kSize; ++x) {
                    top += "+";
                    top += geo::wall(*m, x, y, 0) || (y > 0 && geo::wall(*m, x, y - 1, 4)) ? "--" : "  ";
                    mid += geo::wall(*m, x, y, 6) || (x > 0 && geo::wall(*m, x - 1, y, 2)) ? "|" : " ";
                    const bool party = x == play::pos_x() && y == play::pos_y();
                    const char* f[4] = {"@^", "@>", "@v", "@<"};
                    mid += party ? f[(play::dir() / 2) & 3] : play::map_place(x, y) ? "P " : "  ";
                }
                mid += geo::wall(*m, 15, y, 2) ? "|" : " ";
                printf("%s+\n%s\n", top.c_str(), mid.c_str());
            }
            std::string bot = "  ";
            for (int x = 0; x < geo::kSize; ++x) bot += geo::wall(*m, x, 15, 4) ? "+--" : "+  ";
            printf("%s+\n", bot.c_str());
        }
    }
    if (getenv("MAPREACH") && play::d->map.loaded) {
        // MAPREACH=1: every square the party can walk to from where it stands (MAPPATH's rules - one-way sides
        // count; MAPLOCKED / MAPSECRET as there), with each square's event number (flags & 0x7F) when not 0
        const geo::Map& mp = play::d->map;
        // (the map's own size - the Dark Queen's 28 x 28; until 2026-11-27 16 x 16)
        const int W = mp.w > 0 ? mp.w : 16, H = mp.h > 0 ? mp.h : 16;
        std::vector<char> seen(W * H, 0);
        std::vector<int> q{play::d->gs.y * W + play::d->gs.x};
        seen[q[0]] = true;
        for (size_t k = 0; k < q.size(); ++k)
            for (int dir = 0; dir < 8; dir += 2) {
                int x = q[k] % W, y = q[k] / W;
                const int ox = x, oy = y;
                const int pg = geo::passage(mp, x, y, dir);
                if ((pg != 1 && !(pg == 2 && getenv("MAPLOCKED")) && !(pg >= 3 && getenv("MAPSECRET"))) || !geo::step(mp, x, y, dir)) continue;
                // (MAPWRAP=1: a step off an edge comes in at the other - the Red Tower's floors; the scripts decide)
                if ((abs(x - ox) + abs(y - oy) != 1 && !getenv("MAPWRAP")) || seen[y * W + x]) continue;
                seen[y * W + x] = true;
                q.push_back(y * W + x);
            }
        printf("  MAPREACH %zu squares:", q.size());
        for (int kk : q)
            if (geo::flags(mp, kk % W, kk / W) & 0x7F) printf(" %d,%d=%X", kk % W, kk / W, geo::flags(mp, kk % W, kk / W) & 0x7F);
        // (the reached squares whose outer side on the map's edge is open - where a script's step off the
        // edge may lead on: Champions' catacombs, as "x,y:dir")
        printf("\n  MAPREACH edges:");
        for (int kk : q)
            for (int dir = 0; dir < 8; dir += 2) {
                const int x = kk % W, y = kk / W;
                const bool edge = (dir == 0 && y == 0) || (dir == 2 && x == W - 1) || (dir == 4 && y == H - 1) || (dir == 6 && x == 0);
                if (edge && geo::passage(mp, x, y, dir) == 1) printf(" %d,%d:%c", x, y, "N?E?S?W"[dir]);
            }
        printf("\n  not reached:");
        for (int kk = 0; kk < W * H; ++kk)
            if (!seen[kk]) printf(" %d,%d=%X", kk % W, kk / W, geo::flags(mp, kk % W, kk / W) & 0x7F);
        printf("\n");
    }
    if (getenv("MAPPATH") && play::d->map.loaded) {
        // MAPPATH=x,y: the shortest walk in the 3D map from where the party
        // stands to x,y (open sides only - geo::passage 1), as moves (F a
        // step, L / R a turn, B turning round); MAPAVOID=x,y;x,y... squares
        // not to cross (other events on the way)
        int tx = 0, ty = 0;
        sscanf(getenv("MAPPATH"), "%d,%d", &tx, &ty);
        const geo::Map& mp = play::d->map;
        // (the map's own size: the Dark Queen's reach 28 x 28 - until 2026-11-26 16 x 16, its walks found "no way")
        const int W = mp.w > 0 ? mp.w : 16, H = mp.h > 0 ? mp.h : 16;
        std::vector<int> from3(W * H, -1);
        std::vector<char> avoid3(W * H, 0);
        auto sq = [&](int x, int y) { return ((y % H + H) % H) * W + ((x % W + W) % W); };
        for (const char* q = getenv("MAPAVOID"); q && *q;) {
            int x, y;
            if (sscanf(q, "%d,%d", &x, &y) == 2) avoid3[sq(x, y)] = 1;
            q = strchr(q, ';');
            if (q) ++q;
        }
        // MAPLINK=x,y,d>x2,y2,d2;...: a script's stairs - a step from x,y facing d answered Yes puts the party
        // at x2,y2 facing d2 (the Temple of Tyr's basements share one map: 0,8 S > 8,9 E; the walk had
        // found "no way" and the play-through ran the event by hand where it stood - a wrong battlefield)
        // (a trailing n: no question - a script's door that moves the party by itself, the Dark Queen's
        // Naulidis strips joined so: 15,18,4>8,19,4n)
        struct Link { int x, y, d, x2, y2, d2; bool ask; };
        std::vector<Link> links;
        for (const char* q = getenv("MAPLINK"); q && *q;) {
            Link l;
            int used = 0;
            if (sscanf(q, "%d,%d,%d>%d,%d,%d%n", &l.x, &l.y, &l.d, &l.x2, &l.y2, &l.d2, &used) == 6) {
                l.ask = q[used] != 'n';
                links.push_back(l);
            }
            q = strchr(q, ';');
            if (q) ++q;
        }
        std::vector<int> link3(W * H, -1);     // the link taken into a square (-1: an ordinary step)
        const int sx = play::d->gs.x, sy = play::d->gs.y;
        std::vector<int> q{sq(sx, sy)};
        from3[sq(sx, sy)] = 1 << 30;
        const int goal = sq(tx, ty);
        for (size_t k = 0; k < q.size() && from3[goal] < 0; ++k) {
            for (size_t li = 0; li < links.size(); ++li) {
                const Link& l = links[li];
                const int kk = sq(l.x2, l.y2);
                if (q[k] != sq(l.x, l.y) || from3[kk] >= 0) continue;
                from3[kk] = static_cast<int>(k) * 8 + l.d;
                link3[kk] = static_cast<int>(li);
                q.push_back(kk);
            }
            for (int dir = 0; dir < 8; dir += 2) {
                int x = q[k] % W, y = q[k] / W;
                const int ox = x, oy = y;
                // (MAPLOCKED=1: locked doors passable too - the party bashes / picks them)
                const int pg = geo::passage(mp, x, y, dir);
                if ((pg != 1 && !(pg == 2 && getenv("MAPLOCKED")) && !(pg >= 3 && getenv("MAPSECRET"))) || !geo::step(mp, x, y, dir)) continue;   // (MAPSECRET=1: the other passages too - secret doors)
                if (abs(x - ox) + abs(y - oy) != 1 && !getenv("MAPWRAP")) continue;   // (no wrapping unless MAPWRAP=1: the edges are the scripts')
                const int kk = sq(x, y);
                if (from3[kk] >= 0 || (avoid3[kk] && kk != goal)) continue;
                from3[kk] = static_cast<int>(k) * 8 + dir;
                q.push_back(kk);
            }
        }
        std::vector<int> dirs, via;
        for (int kk = goal; from3[kk] >= 0 && from3[kk] != 1 << 30;) {
            dirs.insert(dirs.begin(), from3[kk] % 8);
            via.insert(via.begin(), link3[kk]);
            kk = q[from3[kk] / 8];
        }
        std::string path;
        int face = play::d->gs.dir;
        for (size_t i = 0; i < dirs.size(); ++i) {
            const int dir = dirs[i];
            const int t = ((dir - face) / 2 + 4) % 4;
            path += t == 1 ? "R" : t == 2 ? "B" : t == 3 ? "L" : "";
            path += 'F';
            face = dir;
            if (via[i] >= 0) { if (links[via[i]].ask) path += "/Y"; face = links[via[i]].d2; }   // (the stairs' question answered)
        }
        printf("  MAPPATH %d,%d -> %d,%d: %s\n", sx, sy, tx, ty, from3[goal] < 0 ? "no way" : path.c_str());
    }
    // PEEKEND=addr,addr: the words after the moves
    for (const char* q = getenv("PEEKEND"); q && *q;) {
        const unsigned a = (unsigned)strtol(q, nullptr, 16);
        printf("  PEEKEND %04X = %04X\n", a, play::vm->get((uint16_t)a));
        q = strchr(q, ',');
        if (q) ++q;
    }
    if (getenv("DEVTEST")) {
        // DEVTEST=dir: Developer Mode's round - on (the game saved in dir), DEVJUMP=area,script,x,y,dir, a save tried
        // (the fence refuses it), then put back: the party where it started
        const int x0 = play::pos_x(), y0 = play::pos_y(), a0 = play::d->gs.game_area, s0 = play::d->gs.script;
        printf("  dev: ready %d begin %d (at %d,%d area %d script %d)\n", play::dev_ready(),
               play::dev_begin(getenv("DEVTEST")), x0, y0, a0, s0);
        play::DevMap dm[512];
        const int nm = play::dev_maps(dm, 512);
        printf("  dev: %d maps:", nm);
        for (int i = 0; i < nm && i < 400; ++i) printf(" %d/%d>%d:%d", dm[i].area, dm[i].script, dm[i].geo_file, dm[i].geo_block);
        printf("\n");
        if (getenv("DEVJUMP")) {
            int a, sc, x, y, dd;
            sscanf(getenv("DEVJUMP"), "%d,%d,%d,%d,%d", &a, &sc, &x, &y, &dd);
            printf("  dev: jump %d\n", play::dev_jump(a, sc, x, y, dd));
            settle(0, 3000);
            char mf[16];
            const int mb = play::map_source(mf, sizeof mf);
            printf("  dev: now %d,%d dir %d area %d script %d map %s #%d\n", play::pos_x(), play::pos_y(), play::d->gs.dir,
                   play::d->gs.game_area, play::d->gs.script, mf, mb);
            play::DevPortal dp[96];
            printf("  dev: %d portals\n", play::dev_portals(dp, 96));
        }
        printf("  dev: save B while on: %s\n", play::save_game('B') ? "SAVED (wrong)" : "refused");
        const char* why = nullptr;
        const bool r = play::dev_restore(getenv("DEVTEST"), C, &why);
        settle(0, 3000);
        play::dev_end();
        printf("  dev: restore %d (%s): at %d,%d area %d script %d - %s\n", r, why ? why : "", play::pos_x(), play::pos_y(),
               play::d->gs.game_area, play::d->gs.script,
               play::pos_x() == x0 && play::pos_y() == y0 && play::d->gs.game_area == a0 && play::d->gs.script == s0 ? "as before" : "DIFFERENT");
    }
    if (getenv("SAVENOW")) {
        // SAVENOW=slot: saved as it stands, without the camp (a save for the original to load)
        const bool ok = play::save_game(getenv("SAVENOW")[0]);
        printf("  saved now (%c): %s, area %d at %d,%d script %d\n", getenv("SAVENOW")[0], ok ? "ok" : "failed",
               play::d->gs.game_area, play::pos_x(), play::pos_y(), play::vm->get(0x4BF2));
    }
    if (getenv("PEEKEND")) for (const char* q = getenv("PEEKEND"); q && *q;) {      // PEEKEND=addr,...: after the moves
        const unsigned a = (unsigned)strtol(q, nullptr, 16);
        printf("  PEEKEND %04X = %04X (selected %d)\n", a, play::vm->get((uint16_t)a), play::pt ? play::pt->selected : -1);
        q = strchr(q, ',');
        if (q) ++q;
    }
    // ENDWAIT=ms: the game left waiting that long before the last snapshot (10 ms ticks: Gateway's VGA water)
    for (int k = 0; getenv("ENDWAIT") && k < atoi(getenv("ENDWAIT")) / 10; ++k) { g_now += 10; play::tick(g_now, C); music_watch(); }
    shot("end");
    save_wav();
    play::close();
}
