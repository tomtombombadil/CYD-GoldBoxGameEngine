// The ECL script machine: runs the games' area scripts (Curse first).
//
// Plain C++ (no Arduino), host-tested in tools/host_tests/test_dax.cpp.
// Behaviour learned from coab (Curse of the Azure Bonds); own code.
//
// Memory the scripts see (16-bit addresses):
//   0x4B00-0x4EFF  area data, a word each (0x4BC5 map block, 0x4BC6-0x4BCC
//                  the clock, 0x4BE6 in a 3D area, 0x4BF0 / 0x4BF1 the last
//                  square, 0x4BF2 the last script block, 0x4BFB area view
//                  blocked, 0x4BFC game speed, 0x4BFD / 0x4BFE outdoor /
//                  indoor sky colour, 0x4C00-0x4C20 per-script variables)
//   0x7A00-0x7BFF  a table, a word each
//   0x7C00-0x7FFF  more game data, a word each; some addresses read the
//                  selected character instead (party::script_value; no
//                  party: 0x7D00 = 0, "no character"), 0x7F3E party size
//                  0x7EC9 >= 0xFF: the party doesn't move this step
//                  0x7ECA search flags, 0x7EE1 head picture, 0x7F12 area,
//                  0x7F22 / 24 / 26 > 0x80: load wall set 1 / 2 / 3
//   0x8000-0x9DFF  the script itself, a byte each
//   0xC04B / 0xC04C / 0xC04D  party x, y, facing (0-3 = N E S W)
//   0xC04E / 0xC04F  wall type ahead, the square's roof flags
// Operands: code 0 = a byte, 2 = a word, 1 / 3 = memory at an address,
// 0x80 = a packed string (3 bytes = four 6-bit characters, 1-26 = A-Z,
// 32-63 as ASCII, 0 skipped), 0x81 = a string in memory.
//
// The machine runs until the script stops (EXIT / RETURN with nothing to
// return to), switches script (NEWECL) or needs the player (text being
// printed, a menu, a pause). The front end then shows it and calls resume()
// or answer(). Everything that needs a party (combat, treasure, checks on
// characters) is logged and passed over for now.
#pragma once

#include <cstddef>
#include <cstdint>

#include "ecl.h"
#include "items.h"
#include "party.h"

