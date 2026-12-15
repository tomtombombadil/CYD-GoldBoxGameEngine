// Game sweeps (Claude's side, Linux): the Play Test driven through every
// spell, monster, item, class and script of the player's own game files,
// to find crashes (build with -fsanitize=address,undefined), hangs and
// wrong results. Nothing from the games is stored: reports go to stdout.
// Build from the repo root:
//   g++ -std=c++17 -O1 -g -fsanitize=address,undefined -Itools/host -Isrc
//       -o sweep tools/playsim/sweep.cpp src/engine/*.cpp tools/host/*.cpp
// (the game code on the PC's platform layer, tools/host)
// Run: sweep <game folder> <mode> [args]; modes:
//   spells           every fight spell cast by a party member at 8AC2's fight (save A)
//   campspells       every camp spell cast while exploring
//   monsters [a]     every monster of MON<a>CHA (all areas without a) fought at 8AC2
//   items <file>     every item record in <file> (63-byte records, made by the
//                    sweep's helper from the player's ITEM / MON*ITM files):
//                    readied, put away (the record must come back the same), used
//   classes          every race / class / alignment made, trained to the top
//   events [a]       every ECL block of area a (all without): its first run, then a
//                    step from every square in every direction, menus answered at random
//   saveload         save, load, save again: the files and the state must match
//   testchars        ITEMTEST1, 2 ... carrying every magic item of the game (its
//                    ITEM*/MON*ITM files, random treasure's rows, EXTRA= more
//                    records), each with a class that may use it, written to the
//                    save folder for Tom to add and try (LIST=1: the items only)
//   monkey [seed [n]] n random taps, keys, moves and cursor keys anywhere, checking
//                    the party's invariants and screens that can't be left
//                    (MAREA / MBLOCK: start in that script block)
//   navcheck [seed [n]] the monkey, with the board's cursor keys / Select / tap
//                    highlight checked on every menu and list (nav_check.inc)
//   campfuzz [seed [n]] n random camp actions (rest, magic, items, Fix, Alter ...)
//                    with the party checker and the camp's rules (camp_fuzz.inc)
// Env: GAME=n (games::Game: 1 Pool of Radiance), BLOCK (events: one block), FIGHTLOG / PAGELOG / TURNLOG / STLOG (a fight's
// progress), AIMLOG, ENTRIES, ONLY. Each run saves over the slots: give each
// its own copy of the game folder.
#include "engine/hlib.h"
#include <malloc.h>
#include "game/play.cpp"
#include "game/music_make.cpp"
#include "host.h"
#include "engine/rules.h"
#include <cstdarg>
#include <sys/stat.h>
#include <algorithm>
#include <random>
#include <string>
#include <vector>
#include <functional>

void audio_play(AudioFill fill, void* ctx)
{
    uint8_t b[512];
    for (int k = 0; k < 50 && fill(b, 512, ctx); ++k) {}
}
void audio_stop() {}
bool audio_running() { return false; }
static bool g_held = false;             // (a fight's hold on the sound output: counted, nothing else)
void audio_hold(bool on, AudioFill, void*) { g_held = on; }
bool audio_held() { return g_held; }
void audio_prepare() {}
uint32_t g_now = 1000;
static std::vector<uint8_t> px(getenv("CANVAS8") ? 320 * 200 : 320 * 200 / 2);   // (exactly the canvas: ASan sees an overrun)
static pic::Canvas C{px.data(), 320, 200, static_cast<uint8_t>(getenv("CANVAS8") ? 8 : 4)};
static std::mt19937 rnd(12345);
static int pick(int n) { return n > 0 ? static_cast<int>(rnd() % static_cast<unsigned>(n)) : 0; }
static std::string game_dir;
static int problems = 0;

static void problem(const char* what)
{
    ++problems;
    printf("!! PROBLEM: %s\n", what);
}

#include <map>
#include <set>
#ifdef CYD_TEST_HOOKS
#include "fight_check.inc"
#endif

// (a menu on two rows - Darkness's, Gateway's fights - the word's own row: text::item_cell)
static bool tap_word(char k)
{
    for (int i = 0; i < play::menu.count; ++i)
        if (text::key(play::menu, i) == k) {
            int col = 0, row = text::kMenuRow;
            text::item_cell(play::menu, i, &col, &row);
            play::tap(col * 8 + 2, row * 8 + 2, C);
            return true;
        }
    return false;
}

static void tap_item(int i)
{
    if (i < 0 || i >= play::menu.count) i = 0;
    int col = 0, row = text::kMenuRow;
    if (play::menu.count) text::item_cell(play::menu, i, &col, &row);
    play::tap(col * 8 + 2, row * 8 + 2, C);
}

#include "party_check.inc"

static int pm_line(char k)
{
    for (int i = 0; i < play::pm_lines; ++i)
        if (play::pm_key(play::pm_item[i]) == k) return i;
    return -1;
}

// What the fight's turn-taker does: `on_menu` decides (default Quick)
static int (*on_menu)() = nullptr;

// Drives the game until the player is free to move (true), the game is
// over (false), or it seems stuck (false, reported)
static const char* stuck_why = "";
static bool god = false;          // (events: the party can't fall - the scripts are what's tested)
// EVMAP=1 (events): a line for what each square's script shows - its menu's
// words, a fight, another screen - and each block's map with its walls: the
// cluebook a play test walks by (the PortMaster port's tools/newgame_test.py;
// Tom, 2026-11-16: "You already KNOW where the encounters / fights / inns /
// shops / trainers are. Use that information"). Made from the player's files:
// its output stays in scratch.
static std::set<std::string> evmap_seen;
static int evmap_from[3] = { 0, 0, 0 };
static void evmap(const char* kind, const char* a = "", const char* b = "")
{
    using namespace play;
    if (!getenv("EVMAP") || !d) return;
    char t[260];
    // (the square and facing the step was taken FROM - a walk goes there, turns
    // that way and steps: where the party stands when a script speaks is often
    // not where it was met)
    snprintf(t, sizeof t, "  @ %d,%d,%d %s [%s%s]", evmap_from[0], evmap_from[1], evmap_from[2], kind, a, b);
    for (char* q = t; *q; ++q) if (*q == '\n' || *q == '\r') *q = ' ';
    if (evmap_seen.insert(t).second) printf("%s\n", t);
}

static bool pump(int max_iter = 400000)
{
    using namespace play;
    int same = 0;
    int last_sig = -1;
    for (int it = 0; it < max_iter; ++it) {
        g_now += 20;
        play::tick(g_now, C);
        {
            char jk;
            int jn;
            if (play::journal_request(&jk, &jn) && getenv("JOURNALLOG"))
                printf("  JOURNAL %c %d (area %d block %d)\n", jk, jn, d ? d->gs.game_area : -1, d ? d->gs.script : -1);
            if (getenv("JOURNALLOG") && vm && vm->wait() == ecl::Wait::Print) {
                static std::string last;
                const std::string t = vm->text();
                if (t != last && (t.find("JOURNAL") != std::string::npos || t.find("TALE") != std::string::npos))
                    printf("  TEXT: %s\n", t.c_str());
                last = t;
            }
        }
        if (!d) return false;
#ifdef CYD_TEST_HOOKS
        fc::tick();
#endif
        if (getenv("FIGHTLOG") && fg && it % 10000 == 0) {
            const combat::Fighter& cf = fg->b.f[fg->cur < 0 ? 0 : fg->cur];
            printf("  [it %d round %d cur %d (%s team %d hp %d at %d,%d) st %d n %d]\n", it, fg->b.round, fg->cur,
                   (const char*)cf.rec.whole(), cf.team(), cf.hp(), cf.x, cf.y, (int)fg->st, fg->b.n);
        }
        const int st_from = getenv("STLOG") && getenv("STLOG")[0] == 'r' ? atoi(getenv("STLOG") + 1) : 20;   // (STLOG=r0: rounds 0-1)
        if (getenv("STLOG") && fg && fg->b.round >= st_from && fg->b.round <= st_from + 1) {
            static int lc = -9, ls = -9, lp = -9;
            if (fg->cur != lc || (int)fg->st != ls || fg->pages != lp) {
                lc = fg->cur;
                ls = (int)fg->st;
                lp = fg->pages;
                const combat::Fighter& f = fg->b.f[fg->cur < 0 ? 0 : fg->cur];
                printf("   st: cur %d st %d pages %d at %d atk %d/%d moves %d delay %d menu [%s%s]\n", fg->cur, ls, fg->pages, fg->at,
                       f.attacks[0], f.attacks[1], f.moves, f.delay, menu.prompt, menu.s);
            }
        }
        if (getenv("TURNLOG") && fg && fg->b.round == 20) {
            static int last_cur = -2;
            if (fg->cur != last_cur && fg->cur >= 0) {
                last_cur = fg->cur;
                const combat::Fighter& f = fg->b.f[fg->cur];
                printf("   turn %d %s team %d st %d up %d status %d at %d,%d moves %d atk %d/%d quick %d guard %d target %d delay %d naff %d:",
                       fg->cur, (const char*)f.rec.whole(), f.team(), (int)fg->st, (int)f.up(), f.status(), f.x, f.y, f.moves,
                       f.attacks[0], f.attacks[1], (int)f.quick, (int)f.guarding, f.target, f.delay, f.n_aff ? *f.n_aff : -1);
                for (int k = 0; f.n_aff && k < *f.n_aff; ++k) printf(" %02X", f.aff[k][0]);
                printf("\n");
                static bool listed = false;
                if (!listed) {
                    listed = true;
                    for (int k = 0; k < fg->b.n; ++k) {
                        const combat::Fighter& o = fg->b.f[k];
                        printf("     #%d team %d at %d,%d size %d up %d hp %d gone %d\n", k, o.team(), o.x, o.y, o.size, (int)o.up(), o.hp(), (int)o.gone);
                    }
                }
                {
                    combat::Battle copy = fg->b;
                    create::Dice dd = rng;
                    const combat::Plan pl = combat::think(copy, fg->t, fg->cur, dd);
                    printf("     plan act %d target %d dir %d missile %d\n", (int)pl.act, pl.target, pl.dir, (int)pl.missile);
                }
            }
        }
        if (getenv("PAGELOG")) {
            static int last_at = -1, last_n = -1;
            static bool was = false;
            const bool in_pages = fg && fg->st == FSt::Pages;
            if (in_pages && (!was || fg->at != last_at || fg->pages != last_n)) {
                last_at = fg->at;
                last_n = fg->pages;
                if (fg->at < fg->pages) {
                    printf("   r%d:", fg->b.round);
                    for (int l = 0; l < fg->page[fg->at].lines; ++l) printf(" %s /", play::page_line(fg->page[fg->at], l));
                    printf("\n");
                }
            }
            was = in_pages;
        }
        if (god && pt)
            for (int i = 0; i < pt->count; ++i) {
                party::Character& m = pt->m[i];
                // (not one fighting for the other side - charmed: the fight
                // ends only when they fall)
                if (m.health() == party::Okay && m.hp() < m.hp_max() && !m.rec[0x197]) m.rec[0x1A4] = m.rec[0x78];
            }
        if (input_mode != Input::None) {
            const char* t = input_mode == Input::Number ? "1" : "A";
            for (const char* q = t; *q; ++q) play::input_key(*q, C);
            play::input_key('\n', C);
            continue;
        }
        const int sig = static_cast<int>(screen) * 1000 + (fg ? static_cast<int>(fg->st) * 10 : 0) + (waiting ? 1 : 0);
        if (sig == last_sig) ++same;
        else same = 0;
        last_sig = sig;
        if (same > 60000) {
            char t[160];
            snprintf(t, sizeof t, "stuck: screen %d fight st %d waiting %d wait %d then %d menu [%s%s]", (int)screen,
                     fg ? (int)fg->st : -1, (int)waiting, vm ? (int)vm->wait() : -1, (int)then, menu.prompt, menu.s);
            stuck_why = "stuck";
            problem(t);
            printf("  (page_prompt %d writer %d note %u text [%s] bigpic %d pic_shown %d)\n", (int)page_prompt, (int)w.state,
                   (unsigned)note_until, vm && vm->wait() == ecl::Wait::Print ? vm->text() : "", bigpic, (int)pic_shown);
            return false;
        }
        if (it % 50) continue;          // (time passes between the answers)
        switch (screen) {
        case Screen::Game:
            if (note_until && note_held) {
                play::tap(2, 2, C);
                continue;
            }
            if (then == Then::Door) {
                play::back(C);
                continue;
            }
            if (!waiting) {
                if (then == Then::Idle && !note_until) return true;
                continue;
            }
            switch (vm->wait()) {
            case ecl::Wait::Print:
                if (getenv("EVMAP")) { char tx[90]; snprintf(tx, sizeof tx, "%.84s", vm->text()); evmap("TEXT", tx); }
                if (page_prompt) play::tap(10, 10, C);
                break;
            case ecl::Wait::Menu:
                evmap("MENU", menu.prompt, menu.s);
                if (anim_block >= 0 || true) tap_item(vm->items() > 1 ? pick(vm->items()) : 0);
                break;
            case ecl::Wait::ListMenu:
                evmap("LIST", menu.prompt, menu.s);
                if (list_wait) play::tap(12, (list_row0 + pick(vm->items())) * 8 + 2, C);
                else if (page_prompt) play::tap(10, 10, C);
                break;
            case ecl::Wait::Who:
                play::tap(17 * 8 + 2, (4 + pick(pt->count)) * 8 + 2, C);
                tap_word('S');
                break;
            case ecl::Wait::Key: play::tap(10, 10, C); break;
            default: break;
            }
            break;
        case Screen::Fight:
            if (!fg) break;
            evmap("FIGHT");
            switch (fg->st) {
            case FSt::Menu: {
                const int r = on_menu ? on_menu() : 0;
                if (r == 0 && !tap_word('Q') && tap_word('D')) tap_word('A');     // (Champions: Done's Auto)
                break;
            }
            case FSt::Aim: {
                // Target, Next and Target again; Exit only after many tries
                // (one creature picked again and again would never end it)
                static int tries = 0;
                if (same == 0) tries = 0;
                ++tries;
                if (getenv("AIMLOG") && tries < 8) {
                    const combat::Fighter& af = fg->b.f[fg->cur];
                    const int ct = fg->manual ? -1 : fg->cand[fg->ci];
                    int sq = -1;
                    if (ct >= 0) combat::range(fg->b, fg->t, fg->cur, ct, false, &sq);
                    printf("  [aim %d: %s%s cand %d (%d of %d) sq %d at %d,%d -> %d,%d spell %02X]\n", tries, menu.prompt, menu.s, ct, fg->ci,
                           fg->n_cand, sq, af.x, af.y, ct >= 0 ? fg->b.f[ct].x : -1, ct >= 0 ? fg->b.f[ct].y : -1, fg->spell);
                }
                // (the aim opens on the fighter itself since v0.221.14 - the originals'; the
                // test's first pick the nearest other, as before)
                // (the test's first pick the nearest foe when there is one, the nearest other else)
                const bool shown = !fg->manual && fg->ci >= 0 && fg->ci < fg->n_cand;
                const bool on_self = shown && fg->cand[fg->ci] == fg->cur;
                const bool on_own = shown && fg->b.f[fg->cand[fg->ci]].team() == fg->b.f[fg->cur].team();
                bool foe_shown = false;
                for (int k = 0; k < fg->n_cand; ++k)
                    if (fg->b.f[fg->cand[k]].team() != fg->b.f[fg->cur].team()) foe_shown = true;
                static bool seeking = false;
                static long aim_key = -1;           // (a new aim: another fighter, spell or round)
                const long key = (long)fg->cur * 1000000L + (long)fg->spell * 1000L + fg->b.round;
                const bool fresh = key != aim_key;
                aim_key = key;
                if (tries == 1 || fresh) seeking = true;
                if (seeking && (!on_own || tries > fg->n_cand)) seeking = false;
                if (tries > 40) tap_word('E');
                else if (seeking && foe_shown) tap_word('N');
                else if ((tries == 1 || fresh) && on_self && fg->n_cand > 1) tap_word('N');
                else if (tries % 3 == 0 || !tap_word('T')) tap_word('N');
                break;
            }
            case FSt::AbortAsk: tap_word('Y'); break;
            case FSt::ContinueAsk: tap_word('N'); break;
            case FSt::FlameAsk: tap_word(pick(2) ? 'H' : 'C'); break;
            case FSt::AllyAsk:
            case FSt::FleeAsk: tap_word('N'); break;
            case FSt::DoneMenu: tap_word('E'); break;
            case FSt::NpcShare:
            case FSt::More:
            case FSt::Results:
            case FSt::Destroyed: play::tap(2, 2, C); break;
            default: break;
            }
            break;
        case Screen::Won: play::tap(100, 100, C); break;
        case Screen::Title: return false;      // (the party is gone: the title again)
        case Screen::PartyMenu:
            evmap("HALL");
            if (in_game_menu && pt->count) {
                { int px_, py_; play::pm_line_point(pm_line('B'), &px_, &py_); play::tap(px_, py_, C); };
                break;
            }
            return false;
        case Screen::Cast:
            if (cr.stage == CastRun::Whom) {
                play::tap((cr.on_camp ? 17 : 1) * 8 + 2, (4 + 1) * 8 + 2, C);     // member 1
                tap_word('S');
            }
            else if (cr.stage == CastRun::Flame) tap_word(pick(2) ? 'H' : 'C');
            else if (cr.stage == CastRun::FlameAbort) tap_word('N');
            break;
        case Screen::Rest:
            break;
        default:
            { char sn[12]; snprintf(sn, sizeof sn, "%d", (int)screen); evmap("SCREEN", sn, menu.s); }
            if (!play::back(C)) {
                char t[80];
                snprintf(t, sizeof t, "Esc does nothing on screen %d", (int)screen);
                problem(t);
                return false;
            }
            break;
        }
    }
    {
        char t[200];
        snprintf(t, sizeof t, "pump: out of time (screen %d fight st %d round %d party %d waiting %d wait %d then %d menu [%s%s])",
                 (int)screen, fg ? (int)fg->st : -1, fg ? fg->b.round : -1, pt ? pt->count : -1, (int)waiting,
                 vm ? (int)vm->wait() : -1, (int)then, menu.prompt, menu.s);
        problem(t);
    }
    return false;
}

