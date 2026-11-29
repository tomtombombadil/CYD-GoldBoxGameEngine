// Behaviour checks: Gateway to the Savage Frontier (included by sweep.cpp
// with -DBEHAVE_GATEWAY; run with GAME=8 on Gateway's folder). Create New
// Character - every race, class, alignment and sex with the dice all
// highest and all lowest - against the oracle: the experience a new
// character starts with (3,000 shared evenly by its classes, GAME.OVR
// 0x2650E +0xF63), its platinum, the levels that experience buys (the
// program's class records), the race's classes and the class's
// alignments (the program's tables, read by a scratch script into
// $ORACLE_DIR/oracle_gateway.txt) - never against the engine's own code.
// ONLY= create, menus
#include "behave_oracle.inc"

namespace bgate {

using namespace play;
Making* m = nullptr;
const char* P = "gateway";

// A class code's classes (bit k: class k - Curse's codes 0-16)
const int kBits[17] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x05, 0x25, 0x11, 0x21, 0x41, 0x24, 0x44, 0x64, 0x60};

const std::vector<int>* row(const char* key, int a) { return b_row(key, a); }
int val(const char* key)
{
    const auto& r = b_rows(key);
    return r.empty() || r[0].empty() ? 0 : r[0][0];
}

// The level experience buys in class k (the oracle's need for levels 2-12)
int level_for(int k, int32_t xp)
{
    const auto* r = row("xp", k);
    int lv = 1;
    // (the row: class, then levels 0 and 1's place, then levels 2-12's need)
    for (int L = 2; r && L <= 12 && L + 1 < static_cast<int>(r->size()); ++L)
        if ((*r)[L + 1] > 0 && xp >= (*r)[L + 1]) lv = L;
    return lv;
}

void creation()
{
    static party::Character c;
    int ncase = 0, nbad = 0;
    const int start = val("start_xp"), plat = val("platinum");
    if (!start || b_rows("raceclasses").empty()) {
        expect(P, "the oracle's creation rows", false);
        return;
    }
    for (const auto& rc : b_rows("raceclasses")) {
        const int race = rc[0];
        for (size_t ci = 1; ci < rc.size(); ++ci) {
            const int cls = rc[ci];
            const auto* al = row("classalign", cls);
            for (size_t ai = 1; al && ai < al->size(); ++ai)
                for (int sex = 0; sex < 2; ++sex)
                    for (int high = 0; high < 2; ++high) {
                        if (high) dice_high();
                        else dice_low();
                        create::begin(c, m->tables, m->facts, m->dice, race, sex, cls, (*al)[ai]);
                        create::roll(c, m->tables, m->facts, m->dice);
                        dice_usual();
                        ++ncase;
                        std::string why;
                        const int bits = kBits[cls];
                        int held = 0;
                        for (int k = 0; k < 8; ++k) held += (bits >> k) & 1;
                        const int32_t xp = start / held;
                        if (static_cast<int32_t>(c.exp()) != xp) why += " xp " + std::to_string(c.exp());
                        if (c.money(4) != plat) why += " platinum " + std::to_string(c.money(4));
                        for (int k = 0; k < 8; ++k) {
                            const int want = (bits >> k) & 1 ? level_for(k, xp) : 0;
                            if (c.level(k) != want)
                                why += " class" + std::to_string(k) + " level " + std::to_string(c.level(k)) + "/" +
                                       std::to_string(want);
                        }
                        if (c.hp_max() < 1) why += " no hit points";
                        if (c.alignment() != (*al)[ai]) why += " alignment";
                        // Modify (GAME.OVR 0x290B7): a new character may be modified
                        // (experience 0 / 3000 / 1000 / 1500, not dual-classed)
                        if (!create::can_modify(c, false, false, false, true)) why += " can't be modified";
                        if (!why.empty()) {
                            if (nbad < 12) {
                                char w[160];
                                snprintf(w, sizeof w, "race %d class %d align %d sex %d %s:%s", race, cls, (*al)[ai],
                                         sex, high ? "high" : "low", why.c_str());
                                expect(P, w, false);
                            }
                            ++nbad;
                        }
                    }
        }
    }
    char w[96];
    snprintf(w, sizeof w, "creation: %d characters as the original makes them", ncase);
    expect(P, w, nbad == 0, nbad ? (std::to_string(nbad) + " wrong").c_str() : "");
}