namespace ecl {
#ifdef CYD_TEST_HOOKS
// (tests: told of every instruction as it runs - address, opcode, the first two operands' values; the
// playsim's ECLTRACE=1)
extern void (*g_insn_hook)(unsigned at, int op, unsigned a, unsigned b);
#endif

constexpr uint32_t kCodeSize = 0x1E00;
constexpr int kMaxStrings = 16;
constexpr int kMaxInput = 40;       // INPUT STRING: characters the player may type

// Treasures of the Savage Frontier: its scripts load into a 14,001-byte
// buffer (0x8000-0xB6B0; GAME.OVR 0x7354 +0x2FA)
constexpr uint32_t kTreasuresCodeSize = 0x36B1;

struct GameState {
    uint8_t  area1[0x800] = {};
    uint8_t  area2[0x800] = {};
    uint8_t  table[0x400] = {};
    uint32_t code_len = 0;
    uint8_t  script = 0;            // the ECL block running
    uint8_t  game_area = 2;         // ECL<n>, GEO<n> ... files
    int      x = 7, y = 13, dir = 0;  // dir 0, 2, 4, 6
    uint8_t  wall_ahead = 0, roof = 0;
    uint8_t  sq_bits = 0;           // (the Dark Queen's 0x3D: OpSet::queen_sq)
    bool     moved = false;          // a script set the position
    // The script's bytes: kCodeSize, or more when the state was made by
    // new_game_state with a bigger room (the array runs on past its end
    // into that room - code stays the last member)
    uint32_t code_cap = kCodeSize;
    uint8_t  code[kCodeSize] = {};
};
// A game state on the heap with room for `cap` script bytes (Treasures:
// kTreasuresCodeSize; nullptr: no memory); free_game_state lets it go
GameState* new_game_state(uint32_t cap);
void free_game_state(GameState* g);
// The script's bytes, all code_cap of them (taken from the state's own
// address: the room past the array's end belongs to the same block)
inline uint8_t* code_of(GameState& g) { return reinterpret_cast<uint8_t*>(&g) + offsetof(GameState, code); }
inline const uint8_t* code_of(const GameState& g)
{
    return reinterpret_cast<const uint8_t*>(&g) + offsetof(GameState, code);
}

// What the machine asks the front end for
enum class Wait : uint8_t {
    None,
    Print,        // text(): print it (clear first if clear()), then resume()
    Menu,         // items: a menu on the menu line, answer(index)
    ListMenu,     // prompt + items as a list in the text area, answer(index)
    Number,       // answer(number), up to 65535 (typed on the menu line)
    String,       // answer_string(text), up to kMaxInput characters
    Pause,        // pause_ms(), then resume()
    Shop,         // COMBAT with the shop flag: the shop's goods are ground(); resume() when the party leaves
    Temple,       // COMBAT with the temple flag: the temple (healing); resume() when the party leaves
    PartyMenu,    // PROGRAM 0: the party menu (training halls); resume() at BEGIN Adventuring
    Combat,       // COMBAT with monsters loaded: the fight (the result in 0x7EC7); resume() after it
    Treasure,     // COMBAT with none: the after-fight step (treasure the script set out); resume() after
    Who,          // WHO: prompt() + "Select" over the party list; answer(member) - it's selected
    Key,          // "press <enter>/<return> to continue" on the menu line; resume() on any key
    Camp,         // PROGRAM 9: the camp; resume() when the party breaks camp (the script has ended)
    Vault,        // COMBAT with Secret's vault word set: its vault (VAULT.DAT); resume() when the party leaves
    Won,          // PROGRAM 8: the game won - the ending, then the party menu (the script has ended; Pool: the ending, then resume())
    Luck,         // Treasures' PROGRAM 3: a LUCK.DAX text (news / the crown's end), page by page; resume() after
    ShipRest,     // Treasures' PROGRAM 4: the party heals itself on the way (Fix, then a rest); resume() after
    Finale,       // the Dark Queen's PROGRAM 1: its ending's picture show (its song started); resume() after
    Movie,        // PROGRAM 1 with program_movie: VACE's FINAL movie (vace.h), then resume()
    Quit,         // PROGRAM 2 with program_quit: the game ends (the original quits to DOS; the script has ended)
};

enum class Stop : uint8_t { Running, Waiting, Stopped, NewScript, Error };

constexpr int kMaxDamageLines = 16;  // DAMAGE: lines at most
constexpr int kSpriteOver = 0x100;   // Host::sprite: over the screen as it is (no view redrawn)

class Host {
public:
    virtual ~Host() = default;
    // Loads ECL block `block` of the current area into code (kCodeSize max,
    // without its 2-byte header). False if it isn't there.
    virtual bool load_script(int block, uint8_t* code, uint32_t* len) = 0;
    virtual void load_map(int geo_block) = 0;
    virtual void load_walls(int set, int block) = 0;    // block < 0: none
    virtual void picture(int id, int head) = 0;         // id 0xFF: back to the view
    virtual void redraw() = 0;                          // the 3D view again (a picture goes), position
    virtual void clear_box() { redraw(); }              // the exploring frame again, the picture kept
    virtual void anim_step() {}                         // the event picture's next frame (CALL 6803)
    virtual void square() {}                            // the square's flags and wall ahead again (Gateway's CALL C01E / C01A)
    // Encounters: the wall type on side `dir` of square (x, y) (0 = none),
    // to see how far the party can see; and a monster's sprite (SPRITn
    // block `id`) drawn in a freshly drawn 3D view, `distance` 0-2 away
    virtual int wall_type(int x, int y, int dir) { (void)x; (void)y; (void)dir; return 1; }
    // (distance | kSpriteOver: drawn over the screen as it is - Pool's
    // wilderness, the first time)
    virtual void sprite(int id, int distance) { (void)id; (void)distance; }
    // TREASURE: the items of ITEM<area> block `block` (shop goods, a
    // treasure) added to g
    virtual void load_items(int block, items::Ground& g) { (void)block; (void)g; }
    // TREASURE 0x80 + n: n random items added to g
    virtual void random_items(int n, items::Ground& g) { (void)n; (void)g; }
    // LOAD MONSTER: `copies` (0 = 1) of MON<area> block `id` for the next
    // fight, its CPIC<area> icon block; CLEARMONSTERS: none
    virtual void load_monster(int id, int copies, int icon) { (void)id; (void)copies; (void)icon; }
    virtual void clear_monsters() {}
    // CALL 0x8000 / 0x8001 (Curse / Pool's arena): the selected member alone
    // in the next fight - against a copy of itself ("ROLF") when `rolf`
    virtual void duel(bool rolf) { (void)rolf; }
    // The k-th monster loaded for the next fight (its own copy's record),
    // nullptr past them: the original's LOAD MONSTER puts them at the end of
    // the party's list, so LOAD CHARACTER can select them
    virtual uint8_t* monster_record(int k) { (void)k; return nullptr; }
    // ADD NPC: MON<area> block `id` (record, effects, items; CPIC icon) joins
    // the party at its end and is selected; false when it can't (full)
    virtual bool add_npc(int id) { (void)id; return false; }
    // The party changed (items gone, a member gone, damage): their values
    // worked out again, the party list drawn again
    virtual void party_changed() {}
    // Pool: the screen redrawn by its state (00BA:27D9 - the frame, the 3D
    // view or the wilderness map, the party list)
    virtual void redraw_by_state() {}
    // DAMAGE killed the whole party ("The entire party is killed!" shown)
    virtual void party_killed() {}
    virtual void party_healed() {}              // Treasures' PROGRAM 5: everyone made well (play.cpp program_heal)
    // A sound effect (the games' sound numbers; CALL B200 - a step, or the
    // fireball's roar when the script set 0x03DE to 10)
    virtual void sound(int id) { (void)id; }
    // Darkness's SOUND v (op 0x2C): effect v in the game's own numbering
    // (2-14 asked; the game plays 2-12)
    virtual void game_sound(int v) { sound(v); }
    // SOUND 0x80 + n (Darkness, Treasures, Death Knights) / Gateway's CALL
    // B200 with 0x03DE 0x80 + n: the game's song n (music_facts.md)
    virtual void music(int n) { (void)n; }
    // Darkness: LOAD FILES' look (WALLDEF1 / 8X8D1 / BACK1 block n at once),
    // JOURNAL n (the engine shows entry n when wanted), SHOP n's goods (DS
    // tables of ITEM0 rows) and TREASURE's items (an ITEM0 row: 0xFF a
    // random one), the frame's style (BORDERS block)
    virtual void load_look(int look) { (void)look; }
    virtual void journal(int n) { (void)n; }
    virtual void shop_items(int n, items::Ground& g) { (void)n; (void)g; }
    virtual void item_row(int row, items::Ground& g) { (void)row; (void)g; }
    virtual void style(int v) { (void)v; }
    // Treasures: the overland's season colours to read again (game byte 0x41)
    virtual void season() {}
    // Darkness / Treasures: the clock's years made every member `years`
    // older (advance_clock)
    virtual void age_party(int years) { (void)years; }
    // Treasures (op 0x42): WALLDEF1 block `block` into wall slot `slot`
    // (0-2) and on, with its own 8X8D1 tiles; block < 0 empties the slot
    virtual void load_slot(int slot, int block) { (void)slot; (void)block; }
    virtual void clear_text() {}                        // the text window emptied
    virtual void slots_done() {}                        // (after a LOAD 3D's slots: their tiles)
    virtual void log(const char* what) = 0;
};

// The Dark Queen's DAMAGE after a save (OpSet::queen_damage): the points
// taken (-1: none) - made or not, the flags (0x10), the whole dice,
// `swapped` the whole party's / a random one's branch, `fixes` the Game Fixes
int queen_damage(bool made, int flags, int dmg, bool swapped, bool fixes);
// ... and its DAMAGE's one-target roll (0x83D0): what the target's hooks
// (event 0x10) add, `sel` the selected one standing as the attacker; *miss
// when the Magical Cloak takes the blow (marked used). `roll` the d20 (20
// as 100) and `rounds` the fight round count byte [0xAE4C] (0 before any
// fight): with that 0 and the roll made exactly 0 by the hooks before it
// the cloak is made fresh instead (round 17)
int queen_target_hooks(party::Character& tg, const party::Character& sel, bool fixes, bool* miss, int roll = 1,
                       int rounds = 1);

class Vm {
public:
    Vm(GameState& s, Host& h, const OpSet& set) : s_(s), h_(h), set_(set) {}