// The Play Test opened, the title passed, saved game `slot` loaded, BEGIN
static void (*boot_probe)() = nullptr;      // (navcheck: the party menu as it first shows)
static bool boot(char slot = 0)
{
    // (BOOTSLOT=x: the saved game booted when none is named - Death Knights'
    // save A starts a new game)
    if (!slot) slot = getenv("BOOTSLOT") ? getenv("BOOTSLOT")[0] : 'A';
    play::close();
    const std::string& host = game_dir;
    const size_t s = host.rfind('/');
    pc::card_root() = host.substr(0, s);
    static std::string folder;
    folder = host.substr(s + 1);
    // GAME=n: another game (games::Game's number: 1 Pool of Radiance)
    const games::Game game = getenv("GAME") ? (games::Game)atoi(getenv("GAME")) : games::Game::CurseOfTheAzureBonds;
    if (getenv("PREPARE") && getenv("CACHE"))       // PREPARE=1: the card scan's step for the game's files first (the editor's catalogue)
        play::prepare_game(folder.c_str(), game, getenv("CACHE"));
    // POOLCLASSES=1: Paladins and Rangers in Pool of Radiance (off by default)
    if (getenv("POOLCLASSES")) play::opts.pool_classes = true;
    const char* e = play::open(folder.c_str(), game, C, getenv("CACHE"));
    if (e) {
        printf("open: %s\n", e);
        return false;
    }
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
    if (boot_probe) boot_probe();
    { int px_, py_; play::pm_line_point(pm_line('L'), &px_, &py_); play::tap(px_, py_, C); };
    if (play::load_where) tap_item(0);          // (Darkness, Death Knights: "Load from where?" - the game's own)
    const char* p = strchr(play::pm_saves, slot);
    if (!p) return false;
    tap_item(static_cast<int>(p - play::pm_saves));
    if (!play::pt->count) return false;
    { int px_, py_; play::pm_line_point(pm_line('B'), &px_, &py_); play::tap(px_, py_, C); };
    return pump();
}

// The fight at 8AC2 (save A's inn): RUNAT as the playsim does
static bool start_fight(int area = 0, int mon = 0, int copies = 0)
{
    // A LOAD MONSTER in save A's script (Curse: 8AC2; Pool, GAME=1: 85F9, the
    // Slums' goblins; Secret, GAME=3: 848A, the fire knives; Darkness, GAME=4: 85BB, its 30-monster
    // fight with the menus answered 0; FIGHTAT=hex another)
    const int game = getenv("GAME") ? atoi(getenv("GAME")) : 0;
    const uint16_t a = getenv("FIGHTAT") ? static_cast<uint16_t>(strtol(getenv("FIGHTAT"), nullptr, 16))
                       : game == 1       ? 0x85F9
                       : game == 3       ? 0x848A
                       : game == 4       ? 0x85BB
                       : game == 8       ? 0x91B1          // (Gateway: save A's script, Yartar)
                       : game == 9      ? 0x9C1D          // (Treasures: save A's 11-monster fight)
                                         : 0x8AC2;
    if (mon) {
        if (area >= 0) play::d->gs.game_area = static_cast<uint8_t>(area);      // (-1: the area's own - the Dark Queen's one file)
        play::vm->set(a + 2, static_cast<uint16_t>(mon));
        if (copies) play::vm->set(a + 4, static_cast<uint16_t>(copies));
        play::vm->set(a + 6, static_cast<uint16_t>(mon));
    }
    play::then = play::Then::Idle;
    play::handle(play::vm->run(a));
    for (int k = 0; k < 400 && play::screen != play::Screen::Fight; ++k) {
        g_now += 20;
        play::tick(g_now, C);
        if (play::waiting && play::vm->wait() == ecl::Wait::Menu) tap_item(0);
        if (play::waiting && play::vm->wait() == ecl::Wait::Print && play::page_prompt) play::tap(10, 10, C);
    }
    return play::screen == play::Screen::Fight;
}

static void party_line(const char* tag)
{
    printf("  %s:", tag);
    for (int i = 0; play::pt && i < play::pt->count; ++i)
        printf(" %d/%d%s", play::pt->m[i].hp(), play::pt->m[i].hp_max(),
               play::pt->m[i].health() == party::Okay ? "" : play::pt->m[i].health() == party::Dead ? "x" : "*");
    printf("\n");
}

// ---- spells
static int sweep_spell = 0;
static bool spell_cast = false;
static int cast_spell_menu()
{
    using namespace play;
    combat::Fighter& f = fg->b.f[fg->cur];
    if (spell_cast || f.member < 0) return 0;
    if (!load_magic()) return 0;
    // A caster of the spell's kind: clerics' by a cleric, magic-users' by a
    // magic-user (the level counts); the items' and the druids' by anyone
    const int kind = mrules->tables.spell_class(sweep_spell);
    const party::Character& ch = pt->m[f.member];
    if ((kind == 0 && ch.level(classes::Cleric) == 0) || (kind == 2 && ch.level(classes::MagicUser) == 0)) return 0;
    // (Champions' / Death Knights' gods' specials, code 2: a cleric's)
    if (mrules->tables.lay.krynn && mrules->tables.spell_code(sweep_spell) == 2 && ch.level(classes::Cleric) == 0) return 0;
    spell_cast = true;
    { char nm[20]; ch.name(nm, sizeof nm); printf("  %s (cleric %d, power %d) casts %02X\n", nm, ch.level(classes::Cleric), combat::power_of(f, mrules->tables, sweep_spell), sweep_spell); }
    f.rec[magic::kListAt] = static_cast<uint8_t>(sweep_spell);
    fight_spell_chosen(sweep_spell, C);
    return 1;
}

static bool monkey_boot();
static void sweep_spells()
{
    for (int sp = 1; sp <= 0x7F; ++sp) {             // (Secret's go to 118)
        if (getenv("ONLY") && sp != static_cast<int>(strtol(getenv("ONLY"), nullptr, 16))) continue;
        bool known = false;
        // (MAREA / MBLOCK: into that block first, as the fuzzer - Champions' save A has no LOAD MONSTER of its own)
        if (!(getenv("MAREA") ? monkey_boot() : boot())) {
            problem("boot");
            return;
        }
        for (int i = 0; i < play::d->prof->fight.n_spells; ++i)
            if (play::d->prof->fight.spells[i].spell == sp) known = true;
        if (!known) continue;
        printf("== spell %02X\n", sp);
        if (!start_fight()) {
            problem("no fight");
            continue;
        }
        sweep_spell = sp;
        spell_cast = false;
        on_menu = cast_spell_menu;
        play::log_pages = true;
        pump();
        on_menu = nullptr;
        play::log_pages = false;
        if (!spell_cast) problem("never cast");
        party_line("after");
    }
}

// ---- camp spells
static void sweep_campspells()
{
    if (!boot()) return;
    const auto& m = play::d->prof->magic;
    for (int k = 0; k < m.n_camp; ++k) {
        const int sp = m.camp[k].spell;
        if (!boot()) return;
        using namespace play;
        if (!load_magic()) {
            problem("magic");
            return;
        }
        const spells::Entry e = spells::entry(mrules->tables, sp);
        printf("== camp spell %02X (targets %d)\n", sp, e.targets);
        // The caster: a magic-user for theirs (PHILIPPE), else a cleric (SHARA)
        const int who = mrules->tables.spell_class(sp) == 2 ? 5 : 4;
        pt->selected = who;
        pt->m[who].rec[magic::kListAt] = static_cast<uint8_t>(sp);
        // member 1 hurt, for the cures to find (and the one picked)
        pt->m[1].rec[0x1A4] = 3;
        cr = CastRun{};
        cr.caster = who;
        screen = Screen::SpellList;
        choose_spell(sp, C);
        pump();
        party_line("after");
        for (int i = 0; i < pt->count; ++i) {
            const party::Character& ch = pt->m[i];
            printf("   fx%d:", i);
            for (int a = 0; a < ch.n_affects; ++a) printf(" %02X/%d/%d", ch.affects[a][0], ch.affects[a][1] | ch.affects[a][2] << 8, ch.affects[a][3]);
            printf("\n");
        }
    }
}