// ---- The shop's, temple's and treasure's menus: the words they offer for
// each state of the counter and the party (the oracle's keys and what each
// word needs - the original's overlays)
std::string keys_of(const text::Menu& mn)
{
    std::string k;
    for (int i = 0; i < mn.count; ++i) k += text::key(mn, i);
    return k;
}

void menus()
{
    if (!pt->count) {
        expect(P, "menus: a party", false);
        return;
    }
    static uint8_t keep_money[party::kMaxParty][14];
    for (int i = 0; i < pt->count; ++i) memcpy(keep_money[i], pt->m[i].rec + 0xFB, 14);
    const int keep_items = pt->sel()->n_items;
    int ncase = 0, nbad = 0;
    for (const char* kind : {"shop", "temple", "treasure"}) {
        const std::string key = std::string(kind) + "word";
        for (int items = 0; items < 2; ++items)
            for (int coins = 0; coins < 2; ++coins)
                for (int ground_items = 0; ground_items < 2; ++ground_items)
                    for (int party_coins = 0; party_coins < 2; ++party_coins) {
                        for (int i = 0; i < pt->count; ++i) memset(pt->m[i].rec + 0xFB, 0, 14);
                        if (party_coins) pt->m[0].rec[0xFB + 3 * 2] = 1;
                        pt->sel()->n_items = items ? 1 : 0;
                        ground->clear();
                        if (coins) ground->money[3] = 5;
                        if (ground_items) ground->n = 1;
                        std::string want;
                        for (const auto& r : b_rows(key.c_str())) {
                            const int need = r[1];
                            const bool on = need == 0 || (need == 1 && items) || (need == 2 && coins) ||
                                            (need == 3 && party_coins) || (need == 4 && (coins || ground_items));
                            if (on) want += static_cast<char>(r[0]);
                        }
                        if (!strcmp(kind, "treasure")) {
                            temple = false;
                            open_treasure(C);
                        } else {
                            treasure_off();
                            temple = !strcmp(kind, "temple");
                            screen = Screen::Shop;
                            shop_menu(C);
                        }
                        const std::string got = keys_of(menu);
                        ++ncase;
                        if (got != want) {
                            if (nbad < 8) {
                                char w[160];
                                snprintf(w, sizeof w, "%s items %d coins %d ground items %d party coins %d: %s / %s",
                                         kind, items, coins, ground_items, party_coins, got.c_str(), want.c_str());
                                expect(P, w, false);
                            }
                            ++nbad;
                        }
                    }
    }
    treasure_off();
    temple = false;
    ground->clear();
    pt->sel()->n_items = keep_items;
    for (int i = 0; i < pt->count; ++i) memcpy(pt->m[i].rec + 0xFB, keep_money[i], 14);
    screen = Screen::PartyMenu;
    char w[96];
    snprintf(w, sizeof w, "menus: %d shop / temple / treasure states as the original offers them", ncase);
    expect(P, w, nbad == 0, nbad ? (std::to_string(nbad) + " wrong").c_str() : "");
}

// ---- The party list's names: magenta (13) for one who may train - its
// routine (GAME.OVR overlay 0x3EB10): classes 0-6 below the class's last
// level (DS 0x1498) and not stopped by its own race limits (by the Strength
// in use), with the experience the next level needs; the colour read off
// the drawn list
bool list_limited(int race, int k, int lvl, int str)
{
    const auto& caps = b_rows("level_cap");
    if (!caps.empty() && lvl >= caps[0][k]) return true;
    for (const auto& r : b_rows("list_limit"))
        // (a limit holds AT OR PAST it - the engine's rule since v0.211.13, SPEC 11; the original's
        // own test is the level alone, so a character past its limit was magenta there)
        if (r[0] == race && r[1] == k && r[2] <= lvl &&
            (r[3] == 0 || (r[3] == 1 && str == 17) || (r[3] == 2 && str < 17) || (r[3] == 3 && str < 18)))
            return true;
    return false;
}