    // Reads the loaded block's 5 entry points and resets the machine's
    // per-script state (as the games do on a new script).
    bool init_script(bool reload = false);
    uint16_t entry(int i) const { return entry_[i]; }   // 0 step, 1 search, 2 pre-camp, 3 camp, 4 first

    // The party the scripts see (nullptr: none)
    void set_party(party::Party* p) { party_ = p; }
    // The effects that double / halve a member's speed (the encounter menu's
    // fleeing: the party's slowest); 0: none
    void set_move_affects(uint8_t haste, uint8_t slow)
    {
        haste_ = haste;
        slow_ = slow;
    }
    // Its own words (ScriptWord order; nullptr / missing: said empty)
    void set_words(const char* const* w) { words_ = w; }
    // Treasure and shop goods the scripts set out (TREASURE)
    void set_ground(items::Ground* g) { ground_ = g; }
    // The scripts' random numbers start from this (as the originals'
    // Randomize: the clock). Never 0 - the generator would stay at 0.
    void seed(uint32_t s) { rng_ = s ? s : 0x2545F491; }
    bool monsters() const { return monsters_; }
    // An arena fight arranged (CALL 0x8000 / 0x8001) for the next COMBAT
    // (the original's flag, cleared after that fight or by a load)
    bool arena() const { return duel_; }
    bool in_damage() const { return dmg_at_ >= 0; }   // (a DAMAGE's lines / key wait under way)
    void end_arena() { duel_ = false; }
#ifdef CYD_TEST_HOOKS
    void test_set_monsters(bool v) { monsters_ = v; }     // (tests: a dumped state put back)
#endif
    // How far apart the two sides start a fight (map squares): the
    // encounter's distance, no further than the party can see
    // Darkness's SETUP MONSTER sides (DS 0xAEE8, set only there - ovr 0x562):
    // bits 0-3 north, east, south, west; 0 = ahead of the party
    uint8_t fight_sides() const { return enc_.sides; }
    int fight_distance() const
    {
        // (Pool: its game word 0x7EC1, as its scripts left it - ovr11 +0x1A44)
        if (set_.pool_map) return get(0x7EC1) & 0xFF;
        const int s = sight();
        return enc_.distance < s ? enc_.distance : s;
    }