// ---- the battle map's visibility (Tom, 2026-12-05: "Did you check any other combinations of spells / abilities
// affecting visibility / detection?"): a foe given each effect, the party member's own effects, play::panel_dot asked
static void sweep_visible()
{
    if (!boot() || !start_fight()) {
        problem("no fight");
        return;
    }
    using namespace play;
    combat::Battle& b = fg->b;
    const combat::Facts& fx = *b.fx;
    int foe = -1, mage = -1;
    for (int i = 0; i < b.n; ++i) {
        if (foe < 0 && b.f[i].team() != 0 && b.f[i].size && b.f[i].up()) foe = i;
        if (b.f[i].member >= 0 && b.f[i].size && b.f[i].up()) mage = i;
    }
    if (foe < 0 || mage < 0) {
        problem("no foe / member");
        return;
    }
    auto clear = [&](combat::Fighter& f, int t) {
        if (!t || !f.n_aff) return;
        for (int k = 0; k < *f.n_aff;)
            if (f.aff[k][0] == t) {
                for (int j = k; j + 1 < *f.n_aff; ++j) memcpy(f.aff[j], f.aff[j + 1], sizeof f.aff[j]);
                --*f.n_aff;
            } else {
                ++k;
            }
    };
    auto reset = [&]() {
        for (int i = 0; i < b.n; ++i) {
            clear(b.f[i], fx.invisible);
            clear(b.f[i], fx.mon.detect);
            clear(b.f[i], fx.faerie);
            clear(b.f[i], fx.blink);
            for (int h = 0; h < 4; ++h) clear(b.f[i], fx.held[h]);
            clear(b.f[i], fx.blinded);
        }
    };
    auto shown = [&]() {
        PanelDot d;
        return panel_dot(foe, d);
    };
    auto give = [&](int who, int t) {
        // (the effect's record as the engine keeps it: type, minutes (2 bytes), data)
        combat::Fighter& f = b.f[who];
        if (!t || !f.n_aff || *f.n_aff >= f.max_aff) return false;
        if (combat::Monster* m = f.rec.monster()) {     // (a monster's effects grow as they come - give_aff's way)
            if (!m->room_for_aff(*f.n_aff + 1)) return false;
            f.aff = m->aff;
        }
        uint8_t* a = f.aff[(*f.n_aff)++];
        memset(a, 0, party::kAffectSize);
        a[0] = static_cast<uint8_t>(t);
        a[1] = 10;
        a[3] = 1;
        return true;
    };
    printf("fx: invisible %02X detect %02X faerie %02X blink %02X blinded %02X held %02X animals_blind %02X\n", fx.invisible,
           fx.mon.detect, fx.faerie, fx.blink, fx.blinded, fx.held[0], fx.animals_blind);
    auto row = [&](const char* what, bool want) {
        const bool got = shown();
        printf("  %-58s %s%s\n", what, got ? "shown" : "hidden", got == want ? "" : "   <-- WRONG");
        if (got != want) problem("visible");
    };
    reset();
    row("a plain foe", true);
    give(foe, fx.invisible);
    row("the foe invisible", false);
    // every party member standing: does anyone see? give the detect to one
    give(mage, fx.mon.detect);
    row("invisible, a party member with Detect Invisibility", true);
    if (give(mage, fx.held[0])) row("invisible, that member held", false);
    clear(b.f[mage], fx.held[0]);
    if (give(mage, fx.blinded)) row("invisible, that member blinded", false);
    clear(b.f[mage], fx.blinded);
    row("invisible, that member well again", true);
    clear(b.f[mage], fx.mon.detect);
    if (give(foe, fx.faerie)) row("invisible, outlined by Faerie Fire", true);
    clear(b.f[foe], fx.faerie);
    clear(b.f[foe], fx.invisible);
    if (give(foe, fx.blink)) {
        b.f[foe].delay = 0;
        row("blinked away", false);
        give(mage, fx.mon.detect);
        row("blinked away, a member with Detect Invisibility", false);
        give(foe, fx.faerie);
        row("blinked away, outlined", false);
        b.f[foe].delay = 1;
        row("blink - back on its own turn (delay)", true);
    }
    reset();
    if (give(foe, fx.animals_blind)) row("Invisibility to Animals on the foe (the party aren't animals)", true);
}

// ---- monsters
static void sweep_monsters(int only)
{
    for (int area = 1; area <= 9; ++area) {
        if (only && area != only) continue;
        char path[300];
        snprintf(path, sizeof path, "%s/MON%dCHA.DAX", game_dir.c_str(), area);
        snprintf(path, sizeof path, "/GOLDBOX/%s/MON%dCHA.DAX", game_dir.substr(game_dir.rfind('/') + 1).c_str(), area);
        plat::File f = plat::open(path, "r");
        if (!f) {
            printf("no %s\n", path);
            continue;
        }
        plat::FileSource src(f);
        static dax::Index dir;
        std::vector<int> ids;
        if (dax::read_index(src, dir) == dax::Status::Ok)
            for (int i = 0; i < dir.count; ++i) ids.push_back(dir.entries[i].id);
        f.close();
        for (int id : ids) {
            if (!boot()) return;
            printf("== monster MON%d #%d\n", area, id);
            if (!start_fight(area, id, 4)) {
                problem("no fight");
                continue;
            }
            play::log_pages = true;
            const bool ok = pump();
            play::log_pages = false;
            printf("  fight %s, round %d result %d\n", ok ? "over" : "not over", play::fg ? play::fg->b.round : -1,
                   play::vm ? play::vm->get(0x7EC7) : -1);
            party_line("party");
        }
    }
}

// ---- testchars: characters carrying every magic item of the game, for
// Tom to try them (Tom, 2026-10-12: "a couple characters for each game ...
// that between them have all the items we need to test"). The items are
// read from the player's own ITEM*.DAX / MON*ITM.DAX; each goes to a
// character whose class may use it (and, for a keyed sword, with its
// alignment); the characters (ITEMTEST1, 2 ...) are made as the game makes
// them, trained to a high level, and written to its save folder.
// Env LIST=1: only list the items. Nothing is stored in the repo.
struct TestItem {
    uint8_t rec[63];
    std::string name;
};
static std::vector<TestItem> test_items()
{
    using namespace play;
    std::vector<TestItem> out;
    std::vector<std::string> seen;
    const std::string folder = game_dir.substr(game_dir.rfind('/') + 1);
    for (int pass = 0; pass < 2; ++pass)
        for (int area = 1; area <= 9; ++area) {
            char path[300];
            snprintf(path, sizeof path, pass ? "/GOLDBOX/%s/MON%dITM.DAX" : "/GOLDBOX/%s/ITEM%d.DAX", folder.c_str(),
                     area);
            plat::File f = plat::open(path, "r");
            if (!f) continue;
            plat::FileSource src(f);
            static dax::Index dir;
            if (dax::read_index(src, dir) != dax::Status::Ok) {
                f.close();
                continue;
            }
            for (int i = 0; i < dir.count; ++i) {
                std::vector<uint8_t> blk(dir.entries[i].raw_size + 64);
                const uint32_t n = dax::load_block(src, dir, dir.entries[i], blk.data());
                for (uint32_t o = 0; o + 63 <= n; o += 63) {
                    TestItem t;
                    memcpy(t.rec, blk.data() + o, 63);
                    uint8_t* r = t.rec;
                    const bool magic = static_cast<int8_t>(r[0x32]) != 0 || r[0x33] || r[0x36] || r[0x3D] || r[0x3E] ||
                                       r[0x2E] == names->flask();
                    if (!r[0x2E] || (!magic && !getenv("ALLITEMS"))) continue;
                    r[0x34] = 0;                    // not readied
                    r[0x35] = 0;                    // identified
                    r[0x39] = r[0x39] ? r[0x39] : 0;
                    char nm[64];
                    names->name(items::Item{r}, nm, sizeof nm, true);
                    char key[96];
                    snprintf(key, sizeof key, "%s|%02X|%02X", nm, r[0x3D], r[0x3E]);
                    bool dup = false;
                    for (auto& k : seen) dup |= k == key;
                    if (dup) continue;
                    seen.push_back(key);
                    t.name = nm;
                    out.push_back(t);
                }
            }
            f.close();
        }
    return out;
}

// Items the game files don't hold (Pool: some exist only in saves): EXTRA=
// a scratch file of 63-byte item records (made from the player's own saves
// or the facts, never in the repo)
static void extra_items(std::vector<TestItem>& v)
{
    using namespace play;
    const char* path = getenv("EXTRA");
    FILE* in = path ? fopen(path, "rb") : nullptr;
    if (!in) return;
    TestItem t{};
    while (fread(t.rec, 1, 63, in) == 63) {
        t.rec[0x34] = t.rec[0x35] = 0;
        char nm[64];
        names->name(items::Item{t.rec}, nm, sizeof nm, true);
        bool have = false;
        for (auto& o : v) have |= o.name == nm;
        if (have) continue;
        t.name = nm;
        v.push_back(t);
    }
    fclose(in);
}