void list_colour()
{
    if (!pt->count) {
        expect(P, "list colour: a party", false);
        return;
    }
    static party::Character keep;
    keep = pt->m[0];
    party::Character& ch = pt->m[0];
    int ncase = 0, nbad = 0;
    for (int race : {1, 2, 3, 4, 5, 7})
        for (int k : {0, 2, 4, 5, 6})
            for (int str : {16, 17, 18})
                for (int lvl = 1; lvl <= 9; ++lvl)
                    for (int enough = 0; enough < 2; ++enough) {
                        ch = keep;
                        ch.rec[0x74] = static_cast<uint8_t>(race);
                        ch.rec[0x75] = static_cast<uint8_t>(k);
                        for (int j = 0; j < 8; ++j) ch.rec[0x109 + j] = 0;
                        ch.rec[0x109 + k] = static_cast<uint8_t>(lvl);
                        ch.rec[0x10] = ch.rec[0x11] = static_cast<uint8_t>(str);
                        ch.rec[0x196] = 1;
                        ch.rec[0x197] = 0;
                        const auto* xr = row("xp", k);
                        const int32_t need = xr && lvl + 2 < static_cast<int>(xr->size()) ? (*xr)[lvl + 2] : -1;
                        const uint32_t xp = enough ? (need > 0 ? static_cast<uint32_t>(need) : 3000000u)
                                                   : (need > 1 ? static_cast<uint32_t>(need - 1) : 0u);
                        for (int i = 0; i < 4; ++i) ch.rec[0x127 + i] = static_cast<uint8_t>(xp >> (8 * i));
                        const bool want = enough && need > 0 && !list_limited(race, k, lvl, str);
                        pt->selected = pt->count > 1 ? 1 : 0;
                        C.fill(0, 0, 320, 200, 0);
                        draw_party(C, 1, true);
                        // (the name's colour: the first lit pixel of its row)
                        int colour = -1;
                        for (int y = 4 * 8; y < 5 * 8 && colour < 0; ++y)
                            for (int x = 8; x < 8 * 16 && colour < 0; ++x)
                                if (C.get(x, y)) colour = C.get(x, y);
                        ++ncase;
                        if ((colour == 13) != want) {
                            if (nbad < 8) {
                                char w[160];
                                snprintf(w, sizeof w, "list colour: race %d class %d level %d Str %d xp %u: colour %d, the original's %d",
                                         race, k, lvl, str, xp, colour, want ? 13 : 11);
                                expect(P, w, false);
                            }
                            ++nbad;
                        }
                    }
    pt->m[0] = keep;
    char w[96];
    snprintf(w, sizeof w, "list colour: %d characters magenta only when they may train (the original's own limits)", ncase);
    expect(P, w, nbad == 0, nbad ? (std::to_string(nbad) + " wrong").c_str() : "");
}

bool open_game()
{
    play::close();
    const size_t sl = game_dir.rfind('/');
    pc::card_root() = game_dir.substr(0, sl);
    static std::string folder;
    folder = game_dir.substr(sl + 1);
    if (play::open(folder.c_str(), games::Game::GatewayToTheSavageFrontier, C, nullptr)) return false;
    for (int guard = 0; (play::screen == play::Screen::Title || play::screen == play::Screen::Movie) && guard < 40; ++guard) {
        if (play::screen == play::Screen::Movie) {          // (Darkness's intro: a tap, held until its keys count)
            play::tap(2, 2, C);
            for (int t = 0; t < 120000 && play::screen == play::Screen::Movie; t += 50) { g_now += 50; play::tick(g_now, C); }
            continue;
        }
        if (play::title_run && play::title_run->prompt) {
            tap_word('P');
            continue;
        }
        play::tap(2, 2, C);
    }
    return play::screen == play::Screen::PartyMenu;
}

} // namespace bgate