    Stop run(uint16_t address);
    Stop resume();
    // A dry run (the Companion map's secret doors - Tom, 2026-11-22: "check if a wall appears to be a wall but
    // allows movement through it"): begin_probe saves the scripts' memory and the machine's place; probe runs
    // a script from `address` with only the instructions that can't reach outside it (jumps, compares,
    // arithmetic, SAVE, GETTABLE, AND / OR) until it ends - 1: it set the "no move" word 0x7EC9 to 0xFF, 0:
    // it didn't, -1: it went somewhere a dry run can't follow (a print, a menu, a fight, a character's
    // record, ...); probe_restore puts memory back as begin_probe found it (call it after each probe),
    // end_probe the same and lets the saved copy go. Only while no script is running or waiting.
    bool begin_probe();
    int  probe(uint16_t address, bool walk = false);     // (walk: prints passed over, a menu's first answer)
    // What a walking probe's prints said: 1 "UP", 2 "DOWN", 4 "STAIR..." (bits)
    uint8_t probe_said() const { return probe_said_; }
    // The instruction a probe stopped at (0: it ended, or stopped otherwise) - NEWECL 0x20: the step leaves the map
    uint8_t probe_stop_op() const { return probe_stop_op_; }
    bool byte_map() const { return set_.byte_map; }
    void probe_restore();
    void end_probe();
    Stop answer(int value);
    Stop answer_string(const char* text);
    // Pool's main loop start (a load; ovr4 +0x32F8): the redraw to do (DS
    // 0x4432) - once both LOAD FILES and LOAD PIECES have run (0x4434 /
    // 0x4433) or, in a 3D area, after the first run (pool_redraw_done)
    void pool_main_start() { pool_redraw_ = true; pool_lf_ = 0; }
    void pool_redraw_done() { pool_redraw_ = false; }