static void sweep_testchars()
{
    using namespace play;
    if (!boot()) {
        problem("boot");
        return;
    }
    const bool pool = pool_files();
    std::vector<TestItem> list = test_items();
    // Random treasure's ready-made items (potions, wands ... from the program's rows)
    {
        items::Ground g;
        for (int k = 0; k < 40; ++k) {
            g.clear();
            host->random_items(20, g);
            for (int i = 0; i < g.n; ++i) {
                uint8_t* r = g.item[i];
                if (!r[0x3D] && !r[0x3E]) continue;
                r[0x35] = 0;
                char chk[64];
                names->name(items::Item{r}, chk, sizeof chk, true);
                if (!strncmp(chk, "of ", 3)) continue;   // (Pool's javelin row read between rows: no item)
                r[0x34] = 0;
                char nm[64];
                names->name(items::Item{r}, nm, sizeof nm, true);
                bool have = false;
                for (auto& o : list) have |= o.name == nm || (o.rec[0x2E] == r[0x2E] && o.rec[0x3D] == r[0x3D] &&
                                                                  o.rec[0x3E] == r[0x3E] && o.rec[0x3D]);
                if (have) continue;
                TestItem t;
                memcpy(t.rec, r, 63);
                t.name = nm;
                list.push_back(t);
            }
        }
    }
    extra_items(list);
    // Plain enchanted gear (no effect, not cursed, not a scroll / potion / wand):
    // one of each type, the highest plus
    {
        std::vector<TestItem> kept;
        for (auto& t : list) {
            const uint8_t* r = t.rec;
            const bool plain = !r[0x36] && !r[0x3C] && !r[0x3D] && !r[0x3E] && r[0x2E] != names->flask();
            if (getenv("ALLITEMS")) {
                kept.push_back(t);
                continue;
            }
            if (!plain) {
                // (the same item again - another count, charges or doses - once)
                bool again = false;
                const magic::Scrolls sc = scroll_facts();
                const bool scroll = sc.types[0] ? magic::is_scroll(sc, r) : r[0x2E] == 0x3D || r[0x2E] == 0x3E;
                for (auto& o : kept) {
                    bool same = true;
                    for (int b : {0x2E, 0x2F, 0x30, 0x31, 0x32, 0x36, 0x3D, 0x3E}) same &= o.rec[b] == r[b];
                    if (scroll) same &= o.rec[0x3C] == r[0x3C];
                    again |= same;
                }
                if (!again) kept.push_back(t);
                continue;
            }
            bool better = false;
            int at = -1;
            for (size_t k = 0; k < kept.size(); ++k) {
                const uint8_t* o = kept[k].rec;
                if (o[0x2E] == r[0x2E] && !o[0x36] && !o[0x3C] && !o[0x3D] && !o[0x3E]) {
                    at = static_cast<int>(k);
                    better = static_cast<int8_t>(r[0x32]) > static_cast<int8_t>(o[0x32]);
                }
            }
            if (at < 0) kept.push_back(t);
            else if (better) kept[at] = t;
        }
        list.swap(kept);
    }
    // A few flasks of oil to throw
    for (auto& t : list)
        if (t.rec[0x2E] == names->flask()) t.rec[0x39] = 6;
    // Specials first (they matter most), then the rest
    std::stable_sort(list.begin(), list.end(), [](const TestItem& a, const TestItem& b) {
        auto rank = [](const TestItem& t) { return t.rec[0x3E] >= 0x80 ? 0 : t.rec[0x3D] || t.rec[0x3C] ? 1 : 2; };
        return rank(a) < rank(b);
    });
    for (auto& t : list) {
        const items::TypeInfo& ti = names->type(t.rec[0x2E]);
        printf("item %-36s type %3d classes %02X 3C %02X 3D %02X 3E %02X plus %d cursed %d\n", t.name.c_str(),
               t.rec[0x2E], ti.classes, t.rec[0x3C], t.rec[0x3D], t.rec[0x3E], static_cast<int8_t>(t.rec[0x32]),
               t.rec[0x36]);
    }
    printf("%zu items\n", list.size());
    if (const char* out = getenv("ITEMS_OUT")) {         // (the records, for behave items' ITEMS_BIN)
        if (FILE* f = fopen(out, "wb")) {
            for (auto& t : list) fwrite(t.rec, 1, 63, f);
            fclose(f);
        }
    }
    if (getenv("LIST")) return;

    // The characters: human, single-classed, made as the game makes them
    Making* mk2 = nullptr;
    if (!load_rules(mk2)) {
        problem("rules");
        return;
    }
    static const int kClassesCurse[] = {create::Fighter, create::Cleric, create::MagicUser, create::Thief,
                                        create::Paladin, create::Ranger};
    static const int kClassesPool[] = {create::Fighter, create::Cleric, create::MagicUser, create::Thief};
    const int* cls_list = pool ? kClassesPool : kClassesCurse;
    const int n_cls = pool ? 4 : 6;
    struct Made {
        party::Character c;
        int cls;
    };
    static std::vector<Made> made;
    made.clear();
    auto make = [&](int cls, int align) -> Made& {
        Made m;
        m.cls = cls;
        party::Character& c = m.c;
        int al[9];
        const int na = create::alignments_for(mk2->tables, cls, al, 9);
        int pick = na ? al[0] : 0;
        for (int k = 0; k < na; ++k)
            if (al[k] == align) pick = align;
        create::begin(c, mk2->tables, mk2->facts, mk2->dice, 7, 0, cls, pick);
        create::roll(c, mk2->tables, mk2->facts, mk2->dice);
        char nm[16];
        snprintf(nm, sizeof nm, "ITEMTEST%d", static_cast<int>(made.size()) + 1);
        create::set_name(c, nm);
        // Experience for the top levels, trained up as the halls would
        // (Secret: as it makes a character - its start experience, trained
        // up silently by create::roll - so the original takes them as its own)
        if (!secret_files()) {
            c.rec[0x127] = 0x40;
            c.rec[0x128] = 0x42;
            c.rec[0x129] = 0x0F;
            c.rec[0x12A] = 0x00;                    // (1,000,000)
            for (int k = 0; k < 40 && create::train(c, mk2->tables, mk2->facts, mk2->dice, true); ++k) {}
        }
        c.rec[0x1A4] = c.rec[0x78];                 // all their hit points
        made.push_back(m);
        return made.back();
    };
    for (auto& t : list) {
        const items::TypeInfo& ti = names->type(t.rec[0x2E]);
        const items::Passive kind = items::passive(t.rec);
        const bool keyed = kind == items::Passive::Alignment;
        const int align = keyed ? (t.rec[0x3D] & 0x0F) : -1;
        // (the thief-skill items to a thief, where they show)
        const int want = kind == items::Passive::Thievery || kind == items::Passive::Dexterity ? create::Thief : -1;
        Made* to = nullptr;
        for (auto& m : made) {
            if (m.c.n_items >= party::kMaxItems || !(m.c.rec[0x12B] & ti.classes)) continue;
            if (keyed && m.c.alignment() != align) continue;
            if (want >= 0 && m.cls != want) continue;
            to = &m;
            break;
        }
        if (!to) {
            for (int k = 0; k < n_cls && !to; ++k) {
                if (want >= 0 && cls_list[k] != want) continue;
                Made& m = make(cls_list[k], keyed ? align : 0);
                if ((m.c.rec[0x12B] & ti.classes) && (!keyed || m.c.alignment() == align)) {
                    to = &m;
                } else {
                    made.pop_back();
                }
            }
        }
        if (!to) {
            printf("  no class takes %s\n", t.name.c_str());
            continue;
        }
        memcpy(to->c.items[to->c.n_items++], t.rec, items::kRecordSize);
    }
    for (size_t i = 0; i < made.size(); ++i) {
        party::Character& c = made[i].c;
        rules::recalc(c, *names, d->facts);
        char nm[20], base[12];
        c.name(nm, sizeof nm);
        snprintf(base, sizeof base, "ITEMTST%d", static_cast<int>(i) + 1);
        const bool ok = write_character(base, c);
        printf("== %s (%s): class %d, alignment %d, levels %d %d %d %d %d %d %d, HP %d, %d items -> %s %s\n", nm,
               base, made[i].cls, c.alignment(), c.level(0), c.level(2), c.level(3), c.level(4), c.level(5),
               c.level(6), c.level(1), c.hp_max(), c.n_items, d->save_dir, ok ? "written" : "NOT WRITTEN");
        for (int k = 0; k < c.n_items; ++k) {
            char in[64];
            names->name(items::Item{c.items[k]}, in, sizeof in, true);
            printf("     %s\n", in);
        }
    }
    delete mk2;
    // Read back as Add Character finds them
    find_guys(secret_files() ? 'S' : 'C');          // (the game's own Add Character list; Secret's: its own)
    int found = 0;
    for (int i = 0; i < d->guys; ++i)
        if (!strncmp(d->gy->name[i], "ITEMTEST", 8)) {
            ++found;
            party::Character& ch = pt->m[pt->count];
            ch = party::Character{};
            plat::File f;
            if (!open_save_file(d->gy->file[i], f)) continue;
            {
                plat::FileSource src(f);
                party::read_record(src, ch, rec_format());
            }
            f.close();
            char base[16];
            strncpy(base, d->gy->file[i], sizeof base - 1);
            base[sizeof base - 1] = 0;
            if (char* dot = strrchr(base, '.')) *dot = 0;
            char fn[24];
            snprintf(fn, sizeof fn, "%s%s", base, ext_items());
            if (open_save_file(fn, f)) {
                plat::FileSource src(f);
                party::read_items(src, ch, item_stride());
                f.close();
            }
            char nm[20];
            ch.name(nm, sizeof nm);
            printf("   read back %s (%s): %d items, level %d\n", nm, d->gy->file[i], ch.n_items, ch.rec[0xE5]);
        }
    if (found != static_cast<int>(made.size())) problem("not all the characters are listed by Add Character");
}

// ---- items
static void sweep_items(const char* file)
{
    FILE* in = fopen(file, "rb");
    if (!in) {
        printf("no %s\n", file);
        return;
    }
    std::vector<uint8_t> all;
    uint8_t b[63];
    while (fread(b, 1, 63, in) == 63) all.insert(all.end(), b, b + 63);
    fclose(in);
    const int n = static_cast<int>(all.size() / 63);
    if (!boot()) return;
    using namespace play;
    for (int k = 0; k < n; ++k) {
        if (k % 20 == 0 && !boot()) return;
        party::Character& ch = pt->m[k % pt->count];
        pt->selected = k % pt->count;
        if (ch.n_items >= party::kMaxItems) ch.n_items = 0;
        const int i = ch.n_items;
        if (!rules::add_item(ch, &all[k * 63])) continue;
        ch.items[i][0x34] = 0;
        ch.items[i][0x36] = 0;                  // (not cursed: it has to come off again)
        rules::recalc(ch, *names, d->facts);
        static party::Character before;
        before = ch;
        char nm[48];
        names->name(items::Item{ch.items[i]}, nm, sizeof nm);
        printf("== item %d: %s (type %d, %02X %02X %02X)\n", k, nm, ch.items[i][0x2E], ch.items[i][0x3C], ch.items[i][0x3D],
               ch.items[i][0x3E]);
        view_from = Screen::Game;
        screen = Screen::Items;
        ready_item(i, C);
        const bool on = ch.items[i][0x34] != 0;
        printf("  readied %d: AC %d THAC0 %d Str %d/%d Dex %d Con %d HP %d/%d fx %d\n", (int)on, ch.ac(), ch.thac0(), ch.stat(0),
               ch.str00(), ch.stat(3), ch.stat(4), ch.hp(), ch.hp_max(), ch.n_affects);
        if (note_until) redraw_menu(C);
        if (on) {
            ready_item(i, C);
            if (note_until) redraw_menu(C);
            rules::recalc(ch, *names, d->facts);
            // The same again (but the spell slots a ring may leave, as the original)
            for (int o = 0; o < party::kRecordSize; ++o)
                if (ch.rec[o] != before.rec[o] && !(o >= 0x12D && o <= 0x13B) && !(o >= 0x1E && o < 0x1E + 84)) {
                    char t[96];
                    snprintf(t, sizeof t, "item %d: record byte %03X %d -> %d after ready + put away", k, o, before.rec[o], ch.rec[o]);
                    problem(t);
                }
            if (ch.n_affects != before.n_affects) problem("effects differ after ready + put away");
            // Use it (readied again)
            ready_item(i, C);
            if (note_until) redraw_menu(C);
            if (ch.items[i][0x34]) {
                use_item(i, C);
                pump(60000);
                printf("  used: items %d HP %d/%d fx %d\n", ch.n_items, ch.hp(), ch.hp_max(), ch.n_affects);
            }
        }
        screen = Screen::Game;
    }
}

// ---- classes
static void sweep_classes()
{
    if (!boot()) {
        problem("boot");
        return;
    }
    using namespace play;
    Making* m = nullptr;
    if (!load_rules(m)) {
        problem("rules");
        return;
    }
    int races[16];
    int nr = create::races(races, 16);
    if (m->tables.lay.krynn)        // (the Krynn games: their own seven races)
        for (nr = 0; nr < 7; ++nr) races[nr] = classes::kKrynnRace + nr;
    for (int ri = 0; ri < nr; ++ri) {
        int cl[32];
        const int nc = create::classes_for(m->tables, races[ri], cl, 32);
        for (int ci = 0; ci < nc; ++ci) {
            int al[16];
            const int na = create::alignments_for(m->tables, cl[ci], al, 16);
            for (int ai = 0; ai < na; ++ai)
                for (int sex = 0; sex < 2; ++sex) {
                    static party::Character c;
                    c = party::Character{};
                    create::begin(c, m->tables, m->facts, m->dice, races[ri], sex, cl[ci], al[ai]);
                    create::roll(c, m->tables, m->facts, m->dice);
                    rules::recalc(c, *names, d->facts);
                    if (c.hp() <= 0 || c.hp_max() <= 0) {
                        char t[80];
                        snprintf(t, sizeof t, "race %d class %d align %d: HP %d/%d", races[ri], cl[ci], al[ai], c.hp(), c.hp_max());
                        problem(t);
                    }
                    // Up to the top: experience for everything, training round by round
                    int rounds = 0;
                    for (; rounds < 40; ++rounds) {
                        c.rec[0x127] = 0x00;
                        c.rec[0x128] = 0x00;
                        c.rec[0x129] = 0x20;     // 2 million
                        const int mask = create::trainable(c, m->tables);
                        if (!mask) break;
                        const int hp = c.hp_max();
                        create::train_classes(c, m->tables, m->facts, m->dice, mask, false);
                        rules::recalc(c, *names, d->facts);
                        if (c.hp_max() < hp) {
                            char t[80];
                            snprintf(t, sizeof t, "race %d class %d: HP max fell %d -> %d training", races[ri], cl[ci], hp, c.hp_max());
                            problem(t);
                        }
                    }
                    if (sex == 0 && ai == 0) {
                        printf("== race %d class %d: levels", races[ri], cl[ci]);
                        for (int k = 0; k < 8; ++k) printf(" %d", c.level(k));
                        printf(" HP %d THAC0 %d AC %d saves %d %d %d %d %d after %d rounds\n", c.hp_max(), c.thac0(), c.ac(), c.rec[0xDF],
                               c.rec[0xE0], c.rec[0xE1], c.rec[0xE2], c.rec[0xE3], rounds);
                    }
                    // Human Change, when it can
                    if (create::can_change(c)) {
                        int to[16];
                        const int nt = create::change_classes(c, m->tables, to, 16);
                        if (nt > 0) create::change_class(c, m->tables, m->facts, to[pick(nt)]);
                    }
                }
        }
    }
    delete m;
}