namespace bgate {
// Ready on a scroll (GAME.OVR 0x2F1C1: its type's slot 11-13 through 0x3B275 -
// the routine leaves at once): the scroll stays as it was, nothing said
void ready_scroll()
{
    if (!play::pt->count) return (void)expect(P, "ready: a party", false);
    int type = -1;
    for (int t = 1; t < 128 && type < 0; ++t)
        if (play::names->type(t).slot >= 11 && play::names->type(t).slot <= 13) type = t;
    if (type < 0) return (void)expect(P, "ready: a scroll type", false);
    party::Character& ch = play::pt->m[0];
    play::pt->selected = 0;
    const int keep_n = ch.n_items;
    if (ch.n_items >= party::kMaxItems) ch.n_items = party::kMaxItems - 1;
    const int i = ch.n_items++;
    memset(ch.items[i], 0, sizeof ch.items[i]);
    ch.items[i][0x2E] = static_cast<uint8_t>(type);
    ch.items[i][0x39] = 1;
    const uint8_t keep_cls = ch.rec[0x12B];
    ch.rec[0x12B] = 0xFF;                                   // (every class: only the scroll rule can stop it)
    play::note_until = 0;
    play::ready_item(i, C);
    const bool readied = ch.items[i][0x34] != 0, said = play::note_until != 0;
    ch.n_items = keep_n;
    ch.rec[0x12B] = keep_cls;
    expect(P, "Ready on a scroll: nothing happens - not readied, nothing said (GAME.OVR 0x2F1C1)", !readied && !said,
           "readied %d, a note %d", readied, said);
}
} // namespace bgate