    Wait wait() const { return wait_; }
    const char* text() const { return text_; }
    bool clear() const { return clear_; }
    // Pool's parchment runes on the Print waiting (font glyphs; 0: none) and
    // their word ("" when no word of the script's fits)
    int runes(const uint8_t** cells) const { *cells = runes_; return wait_ == Wait::Print ? n_runes_ : 0; }
    const char* runes_word() const { return rune_text_; }
    int items() const { return n_items_; }
    const char* item(int i) const { return i >= 0 && i < n_items_ ? item_[i] : ""; }
    const char* prompt() const { return prompt_; }
    uint32_t pause_ms() const { return pause_ms_; }
    bool new_script() const { return new_script_; }

    uint16_t get(uint16_t addr) const;
    // Darkness: the scripts' memory as bytes / words (byte_map); `addr` in
    // its own places (get / set turn Curse's into them)
    uint16_t dk_read(uint16_t addr, int size) const;
    void dk_write(uint16_t addr, uint16_t v, int size);
    static uint16_t dk_addr(uint16_t curse);
    // Death Knights (OpSet::curse_bytes): a byte at each of Curse's
    // addresses; Darkness's game block places (1-0x400) the engine's
    // Darkness code names are turned into Death Knights' own
    uint16_t dkk_read(uint16_t addr, int size) const;
    void dkk_write(uint16_t addr, uint16_t v, int size);
    static uint16_t dkk_addr(uint16_t darkness);
    // Pool of Radiance's 3D view colours as the scripts set them (0xC059
    // the floor's, 0xC05F the line's and band's; screen_facts.md 4)
    uint8_t view_byte(int i) const { return view_bytes_[i & 1]; }
    void set(uint16_t addr, uint16_t v);
    bool flag(int i) const { return flags_[i]; }
    // A fight's end leaves the compare flags in Treasures: all cleared, then
    // "=" or "<>" (GAME.OVR 0x6645 - its scripts go "COMBAT, IF <>, GOTO")
    // (the Dark Queen clears only the first four: n = 4)
    void fight_flags(bool equal, int n = 6)
    {
        for (int i = 0; i < n && i < 6; ++i) flags_[i] = false;
        flags_[equal ? 0 : 1] = true;
    }
    uint16_t pc() const { return pc_; }
    // Game time: adds `amount` to clock slot `slot` (0x4BC6 + slot) with
    // carries (slot 1 = minutes, 2 = ten minutes, 3 = hours ...)
    void advance_clock(int slot, int amount);
    // The Dark Queen's fight round count (DQK.EXE [0xAE4C], a byte: 0 at a
    // fight's set-up 0x2DAE1, + 1 as each round starts 0x23389; 0 before
    // any fight) - DAMAGE's cloak reads it
    void queen_rounds(int n) { q_rounds_ = static_cast<uint8_t>(n); }
    void queen_round() { ++q_rounds_; }
    // Minutes the clock moved since the last call (effects run out by them)
    int take_minutes()
    {
        const int m = minutes_;
        minutes_ = 0;
        return m;
    }
#ifdef CYD_TEST_HOOKS
    // (the tests: every minute the clock has moved - effects follow it)
    long minutes_all() const { return minutes_all_; }
#endif

#ifdef CYD_TEST_HOOKS
    void test_coins_done() { coins_done(); }    // (behave economy K2: a script's end without a script)
#endif
private:
    struct Op {
        uint8_t code, low, high;
        uint16_t word() const { return static_cast<uint16_t>(low | high << 8); }
        int str = -1;               // string slot
    };
    bool operands(int n, Op* out);
    void put(const Op& o, uint16_t v);          // a result written where the operand says (its size)
    bool dk_step(Stop& r);                      // Darkness's own opcodes (true: done)
    void find_item_words(const Op* o, bool destroy);    // FIND / DESTROY ITEM by type and name words
    int  dest_size_ = 2;                        // (Darkness: an answer's size)
    Wait dk_then_ = Wait::None;                 // (Darkness: what waits after a text - JOURNAL's key, WHAT MENU's menu)
    char dk_text_[64] = {};
    const char* dk_items_[2] = {};
    void to_map(Op& o) const;
    uint16_t target(const Op& o) const;
    uint16_t value(const Op& o) const;
    const char* string_of(const Op& o) const;
    uint8_t byte_at(uint32_t p) const { return p < s_.code_cap ? code_of(s_)[p] : 0; }
    Stop step();
    void skip_next();
    void compare(uint16_t a, uint16_t b);
    void store_string(uint16_t addr, const char* text);
    void read_string(uint16_t addr, char* out, size_t cap) const;
    void stop_script();
    Stop wait_for(Wait w);
    void add_string(const char* src, size_t n, bool packed);
    // Encounters (SETUP MONSTER, APPROACH, ENCOUNTER MENU)
    bool open_ground() const;           // (Darkness / Treasures: no 3D view here, or Treasures' overland)
    int  sight() const;                 // squares the party can see ahead (0-2)
    bool show_encounter();              // true: the picture is due after a short pause
    void reset_encounter();
    void pool_enc_words();              // (Pool: the encounter's range / distance in its game words)
    Stop encounter_step();              // the encounter menu, after a wait
    uint32_t game_delay() const;