// ---- events: every ECL block, every square
// combatif: every script block's COMBAT (op 0x24) with the three instructions after it; "!! IF" where an IF
// (0x16 - 0x1B) comes straight after - a script that reads the compare flags the fight's end left (Treasures /
// Darkness: `Vm::fight_flags`). Which games' scripts do it, and where.
static void sweep_combatif()
{
    using namespace play;
    if (!boot()) { printf("no boot\n"); return; }
    const bool queen = getenv("GAME") && atoi(getenv("GAME")) == 7;
    int fights = 0, ifs = 0;
    for (int area = 1; area <= 8; ++area) {
        char path[300];
        std::vector<int> ids;
        if (queen) {
            if (area != 1) continue;
            snprintf(path, sizeof path, "/GOLDBOX/%s/DISK3/ECL.GLB", game_dir.substr(game_dir.rfind('/') + 1).c_str());
            plat::File f = plat::open(path, "r");
            if (!f) continue;
            plat::FileSource src(f);
            hlib::Library lib;
            if (hlib::open(src, 0, static_cast<uint32_t>(src.size()), lib) == hlib::Status::Ok)
                for (int i = lib.first_item(); i < lib.count; ++i) ids.push_back(hlib::id_of(src, lib, i));
            f.close();
        } else {
            snprintf(path, sizeof path, "/GOLDBOX/%s/ECL%d.DAX", game_dir.substr(game_dir.rfind('/') + 1).c_str(), area);
            plat::File f = plat::open(path, "r");
            if (!f) continue;
            plat::FileSource src(f);
            static dax::Index dir;
            if (dax::read_index(src, dir) == dax::Status::Ok)
                for (int i = 0; i < dir.count; ++i) ids.push_back(dir.entries[i].id);
            f.close();
        }
        for (int block : ids) {
            d->gs.game_area = static_cast<uint8_t>(area);
            vm->set(0x7F12, d->gs.game_area);
            d->gs.script = static_cast<uint8_t>(block);
            if (!host->load_script(d->gs.script, d->gs.code, &d->gs.code_len)) continue;
            const auto& gs = d->gs;
            for (uint32_t at = 0; at < gs.code_len;) {
                ecl::Insn in;
                if (!ecl::decode(ecl::code_of(gs), gs.code_len, at, *d->prof->ecl_ops, in)) { ++at; continue; }
                at = in.next;
                // (OPSCAN=hex: every use of that instruction and its first operand instead -
                // e.g. 38 = PROGRAM, which games' scripts reach an ending's PROGRAM 8)
                if (const char* os = getenv("OPSCAN")) {
                    if (in.op == static_cast<uint8_t>(strtol(os, nullptr, 16)))
                        printf("ECL%d block %d %04X op %02X operand %s%u\n", area, block, 0x8000 + in.at, in.op,
                               in.count && !in.ops[0].immediate() ? "@" : "", in.count ? in.ops[0].word() : 0u);
                    continue;
                }
                if (in.op != 0x24) continue;
                ++fights;
                printf("ECL%d block %d %04X COMBAT ->", area, block, 0x8000 + in.at);
                uint32_t q = in.next;
                bool hit = false;
                for (int k = 0; k < 3 && q < gs.code_len; ++k) {
                    ecl::Insn n;
                    if (!ecl::decode(ecl::code_of(gs), gs.code_len, q, *d->prof->ecl_ops, n)) break;
                    printf(" %02X", n.op);
                    if (k == 0 && n.op >= 0x16 && n.op <= 0x1B) hit = true;
                    q = n.next;
                }
                if (hit) ++ifs;
                printf("%s\n", hit ? "   !! IF" : "");
            }
        }
    }
    printf("combatif: %d COMBATs, %d with an IF straight after\n", fights, ifs);
}

static void sweep_events(int only)
{
    for (int area = 1; area <= 8; ++area) {          // (Curse 1-6, Pool 1-8)
        if (only && area != only) continue;
        char path[300];
        std::vector<int> ids;
        const bool queen = getenv("GAME") && atoi(getenv("GAME")) == 7;
        if (queen) {
            // (the Dark Queen: one "area", its scripts ECL.GLB's entries by id)
            if (area != 1) continue;
            snprintf(path, sizeof path, "/GOLDBOX/%s/DISK3/ECL.GLB", game_dir.substr(game_dir.rfind('/') + 1).c_str());
            plat::File f = plat::open(path, "r");
            if (!f) continue;
            plat::FileSource src(f);
            hlib::Library lib;
            if (hlib::open(src, 0, static_cast<uint32_t>(src.size()), lib) == hlib::Status::Ok)
                for (int i = lib.first_item(); i < lib.count; ++i) ids.push_back(hlib::id_of(src, lib, i));
            f.close();
        } else {
        snprintf(path, sizeof path, "/GOLDBOX/%s/ECL%d.DAX", game_dir.substr(game_dir.rfind('/') + 1).c_str(), area);
        plat::File f = plat::open(path, "r");
        if (!f) continue;
        plat::FileSource src(f);
        static dax::Index dir;
        if (dax::read_index(src, dir) == dax::Status::Ok)
            for (int i = 0; i < dir.count; ++i) ids.push_back(dir.entries[i].id);
        f.close();
        }
        for (int block : ids) {
            using namespace play;
            if (getenv("BLOCK") && atoi(getenv("BLOCK")) != block) continue;
            printf("== ECL%d block %d\n", area, block);
            god = true;
            // Into the block as a NEWECL would; again whenever the game has left it
            auto enter = [&]() {
                if (!boot()) return false;
                d->gs.game_area = static_cast<uint8_t>(area);
                vm->set(0x7F12, d->gs.game_area);
                d->gs.script = static_cast<uint8_t>(block);
                waiting = false;
                // SETVAR=addr=value,...: script memory set before the block's start
                // (the Dark Queen's overland: SETVAR=16=18 - arriving from Hizden)
                for (const char* q = getenv("SETVAR"); q && *q;) {
                    unsigned a, v;
                    if (sscanf(q, "%x=%u", &a, &v) == 2) vm->set(static_cast<uint16_t>(a), static_cast<uint16_t>(v));
                    q = strchr(q, ',');
                    if (q) ++q;
                }
                if (!host->load_script(d->gs.script, d->gs.code, &d->gs.code_len) || !vm->init_script()) {
                    problem("script didn't load");
                    return false;
                }
                if (getenv("ENTRIES")) printf("  entries %04X %04X %04X %04X %04X len %u\n", vm->entry(0), vm->entry(1), vm->entry(2), vm->entry(3), vm->entry(4), d->gs.code_len);
                run_entry(4, Then::NewFirst);
                return pump();
            };
            if (!enter()) {
                printf("  first run: %s (screen %d)\n", stuck_why, d ? (int)screen : -1);
                stuck_why = "";
            }
            if (getenv("EVMAP") && d && d->map.loaded) {
                // (the block's map: a square's four walls N E S W, two hex digits each)
                evmap_seen.clear();
                printf("  MAP %d %d\n", d->map.w, d->map.h);
                for (int y = 0; y < d->map.h; ++y) {
                    printf("  M");
                    for (int x = 0; x < d->map.w; ++x)
                        printf(" %02X%02X%02X%02X", geo::wall(d->map, x, y, 0) & 255, geo::wall(d->map, x, y, 2) & 255,
                               geo::wall(d->map, x, y, 4) & 255, geo::wall(d->map, x, y, 6) & 255);
                    printf("\n");
                }
                // (each square's flags byte, plane 2 - its low six bits the step dispatch's event in the Krynn and
                // Secret families' scripts)
                for (int y = 0; y < d->map.h; ++y) {
                    printf("  F");
                    for (int x = 0; x < d->map.w; ++x) printf(" %02X", geo::flags(d->map, x, y) & 255);
                    printf("\n");
                }
            }
            int steps = 0, lost = 0, reentries = 0;
            // (the map's own size - the Dark Queen's up to 39 x 20; its overland
            // of Taladas the script's own 38 x 30 squares)
            const bool qov = q_overland();
            const int mw = qov ? 38 : d && d->map.w ? d->map.w : 16, mh = qov ? 30 : d && d->map.h ? d->map.h : 16;
            // (EVDIRS=1: each square stepped from in all four ways, not one picked at random)
            const int ndirs = getenv("EVDIRS") ? 4 : 1;
            for (int y = 0; y < mh && lost < 20; ++y)
                for (int x = 0; x < mw && lost < 20; ++x)
                for (int dk = 0; dk < ndirs; ++dk) {
                    // (EVAT=x,y: that square only)
                    if (getenv("EVAT")) {
                        int ex = -1, ey = -1;
                        sscanf(getenv("EVAT"), "%d,%d", &ex, &ey);
                        if (x != ex || y != ey) continue;
                    }
                    if (!d || screen != Screen::Game || waiting || d->gs.game_area != area || d->gs.script != block) {
                        ++reentries;
                        if (!enter()) {
                            ++lost;
                            continue;
                        }
                    }
                    for (int i = 0; i < pt->count; ++i) {
                        pt->m[i].rec[0x1A4] = pt->m[i].rec[0x78];
                        pt->m[i].rec[0x195] = party::Okay;
                        pt->m[i].rec[0x196] = 1;
                    }
                    d->gs.x = static_cast<uint8_t>(x);
                    d->gs.y = static_cast<uint8_t>(y);
                    d->gs.dir = static_cast<uint8_t>(ndirs == 4 ? dk * 2 : pick(4) * 2);
                    if (qov && q_overland()) {
                        // (the Dark Queen's overland: the whole map's square 0x111 / 0x112,
                        // the picture's 0x25 / 0x26 - its lower half BIGPIC 241 - any of 8 ways)
                        vm->set(0x111, static_cast<uint16_t>(x));
                        vm->set(0x112, static_cast<uint16_t>(y));
                        vm->set(0x25, static_cast<uint16_t>(x));
                        vm->set(0x26, static_cast<uint16_t>(y < 15 ? y : y - 15));
                        vm->set(0x3E, static_cast<uint16_t>(y < 15 ? 240 : 241));
                        d->gs.dir = static_cast<uint8_t>(pick(8));
                    }
                    after_move_redraw();
                    if (getenv("EVTRACE"))
                        printf("  step at %d,%d dir %d: 0x22 %d 0x24 %d bigpic %d pic_shown %d\n", x, y, d->gs.dir, vm->get(0x22),
                               vm->get(0x24), bigpic, (int)pic_shown);
                    evmap_from[0] = d->gs.x; evmap_from[1] = d->gs.y; evmap_from[2] = d->gs.dir;
                    play::act(play::Act::Forward, C);
                    ++steps;
                    // (VMWATCH=addr: say where a step leaves that script byte set -
                    // the Dark Queen's 0x3C under water, round 22)
                    if (const char* w = getenv("VMWATCH"))
                        if (vm && vm->get(static_cast<uint16_t>(strtol(w, nullptr, 16)))) {
                            printf("  VMWATCH %s = %d after the step at %d,%d\n", w, vm->get(static_cast<uint16_t>(strtol(w, nullptr, 16))), x, y);
                            vm->set(static_cast<uint16_t>(strtol(w, nullptr, 16)), 0);
                        }
                    if (!pump()) {
                        if (stuck_why[0]) printf("  at %d,%d: %s (screen %d)\n", x, y, stuck_why, d ? (int)screen : -1);
                        stuck_why = "";
                        ++lost;
                    }
                }
            god = false;
            printf("  %d steps, %d times back into the block, %d lost\n", steps, reentries, lost);
        }
    }
}

// ---- save and load
static bool slurp(const char* name, std::vector<uint8_t>& out)
{
    char path[300];
    snprintf(path, sizeof path, "%s/SAVE/%s", game_dir.c_str(), name);
    FILE* f = fopen(path, "rb");
    if (!f) {
        snprintf(path, sizeof path, "%s/%s", game_dir.c_str(), name);
        f = fopen(path, "rb");
    }
    if (!f) return false;
    out.clear();
    int ch;
    while ((ch = fgetc(f)) != EOF) out.push_back(static_cast<uint8_t>(ch));
    fclose(f);
    return true;
}

static void ticks(int n)
{
    for (int k = 0; k < n; ++k) {
        g_now += 20;
        play::tick(g_now, C);
    }
}

// (the game as save_to wrote it: the Encamp before it runs the area's camp
// entry - Treasures' sets game byte 0x50 there - so a load is compared with
// this, not with the game before the Encamp)
static ecl::GameState g_at_save;
static party::Party p_at_save;

static bool save_to(char slot)
{
    using namespace play;
    tap_word('E');                      // Encamp
    ticks(200);
    if (screen != Screen::Camp) {
        printf("  encamp: screen %d menu [%s%s]\n", (int)screen, menu.prompt, menu.s);
        return false;
    }
    tap_word('S');                      // Save
    ticks(20);
    printf("  save menu [%s%s] screen %d\n", menu.prompt, menu.s, (int)screen);
    g_at_save = d->gs;
    p_at_save = *pt;
    if (!tap_word(slot)) return false;
    ticks(20);
    if (screen == Screen::YesNo) tap_word('Y');
    ticks(20);
    printf("  after save: screen %d menu [%s%s]\n", (int)screen, menu.prompt, menu.s);
    if (screen == Screen::Camp) tap_word('E');      // leave the camp
    return pump(20000);
}