namespace bgate {
// Fix (GAME.OVR 0x2158D): "Nothing to fix" with nothing to do; a spell still
// to be memorized alone makes it rest (15 minutes a level - 0x2119F; Curse's
// Fix only heals); a cleric's Cure Light Wounds time (4 hours + 15 minutes a
// slot) scaled by lost / 27 (0x212DE); one who knows Cure Disease cures the
// diseased after the rest (0x20EF8 -> 0x37D71); the rest run through
// (Sanctuary: nothing breaks in)
void run_rest()
{
    for (int k = 0; k < 20000 && play::rest.running && play::screen == play::Screen::Rest; ++k) {
        g_now += 1000;
        play::rest_tick(g_now, C);
    }
}
void fix()
{
    if (!play::pt->count || !play::load_magic()) return (void)expect(P, "fix: a party and the magic tables", false);
    party::Party& p = *play::pt;
    static party::Party keep;
    keep = p;
    const auto& mf = play::d->prof->magic.facts;
    auto heal_all = [&]() {
        for (int i = 0; i < p.count; ++i) {
            party::Character& c = p.m[i];
            c.rec[0x195] = party::Okay;
            c.rec[0x1A4] = c.rec[0x78];
            for (int k = 0; k <= 0x50; ++k) c.rec[0x1E + k] = 0;
            c.n_affects = 0;
            for (int k = 0; k < 8; ++k) c.rec[0x109 + k] = 0;
            c.rec[0x79 + 39 - 1] = 0;
        }
    };
    const play::Cheat keep_cheat = play::cheat;
    play::cheat = play::Cheat::Sanctuary;
    // (1) nothing to do
    heal_all();
    play::note_until = 0;
    play::screen = play::Screen::Camp;
    play::fix_party(C);
    expect(P, "Fix with nothing to do: \"Nothing to fix\" and no rest (GAME.OVR 0x215DC)",
           play::note_until != 0 && play::screen != play::Screen::Rest, "note %d, screen %d", play::note_until != 0, (int)play::screen);
    // (2) a 3rd level spell still to be memorized, no one hurt: a rest of 45 minutes
    heal_all();
    int s3 = 0;
    for (int s = 1; s < play::mrules->tables.lay.spell_count && !s3; ++s)
        if (play::mrules->tables.spell_level(s) == 3) s3 = s;
    p.m[0].rec[0x1E] = static_cast<uint8_t>(s3 | 0x80);
    play::screen = play::Screen::Camp;
    play::fix_party(C);
    const int left2 = play::rest.left;
    expect(P, "Fix with only a 3rd level spell to memorize: a rest of 45 minutes (0x2119F)",
           play::screen == play::Screen::Rest && left2 == 45, "screen %d, minutes %d", (int)play::screen, left2);
    run_rest();
    // (3) a 1st level cleric: Cure Light Wounds slots s, the party 9 points down: (240 + 15 s) x 9 / 27
    heal_all();
    party::Character& cl = p.m[0];
    cl.rec[0x109 + classes::Cleric] = 1;
    const int slots = classes::slots(cl, classes::Cleric, 1);
    party::Character& hurt = p.m[p.count > 1 ? 1 : 0];
    hurt.rec[0x1A4] = static_cast<uint8_t>(hurt.rec[0x78] > 9 ? hurt.rec[0x78] - 9 : 1);
    const int lost = hurt.rec[0x78] - hurt.rec[0x1A4];
    play::screen = play::Screen::Camp;
    play::fix_party(C);
    const int want3 = slots ? (240 + 15 * slots) * lost / 27 : 1440;
    expect(P, "Fix: a cleric's Cure Light Wounds time scaled by lost / 27 (0x212DE)",
           play::screen == play::Screen::Rest && play::rest.left == want3, "slots %d, lost %d: minutes %d, want %d", slots, lost,
           play::rest.left, want3);
    run_rest();
    // (4) a diseased one and one who knows Cure Disease: cured after the rest
    heal_all();
    p.m[0].rec[0x79 + 39 - 1] = 1;
    party::Character& sick = p.m[p.count > 1 ? 1 : 0];
    spells::add_affect(sick, mf.disease[0], 0, 0, false);
    play::screen = play::Screen::Camp;
    play::fix_party(C);
    const int left4 = play::rest.left;
    run_rest();
    bool still = false;
    for (int a = 0; a < sick.n_affects; ++a)
        if (sick.affects[a][0] == mf.disease[0]) still = true;
    expect(P, "Fix: one who knows Cure Disease cures the diseased after a 45-minute rest (0x21018, 0x20EF8)", left4 == 45 && !still,
           "minutes %d, still ill %d", left4, still);
    p = keep;
    play::cheat = keep_cheat;
    play::screen = play::Screen::Camp;
}
} // namespace bgate

static void behave_gateway()
{
    using namespace bgate;
    if (!b_oracle_load("gateway")) {
        expect(P, "oracle file", false, "no oracle_gateway.txt");
        return;
    }
    if (!open_game()) {
        expect(P, "the game opened", false);
        return;
    }
    if (!play::load_rules(bgate::m)) {
        expect(P, "rule tables", false);
        return;
    }
    const char* only = getenv("ONLY");
    auto want = [&](const char* s) { return !only || strstr(only, s); };
    if (want("create")) creation();
    if (want("menus")) {
        // (a party: the folder's save A - the run's copy has the test saves)
        play::find_saves();
        if (!play::load_game('A')) expect(P, "menus: save A loaded", false);
        else menus();
    }
    if (want("fix")) {
        play::find_saves();
        if (!play::pt->count && !play::load_game('A')) expect(P, "fix: save A loaded", false);
        else bgate::fix();
    }
    if (want("ready")) {
        play::find_saves();
        if (!play::pt->count && !play::load_game('A')) expect(P, "ready: save A loaded", false);
        else bgate::ready_scroll();
    }
    if (want("list")) {
        play::find_saves();
        if (!play::pt->count && !play::load_game('A')) expect(P, "list colour: save A loaded", false);
        else list_colour();
    }
}