    GameState& s_;
    Host& h_;
    party::Party* party_ = nullptr;
    uint8_t haste_ = 0, slow_ = 0;
    uint16_t sound_kind_ = 0;          // what the scripts wrote to 0x03DE (CALL B200's sound)
    uint8_t  view_bytes_[2] = {0x41, 0x09};   // Pool: 0xC059 / 0xC05F, the 3D view's floor / line (each area's start)
    const char* const* words_ = nullptr;
    const char* word(int i) const { return words_ && words_[i] ? words_[i] : ""; }
    // The selected character: LOAD CHARACTER's (put back at EXIT / PROGRAM),
    // one it didn't find (0x7D00 reads 0 once), the writes of 0 to 0x7C00 /
    // 0x7D00 that let LOAD CHARACTER + 0x80 remove a member
    int  start_sel_ = 0;
    bool    pool_redraw_ = false;       // Pool: DS 0x4432
    uint8_t pool_lf_ = 0;               // Pool: LOAD FILES (1) / LOAD PIECES (2) run since (0x4434 / 0x4433)
    int  sel_mon_ = -1;                 // LOAD CHARACTER chose loaded monster k (-1: a member)
    uint8_t* sel_rec() const { return sel_mon_ >= 0 ? h_.monster_record(sel_mon_) : nullptr; }
    bool restore_ = false;
    // Pool's [0x4431]: LOAD FILES / LOAD PIECES ran since the block began
    // (a NEWECL or a load clears it) - its CALL 0x2C90 redraws only then
    bool view_set_ = false;
    // Pool's [0x84E3]: a monster's sprite is on the view (until the view is
    // drawn again) - its SPRITE OFF redraws the view only then
    bool sprite_up_ = false;
    mutable bool not_found_ = false;
    // Game Fixes' coins (OpSet::five_coins): the members whose coins the
    // running script has looked at or written (a bit each) - each made the
    // highest coins at its first look, all of them again when it ends
    mutable uint16_t coins_seen_ = 0;
    void coins_touch(uint16_t a, bool write) const;
    uint16_t krynn_coin_code(uint16_t off) const;
    void coins_done();
    bool cleared_name_ = false, cleared_status_ = false;
    void restore_selected();
    void party_size();
    uint8_t roll(int sides, int n);
    uint32_t rnd(uint32_t n);
    // DAMAGE's lines, said one by one (then "press <enter>"); the party killed
    struct DmgLine {
        uint8_t who;
        uint8_t amount;
        bool    dies;
        uint8_t hp = 0, st = 0, inc = 0;   // (Pool: the member's HP / health / in-fight after this hit)
    } dmg_[kMaxDamageLines] = {};
    bool dmg_stepwise_ = false;         // (Pool: each hit's HP put in once its line is printed)
    int  dmg_pending_ = -1;             // (the line printed last, its hit not yet put in)
    char dmg_text_[64] = {};
    int  n_dmg_ = 0, dmg_at_ = -1;
    bool xp_pause_ = false;             // (Secret's 0x41: its words stay up for the game's delay)
    char xp_text_[64] = {};
    bool dmg_killed_ = false;
    Stop damage_step();
    int minutes_ = 0;
#ifdef CYD_TEST_HOOKS
    long minutes_all_ = 0;
#endif
    items::Ground* ground_ = nullptr;
    bool monsters_ = false;             // LOAD MONSTER since the last CLEARMONSTERS
    bool shop_goods_ = false;           // SHOP n waits: its goods on the item list, gone when it is left
    bool duel_ = false;                 // CALL 0x8000 / 0x8001 since the last fight
    const OpSet& set_;
    int pos_mask() const { return set_.big_maps ? 0xFF : 15; }   // (the party's x / y: OpSet::big_maps)
    uint16_t entry_[5] = {};
    uint32_t pc_ = 0;               // offset in the code
    uint32_t stack_[32];
    int      sp_ = 0;
    bool     flags_[6] = {};
    bool     stop_ = false, new_script_ = false;
    Wait     wait_ = Wait::None;
    uint16_t dest_ = 0;             // where an answer goes
    uint8_t  op_ = 0;               // the instruction waiting
    uint16_t answer_values_[8] = {};
    int      budget_ = 0;           // instructions left before giving up (endless loops)
    uint32_t rng_ = 0x2545F491;
    uint8_t  q_rounds_ = 0;             // (queen_rounds)
    // (probe: the saved memory and registers; probe_bad_ a write a dry run mustn't make)
    struct ProbeSave;
    ProbeSave* probe_ = nullptr;
    bool probe_bad_ = false;
    uint8_t probe_said_ = 0;
    uint8_t probe_stop_op_ = 0;
    bool probe_safe(uint8_t op) const;