// ---- session: a game left mid-run and Play started again
// Save A booted, a fight started and left up, the session's flags set as a
// run leaves them (the demo, a shop's items, a pick for training, a spell
// being cast, Treasures' romance / LUCK text, Darkness's Load question ...);
// then Play again - another game with DIR2=<folder> GAME2=n: everything
// must start clean (a flag left over ate the next game's input, a fight's
// monsters made the next shop a fight) and the game must load and fight
static void sweep_session()
{
    using namespace play;
    if (!boot('A')) {
        problem("saved game A doesn't load");
        return;
    }
    const bool fought = start_fight();
    printf("  first game: fight up %d\n", fought ? 1 : 0);
    in_demo = auto_tap = true;
    items_from_shop = true;
    pm_pick_for = 'P';
    train_payer = train_who = 1;
    pm_picked = true;
    load_where = load_secret = true;
    moving = party_dead = look_pending = true;
    vault_slot = 'C';
    cr.stage = CastRun::Whom;
    rom.a = 0;
    rom.asking = true;
    lk.on = true;
    lk.buf = static_cast<uint8_t*>(malloc(64));
    lk.len = 64;
    if (getenv("DIR2") && *getenv("DIR2")) {
        game_dir = getenv("DIR2");
        while (game_dir.size() > 1 && game_dir.back() == '/') game_dir.pop_back();
        setenv("GAME", getenv("GAME2") && *getenv("GAME2") ? getenv("GAME2") : "2", 1);
    }
    if (!boot('A')) {
        problem("Play again: saved game A doesn't load / begin");
        return;
    }
    if (in_demo || auto_tap) problem("the demo's flag left over");
    if (items_from_shop) problem("the shop's items flag left over");
    if (pm_pick_for || train_payer != -1 || train_who != -1 || pm_picked) problem("a pick for training left over");
    if (load_where || load_secret) problem("Load's question left over");
    if (moving || party_dead || look_pending) problem("moving / party dead / look left over");
    if (cr.stage != CastRun::None) problem("a spell being cast left over");
    if (rom.a != -1 || rom.asking || lk.on || lk.buf) problem("the romance / LUCK text left over");
    if (vault_slot != 'A') problem("the vault's slot left over (A loaded)");
    if (fg) problem("a fight left over");
    const bool again = start_fight();
    printf("  second game: fight up %d\n", again ? 1 : 0);
    if (fought && !again) problem("no fight in the second session");
}

static void sweep_saveload()
{
    using namespace play;
    if (!boot('A')) return;
    // Change things: walk, effects, items, money
    for (int k = 0; k < 6; ++k) {
        play::act(k % 3 ? play::Act::Forward : play::Act::TurnLeft, C);
        pump();
    }
    pt->m[0].rec[0x103] = 77;
    pt->m[1].rec[0x1A4] = 5;
    // (Death Knights works a character's derived figures out after a load -
    // the encumbrance with the steel too - and so do Darkness and Treasures
    // (play.cpp character_read, as Treasures' own Load in DOSBox): the coins
    // changed above weigh, so the weight is worked out before the save as the
    // load will - else the saved word is the stale one and the load "differs")
    if (d->prof->variant.dkk || darkness_files()) rules::recalc(pt->m[0], *names, d->facts);
    // (Pool's area 3 entry script sets 0x4C05 itself - and 0x7F79 / 0x7F7D,
    // a random number and a counter - every time it starts: another word)
    const bool pool = d->prof->variant.pool_files;
    // (Death Knights: a byte an address, 0x7C00 on the characters' fields -
    // a byte in the area block and one in the table instead)
    const bool bytes = d->prof->variant.dkk;
    // (Darkness, Treasures, the Dark Queen - byte_map: the script's memory
    // is the 1 KB game block at 1-0x400, the one part their saves keep; the
    // Curse places above don't exist there - until 2026-11-09 the check
    // planted them anyway and reported every load as losing them)
    const bool dkmap = d->prof->ecl_ops && d->prof->ecl_ops->byte_map && !d->prof->ecl_ops->curse_bytes;
    const uint16_t aw = dkmap ? 0x3F0 : pool ? 0x4EF0 : bytes ? 0x4EF0 : 0x4C05, bw = dkmap ? 0x3F8 : bytes ? 0x7A10 : 0x7E10;
    const uint16_t av = bytes || dkmap ? 0x34 : 0x1234, bv = bytes || dkmap ? 0x56 : 0x5678;
    vm->set(aw, av);
    vm->set(bw, bv);
    static ecl::GameState g1;
    static party::Party p1;
    g1 = d->gs;
    p1 = *pt;
    const int x = d->gs.x, y = d->gs.y, dr = d->gs.dir;
    if (!save_to('C')) problem("couldn't save C");
    // (the bytes the Encamp's own script changed - Treasures' camp entry sets
    // game byte 0x50, Darkness's the rest encounter's, the Krynn games'
    // their camp words - are left out: a load runs the area's start again,
    // as the originals do, so those come back as the start sets them; every
    // other byte must come back as it was before the Encamp)
    static bool camp_set1[sizeof g1.area1], camp_set2[sizeof g1.area2];
    int camp_n = 0;
    for (size_t o = 0; o < sizeof g1.area1; ++o) camp_n += camp_set1[o] = g1.area1[o] != g_at_save.area1[o];
    for (size_t o = 0; o < sizeof g1.area2; ++o) camp_n += camp_set2[o] = g1.area2[o] != g_at_save.area2[o];
    if (camp_n) printf("  the camp's script changed %d bytes (left out of the comparison)\n", camp_n);
    printf("  saved C at %d,%d dir %d area %d script %d\n", x, y, dr, d->gs.game_area, d->gs.script);
    {
        // (a save's files are written under temporary names, then renamed:
        // none may be left behind)
        int left = 0;
        plat::File dir = plat::open(d->save_dir, "r");
        for (plat::File e = dir ? dir.openNextFile() : plat::File(); e; e = dir.openNextFile()) {
            const size_t n = strlen(e.name());
            if (n && e.name()[n - 1] == '~') ++left;
            e.close();
        }
        if (dir) dir.close();
        if (left) problem("a save's temporary files left behind");
    }
    if (!boot('C')) {
        problem("saved game C doesn't load");
        return;
    }
    printf("  loaded C at %d,%d dir %d area %d script %d\n", d->gs.x, d->gs.y, d->gs.dir, d->gs.game_area, d->gs.script);
    if (d->gs.x != x || d->gs.y != y || d->gs.dir != dr) problem("position not the same after load");
    if (vm->get(aw) != av || vm->get(bw) != bv) {
        printf("  script memory: %04X = %X (saved %X), %04X = %X (saved %X)\n", aw, vm->get(aw), av, bw, vm->get(bw), bv);
        problem("script memory not the same after load");
    }
    if (pt->count != p1.count) problem("party size differs");
    for (int i = 0; i < pt->count && i < p1.count; ++i) {
        const party::Character& a = p1.m[i];
        const party::Character& b = pt->m[i];
        for (int o = 0; o < party::kRecordSize; ++o)
            if (a.rec[o] != b.rec[o]) {
                char t[80];
                snprintf(t, sizeof t, "member %d record %03X: %d saved, %d loaded", i, o, a.rec[o], b.rec[o]);
                problem(t);
            }
        if (a.n_items != b.n_items || memcmp(a.items, b.items, sizeof a.items[0] * a.n_items)) problem("items differ");
        if (a.n_affects != b.n_affects || memcmp(a.affects, b.affects, sizeof a.affects[0] * a.n_affects)) {
            printf("  member %d effects: %d saved, %d loaded\n", i, a.n_affects, b.n_affects);
            for (int k = 0; k < a.n_affects || k < b.n_affects; ++k) {
                printf("   %d:", k);
                for (size_t j = 0; j < sizeof a.affects[0]; ++j) printf(" %02X", k < a.n_affects ? ((const uint8_t*)&a.affects[k])[j] : 0);
                printf("  |");
                for (size_t j = 0; j < sizeof b.affects[0]; ++j) printf(" %02X", k < b.n_affects ? ((const uint8_t*)&b.affects[k])[j] : 0);
                printf("\n");
            }
            problem("effects differ");
        }
    }
    for (size_t o = 0; o < sizeof g1.area1; ++o)
        // (Death Knights' block 36 sets 0x4C00 in its first entry - SAVE 1 at
        // 0x8014 - which a load runs again)
        // (Pool: 0x3F4-0x3FF = area words 0x4CFA-0x4CFF, the wall sets every
        // save writes there for the original's load - save_game_now; the
        // engine's load takes them from the header, the words not read)
        if (g1.area1[o] != d->gs.area1[o] && !camp_set1[o] && !(pool && (o == 0x20A || o == 0x20B || o >= 0x3F4)) && !(bytes && o == 0x100)) {
            char t[64];
            snprintf(t, sizeof t, "area1 byte %03zX differs (%02X saved, %02X loaded)", o, g1.area1[o], d->gs.area1[o]);
            problem(t);
        }
    for (size_t o = 0; o < sizeof g1.area2; ++o)
        if (g1.area2[o] != d->gs.area2[o] && !camp_set2[o] && o != 0x58E && !(pool && o >= 0x6F2 && o <= 0x6FB)) {
            char t[64];
            snprintf(t, sizeof t, "area2 byte %03zX differs (%02X saved, %02X loaded)", o, g1.area2[o], d->gs.area2[o]);
            problem(t);
        }
    // Saved again as D straight away: the same file
    if (!save_to('D')) problem("couldn't save D");
    std::vector<uint8_t> c1, c2;
    // (the game's own names: SAVGAMx.DAT / .PTY / .QSV - save_file_name; the
    // characters' CHRDATxn with the game's extensions)
    char fc[24], fd[24];
    save_file_name('C', fc, sizeof fc);
    save_file_name('D', fd, sizeof fd);
    if (!slurp(fc, c1) || !slurp(fd, c2))
        problem("save files not found");
    else if (c1 != c2) {
        size_t o = 0;
        // (the characters' file names say C and D: CHRDATC1 / CHRDATD1)
        while (o < c1.size() && o < c2.size() && (c1[o] == c2[o] || (c1[o] == 'C' && c2[o] == 'D'))) ++o;
        if (o == c1.size() && c1.size() == c2.size()) o = SIZE_MAX;
    }
    const char* const exts[4] = {ext_member(), ext_items(), ext_fx(), bytes ? ".WIZ" : nullptr};
    if (c1.size() && c2.size() && c1.size() == c2.size() && !hl()) {
        // the characters' files: the same bytes (the Dark Queen keeps them in its one file)
        for (int i = 1; i <= pt->count; ++i)
            for (const char* ext : exts) {
                if (!ext) break;
                char a[24], b[24], na[16], nb[16];
                savegame::char_file('C', i, na, sizeof na);
                savegame::char_file('D', i, nb, sizeof nb);
                snprintf(a, sizeof a, "%s%s", na, ext);
                snprintf(b, sizeof b, "%s%s", nb, ext);
                std::vector<uint8_t> x1, x2;
                const bool h1 = slurp(a, x1), h2 = slurp(b, x2);
                if (h1 != h2 || x1 != x2) {
                    char t[80];
                    snprintf(t, sizeof t, "%s / %s differ", a, b);
                    problem(t);
                }
            }
    }
    if (false) {
        size_t o = 0;
        char t[96];
        snprintf(t, sizeof t, "SAVGAMC / SAVGAMD differ (sizes %zu %zu, first at %zu)", c1.size(), c2.size(), o);
        problem(t);
    }
}


// ---- monkey: random taps, keys and moves everywhere (crashes, stuck
// screens, broken invariants)
// A boot, then (MAREA / MBLOCK set) into that script block as a NEWECL would
static int fights_seen = 0;
static void (*monkey_probe)() = nullptr;    // (navcheck: after every action)
static bool (*monkey_modify)() = nullptr;   // (navcheck: into Modify from a hall's party menu)
static bool monkey_boot()
{
    using namespace play;
    // (a save that opens into a fight - Death Knights' - may lose it: the
    // dice go on, so boot again)
    bool booted = false;
    for (int t = 0; t < 6 && !booted; ++t) booted = boot();
    if (!booted) return false;
    // (navcheck NMODIFY: every boot starts in the Trainer - a game whose save
    // walks into a fight at once never explores long enough to open it)
    if (monkey_modify && getenv("NMODIFY") && !getenv("MAREA") && play::cheats_ready()) play::cheat_open(3, C);
    if (!getenv("MAREA")) return true;
    const int area = atoi(getenv("MAREA"));
    int block = getenv("MBLOCK") ? atoi(getenv("MBLOCK")) : 1;
    d->gs.game_area = static_cast<uint8_t>(area);
    vm->set(0x7F12, d->gs.game_area);
    d->gs.script = static_cast<uint8_t>(block);
    waiting = false;
    if (!host->load_script(d->gs.script, d->gs.code, &d->gs.code_len) || !vm->init_script()) return false;
    run_entry(4, Then::NewFirst);
    pump(20000);
    if (d && monkey_modify && getenv("NMODIFY") && play::cheats_ready()) play::cheat_open(3, C);
    return d && pt && pt->count;
}