    // String operands of the instruction being run
    char     arena_[2048];
    size_t   arena_used_ = 0;
    char*    slot_[kMaxStrings] = {};
    int      n_slots_ = 0;
    char     num_[8] = {};

    struct Encounter {
        bool sprite_on = false, pic_on = false, in_menu = false, pic_due = false;
        uint8_t sprite = 0, pic = 0, head = 0xFF;
        int distance = 0, max = 0;
        uint8_t sides = 0;              // Darkness: SETUP MONSTER's 4th - the sides the monsters come from
    } enc_;
    // The encounter menu in progress: what it waits for next
    enum class EncPhase : uint8_t { None, Text, Menu, Note };
    EncPhase enc_phase_ = EncPhase::None;
    uint16_t enc_dest_ = 0;
    uint8_t  enc_result_[5] = {};
    uint8_t  enc_flee_ = 0, enc_monster_speed_ = 0;
    const char* enc_text_[3] = {};
    bool     enc_again_ = false;

    const char* text_ = "";
    bool clear_ = false;
    // Pool's PROTECTION runes on the Print waiting (rune_word): the cells
    // to draw before text_ (its word), and the runes' letters learned so far
    uint8_t runes_[24] = {};
    uint8_t n_runes_ = 0;
    char    rune_text_[20] = {};
    char    rune_map_[128] = {};
    const char* item_[kMaxStrings] = {};
    int n_items_ = 0;
    const char* prompt_ = "";
    uint32_t pause_ms_ = 0;
};

// Unpacks a packed ECL string (n bytes) into out.
void unpack_string(const uint8_t* p, size_t n, char* out, size_t cap);

// Pool's PROTECTION (0x3C - Sokal Keep's parchment): the runes it draws
// (font glyphs, each cell's byte + 1; a rune 1-3 cells wide) read as the
// one word, among those the script SAVEs (0x09) to compare a typed word
// with, whose letters fit them - the same rune the same letter, as `map`
// (rune cell - 0x40 -> letter, 0 unknown) learned from the words before.
// The code wheel's translation, from the player's own script; false: no
// single word fits. Tom, 2026-11-06 (SPEC 12).
bool rune_word(const uint8_t* code, uint32_t len, const OpSet& set, const uint8_t* cells, int n, char map[128],
               char* out, size_t cap);

} // namespace ecl