static int monkey_settle = 5;               // (ticks after each action; flashcheck: 1.5 s)
static void (*monkey_tick)() = nullptr;     // (flashcheck: after every tick)
static void (*monkey_input)() = nullptr;    // (flashcheck: before every action)
static void sweep_monkey(int rounds)
{
    using namespace play;
    if (rounds <= 0) rounds = 20000;
    int boots = 0;
    // The monkey saves over the slots: every boot starts from the folder's
    // first state (kept in SAVE.MONKEY)
    // (GOG's Pool keeps its saves beside the game's files: the whole folder, kept beside it)
    struct stat st;
    const bool own = stat((game_dir + "/SAVE").c_str(), &st) != 0;
    const std::string save = own ? game_dir : game_dir + "/SAVE", keep = own ? game_dir + ".MONKEY" : game_dir + "/SAVE.MONKEY";
    const std::string snap = "rm -rf '" + keep + "' && cp -r '" + save + "' '" + keep + "'";
    const std::string back_up = "rm -rf '" + save + "' && cp -r '" + keep + "' '" + save + "'";
    if (system(snap.c_str()) != 0) return;
    if (!monkey_boot()) return;
    int last_screen = -1, same_screen = 0;
    for (int r = 0; r < rounds; ++r) {
        if (monkey_input) monkey_input();
        if (!d || screen == Screen::Title || !pt || pt->count < 3) {
            if (++boots > 200 || system(back_up.c_str()) != 0 || !monkey_boot()) break;
            continue;
        }
        // The icon editor and Alter swallow random taps: leave them soon
        if ((screen == Screen::Icon || screen == Screen::Alter || screen == Screen::Effects) && pick(20) == 0) {
            play::back(C);
            continue;
        }
        // MCAMP=n: n in 100 of the exploring turns open the camp (its spells,
        // rest, items, training's screens get the actions)
        if (play::walking() && getenv("MCAMP") && pick(100) < atoi(getenv("MCAMP"))) {
            if (!tap_word('E') && !tap_word('C')) tap_item(pick(menu.count));
            for (int k = 0; k < monkey_settle; ++k) {
                g_now += 20;
                play::tick(g_now, C);
                if (monkey_tick) monkey_tick();
            }
            pcheck::check();
            continue;
        }
        // NFIGHT=n: n in 1000 of the exploring turns boot again and start the
        // saved game's own fight (start_fight: its LOAD MONSTER, FIGHTAT=)
        if (play::walking() && getenv("NFIGHT") && pick(1000) < atoi(getenv("NFIGHT"))) {
            if (system(back_up.c_str()) != 0 || !monkey_boot()) break;
            start_fight();
            continue;
        }
        // NCHEAT=n: n in 100 of the exploring turns open a Cheats tab screen
        if (play::walking() && getenv("NCHEAT") && pick(100) < atoi(getenv("NCHEAT")) && play::cheats_ready()) {
            play::cheat_open(pick(4), C);
            if (monkey_probe) monkey_probe();
            continue;
        }
        // NMODIFY=n: on a training hall's party menu (a hall's script, the
        // Trainer) n in 100 actions go into Modify Character the board's way
        // (and n / 2 in 100 exploring turns open the Cheats tab's Trainer)
        if (monkey_modify && getenv("NMODIFY")) {
            const int n = atoi(getenv("NMODIFY"));
            if (play::walking() && play::cheats_ready() && pick(200) < n) {
                play::cheat_open(3, C);
                continue;
            }
            if (screen == Screen::PartyMenu && (in_game_menu || cheat == Cheat::Trainer) && pick(100) < n) {
                if (monkey_modify() && monkey_probe) monkey_probe();
                continue;
            }
        }
        if (play::walking() && pick(100) < 60) {
            static const play::Act acts[] = {play::Act::Forward, play::Act::Forward, play::Act::Forward, play::Act::TurnLeft,
                                             play::Act::TurnRight, play::Act::TurnAround, play::Act::StepLeft, play::Act::StepRight};
            play::act(acts[pick(8)], C);
            for (int k = 0; k < monkey_settle; ++k) {
                g_now += 20;
                play::tick(g_now, C);
                if (monkey_tick) monkey_tick();
            }
            continue;
        }
        const int a = pick(100);
        static char ring[16][96];
        static int ri = 0;
        {
            static bool told = false;
            snprintf(ring[ri++ % 16], 96, "a %d screen %d fg %d st %d menu [%s%s] vf %d", a, (int)screen, fg ? 1 : 0,
                     fg ? (int)fg->st : -1, menu.prompt, menu.s, (int)view_from);
            if (!told && !fg && view_from == Screen::Fight && (screen == Screen::View || screen == Screen::Items)) {
                told = true;
                printf("  [fight gone under View / Items:]\n");
                for (int k = 0; k < 16; ++k) printf("    %s\n", ring[(ri + k) % 16]);
            }
        }
        if (a < 45 && menu.count > 0) {
            tap_item(pick(menu.count));
        } else if (a < 60) {
            play::tap(pick(320), pick(200), C);             // anywhere on the game screen
        } else if (a < 70) {
            static const play::Act acts[] = {play::Act::Forward, play::Act::TurnLeft, play::Act::TurnRight, play::Act::TurnAround,
                                             play::Act::StepLeft, play::Act::StepRight, play::Act::Area, play::Act::Look};
            play::act(acts[pick(8)], C);
        } else if (a < 78) {
            static const play::Nav navs[] = {play::Nav::Up, play::Nav::Down, play::Nav::Left, play::Nav::Right};
            play::nav(navs[pick(4)], C);
        } else if (a < 82) {
            int x, y;
            if (play::nav_point(&x, &y)) play::tap(x, y, C);
        } else if (a < 86) {
            play::back(C);
        } else if (a < 90 && input_mode != Input::None) {
            play::input_key(pick(3) ? static_cast<char>('A' + pick(26)) : '\n', C);
        } else {
            for (int k = 0; k < 50; ++k) {
                g_now += 20;
                play::tick(g_now, C);
                if (monkey_tick) monkey_tick();
            }
        }
        for (int k = 0; k < monkey_settle; ++k) {
            g_now += 20;
            play::tick(g_now, C);
            if (monkey_tick) monkey_tick();
        }
        if (!d) continue;
        {
            char jk;
            int jn;
            play::journal_request(&jk, &jn);
        }
        // A party member's turn begins: Move offered (unless held or slowed
        // to nothing). Also looked at after navcheck's probe: a turn that
        // began while the probe settled was otherwise first seen after the
        // next action had spent its moves (Death Knights, NMODIFY=60 seed
        // 2: "turn without Move" with the moves the fighter's own Move used)
        auto turn_start_check = [&]() {
            static int last_cur = -1, last_round = -1;
            if (fg && fg->st == FSt::Menu && screen == Screen::Fight && fg->cur >= 0 && fg->cur < fg->b.party_size &&
                (fg->cur != last_cur || fg->b.round != last_round)) {
                last_cur = fg->cur;
                last_round = fg->b.round;
                const auto& f = fg->b.f[fg->cur];
                bool mv = false;
                for (int k = 0; k < menu.count; ++k) if (text::key(menu, k) == 'M') mv = true;
                if (!mv && f.turns == 0 && f.delay != 1) {      // (back from Delay: its moves may be spent)
                    char tx[128];
                    snprintf(tx, sizeof tx, "fight: fighter %d's turn without Move (moves %d, rec move %d)", fg->cur, f.moves,
                             (int)f.rec[0x1A5]);
                    problem(tx);
                    printf("    [round %d surprise %d delay %d attacks %d/%d helpless %d menu %s affects:", fg->b.round, fg->b.surprise, f.delay,
                           f.attacks[0], f.attacks[1], (int)combat::helpless(fg->b, f), menu.s);
                    for (int k = 0; f.n_aff && k < *f.n_aff; ++k) printf(" %02X", f.aff[k][0]);
                    printf("]\n");
                    for (int k = 0; k < 16; ++k) printf("    %s\n", ring[(ri + k) % 16]);
                }
            }
            if (!fg) last_cur = -1;
        };
        // Invariants
        // Fights: at the start every party fighter can walk to an enemy
        // (walls only); on a party member's menu that fighter is in view
        {
            static const void* last_fg = nullptr;
            if (fg && fg != last_fg && fg->b.tables) {
                last_fg = fg;
                const combat::Battle& b = fg->b;
                ++fights_seen;
                for (int i = 0; i < b.party_size; ++i) {
                    const auto& f = b.f[i];
                    if (!f.size) continue;
                    static uint8_t seen[combat::kH][combat::kW];
                    memset(seen, 0, sizeof seen);
                    static int qx[combat::kH * combat::kW], qy[combat::kH * combat::kW];
                    int h = 0, t = 0;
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
                    if (!found && b.n > b.party_size) {
                        char tx[128];
                        snprintf(tx, sizeof tx, "fight in area %d at %d,%d: party fighter %d at %d,%d can't reach an enemy (%d squares)",
                                 d->gs.game_area, d->gs.x, d->gs.y, i, f.x, f.y, t);
                        problem(tx);
                    }
                }
            }
            if (fg && fg == last_fg && getenv("FIGHTSTART")) {
                static const void* told = nullptr;
                if (told != fg) {
                    told = fg;
                    printf("  [fight start: area %d at %d,%d, %d fighters, party %d, view %d,%d, indoors %d]\n", d->gs.game_area,
                           d->gs.x, d->gs.y, fg->b.n, fg->b.party_size, fg->b.vx, fg->b.vy, (int)fg->b.indoors);
                    for (int i = 0; i < fg->b.n; ++i)
                        printf("    f%d at %d,%d size %d moves %d up %d\n", i, fg->b.f[i].x, fg->b.f[i].y, fg->b.f[i].size,
                               fg->b.f[i].moves, (int)fg->b.f[i].up());
                }
            }
            turn_start_check();
            if (!fg) last_fg = nullptr;
            if (fg && fg->st == FSt::Menu && fg->cur >= 0 && fg->cur < fg->b.party_size) {
                const auto& f = fg->b.f[fg->cur];
                if (f.x < fg->b.vx || f.x >= fg->b.vx + 7 || f.y < fg->b.vy || f.y >= fg->b.vy + 7) {
                    char tx[128];
                    snprintf(tx, sizeof tx, "fight: fighter %d's menu with them out of view (%d,%d, view %d,%d)", fg->cur, f.x, f.y,
                             fg->b.vx, fg->b.vy);
                    problem(tx);
                    static int rings = 0;
                    if (rings++ < 4) for (int k = 0; k < 16; ++k) printf("    %s\n", ring[(ri + k) % 16]);
                }
            }
        }
        pcheck::check();
        if (monkey_probe && d && pt) {
            monkey_probe();
            if (d && pt) turn_start_check();
        }
        if (!d || !pt) continue;
        if (pt->count < 0 || pt->count > party::kMaxParty) problem("party size out of range");
        if (pt->count && (pt->selected < 0 || pt->selected >= pt->count)) {
            char t[64];
            snprintf(t, sizeof t, "selected %d of %d (screen %d)", pt->selected, pt->count, (int)screen);
            problem(t);
            pt->selected = 0;
        }
        for (int i = 0; i < pt->count; ++i) {
            const party::Character& m = pt->m[i];
            if (m.n_items < 0 || m.n_items > party::kMaxItems || m.n_affects < 0 || m.n_affects > party::kMaxAffects)
                problem("items / effects count out of range");
        }
        if ((int)screen == last_screen) ++same_screen;
        else {
            same_screen = 0;
            last_screen = (int)screen;
        }
        if (same_screen > 3000 && screen != Screen::Game) {
            char t[160];
            snprintf(t, sizeof t, "screen %d for 3000 actions (menu [%s%s])", (int)screen, menu.prompt, menu.s);
            problem(t);
            printf("  [view_from %d items_direct %d note_held %d]\n", (int)view_from, (int)items_direct, (int)note_held);
            if (fg)
                printf("  [fight st %d round %d cur %d manual %d spell %02X sp_n %d budget %d sel %d count %d]\n", (int)fg->st,
                       fg->b.round, fg->cur, (int)fg->manual, fg->spell, fg->sp_n, fg->pick_budget, menu.selected, menu.count);
            same_screen = 0;
            play::back(C);
        }
        static int last_area = -1;
        if (d->gs.game_area != last_area) {
            last_area = d->gs.game_area;
            printf("  monkey %d: now in area %d\n", r, last_area);
        }
        if (r % (getenv("MEVERY") ? atoi(getenv("MEVERY")) : 1000) == 0)
            printf("  monkey %d: screen %d party %d area %d script %d%s\n", r, (int)screen, pt->count, d->gs.game_area, d->gs.script,
                   fg ? (" fight st " + std::to_string((int)fg->st) + " round " + std::to_string(fg->b.round) + " cur " + std::to_string(fg->cur)).c_str() : "");
        if (getenv("HEAPLOG") && play::walking() && r % 200 == 0) printf("  heap %d: %zu in use (boot %d)\n", r, mallinfo2().uordblks, boots);
    }
    printf("  %d boots, %d fights\n", boots, fights_seen);
    pcheck::report();
}

// ---- memloop (v0.85.5, Tom's 3.2": after a long session the fight's pictures
// stopped loading): ONE session, fight after fight (MON swaps of every area
// file's monsters), the party healed between; the heap in use (mallinfo2)
// printed when back to walking after each - it should stay flat
static size_t heap_in_use() { return mallinfo2().uordblks; }
static void sweep_memloop(int rounds)
{
    using namespace play;
    if (!boot()) return;
    size_t first = 0, last = 0;
    for (int r = 0; r < (rounds > 0 ? rounds : 60); ++r) {
        if (!d || !pt || pt->count == 0) {
            problem("party gone");
            return;
        }
        for (int i = 0; i < pt->count; ++i) {             // healed, back on their feet
            party::Character& m = pt->m[i];
            m.rec[0x1A4] = m.rec[0x78];
            m.rec[0x195] = party::Okay;
            m.rec[0x196] = 1;
        }
        const int area = 1 + r % 9, id = 1 + (r * 7) % 40;
        if (!start_fight(area, id, 3)) {
            pump(20000);
            continue;
        }
        pump();
        for (int k = 0; k < 200 && !play::walking(); ++k) {     // (treasure, results: tapped through)
            play::tap(2, 2, C);
            pump(2000);
        }
        const size_t h = heap_in_use();
        if (!first) first = h;
        last = h;
        printf("  memloop %d: MON%d #%d, heap in use %zu (%+ld since the first)\n", r, area, id, h, (long)h - (long)first);
    }
    printf("  memloop: grew %ld bytes over the run\n", (long)last - (long)first);
}

// ---- behaviour checks (CLAUDE.md "Game testing"): what each thing DOES,
// against what the original does (the rules, the program's tables, the
// coab facts - claude/behaviour_facts.md), never against our own code.
// Build with -DCYD_TEST_HOOKS (the die hook) and -DBEHAVE_<PART> for the
// parts wanted: CLASSES, ITEMS, SPELLS, MONSTERS, EVENTS, SAVES, POOL (GAME=1),
// SECRET (GAME=3).
#ifdef CYD_TEST_HOOKS
static int b_pass = 0, b_fail = 0;
// One check: "PASS part: what - detail" / "FAIL ..."; a failure counts as a problem
static bool expect(const char* part, const char* what, bool ok, const char* fmt = "", ...) __attribute__((format(printf, 4, 5)));
static bool expect(const char* part, const char* what, bool ok, const char* fmt, ...)
{
    char detail[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(detail, sizeof detail, fmt, ap);
    va_end(ap);
    // TOGGLEMAP=1: the switches the engine asked since the last check (F = Game Fix by
    // its number, A = AD&D 1E Rule bit, E = Enhancement bit) - the toggle checks' map
    char sw[300] = "";
    static const bool map = getenv("TOGGLEMAP") != nullptr;
    if (map) {
        int n = 0;
        for (int k = 0; k < rules::kFixCount; ++k)
            if (rules::test::seen_fix.has(k)) n += snprintf(sw + n, sizeof sw - n, "%sF%d", n ? "," : " [sw ", k);
        for (int b = 0; b < 16; ++b)
            if (rules::test::seen_adnd >> b & 1) n += snprintf(sw + n, sizeof sw - n, "%sA%x", n ? "," : " [sw ", 1 << b);
        for (int b = 0; b < 8; ++b)
            if (rules::test::seen_enh >> b & 1) n += snprintf(sw + n, sizeof sw - n, "%sE%d", n ? "," : " [sw ", 1 << b);
        if (n) snprintf(sw + n, sizeof sw - n, "]");
        rules::test::seen_fix = rules::FixSet{};
        rules::test::seen_adnd = 0;
        rules::test::seen_enh = 0;
    }
    printf("%s %s: %s%s%s%s\n", ok ? "PASS" : "FAIL", part, what, detail[0] ? " - " : "", detail, sw);
    if (ok) ++b_pass;
    else {
        ++b_fail;
        ++problems;
    }
    return ok;
}
// The dice: as usual, all highest, all lowest, or these faces in turn (1-based;
// when they run out: as usual)
static int b_dice_mode = 0;                 // 0 usual, 1 highest, 2 lowest, 3 middle (a d6's 3)
static std::vector<int> b_faces;
static size_t b_face_at = 0;
static int b_die(int n)
{
    if (b_face_at < b_faces.size()) {
        const int f = b_faces[b_face_at++];
        return f - 1 < n ? f - 1 : n - 1;
    }
    if (b_dice_mode == 1) return n - 1;
    if (b_dice_mode == 2) return 0;
    if (b_dice_mode == 3) return (n - 1) / 2;
    return -1;
}
static void dice_usual() { b_dice_mode = 0; b_faces.clear(); b_face_at = 0; create::g_die_hook = b_die; }
static void dice_high() { dice_usual(); b_dice_mode = 1; }
static void dice_low() { dice_usual(); b_dice_mode = 2; }
[[maybe_unused]] static void dice_mid() { dice_usual(); b_dice_mode = 3; }
static void dice_faces(std::initializer_list<int> f) { dice_usual(); b_faces.assign(f); }
#endif

#ifdef BEHAVE_CLASSES
#include "behave_classes.inc"
#endif
#ifdef BEHAVE_ITEMS
#include "behave_items.inc"
#endif
#ifdef BEHAVE_SPELLS
#include "behave_spells.inc"
#endif
#ifdef BEHAVE_MONSTERS
#include "behave_monsters.inc"
#endif
#ifdef BEHAVE_EVENTS
#include "behave_events.inc"
#endif
#ifdef BEHAVE_SAVES
#include "behave_saves.inc"
#endif
#ifdef BEHAVE_POOL
#include "behave_pool.inc"
#endif
#ifdef BEHAVE_SECRET
#include "behave_secret.inc"
#endif
#if defined(BEHAVE_DARKNESS) || defined(BEHAVE_TREASURES)
#include "behave_darkness.inc"
#endif
#ifdef BEHAVE_GATEWAY
#include "behave_gateway.inc"
#endif
#ifdef BEHAVE_CHAMPIONS
#include "behave_champions.inc"
#endif
#ifdef BEHAVE_DEATHKNIGHTS
#include "behave_deathknights.inc"
#endif
#ifdef BEHAVE_QUEEN
#include "behave_queen.inc"
#endif
#ifdef BEHAVE_MATRIX
#include "behave_matrix.inc"
#endif
#ifdef BEHAVE_LEVELS
#include "behave_levels.inc"
#endif
#ifdef BEHAVE_FEATURES
#include "behave_features.inc"
#endif
#ifdef BEHAVE_ECONOMY
#include "behave_economy.inc"
#endif
#ifdef BEHAVE_TOGGLES
#include "behave_toggles.inc"
#endif
#ifdef BEHAVE_ROUND4
#include "behave_round4.inc"
#endif

#ifdef CYD_TEST_HOOKS
#include "fx_check.inc"
#include "fight_fuzz.inc"
#endif
#include "camp_fuzz.inc"
#include "nav_check.inc"
#ifdef CYD_TEST_FLASH
#include "flash_check.inc"
#endif

int main(int argc, char** argv)
{
    play::load_begins = false;          // (Pool: the loaded party at the party menu, to work on)
    setvbuf(stdout, nullptr, _IOLBF, 0);    // (a crash's report keeps the lines before it)
    if (argc < 3) {
        printf("sweep <game folder> <mode> [arg]\n");
        return 1;
    }
    game_dir = argv[1];
    while (game_dir.size() > 1 && game_dir.back() == '/') game_dir.pop_back();
    pc::card_root() = game_dir.substr(0, game_dir.rfind('/'));
    const std::string mode = argv[2];
    const int arg = argc > 3 ? atoi(argv[3]) : 0;
#ifdef CYD_TEST_HOOKS
    if (getenv("FCHECK")) fc::install();        // (FCHECK=1: the fight checker / FCACTLOG trace in any mode)
    // The toggle checks: FIXOFF / ADNDOFF / ENHOFF (hex masks) hold those switches off
    // whatever the checks set (FIXOFF bit k = Game Fix k; "all" = every one)
    {
        auto mask = [](const char* v) -> uint64_t { return !v ? 0 : !strcmp(v, "all") ? ~0ull : strtoull(v, nullptr, 16); };
        rules::test::off_fix = rules::fix_mask(getenv("FIXOFF"));
        rules::test::off_adnd = static_cast<uint16_t>(mask(getenv("ADNDOFF")));
        rules::test::off_enh = static_cast<uint8_t>(mask(getenv("ENHOFF")));
        if (getenv("FIXLIST")) {
            for (int k = 0; k < rules::kFixCount; ++k)
                printf("F%d %s games %03x\n", k, rules::fix_info(k).name, rules::fix_info(k).games);
            for (int k = 0; k < rules::kAdndCount; ++k)
                printf("A%x %s games %03x\n", rules::adnd_info(k).bit, rules::adnd_info(k).name, rules::adnd_info(k).games);
        }
    }
#endif
    if (mode == "spells") sweep_spells();
    else if (mode == "campspells") sweep_campspells();
    else if (mode == "visible") sweep_visible();
    else if (mode == "monsters") sweep_monsters(arg);
    else if (mode == "items") sweep_items(argc > 3 ? argv[3] : "items.bin");
    else if (mode == "testchars") sweep_testchars();
    else if (mode == "classes") sweep_classes();
    else if (mode == "combatif") sweep_combatif();
    else if (mode == "events") sweep_events(arg);
    else if (mode == "saveload") sweep_saveload();
    else if (mode == "session") sweep_session();
    else if (mode == "memloop") sweep_memloop(arg);
    else if (mode == "campfuzz") cfz::run(static_cast<unsigned>(arg ? arg : 1), argc > 4 ? atoi(argv[4]) : 3000);
    else if (mode == "navcheck") {
        rnd.seed(static_cast<unsigned>(arg ? arg : 1));
        boot_probe = [] { nvc::no_select = true; nvc::probe(); nvc::no_select = false; };
        monkey_probe = nvc::probe;
        monkey_modify = nvc::enter_modify;
        sweep_monkey(argc > 4 ? atoi(argv[4]) : 5000);
        nvc::report();
    }
#ifdef CYD_TEST_FLASH
    else if (mode == "flashcheck") {
        rnd.seed(static_cast<unsigned>(arg ? arg : 1));
        if (getenv("READTIME") && atoi(getenv("READTIME")) == 0) {
            play::opts.read_time = false;
        }
        monkey_tick = flash::tick;
        monkey_settle = 75;
        monkey_input = flash::input;
        monkey_modify = nvc::enter_modify;
        sweep_monkey(argc > 4 ? atoi(argv[4]) : 5000);
        flash::report();
    }
#endif
    else if (mode == "monkey") {
        rnd.seed(static_cast<unsigned>(arg ? arg : 1));
        sweep_monkey(argc > 4 ? atoi(argv[4]) : 20000);
    }
#ifdef CYD_TEST_HOOKS
    else if (mode == "effects") sweep_effects();
    else if (mode == "fightfuzz") sweep_fightfuzz(static_cast<unsigned>(arg ? arg : 1), argc > 4 ? atoi(argv[4]) : 1000);
    else if (mode == "behave") {
        // (each part: a function of its own .inc; argv[3] = one part's name, or all)
        const std::string only = argc > 3 ? argv[3] : "";
        auto want = [&](const char* p) { return only.empty() || only == p; };
        (void)want;
#ifdef BEHAVE_CLASSES
        if (want("classes")) behave_classes();
#endif
#ifdef BEHAVE_ITEMS
        if (want("items")) behave_items();
        if (only == "itemtest") behave_itemtest();         // (the ITEMTEST characters: only when asked)
#endif
#ifdef BEHAVE_SPELLS
        if (want("spells")) behave_spells();
#endif
#ifdef BEHAVE_MONSTERS
        if (want("monsters")) behave_monsters();
#endif
#ifdef BEHAVE_EVENTS
        if (want("events")) behave_events();
#endif
#ifdef BEHAVE_SAVES
        if (want("saves")) behave_saves();
#endif
#ifdef BEHAVE_POOL
        if (want("pool")) behave_pool();
#endif
#ifdef BEHAVE_SECRET
        if (want("secret")) behave_secret();
#endif
#ifdef BEHAVE_DARKNESS
        if (want("darkness")) behave_darkness();
#endif
#ifdef BEHAVE_GATEWAY
        if (want("gateway")) behave_gateway();
#endif
#ifdef BEHAVE_CHAMPIONS
        if (want("champions")) behave_champions();
#endif
#ifdef BEHAVE_DEATHKNIGHTS
        if (want("deathknights")) behave_deathknights();
#endif
#ifdef BEHAVE_QUEEN
        if (want("queen")) behave_queen();
#endif
#ifdef BEHAVE_MATRIX
        if (want("matrix")) behave_matrix();
#endif
#ifdef BEHAVE_LEVELS
        if (want("levels")) behave_levels();
#endif
#ifdef BEHAVE_ECONOMY
        if (want("economy")) behave_economy();
#endif
#ifdef BEHAVE_FEATURES
        if (want("features")) behave_features();
#endif
#ifdef BEHAVE_TOGGLES
        if (want("toggles")) behave_toggles();
#endif
#ifdef BEHAVE_ROUND4
        if (want("rules4")) behave_round4();
#endif
#ifdef BEHAVE_TREASURES
        if (want("treasures")) behave_darkness();       // (Darkness's checks, Treasures' oracles)
#endif
        create::g_die_hook = nullptr;
        printf("== behaviour: %d passed, %d failed\n", b_pass, b_fail);
    }
#endif
#ifdef BEHAVE_EVENTS
    else if (mode == "events_dump") behave_events_dump(argc > 3 ? argv[3] : "events_state.txt");
#endif
    else printf("no mode %s\n", mode.c_str());
    play::close();
    printf("== %d problems\n", problems);
    return problems ? 2 : 0;
}
