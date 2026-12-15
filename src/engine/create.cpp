#include "create.h"

#include "rules.h"
#include "levelbook.h"

#include <cstring>

namespace create {

namespace {

// Curse record offsets (party.h lists the rest)
constexpr int kStats = 0x10, kThac0 = 0x73, kRace = 0x74, kClass = 0x75, kAge = 0x76, kHpMax = 0x78;
constexpr int kSpellBook = 0x79, kFieldDE = 0xDE, kBaseMove = 0xE4, kHitDice = 0xE5, kMultiLevel = 0xE6;
constexpr int kMoney = 0xFB, kLevels = 0x109, kSex = 0x119, kAlign = 0x11B, kAttacks = 0x11C;
constexpr int kDiceBase = 0x11E, kSidesBase = 0x120, kBaseAc = 0x124, kUsesStr = 0x125, kModId = 0x126;
constexpr int kExp = 0x127, kHpRolled = 0x12C, kCastCount = 0x12D, kIconId = 0x143, kIconSize = 0x144;
constexpr int kIconColours = 0x145, kCures = 0x191, kInCombat = 0x196, kHp = 0x1A4;
constexpr int kOldLevels = 0x111, kListAt = 0x1E, kListSize = 84;   // former levels, the memorized spells

// Constitution's hit point adjustment by Con (coab's table)
constexpr int8_t kConHp[26] = {0, 0, 0, -2, -1, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2};

// Hit point dice being rolled (Dice::hp - the Max Hit Points cheat's dice)
struct HpDice {
    Dice& d;
    bool was;
    explicit HpDice(Dice& x) : d(x), was(x.hp) { d.hp = true; }
    ~HpDice() { d.hp = was; }
};

// The levels each class starts with: bits cleric, druid, fighter,
// paladin, ranger, magic-user, thief, monk
constexpr uint8_t kStartLevels[17] = {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80,
                                      0x05, 0x25, 0x11, 0x21, 0x41, 0x24, 0x44, 0x64, 0x60};

void put16(uint8_t* r, int o, int v)
{
    r[o] = static_cast<uint8_t>(v);
    r[o + 1] = static_cast<uint8_t>(v >> 8);
}

void put32(uint8_t* r, int o, uint32_t v)
{
    for (int i = 0; i < 4; ++i) r[o + i] = static_cast<uint8_t>(v >> (8 * i));
}

void add_affect(party::Character& c, uint8_t type)
{
    if (!type || c.n_affects >= party::kMaxAffects) return;
    uint8_t* a = c.affects[c.n_affects++];
    memset(a, 0, party::kAffectSize);
    a[0] = type;                 // 1-2 minutes: 0 = lasting
    a[3] = 0xFF;                 // its value (the games pass 0xFF for these)
}

void learn(party::Character& c, int spell) { classes::to_book(c, spell); }

// The experience a new character starts with: 25,000 for one class, 12,500
// for two, 8,333 for three - and for the magic-user / thief, as the
// original gives it (its createPlayer: 8,333 for C/F/MU, F/MU/T and MU/T)
uint32_t start_exp(int cls, bool secret = false, bool dk = false, uint32_t xp = 0)
{
    // (Gateway's: 3,000 shared by the classes - the magic-user / thief's too)
    // (Death Knights' 210,003: 105,002 and 70,001 - the share rounded up, its
    // createPlayer GAME.OVR ovl 0x61 +0xBA3; Gateway's divide evenly)
    if (xp) {
        const uint32_t n = cls < ClericFighter ? 1 : (cls == ClericFighterMU || cls == FighterMUThief) ? 3 : 2;
        // (Treasures' - Darkness's program with its own figure: shared out rounded down, 22,600 / 11,300 / 7,533)
        return dk ? xp / n : (xp + n - 1) / n;
    }
    // (Darkness's, GAME.OVR 0x14D74: 1,500,001; two classes 750,000 - the
    // magic-user / thief too -, cleric / fighter / magic-user and fighter /
    // magic-user / thief 500,000)
    if (dk) return cls < ClericFighter ? 1500001u : (cls == ClericFighterMU || cls == FighterMUThief) ? 500000u : 750000u;
    // (Secret's: 200,000, 100,000, 66,667 - secret_facts_2.md 21)
    if (cls < ClericFighter) return secret ? 200000u : 25000u;
    if (cls == ClericFighterMU || cls == FighterMUThief || cls == MUThief) return secret ? 66667u : 8333u;
    return secret ? 100000u : 12500u;
}

// The games' race / class level limits for training (the original's
// train_player: a half-elf magic-user's by Intelligence, as an elf's)
bool race_limited(const party::Character& c, int cls, int lvl, bool pool = false, bool secret = false, bool dk = false)
{
    const int str = c.stat(0), intel = c.stat(1);
    if (pool && cls == MagicUser) return false;         // (Pool's train_player: none for magic-users)
    // Darkness stops gnome clerics at 7 (and half-elves' at 5 as the rest;
    // no dwarf / elf cleric limit - darkness_facts.md 36)
    if (dk && cls == Cleric && c.race() == 3 && lvl >= 7) return true;
    // Secret's training also stops demihuman clerics (secret_facts_2.md 18):
    // dwarves at 8, elves and gnomes at 7 (half-elves at 5, as Curse's)
    if (secret && !dk && cls == Cleric) {
        const int r = c.race();
        if ((r == 1 && lvl >= 8) || ((r == 2 || r == 3) && lvl >= 7)) return true;
    }
    // (The originals test "level == limit": nobody is past it there. Here the
    // Cheats' Disable Race Level Limits can put a character past its limit,
    // and with the cheat off again it must stay stopped - so "at or past",
    // Tom, 2026-11-21. The limits themselves are the originals'.)
    int cap = 0;                                // (0: none)
    switch (c.race()) {
    case 1:                                     // dwarf
        if (cls == Fighter) cap = str < 17 ? 7 : str == 17 ? 8 : 9;
        break;
    case 2:                                     // elf
        if (cls == Fighter) cap = str < 17 ? 5 : str == 17 ? 6 : 7;
        if (cls == MagicUser) cap = intel < 17 ? 9 : intel == 17 ? 10 : 11;
        break;
    case 3:                                     // gnome
        if (cls == Fighter) cap = str < 18 ? 5 : 6;
        break;
    case 4:                                     // half-elf
        if (cls == Cleric) cap = 5;
        if (cls == Fighter || cls == Ranger) cap = str < 17 ? 6 : str == 17 ? 7 : 8;
        if (cls == MagicUser) cap = intel < 17 ? 6 : intel == 17 ? 7 : 8;
        break;
    case 5:                                     // halfling
        if (cls == Fighter) cap = str < 17 ? 4 : str == 17 ? 5 : 6;
        break;
    default:
        break;
    }
    return cap && lvl >= cap;
}

} // namespace

// The Cheats' Disable Race Level Limits (Tom, 2026-11-21; CYD_NO_RACE_LIMITS):
// off, no race stops a class's levels - the game's own last levels stay
static bool g_race_limits = true;
void set_race_limits(bool on) { g_race_limits = on; }
bool race_limits() { return g_race_limits; }

// Gateway's party list (its "may train" colour, GAME.OVR overlay 0x3EB10
// +0x382E): by the Strength in use, fighters only but the half-elf cleric
// (5) - with its classes' last levels (DS 0x1498: cleric / magic-user 6,
// ranger 7, the rest 8)
bool gw_race_limited(const party::Character& c, int cls, int lvl)
{
    if (!g_race_limits) return false;
    const int str = c.stat(0);                  // (record 0x11, as the program reads it)
    int cap = 0;                                // (at or past, as race_limited)
    switch (c.race()) {
    case 1: if (cls == Fighter && str <= 17) cap = str < 17 ? 7 : 8; break;
    case 2: if (cls == Fighter) cap = str < 17 ? 5 : str == 17 ? 6 : 7; break;
    case 3: if (cls == Fighter) cap = str < 18 ? 5 : 6; break;
    case 4:
        if (cls == Cleric) cap = 5;
        if (cls == Fighter) cap = str < 17 ? 6 : str == 17 ? 7 : 8;
        break;
    case 5: if (cls == Fighter) cap = str < 17 ? 4 : str == 17 ? 5 : 6; break;
    default: break;
    }
    return cap && lvl >= cap;
}

// Training stops for class `cls` at `lvl`: its last level (Gateway: its
// hall, GAME.OVR 0x2650E +0x5153, takes the cap and then Curse's race
// limits - the party list's colour has the fewer limits above) or the
// race's limit
bool train_limited(const party::Character& c, const classes::Tables& t, int cls, int lvl)
{
    // (the Cheats' Disable Race Level Limits: in the Krynn games' race x class
    // tables the character counts as a human, row 6 - what is no race's limit
    // stays: the class's last level, the Dark Queen's knightly orders)
    const int krace = g_race_limits ? c.ext[party::kExtRace] : 6;
    // (Death Knights, its training ovl 0x61 +0x447E: its race x class table -
    // training goes on while the limit is above the level)
    if (t.lay.dkk && t.lay.race_caps)
        return t.u8(static_cast<uint16_t>(t.lay.race_caps + (krace & 7) * 8 + cls)) <= lvl;
    if (t.lay.queen) {
        // (the Dark Queen's training, ovl 5 +0x5052: a knight of the Rose 40,
        // of the Sword (and an order 4) 18, else its race x class table)
        if (cls == classes::Monk) {
            const int o = c.ext[party::kExtKnight];
            if (o == 3) return lvl >= 40;
            if (o == 2 || o == 4) return lvl >= 18;
        }
        return lvl >= t.u8(static_cast<uint16_t>(t.lay.q_caps + (krace % 7) * 8 + cls));
    }
    if (t.lay.level_caps && lvl >= t.u8(static_cast<uint16_t>(t.lay.level_caps + cls))) return true;
    if (!g_race_limits) return false;
    return race_limited(c, cls, lvl, t.lay.pool, t.lay.secret, t.lay.dk);
}

namespace {

// Restoration's own limits (the original's, a routine of its own): fewer
// than training's - no dwarf fighter 9, no elf magic-user, half-elves'
// clerics and fighters only
bool restore_limited(const party::Character& c, int cls, int lvl)
{
    const int str = c.stat(0);
    switch (c.race()) {
    case 1: return cls == Fighter && ((lvl == 8 && str == 17) || (lvl == 7 && str < 17));
    case 2: return cls == Fighter && (lvl == 7 || (lvl == 6 && str == 17) || (lvl == 5 && str < 17));
    case 3: return cls == Fighter && (lvl == 6 || (lvl == 5 && str < 18));
    case 4:
        if (cls == Cleric) return lvl == 5;
        return cls == Fighter && (lvl == 8 || (lvl == 7 && str == 17) || (lvl == 6 && str < 17));
    case 5: return cls == Fighter && (lvl == 6 || (lvl == 5 && str == 17) || (lvl == 4 && str < 17));
    default: return false;
    }
}

// Hit points rolled for the classes in `mask`: the better of two rolls
// of the class's dice (more dice at level 1 for some); fixed amounts past
// the hit dice
int hp_roll(const party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask)
{
    HpDice hp_dice(d);
    int total = 0;
    for (int k = 0; k < classes::kClasses; ++k) {
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (t.lay.pool) {
            // Pool (create_facts.md 1.12): one roll of the class's dice every
            // level; at level 1 a roll under 2/3 of the die is raised to it
            // (its dice count is 1 for every class it offers; a ranger's 2 are its 1st level's alone)
            int v = d.roll(f.hp_dice[k], lv > 1 ? 1 : f.hp_count[k]);
            const int least = f.hp_dice[k] * 2 / 3;
            if (lv == 1 && v < least) v = least;
            total += v;
        } else if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 ? 1 : f.hp_count[k];
            const int a = d.roll(f.hp_dice[k], n), b = d.roll(f.hp_dice[k], n);
            total += a > b ? a : b;
        } else if (k == 2 || k == 3) {
            total = 3;
        } else if (k == 4 || k == 0 || k == 6) {
            total = 2;
        } else if (k == 5) {
            total = 1;
        }
    }
    return total;
}

int stat_full(const party::Character& c, int i) { return c.rec[kStats + i * 2 + 1]; }

// Secret's hit points (GAME.OVR 0x21DDC - creation and training): for each
// class in `mask` below its last hit die the better of two rolls of its
// dice (level 1: DS 0x9B0's count) and its Constitution figure (0x21A99:
// the table by the Constitution in use, fighters / paladins / rangers more
// from 17 - by the class being rolled) times that count; past the hit dice
// 3 / 2 / 1 (the last such class's, as Curse's). The rolls and the
// Constitution are each divided by the classes held (the rolls at least
// 1); the Constitution's byte is divided unsigned - a multi-class's
// penalty comes out a large gain (with the rules fixes: signed)
void secret_hp(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, int held)
{
    HpDice hp_dice(d);
    uint8_t* r = c.rec;
    int rolled = 0, con = 0;
    const int cv = stat_full(c, 4);
    // (Champions' the same, GAME.OVR 0x24D43: its knights too - fighters'
    // Constitution and figure past the hit dice, not paladins' -, and a
    // neutral god's cleric one die at level 1)
    const bool kr = t.lay.krynn;
    // (the Krynn games' paladins take neither - the knight took Curse's
    // paladin's place in the test; Game Fixes: AD&D's, a fighter's
    // Constitution and 3 a level past the hit dice - SPEC 12)
    const bool kpal = kr && rules::fix(rules::kFixPalHp);
    for (int k = 0; k < (kr ? 8 : 7); ++k) {
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 || (kr && k == 0 && c.ext[party::kExtGod] > 4) ? 1 : f.hp_count[k];
            const int a = d.roll(f.hp_dice[k], n), b = d.roll(f.hp_dice[k], n);
            rolled += a > b ? a : b;
            int cb = cv >= 0 && cv < 26 ? kConHp[cv] : 0;
            if (k == 2 || k == 4 || (kr ? k == 7 || (kpal && k == 3) : k == 3))
                cb += cv == 17 ? 1 : cv == 18 ? 2 : cv == 19 || cv == 20 ? 3 : cv >= 21 && cv <= 23 ? 4 : cv >= 24 && cv <= 25 ? 5 : 0;
            con += cb * n;
        } else if (k == 2 || (kr ? k == 7 || (kpal && k == 3) : k == 3)) {
            rolled = 3;
        } else if (k == 4 || k == 0 || k == 6) {
            rolled = 2;
        } else if (k == 5) {
            rolled = 1;
        }
    }
    if (held < 1) held = 1;
    int inc = (rolled & 0xFF) / held;
    if (inc < 1) inc = 1;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + inc);
    int cp = rules::fix(rules::kFixHpLevel) ? static_cast<int8_t>(con & 0xFF) / held : (con & 0xFF) / held;
    // (the original's gain can be below 1 - Constitution 3: none or less;
    // AD&D's at least 1 a level with the rules fixes)
    if (rules::fix(rules::kFixHpLevel) && inc + cp < 1) cp = 1 - inc;
    const int lost = (r[kHpMax] - r[kHp]) & 0xFF;
    // Darkness (GAME.OVR 0x270DD): the gain added to the byte as it is - past
    // 255 it wraps round - and the hit points now 0 when the damage taken is
    // more than the new maximum. Game Fixes: the maximum stops at 255
    int top = r[kHpMax] + inc + cp;
    if (t.lay.dk && top > 255 && rules::fix(rules::kFixHp255)) top = 255;
    r[kHpMax] = static_cast<uint8_t>(top);
    r[kHp] = t.lay.dk && lost > r[kHpMax] ? 0 : static_cast<uint8_t>(r[kHpMax] - lost);
}
void set_stat(party::Character& c, int i, int v)
{
    if (v < 0) v = 0;
    c.rec[kStats + i * 2] = static_cast<uint8_t>(v);
    c.rec[kStats + i * 2 + 1] = static_cast<uint8_t>(v);
}

} // namespace

uint32_t Dice::next()
{
    s_ ^= s_ << 13;
    s_ ^= s_ >> 17;
    s_ ^= s_ << 5;
    return s_;
}

#ifdef CYD_TEST_HOOKS
int (*g_die_hook)(int n) = nullptr;
#endif

uint32_t* g_tp_seed = nullptr;

int tp_random(int n)
{
    *g_tp_seed = *g_tp_seed * 0x08088405u + 1u;
    return n > 0 ? static_cast<int>((*g_tp_seed >> 16) % static_cast<uint32_t>(n)) : 0;
}

int Dice::random(int n)
{
#ifdef CYD_TEST_HOOKS
    if (g_die_hook && n > 0) {
        const int v = g_die_hook(n);
        if (v >= 0) {
            if (g_tp_seed) tp_random(n); else next();     // (the sequence moves on as usual)
            return v < n ? v : n - 1;
        }
    }
#endif
    if (g_tp_seed) return tp_random(n);
    return n > 0 ? static_cast<int>(next() % static_cast<uint32_t>(n)) : 0;
}

int Dice::roll(int sides, int count)
{
    if (max && hp) return sides > 0 && count > 0 ? sides * count : 0;
    int t = 0;
    for (int i = 0; i < count; ++i) t += sides > 0 ? random(sides) + 1 : 0;
    return t;
}

int races(int* out, int cap, bool secret)
{
    // (Secret lists its own order: elf, half-elf, dwarf, gnome, halfling, human)
    static const int kRaces[] = {1, 2, 3, 4, 5, 7};
    static const int kSecretRaces[] = {2, 4, 1, 3, 5, 7};
    int n = 0;
    for (int r : secret ? kSecretRaces : kRaces)
        if (n < cap) out[n++] = r;
    return n;
}

int race_code(const party::Character& c, const classes::Tables& t)
{
    return t.lay.krynn ? classes::kKrynnRace + c.ext[party::kExtRace] : c.race();
}

int classes_for(const classes::Tables& t, int race, int* out, int cap)
{
    const int stride = t.lay.pool ? 12 : t.lay.krynn ? 15 : 14;
    const uint16_t at = static_cast<uint16_t>(t.lay.race_classes + t.race_row(race) * stride);
    int n = t.u8(at);
    if (n > stride - 1) n = stride - 1;
    int k = 0;
    for (int i = 0; i < n && k < cap; ++i) {
        out[k++] = t.u8(static_cast<uint16_t>(at + 1 + i));
        // (Paladins and Rangers: a half-elf's Ranger after its Thief, where Curse has it - PoolRad's row
        // of 11 is full, so it isn't in the table; PHB p.24: humans and half-elves)
        // ... and its Cleric/Ranger after the Cleric/Fighter (Curse's place; the program has the class's
        // name and row, never offered)
        if (t.lay.pool && !t.lay.queen && race == 4 && classes::pool_classes() && k < cap) {
            if (out[k - 1] == Thief) out[k++] = Ranger;
            else if (out[k - 1] == ClericFighter) out[k++] = ClericRanger;
        }
    }
    return k;
}

int alignments_for(const classes::Tables& t, int cls, int* out, int cap, int god_mask)
{
    if (t.lay.krynn) {
        // (Champions, GAME.OVR 0x21496: a mask a class and the god's, bit i
        // the i-th of its six alignments - DS lo2)
        const int mask = t.u8(static_cast<uint16_t>(t.lay.class_alignments + cls)) & god_mask;
        int k = 0;
        for (int i = 0; i < 6 && k < cap; ++i)
            if (mask >> i & 1) out[k++] = t.u8(static_cast<uint16_t>(t.lay.lo2 + i));
        return k;
    }
    const uint16_t at = static_cast<uint16_t>(t.lay.class_alignments + cls * 10);
    int n = t.u8(at);
    if (n > 9) n = 9;
    int k = 0;
    for (int i = 0; i < n && k < cap; ++i) out[k++] = t.u8(static_cast<uint16_t>(at + 1 + i));
    return k;
}

int con_hp_adj(const party::Character& c, const classes::Tables& t)
{
    int adj = 0;
    const int con = stat_full(c, 4);
    int held = 0;
    for (int k = 0; k <= classes::Monk; ++k) held += c.level(k) > 0;
    if (held > 1 && rules::adnd(rules::kAdndMultiHp)) {
        // (a multi-class with the Game Fixes: each class's figure as a single
        // class of it gets it - multi_hp; Modify Character's bounds)
        for (int k = 0; k <= classes::Monk; ++k) {
            const int lv = c.level(k);
            if (lv <= 0 || (!t.lay.pool && lv >= t.max_hit_dice(k))) continue;
            int v = con >= 0 && con < 26 ? kConHp[con] : 0;
            if (t.lay.pool) v += k == Fighter || (classes::pool_classes() && k == Ranger) ? (con > 16) + (con > 17) : 0;
            else if (k == Fighter || k == Paladin || k == Ranger)
                v += con == 17 ? 1 : con == 18 ? 2 : con == 19 || con == 20 ? 3 : con >= 21 && con <= 23 ? 4 : con >= 24 ? 5 : 0;
            // (a 1st level ranger's two dice: PoolRad's Cleric/Ranger too, with Paladins and Rangers)
            adj += (!t.lay.pool || classes::pool_classes()) && k == Ranger && lv == 1 ? v * 2 : v;
        }
        return adj;
    }
    if (t.lay.pool) {
        // Pool (create_facts.md 2.5): the table's figure per class held; a
        // single-class fighter +1 over 16 and +1 more over 17
        for (int k = 0; k <= classes::Monk; ++k)
            if (c.level(k) > 0) adj += con >= 0 && con < 26 ? kConHp[con] : 0;
        if (c.cls() == Fighter) adj += (con > 16) + (con > 17);
        // (Paladins and Rangers: the fighter's more for the two fighter kinds, and a ranger's two dice
        // at 1st level each with the figure - PHB p.24)
        if (classes::pool_classes() && (c.cls() == Paladin || c.cls() == Ranger)) {
            adj += (con > 16) + (con > 17);
            if (c.cls() == Ranger && c.level(Ranger) == 1) adj *= 2;
        }
        return adj;
    }
    for (int k = 0; k <= classes::Monk; ++k) {
        const int lv = c.level(k);
        if (lv <= 0 || lv >= t.max_hit_dice(k)) continue;
        adj += con >= 0 && con < 26 ? kConHp[con] : 0;
        const int cls = c.cls();
        if (cls == Fighter || cls == Paladin || cls == Ranger) {
            if (con == 17) adj += 1;
            else if (con == 18) adj += 2;
            else if (con == 19 || con == 20) adj += 3;
            else if (con >= 21 && con <= 23) adj += 4;
            else if (con == 24 || con == 25) adj += 5;
        }
        if (k == classes::Ranger && lv == 1) adj *= 2;
    }
    return adj;
}

int gods_for(const classes::Tables& t, int race, int* out, int cap)
{
    int n = 0;
    const bool dwarf = race == classes::kKrynnRace + 3 || race == classes::kKrynnRace + 4;
    (void)t;
    for (int g = 1; g <= 7 && n < cap; ++g)
        if (!dwarf || g == 6) out[n++] = g;
    return n;
}

int knight_petition(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    const int order = c.ext[party::kExtKnight], lv = c.level(classes::Monk);
    if (!t.lay.krynn || lv <= 0 || order < 1 || order > 2) return -1;
    const int least = order == 1 ? 3 : 4;
    const int32_t need = t.exp_needed(order == 1 ? 4 : 5, least - 1, true);
    if (lv < least || static_cast<int64_t>(c.exp()) < need) return 1;
    for (int i = 0; i < 6; ++i)
        if (c.rec[kStats + i * 2] < f.knight_mins[order - 1][i]) return 2;
    return 0;
}

void knight_change(party::Character& c, const classes::Tables& t)
{
    uint8_t* r = c.rec;
    const int lv = c.level(classes::Monk), order = c.ext[party::kExtKnight];
    if (lv <= 0 || order < 1 || order > 2) return;
    // (the Dark Queen, DQK 0x48710: the levels come off one by one while
    // the new order's experience for the level held is more than the
    // character has)
    const bool queen = t.lay.queen;
    for (int lvn = lv;;) {
    const int32_t need = lvn >= 2 ? t.exp_needed(order == 1 ? 4 : 5, lvn - 1, true) : 0;
    if (static_cast<int64_t>(c.exp()) >= need) break;
    {
        const int lv = lvn--;
        // (0x258D9: the level's share of the rolled hit points, and the
        // knight's Constitution figure, come off)
        --r[kLevels + classes::Monk];
        // (Death Knights, GAME.OVR 061:4E02: a knight past 9th loses 2 hit
        // points, nothing for Constitution - the levels with fixed points)
        const bool fixed = (t.lay.dkk || queen) && lv > 9;
        const int share = fixed ? 2 : r[kHpRolled] / (lv + 1);
        r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] - share);
        const int con = stat_full(c, 4);
        int b = con == 3 ? -2 : con <= 6 ? -1 : con <= 14 ? 0 : con == 15 ? 1 : con == 16 ? 2 : 0;
        if (con >= 17 && con <= 19) b = con - 14;
        if (fixed) b = 0;
        r[kHpMax] = static_cast<uint8_t>(r[kHpMax] - (share + b));
        if (r[kHp] >= r[kHpMax]) r[kHp] = r[kHpMax];
    }
    if (!queen || lvn < 1) break;
    }
    c.ext[party::kExtKnight] = static_cast<uint8_t>(order + 1);
    classes::class_bonuses(c, t);
    if (queen) c.ext[party::kExtTrain] = trainable(c, t) ? 1 : 0;
}

int god_alignments(int god)
{
    // (Paladine, Majere, Kiri-Jolith, Mishakal: the good ones; Sirrion,
    // Reorx, Shinare: the neutral ones - 0x15 / 0x2E; none: all)
    return god >= 1 && god <= 4 ? 0x15 : god >= 5 && god <= 7 ? 0x2E : 0xFF;
}

namespace {
// Champions' start (its createPlayer, GAME.OVR 0x20E3A-0x210DF and
// 0x215D8-0x21687): fighters, rangers, mages and thieves start at 2nd level,
// knights in the Order of the Crown; the experience by class, a cleric's
// (none given by the class) 2,000 when good, 1,500 when neutral; a mage's
// robe by the alignment (good White, neutral Red); the god's spell
// (the knights' / gods' list, record 0xC7-0xCD)
void krynn_start(party::Character& c, int god, uint32_t dkk_xp = 0)
{
    uint8_t* r = c.rec;
    if (dkk_xp) {
        // Death Knights (its createPlayer, GAME.OVR ovl 0x61 +0xB9F): every
        // class at 1st level - a ranger alone at 2nd -, the experience shared
        // (start_exp), the robe, the order and the god's spell as Champions'
        const int a = r[kAlign];
        if (r[kClass] == Ranger) r[kLevels + classes::Ranger] = 2;
        put32(r, kExp, dkk_xp);
        if (r[kLevels + classes::MagicUser]) c.ext[party::kExtRobe] = a % 3 == 0 ? 1 : a % 3 == 1 ? 2 : 0;
        if (r[kLevels + classes::Monk]) c.ext[party::kExtKnight] = 1;
    } else {
    static const uint16_t kXp[17] = {0, 0, 2001, 0, 2251, 5000, 1251, 2500, 2001, 5000, 2251, 5000, 0, 5000, 2001,
                                     5000, 5000};
    const int cls = r[kClass];
    if (cls == Fighter || cls == Ranger || cls == MagicUser || cls == Thief) r[kLevels + cls] = 2;
    uint32_t xp = cls >= 0 && cls < 17 ? kXp[cls] : 0;
    const int a = r[kAlign];
    if (xp == 0 && r[kLevels + classes::Cleric]) xp = a % 3 == 0 ? 2000 : a % 3 == 1 ? 1500 : 0;
    put32(r, kExp, xp);
    if (r[kLevels + classes::MagicUser]) c.ext[party::kExtRobe] = a % 3 == 0 ? 1 : a % 3 == 1 ? 2 : 0;
    if (r[kLevels + classes::Monk]) c.ext[party::kExtKnight] = 1;
    }
    c.ext[party::kExtGod] = static_cast<uint8_t>(r[kLevels + classes::Cleric] ? god : 0);
    switch (c.ext[party::kExtGod]) {
    case 1: c.ext[party::kExtBook + 0] = 1; break;
    case 2: c.ext[party::kExtBook + 1] = 1; break;
    case 3: c.ext[party::kExtBook + 2] = 1; break;
    case 4: c.ext[party::kExtBook + 3] = c.ext[party::kExtBook + 4] = c.ext[party::kExtBook + 5] = 1; break;
    case 5: c.ext[party::kExtBook + 6] = 1; break;
    case 7: c.ext[party::kExtBook + 5] = 1; break;
    default: break;
    }
}
} // namespace

// ---- The Dark Queen of Krynn (queen_facts_4.md 5-6: its createPlayer, ovl
// 5, and its rules routines, ovl 0xB)
namespace {

// The engine's classes in its order (cleric, knight, fighter, paladin,
// ranger, magic-user, thief): the order its loops take them in
constexpr int kQueenOrder[7] = {Cleric, Monk, Fighter, Paladin, Ranger, MagicUser, Thief};

// Its Constitution figure for hit points (ovl 0xB +0x3A5B): the table's by
// the Constitution in use, more from 17 for knights, fighters, paladins and
// rangers (a byte)
int queen_con(const party::Character& c, const classes::Tables& t, int k)
{
    const int con = stat_full(c, 4);
    int v = static_cast<int8_t>(t.u8(static_cast<uint16_t>(t.lay.q_con_hp + (con < 26 ? con : 25))));
    if (k == Monk || k == Fighter || k == Paladin || k == Ranger) {
        if (con == 17) v += 1;
        else if (con == 18) v += 2;
        else if (con == 19 || con == 20) v += 3;
        else if (con >= 21 && con <= 23) v += 4;
        else if (con == 24 || con == 25) v += 5;
    }
    return v;
}

// Its hit points (ovl 0xB +0x380E): for the classes in `mask` below their
// last hit die the better of two rolls of their dice (level 1: the table's
// count) and the Constitution figure times that count; past the hit dice a
// fixed amount by the experience row that REPLACES the sum (clerics and
// mages 1, knights, rangers and thieves 2, fighters and paladins 3); both
// divided by the classes held (the rolls at least 1, the Constitution's
// byte unsigned); then the most and the rolled hit points grow, the hit
// points now the most less the damage taken
void queen_hp(party::Character& c, const classes::Tables& t, Dice& d, int mask, int held)
{
    HpDice hp_dice(d);
    uint8_t* r = c.rec;
    static const uint8_t kPast[11] = {1, 1, 3, 2, 2, 2, 2, 1, 1, 2, 3};
    int rolled = 0;
    uint8_t con = 0;
    for (int k : kQueenOrder) {
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 ? 1 : t.u8(static_cast<uint16_t>(t.lay.q_hp_count + k));
            const int sides = t.u8(static_cast<uint16_t>(t.lay.q_hp_sides + k));
            const int a = d.roll(sides, n), b = d.roll(sides, n);
            rolled = (rolled + (a > b ? a : b)) & 0xFF;
            con = static_cast<uint8_t>(con + queen_con(c, t, k) * n);
        } else {
            const int row = t.xp_row(&c, k);
            rolled = row >= 0 && row < 11 ? kPast[row] : 1;
        }
    }
    int cp = con;
    if (held > 0) {
        rolled /= held;
        if (rolled < 1) rolled = 1;
        // (the byte divided unsigned: a multi-class's penalty a large gain;
        // Game Fixes signed, and at least 1 a level - Secret's / Krynn's the
        // same, secret_hp; SPEC 12)
        cp = rules::fix(rules::kFixHpLevel) ? static_cast<int8_t>(con) / held : con / held;
    }
    if (rules::fix(rules::kFixHpLevel) && rolled + cp < 1) cp = 1 - rolled;
    const uint8_t lost = static_cast<uint8_t>(r[kHpMax] - r[kHp]);
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + rolled);
    r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + rolled + cp);
    r[kHp] = r[kHpMax] < lost ? 0 : static_cast<uint8_t>(r[kHpMax] - lost);
}

// A magic-user's spells from silent training (creation's; ovl 5 +0x5BE3):
// at 3rd, 5th and 7th level a White robe's list or the others'
void queen_mu_spells(party::Character& c)
{
    static const uint8_t kWhite[3][4] = {{29, 33, 34, 0}, {46, 47, 51, 0}, {81, 82, 85, 87}};
    static const uint8_t kOther[3][4] = {{30, 31, 32, 34}, {45, 47, 48, 50}, {83, 85, 84, 87}};
    const int lv = c.level(MagicUser);
    const int i = lv == 3 ? 0 : lv == 5 ? 1 : lv == 7 ? 2 : -1;
    if (i < 0) return;
    for (uint8_t s : (c.ext[party::kExtRobe] == 1 ? kWhite : kOther)[i])
        if (s) learn(c, s);
}

// Its record's defaults for a new character (ovl 5 +0x2F95) and the race's
// effects (+0x1839): kender 0x5C 0x5E, dwarves 0x5E 0x1A 0x2F, elves 0x5F,
// half-elves 0x12; the small races' icons 1, the rest 2
void queen_begin(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int qrace, int sex, int cls,
                 int alignment, int god)
{
    uint8_t* r = c.rec;
    c.ext[party::kExtRace] = static_cast<uint8_t>(qrace);
    r[kRace] = party::race_from_krynn(static_cast<uint8_t>(qrace));
    r[kBaseAc] = 50;
    r[kThac0] = 40;
    r[kInCombat] = 1;
    r[kFieldDE] = 1;
    switch (qrace) {
    case 5: add_affect(c, f.kender_fear); add_affect(c, f.con_save); break;
    case 3:
    case 4:
        add_affect(c, f.con_save);
        add_affect(c, f.dwarf_orc);
        add_affect(c, f.giants);
        break;
    case 0:
    case 1: add_affect(c, f.elf_sleep); break;
    case 2: add_affect(c, f.halfelf); break;
    default: break;
    }
    r[kIconSize] = qrace >= 3 && qrace <= 5 ? 1 : 2;
    r[kSex] = static_cast<uint8_t>(sex);
    r[kClass] = static_cast<uint8_t>(cls);
    r[kAlign] = static_cast<uint8_t>(alignment);
    // (its Done, +0x220A, and the class's start, +0xDBF: every class at 1st
    // level, 1,000,001 experience - 500,000 for two classes, 333,333 for
    // three -, a paladin's cure and its effect, a ranger's, a knight in
    // the Order of the Crown)
    const uint8_t lv = cls >= 0 && cls < 17 ? kStartLevels[cls] : 0;
    int held = 0;
    for (int k = 0; k < 8; ++k)
        if (lv & (1 << k)) {
            r[kLevels + k] = 1;
            ++held;
        }
    r[kHitDice] = 1;
    put32(r, kExp, held >= 3 ? 333333u : held == 2 ? 500000u : 1000001u);
    if (r[kLevels + classes::Paladin]) {
        r[kCures] = 1;
        add_affect(c, f.prot_evil);
    }
    if (r[kLevels + classes::Ranger]) add_affect(c, f.ranger_giant);
    if (r[kLevels + classes::Monk]) c.ext[party::kExtKnight] = 1;
    // (its god, +0x36B0: a cleric's - the dwarves' Reorx, unasked)
    c.ext[party::kExtGod] = static_cast<uint8_t>(!r[kLevels + classes::Cleric] ? 0 : qrace == 3 || qrace == 4 ? 6 : god);
    // (the god's spells, +0x393F: Paladine 57, Majere 59, Kiri-Jolith 60,
    // Mishakal 61-63, Sirrion 64, Shinare 63; Reorx none)
    switch (c.ext[party::kExtGod]) {
    case 1: learn(c, 57); break;
    case 2: learn(c, 59); break;
    case 3: learn(c, 60); break;
    case 4: learn(c, 61); learn(c, 62); learn(c, 63); break;
    case 5: learn(c, 64); break;
    case 7: learn(c, 63); break;
    default: break;
    }
    classes::class_bonuses(c, t);
    // (its age, +0x1F25: a mage's robe by the alignment - good White,
    // neutral Red -; a single class's dice + 10 years, a multi-class's
    // entry - the cleric's, the fighter / thief's fighter one, the other
    // magic-users' magic-user one - with no 10)
    const int a = alignment;
    if (r[kLevels + classes::MagicUser]) c.ext[party::kExtRobe] = a % 3 == 0 ? 1 : a % 3 == 1 ? 2 : 0;
    const int e = cls <= Monk ? cls : cls == FighterThief ? Fighter : (cls == FighterMU || cls == FighterMUThief || cls == MUThief) ? MagicUser : Cleric;
    const uint16_t at = static_cast<uint16_t>(t.lay.race_ages + (qrace % 7) * 32 + e * 4);
    const int age = t.u16(at) + d.roll(t.u8(static_cast<uint16_t>(at + 3)), t.u8(static_cast<uint16_t>(at + 2)));
    put16(r, kAge, age + (cls <= Monk ? 10 : 0));
}

// Its stats' roll (+0x1A90): best of six 3d6 + 1 with the race's own
// adjustments (dwarves Con +1 Cha -1, elves Dex +1 Con -1, half-elves Dex
// +2, kender Str -1 Dex +2), then each stat (+0xF47): the age's effects -
// a bracket later than the older games' (its tables' 2nd-5th ages) -, the
// race's and sex's limits, the class's least, 18/xx for knights, fighters,
// paladins and rangers. (Curse's multi-class cleric Wisdom of 13 is
// tested for classes both below 9 and above 11 - never; with Game Fixes,
// for the cleric multi-classes)
void queen_stats(party::Character& c, const classes::Tables& t, Dice& d)
{
    const int qrace = c.ext[party::kExtRace] % 7, sex = c.sex() ? 1 : 0, cls = c.cls(), age = c.age();
    auto race_adj = [&](int i) {
        switch (qrace) {
        case 3: case 4: return i == 4 ? 1 : i == 5 ? -1 : 0;
        case 0: case 1: return i == 3 ? 1 : i == 4 ? -1 : 0;
        case 2: return i == 3 ? 2 : 0;
        case 5: return i == 0 ? -1 : i == 3 ? 2 : 0;
        default: return 0;
        }
    };
    static const int8_t kAgeEffect[6][4] = {
        {1, -1, -2, -1},       // Str
        {0, 1, 0, 1},          // Int
        {0, 1, 1, 1},          // Wis (-1 while not past the first)
        {0, 0, -2, -1},        // Dex
        {0, -1, -1, -1},       // Con
        {0, 0, 0, 0},          // Cha
    };
    const uint16_t lim = static_cast<uint16_t>(t.lay.stat_limits + qrace * 16);
    for (int i = 0; i < 7; ++i) set_stat(c, i, 0);
    for (int i = 0; i < 6; ++i) {
        int v = 0;
        for (int k = 0; k < 6; ++k) {
            const int x = d.roll(6, 3) + 1 + race_adj(i);
            if (x > v) v = x;
        }
        for (int b = 1; b <= 4; ++b) {
            const bool past = age > t.u16(static_cast<uint16_t>(t.lay.age_brackets + qrace * 10 + b * 2));
            if (i == 2 && b == 1) {
                if (!past) --v;
                continue;
            }
            if (v > 0 && past) v += kAgeEffect[i][b - 1];
        }
        int lo, hi;
        if (i == 0) {
            lo = t.u8(static_cast<uint16_t>(lim + sex));
            hi = t.u8(static_cast<uint16_t>(lim + 2 + sex));
        } else {
            lo = t.u8(static_cast<uint16_t>(lim + 4 + i * 2));
            hi = t.u8(static_cast<uint16_t>(lim + 5 + i * 2));
        }
        if (v > hi) v = hi;
        if (v < lo) v = lo;
        const int mn = t.u8(static_cast<uint16_t>(t.lay.class_min + cls * 6 + i));
        if (v < mn) v = mn;
        if (rules::fix(rules::kFixQWis13) && i == 2 && v < 13 && cls >= ClericFighter && cls <= ClericThief) v = 13;
        set_stat(c, i, v);
        if (i == 0 && v == 18 &&
            (c.level(classes::Fighter) || c.level(classes::Ranger) || c.level(classes::Paladin) || c.level(classes::Monk))) {
            int e = d.random(100) + 1;
            const int emax = t.u8(static_cast<uint16_t>(lim + 4 + sex));
            if (e > emax) e = emax;
            set_stat(c, 6, e);
        }
    }
}

int queen_held(const party::Character& c)
{
    int n = 0;
    for (int k = 0; k < 8; ++k)
        if (c.level(k) > 0) ++n;
    return n;
}

// A Constitution figure as a single class of k gets it (every game but Pool
// and the Dark Queen): the table's, fighters / paladins / rangers (the Krynn
// games: fighters, rangers, knights - and with the Game Fixes paladins)
// more from 17
int single_con_fig(const classes::Tables& t, int k, int con)
{
    int v = con >= 0 && con < 26 ? kConHp[con] : 0;
    const bool fighter = k == Fighter || k == Ranger || k == Paladin || (t.lay.krynn && k == Monk);
    if (fighter && (k != Paladin || !t.lay.krynn || rules::fix(rules::kFixPalHp))) {
        if (con == 17) v += 1;
        else if (con == 18) v += 2;
        else if (con == 19 || con == 20) v += 3;
        else if (con >= 21 && con <= 23) v += 4;
        else if (con >= 24 && con <= 25) v += 5;
    }
    return v;
}

// A multi-class's hit points with the Game Fixes (Tom, 2026-11-06; SPEC 12):
// each class in `mask` gains what a single class of it gets in this game
// (its dice - the better of two rolls, Pool's one roll raised at 1st level -
// with the Constitution figure a single class of it gets, or the fixed gain
// past its hit dice; at least 1), the gains summed and divided by the
// classes held, at least 1. Creation: every class's 1st level; training: the
// classes trained (one, or Pool's / the Dark Queen's every ready class) - so
// a class's levels each add its share, the division done once a training.
// `dice_share`: the dice's part (record 0xAC, hit points rolled), the same
// way. The originals' own (shared dice, the Constitution per class held or
// the fighter's 17+ never) is kept with the switch off
int multi_hp(const party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, int held,
             int* dice_share)
{
    HpDice hp_dice(d);
    const int con = stat_full(c, 4);
    const bool kr = t.lay.krynn, curse = !t.lay.pool && !t.lay.secret && !kr;
    static const int kOrder[8] = {0, 1, 2, 3, 4, 5, 6, 7};
    int sum = 0, dice = 0;
    for (int i = 0; i < (t.lay.queen ? 7 : 8); ++i) {
        const int k = t.lay.queen ? kQueenOrder[i] : kOrder[i];
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        int roll = 0, cf = 0;
        if (t.lay.pool) {
            // (Pool: one roll, a 1st level's at least 2/3 of the die; the
            // figure once, a fighter's more over 16 - create_facts.md 1.12 / 2.5)
            roll = d.roll(f.hp_dice[k], lv > 1 ? 1 : f.hp_count[k]);
            if (lv == 1 && roll < f.hp_dice[k] * 2 / 3) roll = f.hp_dice[k] * 2 / 3;
            cf = (con >= 0 && con < 26 ? kConHp[con] : 0) +
                 (k == Fighter || (classes::pool_classes() && k == Ranger) ? (con > 16) + (con > 17) : 0);
            if (classes::pool_classes() && k == Ranger && lv == 1) cf *= 2;       // (its two dice)
        } else if (lv < t.max_hit_dice(k)) {
            int n, sides;
            if (t.lay.queen) {
                n = lv > 1 ? 1 : t.u8(static_cast<uint16_t>(t.lay.q_hp_count + k));
                sides = t.u8(static_cast<uint16_t>(t.lay.q_hp_sides + k));
            } else {
                n = lv > 1 || (kr && k == Cleric && c.ext[party::kExtGod] > 4) ? 1 : f.hp_count[k];
                sides = f.hp_dice[k];
            }
            const int a = d.roll(sides, n), b = d.roll(sides, n);
            roll = a > b ? a : b;
            const int fig = t.lay.queen ? queen_con(c, t, k) : single_con_fig(t, k, con);
            // (Curse's / Gateway's figure once a level, a 1st level ranger's
            // twice; the others' a die)
            cf = curse ? fig * (k == Ranger && lv == 1 ? 2 : 1) : fig * n;
        } else if (t.lay.queen) {
            static const uint8_t kPast[11] = {1, 1, 3, 2, 2, 2, 2, 1, 1, 2, 3};
            const int row = t.xp_row(&c, k);
            roll = row >= 0 && row < 11 ? kPast[row] : 1;
        } else if (k == Fighter || k == Paladin || (kr && k == Monk)) {
            roll = 3;                   // (the Krynn paladin's 3: Game Fixes, as its single class)
        } else if (k == Ranger || k == Cleric || k == Thief) {
            roll = 2;
        } else if (k == MagicUser) {
            roll = 1;
        }
        const int g = roll + cf;
        sum += g < 1 ? 1 : g;
        dice += roll;
    }
    if (held < 1) held = 1;
    if (dice_share) *dice_share = dice / held < 1 ? 1 : dice / held;
    return sum / held < 1 ? 1 : sum / held;
}

// A training's multi_hp: the most and the rolled hit points grow, the hit
// points now the most less the damage taken
void multi_gain(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, int held)
{
    uint8_t* r = c.rec;
    int dice = 0;
    const int up = multi_hp(c, t, f, d, mask, held, &dice);
    const int lost = (r[kHpMax] - r[kHp]) & 0xFF;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + dice);
    // (our rule, so never past the byte: the maximum stops at 255)
    r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + up > 255 ? 255 : r[kHpMax] + up);
    r[kHp] = static_cast<uint8_t>(lost > r[kHpMax] ? 0 : r[kHpMax] - lost);
}

} // namespace

int queen_icon(int sex, int qrace, int qcls, int alignment)
{
    // (its createPlayer, ovl 5 +0x1: by sex, then kender, dwarves or the
    // rest, then its class; a cleric's and a mage's by good or not)
    static const uint8_t kMale[3][17] = {
        {47, 0, 43, 0, 42, 0, 46, 0, 43, 43, 42, 47, 46, 43, 43, 43, 46},
        {37, 0, 34, 34, 34, 0, 39, 0, 34, 34, 34, 37, 39, 34, 34, 34, 39},
        {23, 0, 3, 2, 8, 27, 17, 1, 3, 3, 8, 23, 17, 3, 3, 3, 17}};
    static const uint8_t kFemale[3][17] = {
        {43, 0, 45, 0, 44, 0, 45, 0, 45, 45, 44, 43, 45, 45, 45, 45, 45},
        {38, 0, 36, 36, 36, 0, 40, 0, 36, 36, 36, 38, 40, 36, 36, 36, 40},
        {24, 12, 10, 11, 14, 31, 20, 0, 10, 10, 14, 24, 20, 10, 10, 10, 20}};
    if (qcls < 0 || qcls > 16) return 0;
    const int g = qrace == 5 ? 0 : qrace == 3 || qrace == 4 ? 1 : 2;
    int v = (sex ? kFemale : kMale)[g][qcls];
    // (the others' clerics and mages: not good the next picture)
    if (g == 2 && alignment % 3 != 0 && (qcls == 0 || qcls == 5 || qcls == 11)) v = sex ? (qcls == 5 ? 32 : 25) : (qcls == 5 ? 28 : 26);
    return v;
}

void queen_mu_book(party::Character& c, const classes::Tables& t)
{
    // (its save, ovl 5 +0x30D3: the magic-user spells of 1st level, a
    // robe's lists by the slots of levels 2-8 - White's or the others' -,
    // with 9th level slots every magic-user spell)
    if (c.level(classes::MagicUser) <= 0) return;
    static const uint8_t kWhite[7][6] = {{29, 33, 34}, {46, 47, 49, 52, 54}, {82, 88, 81, 85, 87}, {91, 92}, {112},
                                         {115, 117}, {121}};
    static const uint8_t kOther[7][6] = {{30, 31, 32, 34, 35}, {45, 47, 48, 50, 51, 55}, {84, 83, 85, 87},
                                         {92, 118, 119}, {113, 114, 111}, {117}, {123}};
    const bool all = classes::slots(c, 2, 9) > 0;
    for (int s = 1; s < 127 && s < t.lay.spell_count; ++s)
        if (t.spell_class(s) == 2 && (all || t.spell_level(s) == 1)) learn(c, s);
    for (int l = 2; l <= 8; ++l) {
        if (classes::slots(c, 2, l) <= 0) continue;
        for (uint8_t s : (c.ext[party::kExtRobe] == 1 ? kWhite : kOther)[l - 2])
            if (s) learn(c, s);
    }
}

void queen_roll(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d)
{
    uint8_t* r = c.rec;
    for (int k = 0; k < 8; ++k)
        if (r[kLevels + k]) r[kLevels + k] = 1;
    r[kHitDice] = 1;
    queen_stats(c, t, d);
    r[kAttacks] = 2;
    r[kDiceBase] = 1;
    r[kSidesBase] = 2;
    r[kBaseMove] = 12;
    // (its slots on nothing: a cleric's 1st level ones by the table and its
    // first list, a magic-user its six spells - the training that follows
    // works the slots out again at every level)
    classes::spell_slots(c, t);
    if (c.level(classes::MagicUser) > 0) {
        for (uint8_t s : f.mu_first)
            if (s) learn(c, s);
        for (uint8_t s : f.mu_more)
            if (s) learn(c, s);
    }
    put16(r, kMoney + 4 * 2, f.platinum);
    r[kHpMax] = r[kHp] = r[kHpRolled] = 0;
    if (queen_held(c) > 1 && rules::adnd(rules::kAdndMultiHp)) {
        int dice = 0;                   // (a multi-class with the Game Fixes: multi_hp)
        r[kHpMax] = r[kHp] = static_cast<uint8_t>(multi_hp(c, t, f, d, 0xFF, queen_held(c), &dice));
        r[kHpRolled] = static_cast<uint8_t>(dice);
    } else {
        queen_hp(c, t, d, 0xFF, queen_held(c));
    }
    classes::class_bonuses(c, t);
    while (train(c, t, f, d, true)) {
    }
}

void begin(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int race, int sex, int cls,
           int alignment, int god)
{
    c = party::Character{};
    if (t.lay.queen) {
        queen_begin(c, t, f, d, race >= classes::kKrynnRace ? race - classes::kKrynnRace : party::race_to_krynn(race), sex,
                    cls, alignment, god);
        return;
    }
    uint8_t* r = c.rec;
    // (Champions: its own race kept in ext, the record Curse's number; the
    // tables' rows by its own - race_code)
    const int code = race;
    if (race >= classes::kKrynnRace) {
        c.ext[party::kExtRace] = static_cast<uint8_t>(race - classes::kKrynnRace);
        race = party::race_from_krynn(c.ext[party::kExtRace]);
    }
    for (int i = 0; i < 6; ++i) r[kIconColours + i] = static_cast<uint8_t>(((f.icon_colours[i] + 8) << 4) + f.icon_colours[i]);
    r[kBaseAc] = 50;
    r[kThac0] = 40;
    r[kInCombat] = 1;
    r[kFieldDE] = 1;
    r[kModId] = static_cast<uint8_t>(d.random(256));
    r[kIconId] = 0x0A;

    r[kRace] = static_cast<uint8_t>(race);
    r[kIconSize] = race == 1 || race == 3 || race == 5 ? 1 : 2;
    r[0x13F] = r[0x140] = t.lay.pool ? 1 : 0;      // (Pool: the portrait's head and body, from 1)
    if (race == 1 || race == 5) add_affect(c, f.poison_save);     // (Pool's dwarves and halflings)
    if (t.lay.krynn) {
        // Champions' races' effects (GAME.OVR 0x20ABB on): kender 0x5C 0x5E,
        // dwarves 0x5E 0x1A 0x2F, elves 0x5F, half-elves 0x12
        switch (c.ext[party::kExtRace]) {
        case 5: add_affect(c, f.kender_fear); add_affect(c, f.con_save); break;
        case 3:
        case 4:
            add_affect(c, f.con_save);
            add_affect(c, f.dwarf_orc);
            add_affect(c, f.giants);
            break;
        case 0:
        case 1: add_affect(c, f.elf_sleep); break;
        case 2: add_affect(c, f.halfelf); break;
        default: break;
        }
    } else if (t.lay.dk) {
        // Darkness's races' effects in its order (GAME.OVR 0x149AA): dwarves
        // 0x2F 0x1A 0x61, gnomes 0x30 0x07 0x61, halflings 0x61, elves 0x5F,
        // half-elves 0x12; its record's 0x1A4 / 0x1A5 (flags) are 2 (0x16217)
        switch (race) {
        case 1: add_affect(c, f.giants); add_affect(c, f.dwarf_orc); add_affect(c, f.con_save); break;
        case 3: add_affect(c, f.gnome_extra); add_affect(c, f.gnome_giant); add_affect(c, f.con_save); break;
        case 5: add_affect(c, f.con_save); break;
        case 2: add_affect(c, f.elf_sleep); break;
        case 4: add_affect(c, f.halfelf); break;
        default: break;
        }
        r[0x14B] = 2;
        c.ext[party::kExtFlags2] = 2;
        r[kModId] = 0;                          // (its 0x171: left 0)
    } else switch (race) {
    case 5: add_affect(c, f.con_save); break;
    case 1:
        add_affect(c, f.con_save);
        add_affect(c, f.dwarf_orc);
        add_affect(c, f.giants);
        break;
    case 3:
        add_affect(c, f.con_save);
        add_affect(c, f.gnome_giant);
        if (!t.lay.secret) add_affect(c, f.giants);     // (Secret's gnomes: 0x30, 0x07, 0x61 only)
        add_affect(c, f.gnome_extra);
        break;
    case 2: add_affect(c, f.elf_sleep); break;
    case 4: add_affect(c, f.halfelf); break;
    default: break;
    }
    r[kSex] = static_cast<uint8_t>(sex);

    r[kClass] = static_cast<uint8_t>(cls);
    r[kHitDice] = 1;
    const uint8_t lv = cls >= 0 && cls < 17 ? kStartLevels[cls] : 0;
    for (int k = 0; k < 8; ++k)
        if (lv & (1 << k)) r[kLevels + k] = 1;
    put32(r, kExp, t.lay.pool ? 0 : start_exp(cls, t.lay.secret, t.lay.dk, f.start_xp));
    if (r[kLevels + classes::Paladin]) {
        r[kCures] = 1;
        add_affect(c, f.prot_evil);
    }
    if (r[kLevels + classes::Ranger]) add_affect(c, f.ranger_giant);

    r[kAlign] = static_cast<uint8_t>(alignment);
    if (t.lay.krynn) krynn_start(c, god, t.lay.dkk ? start_exp(cls, false, false, f.start_xp) : 0);
    if (t.lay.dk) {
        // Darkness's first icon (GAME.OVR 0x179A5, before the editor): the
        // head - halflings 3, women 9 (small races 7), men 5 (small 0) -; the
        // body - clerics 23, rangers 1, paladins and fighters 24,
        // magic-users 29, thieves 5 (the first that fits)
        r[0x141] = race == 5 ? 3 : sex == 1 ? (r[kIconSize] == 2 ? 9 : 7) : (r[kIconSize] == 2 ? 5 : 0);
        r[0x142] = r[kLevels + classes::Cleric] ? 23 : r[kLevels + classes::Ranger] ? 1
                 : (r[kLevels + classes::Paladin] || r[kLevels + classes::Fighter]) ? 24
                 : r[kLevels + classes::MagicUser] ? 29 : 5;
    }

    // Age: the race's dice for the class; a fixed age for multi-classes
    auto age_entry = [&](int e, int* base, int* count, int* sides) {
        // (Champions: 8 classes' entries a race - the knight's last)
        const uint16_t at = static_cast<uint16_t>(t.lay.race_ages + t.race_row(code) * (t.lay.krynn ? 32 : 28) + e * 4);
        *base = t.u16(at);
        *count = t.u8(static_cast<uint16_t>(at + 2));
        *sides = t.u8(static_cast<uint16_t>(at + 3));
    };
    int base, count, sides;
    if (cls <= Monk) {
        age_entry(cls, &base, &count, &sides);
        // (Paladins and Rangers: PoolRad has no age for a half-elf ranger - its fighter's)
        if (t.lay.pool && !t.lay.queen && cls == Ranger && base == 0 && classes::pool_classes())
            age_entry(Fighter, &base, &count, &sides);
        // (Darkness adds 10 years to a single class's - GAME.OVR 0x1528A)
        put16(r, kAge, d.roll(sides, count) + base + (t.lay.dk ? 10 : 0));
    } else {
        // (the entry: Curse's thief one for the magic-users, Pool's and Secret's
        // magic-user one - Secret's GAME.OVR 0x1E8F5: DS 0x4E59 = entry 5)
        const int mu = t.lay.pool || t.lay.secret ? 5 : 6;
        const int e = cls == FighterThief ? 2 : (cls == FighterMU || cls == FighterMUThief || cls == MUThief) ? mu : 0;
        age_entry(e, &base, &count, &sides);
        put16(r, kAge, base + count * sides);
    }
    classes::class_bonuses(c, t);
}

void roll(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d)
{
    if (t.lay.queen) {
        queen_roll(c, t, f, d);
        return;
    }
    uint8_t* r = c.rec;
    const int race = race_code(c, t), sex = c.sex() ? 1 : 0, cls = c.cls(), age = c.age();
    // Back to level 1, no spells, no money (a reroll starts again)
    for (int k = 0; k < 8; ++k)
        if (r[kLevels + k]) r[kLevels + k] = 1;
    r[kHitDice] = 1;
    // (the whole book: the spells past 100 are the same array's rest in the
    // originals' records - Secret 0xD5, Champions 0xC7, Death Knights' spell
    // part 0xAE, Darkness 0x117 / 0x128 -, kept in ext by the engine)
    memset(r + kSpellBook, 0, 100);
    memset(c.ext + party::kExtBook, 0, 17);
    memset(c.ext + party::kExtBook2, 0, 9);
    memset(r + kMoney, 0, 14);
    const bool pool = t.lay.pool;
    put32(r, kExp, pool ? 0 : start_exp(cls, t.lay.secret, t.lay.dk, f.start_xp));
    if (t.lay.krynn) krynn_start(c, c.ext[party::kExtGod], t.lay.dkk ? start_exp(cls, false, false, f.start_xp) : 0);

    // Secret adds its races' adjustments to each roll (GAME.OVR 0x1EA28):
    // dwarves Con +1 Cha -1, elves Dex +1 Con -1, halflings Str -1 Dex +1
    auto race_adj = [&](int i) {
        if (t.lay.krynn) {
            // Champions (GAME.OVR ovl 0xA4 +0x1680) and Death Knights (ovl
            // 0x61 +0x1586): the code's races' own - dwarves Con +1 Cha -1,
            // elves Dex +1 Con -1, half-elves Dex +2, kender Str -1 Dex +2 -
            // but it tests the race list's loop counter, left at its last
            // line (human), not the race picked, so the originals never add
            // them (checked in DOSBox: Champions' kender keep their Dex);
            // with Game Fixes on, the races' own (SPEC 12)
            if (!rules::fix(rules::kFixRaceAdj)) return 0;
            switch (c.ext[party::kExtRace]) {
            case 3: case 4: return i == 4 ? 1 : i == 5 ? -1 : 0;
            case 0: case 1: return i == 3 ? 1 : i == 4 ? -1 : 0;
            case 2: return i == 3 ? 2 : 0;
            case 5: return i == 0 ? -1 : i == 3 ? 2 : 0;
            default: return 0;
            }
        }
        if (!t.lay.secret) {
            // PoolRad's (poolrad-decomp ovl16:1236), Curse's (GAME.OVR 0x215F3) and Gateway's (0x27DAB) - the same
            // code: the roll's changes for dwarves Con +1 Cha -1, elves Dex +1 Con -1, halflings Str -1 Dex +1,
            // half-orcs Str +1 Con +1 Cha -2 - but it tests [bp-0x17], the race menu's loop variable, 7 after the
            // loop, so the originals never add them; with the Race Adjustments fix the race picked (Tom,
            // 2026-12-14 / 15). Then held to the race's limits as any roll (Tom, 2026-12-15).
            if (!rules::fix(rules::kFixRaceAdj)) return 0;
            switch (race) {
            case 1: return i == 4 ? 1 : i == 5 ? -1 : 0;
            case 2: return i == 3 ? 1 : i == 4 ? -1 : 0;
            case 5: return i == 0 ? -1 : i == 3 ? 1 : 0;
            case 6: return i == 0 ? 1 : i == 4 ? 1 : i == 5 ? -2 : 0;
            default: return 0;
            }
        }
        // (Secret's (GAME.OVR 0x1EA28), Darkness's (0x15449) and Treasures' (0x1AAF5) programs test [bp-0x17],
        // the race menu's loop variable - its last line, human - not the race picked, so they never add them
        // (Secret's too: found 2026-12-15 - the engine had added them always); AD&D's with the Race Adjustments
        // fix - SPEC 12)
        if (!rules::fix(rules::kFixRaceAdj)) return 0;
        switch (race) {
        case 1: return i == 4 ? 1 : i == 5 ? -1 : 0;
        case 2: return i == 3 ? 1 : i == 4 ? -1 : 0;
        case 5: return i == 0 ? -1 : i == 3 ? 1 : 0;
        default: return 0;
        }
    };
    for (int i = 0; i < 7; ++i) set_stat(c, i, 0);
    for (int k = 0; k < 6; ++k)
        for (int i = 0; i < 6; ++i) {
            const int v = d.roll(6, 3) + (pool ? 0 : 1) + race_adj(i);     // (Pool: no +1)
            if (v > stat_full(c, i)) set_stat(c, i, v);
        }
    // The age's effects (the program's: per stat, for each age bracket the
    // character is past)
    static const int8_t kAgeEffect[6][5] = {
        {1, -1, -2, -1, 0},    // Str
        {0, 1, 0, 1, 0},       // Int
        {-1, 1, 1, 1, 0},      // Wis
        {0, 0, -2, -1, 0},     // Dex
        {0, -1, -1, -1, 0},    // Con
        {0, 0, 0, 0, 0},       // Cha
    };
    const uint16_t lim = static_cast<uint16_t>(t.lay.stat_limits + t.race_row(race) * 16);
    for (int i = 0; i < 6; ++i) {
        int v = stat_full(c, i);
        for (int b = 0; b < 5; ++b) {
            const bool past = t.u16(static_cast<uint16_t>(t.lay.age_brackets + t.race_row(race) * 10 + b * 2)) < age;
            // Secret's Wisdom: -1 while NOT past the first bracket - the young
            // (GAME.OVR 0x1EEB9: the decrement skipped when the bracket < age;
            // Champions' ovl 0xA4 +0x1B2B and Death Knights' ovl 0x61 +0x1A32
            // the same)
            if ((t.lay.secret || t.lay.krynn) && i == 2 && b == 0) {
                if (!past) --v;
                continue;
            }
            if (v > 0 && past) v += kAgeEffect[i][b];
        }
        int lo, hi;
        if (i == 0) {
            lo = t.u8(static_cast<uint16_t>(lim + sex));
            hi = t.u8(static_cast<uint16_t>(lim + 2 + sex));
        } else {
            lo = t.u8(static_cast<uint16_t>(lim + 4 + i * 2));
            hi = t.u8(static_cast<uint16_t>(lim + 5 + i * 2));
        }
        if (v > hi) v = hi;
        if (v < lo) v = lo;
        const int mn = t.u8(static_cast<uint16_t>(t.lay.class_min + cls * 6 + i));
        if (v < mn) v = mn;
        if (!pool && i == 2 && v < 13 && cls >= ClericFighter && cls <= ClericThief) v = 13;   // multi-class clerics (Curse)
        set_stat(c, i, v);
        if (i == 0 && v == 18 && (c.level(classes::Fighter) || c.level(classes::Ranger) || c.level(classes::Paladin))) {
            int e = d.random(100) + 1;
            const int emax = t.u8(static_cast<uint16_t>(lim + 4 + sex));
            if (e > emax) e = emax;
            set_stat(c, 6, e);
        }
    }

    r[kHp] = r[kHpMax];
    r[kAttacks] = 2;
    r[kDiceBase] = 1;
    r[kSidesBase] = 2;
    r[kUsesStr] = 1;
    r[kBaseMove] = 12;
    memset(r + kCastCount, 0, 15);
    int held = 0;
    for (int k = 0; k < 8; ++k) {
        if (!c.level(k)) continue;
        ++held;
        if (k == classes::Cleric && t.lay.krynn) {
            // Champions (GAME.OVR 0x2236F): a slot for a good god's cleric,
            // two for a neutral one's; the spells of its list (DS 0x423A)
            r[kCastCount] = c.ext[party::kExtGod] <= 4 ? 1 : 2;
            classes::spell_slots(c, t);
            for (uint8_t s : f.cleric_first)
                if (s) learn(c, s);
                else break;
        } else if (k == classes::Cleric) {
            r[kCastCount] = 1;
            classes::spell_slots(c, t);
            for (int s = 1; s < t.lay.spell_count; ++s)
                if (t.spell_class(s) == 0 && t.spell_level(s) == 1) learn(c, s);
        } else if (k == classes::MagicUser) {
            r[kCastCount + 10] = 1;
            for (uint8_t s : f.mu_first) learn(c, s);
            if (t.lay.dkk) {
                // (Death Knights, ovl 0x61 +0x20E6: seven - mu_first and these)
                for (uint8_t s : f.mu_more)
                    if (s) learn(c, s);
            } else if (t.lay.krynn) {
                learn(c, f.mu_level2);         // (Champions: five - 0x22444)
            }
        } else if (k == classes::Thief && t.lay.secret && !t.lay.dk) {
            // Secret's thieves start with 2d6 gold (GAME.OVR 0x1F589, record
            // 0x109; DOSBox: a new human thief with GOLD 7)
            put16(r, kMoney + 3 * 2, d.roll(6, 2));
        }
    }
    if (t.lay.dkk) {
        put16(r, kMoney + 4 * 2, f.platinum);   // Death Knights: 500 steel (ovl 0x61 +0x2154)
    } else if (t.lay.krynn) {
        // Champions' steel (GAME.OVR 0x22364): per class held clerics 3d6,
        // fighters and rangers 5d4, mages 2d4, thieves 2d6, a knight 1d4 in
        // place of the rest; the share by classes is never taken (the loop
        // always ends at 7 - 0x22489); then 20% more
        int s = 0;
        for (int k = 0; k < 8; ++k) {
            if (!c.level(k)) continue;
            if (k == classes::Monk) s = d.roll(4, 1);
            else if (k == classes::Fighter || k == classes::Ranger) s += d.roll(4, 5);
            else if (k == classes::Cleric) s += d.roll(6, 3);
            else if (k == classes::MagicUser) s += d.roll(4, 2);
            else if (k == classes::Thief) s += d.roll(6, 2);
        }
        s &= 0xFF;
        put16(r, kMoney + 3 * 2, (s + s * 20 / 100) & 0xFF);
    } else if (pool) {
        // Pool: gold only, 10 x the classes' money dice (a byte), shared
        // by the classes held (create_facts.md 1.11)
        int sum = 0, n = 0;
        for (int k = 0; k < 8; ++k)
            if (c.level(k)) {
                sum += d.roll(t.u8(static_cast<uint16_t>(t.lay.money_dice + 2 * k + 1)),
                              t.u8(static_cast<uint16_t>(t.lay.money_dice + 2 * k)));
                ++n;
            }
        put16(r, kMoney + 3 * 2, n ? (sum & 0xFF) * 10 / n : 0);
    } else if (t.lay.dk) {
        put16(r, kMoney + 4 * 2, 200);          // Darkness: 200 platinum (GAME.OVR 0x15FB5)
    } else if (!t.lay.secret) {
        put16(r, kMoney + 4 * 2, f.platinum ? f.platinum : 300);   // 300 platinum (Secret's start with none; Gateway 35)
    }

    if (held > 1 && rules::adnd(rules::kAdndMultiHp)) {
        // (a multi-class with the Game Fixes: each class's 1st level as a
        // single class's, shared - Tom, 2026-11-06; multi_hp)
        int dice = 0;
        r[kHpMax] = r[kHp] = static_cast<uint8_t>(multi_hp(c, t, f, d, 0xFF, held, &dice));
        r[kHpRolled] = static_cast<uint8_t>(dice);
        classes::class_bonuses(c, t);
        // (then trained as the game's own creation goes on: not Pool's or Champions')
        if (!pool && (!t.lay.krynn || t.lay.dkk))
            while (train(c, t, f, d, true)) {
            }
        if (t.lay.dk && c.level(classes::MagicUser) > 0) dk_mu_book(c, t, f);
        return;
    }
    if (t.lay.secret) {
        // Secret's creation: its hit point routine on nothing (GAME.OVR 0x1F5B4)
        r[kHpMax] = r[kHp] = r[kHpRolled] = 0;
        secret_hp(c, t, f, d, 0xFF, held);
        classes::class_bonuses(c, t);
        while (train(c, t, f, d, true)) {
        }
        // (Darkness: a magic-user's book by its slots - at its save in the
        // original, GAME.OVR 0x16287; nothing between looks at it)
        if (t.lay.dk && c.level(classes::MagicUser) > 0) dk_mu_book(c, t, f);
        return;
    }
    if (t.lay.krynn) {
        // Champions' creation: Secret's hit point routine on nothing (GAME.OVR 0x224C9)
        r[kHpMax] = r[kHp] = r[kHpRolled] = 0;
        secret_hp(c, t, f, d, 0xFF, held);
        classes::class_bonuses(c, t);
        // (Death Knights: then trained as far as the experience goes - its
        // ovl 0x92 +0x66, silent)
        if (t.lay.dkk)
            while (train(c, t, f, d, true)) {
            }
        return;
    }
    const int rolled = hp_roll(c, t, f, d, 0xFF);
    int hp = rolled;
    const int adj = con_hp_adj(c, t);
    if (held < 1) held = 1;
    if (adj < 0) hp = hp > -adj + held ? (hp + adj) / held : 1;
    else hp = (hp + adj) / held;
    if (hp < 1) hp = 1;
    r[kHpMax] = static_cast<uint8_t>(hp);
    r[kHp] = r[kHpMax];
    r[kHpRolled] = static_cast<uint8_t>(rolled / held);

    classes::class_bonuses(c, t);
    if (!pool)
        while (train(c, t, f, d, true)) {
        }
}

void set_name(party::Character& c, const char* name)
{
    size_t n = strlen(name);
    if (n > party::kNameMax) n = party::kNameMax;
    memset(c.rec, 0, 16);
    c.rec[0] = static_cast<uint8_t>(n);
    memcpy(c.rec + 1, name, n);
}

int ready_classes(const party::Character& c, const classes::Tables& t)
{
    int bits = 0;
    const uint32_t xp = c.exp();
    for (int k = 0; k < classes::kClasses; ++k) {
        const int lv = c.level(k);
        if (lv <= 0 || lv >= t.top_level() || train_limited(c, t, k, lv)) continue;
        const int32_t need = t.exp_needed(k, lv, &c);
        if (need > 0 && static_cast<uint32_t>(need) <= xp) bits |= 1 << k;
    }
    return bits;
}

int trainable(const party::Character& c, const classes::Tables& t)
{
    int mask = 0;
    const int bits = ready_classes(c, t);
    for (int k = 0; k < classes::kClasses; ++k)
        if (bits >> k & 1) mask |= t.u8(static_cast<uint16_t>(t.lay.class_masks + k));
    return mask;
}

int train_pick(const party::Character& c, const classes::Tables& t, uint32_t* exp_after)
{
    // The experience figure to go on from `lvl` (none past the table)
    auto need_at = [&](int k, int lvl) -> int32_t { return t.exp_needed(k, lvl, &c); };
    const uint32_t xp = c.exp();
    int ready = 0, last = 0;
    int32_t keep = 0;
    for (int k = 0; k < classes::kClasses; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        last = lv;
        if (train_limited(c, t, k, lv)) continue;
        const int32_t need = need_at(k, lv);
        if (need <= 0 || static_cast<uint32_t>(need) > xp) continue;
        ready |= t.u8(static_cast<uint16_t>(t.lay.class_masks + k));
        int32_t after = need_at(k, lv + 1);
        // (Darkness GAME.OVR 0x189BA, Treasures the same: no less than what
        // any class held needs for ITS next level - a class still short of
        // its level is not cut off from it)
        // (Curse / Gateway with Training Every Class: the same)
        if (t.lay.dk || (!t.lay.pool && !t.lay.queen && !t.lay.secret && !t.lay.krynn && rules::fix(rules::kFixTrainAll)))
            for (int j = 0; j < 7; ++j)
                if (c.level(j) > 0 && need_at(j, c.level(j)) > after) after = need_at(j, c.level(j));
        if (after > 0 && xp >= static_cast<uint32_t>(after) && after > keep) keep = after - 1;
    }
    if (t.lay.queen && ready) {
        // The Dark Queen's hall (queen_facts_4.md 6) looks again at the ready
        // class needing the most to go on from the level of the last class
        // held in its own order (cleric, knight, fighter, paladin, ranger,
        // magic-user, thief - a level left over from its first loop): the
        // experience to go a level past that, less one, is kept too when
        // more
        int stale = 0;
        for (int i = 0; i < 7; ++i) {
            const int k = i == 1 ? 7 : i;
            if (c.level(k) > 0) stale = c.level(k);
        }
        int pk = -1;
        int32_t most = 0;
        for (int i = 0; i < 7; ++i) {
            const int k = i == 1 ? 7 : i;
            if (!(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & ready)) continue;
            const int32_t need = need_at(k, stale);
            if (need > most) {
                most = need;
                pk = k;
            }
        }
        if (pk >= 0) {
            const int32_t after = need_at(pk, stale + 1);
            if (after > 0 && xp >= static_cast<uint32_t>(after) && after - 1 > keep) keep = after - 1;
        }
    }
    if (t.lay.pool || t.lay.queen) {
        // Pool (create_facts.md 3): every ready class trains, a level each
        // (the Dark Queen's hall too, ovl 5 +0x5052)
        *exp_after = keep > 0 ? static_cast<uint32_t>(keep) : xp;
        return ready;
    }
    int pick = -1;
    int32_t most = 0;
    for (int k = 0; k < classes::kClasses; ++k)
        if (t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & ready) {
            const int32_t need = need_at(k, last);
            if (need > most) {
                most = need;
                pick = k;
            }
        }
    if (pick >= 0) {
        // Curse (GAME.OVR, "mov [bp-0xA],al") and Gateway ("mov [bp-0xB],al")
        // train this class ALONE; Secret, Champions, Death Knights, Darkness
        // and Treasures OR its mask into the ready ones ("or al,[bp-0xA]":
        // Secret after its 0x21FF4, Champions 0x24F71, Death Knights 0x196EA,
        // Darkness 0x18B11, Treasures after 0x1DEDC) - every ready class
        // trains, a level each (DOSBox, Darkness: "will become: a level 6
        // Fighter and a level 10 Magic-User", the experience kept)
        // (their mistake - the level waiting in the other class is lost with
        // the experience: Game Fixes' Training Every Class trains them all)
        if (!t.lay.secret && !t.lay.krynn && !rules::fix(rules::kFixTrainAll))
            ready = t.u8(static_cast<uint16_t>(t.lay.class_masks + pick));
        const int32_t after = need_at(pick, last + 1);
        if (after > 0 && xp >= static_cast<uint32_t>(after) && after > keep) keep = after - 1;
    }
    *exp_after = keep > 0 ? static_cast<uint32_t>(keep) : xp;
    return ready;
}

namespace {
void train_classes_now(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, bool silent);
}
// Training, the hit points each new level gave written in the level book
// (the AD&D 1E drain takes them; a multi-class's gain shared by the classes
// trained together)
void train_classes(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, bool silent)
{
    uint8_t before[8];
    for (int k = 0; k < 8; ++k) before[k] = c.rec[kLevels + k];
    const int hp0 = c.rec[kHpMax];
    train_classes_now(c, t, f, d, mask, silent);
    if (!levelbook::have_file()) return;
    int up = 0;
    for (int k = 0; k < 8; ++k)
        if (c.rec[kLevels + k] > before[k]) ++up;
    if (!up) return;
    const int gain = c.rec[kHpMax] - hp0;
    char name[24];
    c.name(name, sizeof name);
    int first = 1;
    for (int k = 0; k < 8; ++k) {
        if (c.rec[kLevels + k] <= before[k]) continue;
        const int share = gain > 0 ? gain / up + (first ? gain % up : 0) : 0;
        first = 0;
        levelbook::set_hp(name, k, c.rec[kLevels + k], share);
    }
}
namespace {
void train_classes_now(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, bool silent)
{
    uint8_t* r = c.rec;
    if (t.lay.queen) {
        // (the Dark Queen's, ovl 5 +0x5052: the classes a level each, its
        // class values again, a magic-user's spells (silent training's
        // lists; a hall's pick is the caller's), the hit points)
        for (int k = 0; k < classes::kClasses; ++k)
            if (c.level(k) > 0 && (t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) ++r[kLevels + k];
        classes::class_bonuses(c, t);
        if (silent) queen_mu_spells(c);
        if (queen_held(c) > 1 && rules::adnd(rules::kAdndMultiHp)) multi_gain(c, t, f, d, mask, queen_held(c));
        else queen_hp(c, t, d, mask, queen_held(c));
        return;
    }
    int held = 0;
    for (int k = 0; k < classes::kClasses; ++k) {
        if (c.level(k) <= 0) continue;
        ++held;
        if (t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask) {
            ++r[kLevels + k];
            // A level lost (record 0xE7, its hit points 0xE8) is made up by
            // one trained: its share of the lost hit points no longer owed
            // (the original's train_player)
            if (rules::lost_levels(r[0xE7]) > 0) {
                r[0xE8] = static_cast<uint8_t>(r[0xE8] - r[0xE8] / r[0xE7]);
                --r[0xE7];
            }
        }
    }
    classes::class_bonuses(c, t);
    if (silent) {
        switch (c.level(classes::MagicUser)) {
        case 2: learn(c, f.mu_level2); break;
        case 3:
            learn(c, f.mu_level3[0]);
            learn(c, f.mu_level3[1]);
            break;
        case 4: learn(c, f.mu_level4); break;
        case 5: learn(c, f.mu_level5); break;
        default: break;
        }
        // Secret's: whole lists at levels 6-9 (GAME.OVR 0x22921)
        const int lv = c.level(classes::MagicUser) - f.mu_by_level_from;
        if (f.mu_by_level && lv >= 0 && lv < f.mu_by_level_n)
            for (uint8_t s : f.mu_by_level[lv])
                if (s) learn(c, s);
    }
    if (r[kHitDice] <= r[kMultiLevel]) return;
    if (held > 1 && rules::adnd(rules::kAdndMultiHp)) {
        multi_gain(c, t, f, d, mask, held);
        return;
    }
    if (t.lay.secret || t.lay.krynn) {
        secret_hp(c, t, f, d, mask, held);
        return;
    }
    const int gain = hp_roll(c, t, f, d, mask);
    if (held < 1) held = 1;
    int inc = gain / held;
    if (inc == 0) inc = 1;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + inc);
    int up = (gain + con_hp_adj(c, t)) / held;
    if (up < 1) up = 1;
    const int lost = r[kHpMax] - r[kHp];
    r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + up);
    r[kHp] = static_cast<uint8_t>(r[kHpMax] - lost);
}
} // namespace

namespace { int class_con_bonus(int con, int cls); }
int hp_rule_most(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    // The rulebook's most (the editor's bound with game limits - Tom's figures, not the game's training's: higher for
    // a multi-class, lower for a class Secret gives two dice at 1st level) (Tom, 2026-12-12: an 18 Constitution F6 / M7 / T7 is (6 x 14 + 7 x 6 + 7 x 8) / 3 = 60, the
    // editor had stopped at the game's own training's 55 - Secret divides each level's roll and Constitution by
    // the classes held and drops the fractions): each class's dice at their highest with its Constitution bonus at
    // every level under its last hit die (level 1's dice count - a ranger's two), its fixed points past it, the
    // classes' totals added and divided once by the classes held
    const int con = stat_full(c, 4);
    const bool kr = t.lay.krynn;
    int total = 0, n = 0;
    for (int k = 0; k <= classes::Monk; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        int cb = class_con_bonus(con, k);
        if (kr && k == 7) cb = class_con_bonus(con, Fighter);
        const int top = t.max_hit_dice(k) > 1 ? t.max_hit_dice(k) : 99;
        const int dice_levels = lv < top ? lv : top - 1;
        // (the rulebook's 1st level: two dice for a ranger (2d8) and a monk (2d4), one for every other class - Tom,
        // 2026-12-12: an 18-Constitution 8th-level cleric is 8 x (8 + 2) = 80; Secret's own tables give a cleric two
        // dice at 1st level, its training's most 90)
        const int count = k == Ranger || (!kr && k == Monk) ? 2 : 1;
        (void)f;
        total += (f.hp_dice[k] + cb) * (dice_levels + count - 1);
        const int fixed = k == Fighter || k == Paladin || (kr && k == 7) ? 3 : k == classes::MagicUser ? 1 : 2;
        if (lv >= top) total += fixed * (lv - top + 1);
    }
    if (!n) return 1;
    const int v = total / n;
    return v < 1 ? 1 : v > 255 ? 255 : v;
}

int hp_trained_most(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    // The member made again at level 1 in each class held (the game's own most for a new character - every die
    // at its highest, Constitution's figure as at creation), then trained by the game's own routine a level at
    // a time back to the levels it has, the dice at their highest: each level's die and its Constitution bonus,
    // a multi-class's share, the last hit die's fixed points. On a copy; no level book written.
    party::Character p = c;
    uint8_t* r = p.rec;
    uint8_t target[8];
    for (int k = 0; k < 8; ++k) {
        target[k] = r[kLevels + k];
        if (r[kLevels + k] > 0) r[kLevels + k] = 1;
    }
    r[0xE7] = 0;
    r[0xE8] = 0;
    classes::class_bonuses(p, t);
    r[kHpMax] = static_cast<uint8_t>(hp_most(p, t, f));
    r[kHp] = r[kHpMax];
    r[kHpRolled] = r[kHpMax];
    Dice d;
    d.max = true;
    int most = r[kHpMax];
    for (bool any = true; any;) {
        any = false;
        for (int k = 0; k < 8; ++k) {
            if (r[kLevels + k] >= target[k]) continue;
            const int mask = t.u8(static_cast<uint16_t>(t.lay.class_masks + k));
            const int was = r[kHpMax];
            const uint8_t lv = r[kLevels + k];
            train_classes_now(p, t, f, d, mask, true);
            if (r[kLevels + k] == lv) r[kLevels + k] = static_cast<uint8_t>(lv + 1);     // (a class the mask missed)
            // (the byte wraps past 255: the most stays at its storage's top)
            most = r[kHpMax] < was ? 255 : most > r[kHpMax] ? most : r[kHpMax];
            if (most >= 255) return 255;
            any = true;
        }
    }
    return most;
}

bool drained(const party::Character& c, bool queen)
{
    if (c.rec[0xE7] > 0 && c.rec[0xE7] < 0x80) return true;   // (0x80 on: filler, never a count - rules::lost_levels)
    // (the best levels in the record's order: the Dark Queen's its own -
    // cleric, knight, fighter ...; Death Knights' knight a byte of its own)
    for (int j = 0; j < 7; ++j)
        if (c.ext[party::kExtBestLevels + j] > c.rec[kLevels + (queen ? kQueenOrder[j] : j)]) return true;
    return !queen && c.ext[party::kExtDkBestKnight] > c.rec[kLevels + 7];
}

bool restore(party::Character& c, const classes::Tables& t)
{
    if (rules::adnd(rules::kAdndDrain) && adnd_restore(c, t)) return true;   // (AD&D 1E: the drained level back)
    uint8_t* r = c.rec;
    const int lost = rules::lost_levels(r[0xE7]);
    if (lost <= 0) return false;
    const int hp = r[0xE8] / lost;
    r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + hp);
    r[kHp] = static_cast<uint8_t>(r[kHp] + hp);
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + hp);
    r[0xE8] = static_cast<uint8_t>(r[0xE8] - hp);
    --r[0xE7];
    int pick = -1, lim_level = 13;
    int32_t lim_exp = 10000000, need_pick = 0;
    for (int k = 0; k <= classes::Monk; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        const int32_t need = t.exp_needed(k, lv, &c);
        // (the Cheats' Disable Race Level Limits takes Restoration's own race limits away too - 2026-12-05)
        if (lv <= lim_level && need > 0 && need < lim_exp && !(g_race_limits && restore_limited(c, k, lv))) {
            pick = k;
            lim_level = lv;
            lim_exp = need;
            need_pick = need;
        }
    }
    if (pick >= 0) {
        ++r[kLevels + pick];
        if (c.exp() < static_cast<uint32_t>(need_pick))
            for (int i = 0; i < 4; ++i) r[kExp + i] = static_cast<uint8_t>(need_pick >> (8 * i));
        classes::class_bonuses(c, t);
    }
    return true;
}

bool train(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, bool silent)
{
    const int mask = trainable(c, t);
    if (!mask) return false;
    train_classes(c, t, f, d, mask, silent);
    return true;
}

// ---- Human Change
namespace {
int present_class(const party::Character& c)
{
    for (int k = 0; k <= classes::Monk; ++k)
        if (c.level(k) > 0) return k;
    return -1;
}
} // namespace

bool can_change(const party::Character& c)
{
    if (c.race() != 7) return false;                       // humans only
    for (int k = 0; k <= classes::Monk; ++k)
        if (c.old_level(k) > 0) return false;
    return present_class(c) >= 0;
}

int change_classes(const party::Character& c, const classes::Tables& t, int* out, int cap)
{
    if (!can_change(c)) return 0;
    const int now = present_class(c);
    for (int i = 0; i < 6; ++i)
        if (t.u8(static_cast<uint16_t>(t.lay.class_min + now * 6 + i)) >= 9 && c.rec[kStats + i * 2] < 15) return 0;
    int list[17];
    const int nl = classes_for(t, c.race(), list, 17);
    int n = 0;
    for (int j = 0; j < nl && n < cap; ++j) {
        const int k = list[j];
        if (k == now || k > classes::Monk) continue;
        bool ok = true;
        for (int i = 0; i < 6 && ok; ++i)
            if (t.u8(static_cast<uint16_t>(t.lay.class_min + k * 6 + i)) >= 9 && c.rec[kStats + i * 2] < 17) ok = false;
        int al[9];
        const int na = alignments_for(t, k, al, 9);
        bool align = false;
        for (int a = 0; a < na; ++a) align = align || al[a] == c.alignment();
        if (ok && align) out[n++] = k;
    }
    return n;
}

void pool_name(const uint8_t* pool, char* out, size_t cap)
{
    if (!cap) return;
    size_t n = pool[0] > 15 ? 15 : pool[0];
    if (n > cap - 1) n = cap - 1;
    memcpy(out, pool + 1, n);
    out[n] = 0;
}

bool pool_is_pc(const uint8_t* pool) { return pool[0x84] <= 0x7F; }

bool pool_effect_kept(uint8_t type)
{
    static const uint8_t kKept[] = {0x12, 0x1A, 0x2F, 0x30, 0x61, 0x6B, 0x7C};
    for (uint8_t k : kKept)
        if (k == type) return true;
    return false;
}

void from_pool(const uint8_t* p, party::Character& c, const classes::Tables& t)
{
    c = party::Character{};
    uint8_t* r = c.rec;
    // Byte runs copied as they are: Pool offset, Curse offset, length
    static const uint16_t kRuns[][3] = {
        {0x00, 0x00, 16},   {0x2D, 0x73, 1},   {0x2E, 0x74, 1},   {0x2F, 0x75, 1},   {0x30, 0x76, 2},
        {0x32, 0x78, 1},    {0x33, 0x79, 56},  {0x6B, 0xDD, 1},   {0x6C, 0xDE, 1},   {0x6D, 0xDF, 5},
        {0x72, 0xE4, 1},    {0x73, 0xE5, 1},   {0x73, 0xE6, 1},   {0x74, 0xE7, 1},   {0x75, 0xE8, 1},
        {0x76, 0xE9, 1},    {0x77, 0xEA, 8},   {0x83, 0xF6, 1},   {0x84, 0xF7, 1},   {0x85, 0xF8, 1},
        {0x86, 0xF9, 2},    {0x96, 0x109, 8},  {0x9E, 0x119, 1},  {0x9F, 0x11A, 1},  {0xA0, 0x11B, 1},
        {0xA1, 0x11C, 8},   {0xA9, 0x124, 1},  {0xAA, 0x125, 1},  {0xAB, 0x126, 1},  {0xAC, 0x127, 4},
        {0xB0, 0x12B, 1},   {0xB1, 0x12C, 1},  {0xB2, 0x12D, 3},  {0xB5, 0x137, 3},  {0xB8, 0x13C, 2},
        {0xBA, 0x13E, 3},   {0xBD, 0x141, 2},  {0xC0, 0x144, 7},  {0x100, 0x185, 1}, {0x101, 0x186, 1},
        {0x102, 0x187, 2},  {0x10C, 0x195, 1}, {0x10D, 0x196, 1}, {0x10E, 0x197, 1}, {0x110, 0x199, 1},
        {0x111, 0x19A, 2},  {0x113, 0x19C, 8}, {0x11B, 0x1A4, 1}, {0x11C, 0x1A5, 1},
    };
    for (const auto& run : kRuns) memcpy(r + run[1], p + run[0], run[2]);
    if (r[0] > 15) r[0] = 15;
    // The stats, held to the race's and sex's limits
    const int race = r[kRace], sex = r[kSex] ? 1 : 0;
    const uint16_t lim = static_cast<uint16_t>(t.lay.stat_limits + t.race_row(race) * 16);
    for (int i = 0; i < 6; ++i) {
        int v = p[0x10 + i], lo, hi;
        if (i == 0) {
            lo = t.u8(static_cast<uint16_t>(lim + sex));
            hi = t.u8(static_cast<uint16_t>(lim + 2 + sex));
        } else {
            lo = t.u8(static_cast<uint16_t>(lim + 4 + i * 2));
            hi = t.u8(static_cast<uint16_t>(lim + 5 + i * 2));
        }
        if (hi > 0 && v > hi) v = hi;
        if (v < lo) v = lo;
        set_stat(c, i, v);
    }
    int e = p[0x16];
    const int emax = t.u8(static_cast<uint16_t>(lim + 4 + sex));
    if (e > emax) e = emax;
    set_stat(c, 6, e);
    r[kSpellBook + 0x23] = 0;                   // no Animate Dead (spell 0x24) in Curse's book
    memset(r + kMoney, 0, 14);
    put16(r, kMoney + 4 * 2, 300);              // 300 platinum, whatever they had
    r[kIconId] = 0x0A;                          // (a slot when they join)
    classes::class_bonuses(c, t);
}

void change_class(party::Character& c, const classes::Tables& t, const Facts& f, int cls)
{
    const int now = present_class(c);
    if (now < 0 || cls < 0 || cls > classes::Monk) return;
    uint8_t* r = c.rec;
    put32(r, kExp, 0);
    r[kAttacks] = 2;
    r[kOldLevels + now] = r[kLevels + now];
    r[kMultiLevel] = r[kHitDice];
    r[kHitDice] = 1;
    r[kLevels + now] = 0;
    r[kLevels + cls] = 1;
    r[kClass] = static_cast<uint8_t>(cls);
    memset(r + kCastCount, 0, 15);
    if (cls == classes::Cleric) r[kCastCount] = 1;
    if (cls == classes::MagicUser) {
        r[kCastCount + 10] = 1;
        for (uint8_t s : f.mu_change) learn(c, s);
    }
    memset(r + kListAt, 0, kListSize);
    if (t.lay.dk) {
        // Darkness (GAME.OVR 0x39173 on): the best levels, every slot (6-9
        // too) and all 141 memorized places cleared; the paladin's and
        // ranger's effects (0x08, 0x69) taken away and given to a new one
        // (the party menu's, 0x1447D)
        memset(c.ext + party::kExtBestLevels, 0, 7);
        memset(c.ext + party::kExtCleric67, 0, 2);
        memset(c.ext + party::kExtDruidMore, 0, 2);
        memset(c.ext + party::kExtMage67, 0, 2);
        memset(c.ext + party::kExtCleric89, 0, 6);
        memset(c.ext + party::kExtMemorized, 0, 57);
        for (int k = 0; k < c.n_affects;) {
            const uint8_t ty = c.affects[k][0];
            if ((ty && ty == f.prot_evil) || (ty && ty == f.ranger_giant)) {
                for (int j = k; j + 1 < c.n_affects; ++j) memcpy(c.affects[j], c.affects[j + 1], party::kAffectSize);
                --c.n_affects;
            } else {
                ++k;
            }
        }
        if (cls == classes::Paladin) add_affect(c, f.prot_evil);
        if (cls == classes::Ranger) add_affect(c, f.ranger_giant);
    }
    classes::class_bonuses(c, t);
}

// ---- Modify Character
namespace {
// A class's Constitution bonus to each hit die (the fighters' extra for 17 and up)
int class_con_bonus(int con, int cls)
{
    int b = con >= 0 && con < 26 ? kConHp[con] : 0;
    if (cls == Fighter || cls == Paladin || cls == Ranger) {
        if (con == 17) b += 1;
        else if (con == 18) b += 2;
        else if (con == 19 || con == 20) b += 3;
        else if (con >= 21 && con <= 23) b += 4;
        else if (con >= 24) b += 5;
    }
    return b;
}
} // namespace

bool can_modify(const party::Character& c, bool pool, bool secret, bool dk, bool gw, bool krynn, bool queen, uint32_t start_xp)
{
    const uint32_t e = c.exp();
    if (queen) return e == 1000001 || e == 500000 || e == 333333;
    if (krynn)
        return (e == 1500 || e == 1251 || e == 2000 || e == 2001 || e == 2251 || e == 2500 || e == 5000) &&
               c.rec[kMultiLevel] == 0;
    if (pool) return e == 0;
    // (Gateway's: 0 or its starting 3000 / 1000 / 1500, not dual-classed -
    // GAME.OVR 0x290B7)
    if (gw) return (e == 0 || e == 3000 || e == 1000 || e == 1500) && c.rec[kMultiLevel] == 0;
    // (Treasures': its own starting experience - GAME.OVR 0x1BEDF: 22,600, 11,300, 7,533)
    if (dk && start_xp) return e == start_xp || e == start_xp / 2 || e == start_xp / 3;
    if (dk) return e == 1500001 || e == 750000 || e == 500000;
    // (Secret's: its own starting experience - GAME.OVR 0x1FBF0)
    if (secret) return (e == 0 || e == 66667 || e == 100000 || e == 200000) && c.rec[kMultiLevel] == 0;
    return (e == 0 || e == 8333 || e == 12500 || e == 25000) && c.rec[kMultiLevel] == 0;
}

// Secret's Modify bounds (GAME.OVR 0x21B18 / 0x21BF1): the least - the
// levels (rangers + 1) and each class's Constitution figure (0x21A99) over
// the classes; the most - each class below its last hit die its levels x
// (its die + Constitution: 3 -2, 4-6 -1, 15 +1, 16 +2, 17-19 +2, fighters /
// paladins / rangers Con - 14 - 0x1F86B), past it a fixed figure that
// replaces the sum (as its code does), over the classes; bytes
static int secret_con_fig(int con, int k)
{
    int v = con >= 0 && con < 26 ? kConHp[con] : 0;
    if (k == 2 || k == 3 || k == 4)
        v += con == 17 ? 1 : con == 18 ? 2 : con == 19 || con == 20 ? 3 : con >= 21 && con <= 23 ? 4 : con >= 24 && con <= 25 ? 5 : 0;
    return v;
}
static int secret_hp_least(const party::Character& c)
{
    int sum = 0, n = 0, con = 0;
    for (int k = 0; k < 7; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        sum += lv + (k == 4);
        ++n;
        con += secret_con_fig(stat_full(c, 4), k);
    }
    if (!n) return 1;
    sum &= 0xFF;
    con = static_cast<int8_t>(con & 0xFF);
    if (con < 0 && sum <= n - con) return 1;
    return static_cast<uint8_t>((sum + con) / n);
}
static int secret_hp_most(const party::Character& c, const classes::Tables& t)
{
    const int con = stat_full(c, 4);
    int most = 0, n = 0;
    for (int k = 0; k < 7; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        int b = con == 3 ? -2 : con <= 6 ? -1 : con <= 14 ? 0 : con == 15 ? 1 : con == 16 ? 2 : 0;
        if (con >= 17 && con <= 19) b = k == 2 || k == 3 || k == 4 ? con - 14 : 2;
        static const int kDie[7] = {8, 8, 10, 10, 8, 4, 6};
        if (lv < t.max_hit_dice(k)) {
            most += (k == 4 ? lv + 1 : lv) * (b + kDie[k]);
        } else {
            const int x = lv - t.max_hit_dice(k) + 1;
            static const int kPast[7] = {0x48, 0x70, 0x58, 0x58, 0x58, 0x2C, 0x3C};
            most = k == 1 ? kPast[1] : k == 5 ? x + kPast[5] : 2 * x + kPast[k];
        }
        most &= 0xFF;
    }
    return n ? most / n : 1;
}

// Champions' Modify bounds (GAME.OVR 0x24A11 least, 0x24AF2 most): as
// Secret's with its knights (fighters' Constitution figure, a level more
// as rangers, a fighter's die and figure past the last), a neutral god's
// cleric without the extra level; the least's figure once a class
static int krynn_hp_least(const party::Character& c)
{
    int sum = 0, n = 0, con = 0;
    for (int k = 0; k < 8; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        sum += lv + (k == 4 || k == 7);
        ++n;
        const int cv = stat_full(c, 4);
        int v = cv >= 0 && cv < 26 ? kConHp[cv] : 0;
        if (k == 2 || k == 4 || k == 7)
            v += cv == 17 ? 1 : cv == 18 ? 2 : cv == 19 || cv == 20 ? 3 : cv >= 21 && cv <= 23 ? 4 : cv >= 24 && cv <= 25 ? 5 : 0;
        con += v;
    }
    if (!n) return 1;
    sum &= 0xFF;
    con = static_cast<int8_t>(con & 0xFF);
    if (con < 0 && sum <= n - con) return 1;
    return static_cast<uint8_t>((sum + con) / n);
}
static int krynn_hp_most(const party::Character& c, const classes::Tables& t)
{
    const int con = stat_full(c, 4);
    int most = 0, n = 0;
    for (int k = 0; k < 8; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        int b = con == 3 ? -2 : con <= 6 ? -1 : con <= 14 ? 0 : con == 15 ? 1 : con == 16 ? 2 : 0;
        if (con >= 17 && con <= 19) b = k == 2 || k == 4 || k == 7 ? con - 14 : 2;
        static const int kDie[8] = {8, 8, 10, 10, 8, 4, 6, 10};
        if (lv < t.max_hit_dice(k)) {
            const bool more = k == 4 || k == 7 || (k == 0 && c.ext[party::kExtGod] <= 4);
            most += (more ? lv + 1 : lv) * (b + kDie[k]);
        } else {
            const int x = lv - t.max_hit_dice(k) + 1;
            most = k == 0 ? 2 * x + 0x48 : k == 1 ? 0x70 : (k == 2 || k == 3 || k == 7) ? 3 * x + 0x5A
                 : k == 4 ? 2 * x + 0x58 : k == 5 ? x + 0x2C : 2 * x + 0x3C;
        }
        most &= 0xFF;
    }
    return n ? most / n : 1;
}

// Darkness's Modify bounds (GAME.OVR 0x184FE least, 0x27206 most): the
// least - a point a hit die (rangers one more), past the last die each
// class's fixed figures (cleric 2 a level + 9, fighter / paladin 3 + 9,
// ranger 2 + 11, magic-user 1 + 11, thief 2 + 10), and each class's
// Constitution figure times its dice when their sum is above 0; the most -
// every die at its highest with the figure, past the last die those dice
// and 2 / 3 / 1 a level; a human's former classes count, the classes
// held divide
static int dk_con_fig(const party::Character& c, int k) { return secret_con_fig(stat_full(c, 4), k); }
static int dk_hp_least(const party::Character& c, const classes::Tables& t)
{
    int base = 0, con = 0, n = 0;
    for (int k = 0; k < 7; ++k) {
        const int lv = c.level(k), hd = t.max_hit_dice(k);
        if (lv <= 0) continue;
        ++n;
        if (lv < hd) {
            base += lv + (k == 4);
            con += dk_con_fig(c, k) * lv;
        } else {
            const int x = lv - hd + 1;
            static const int kTimes[7] = {2, 0, 3, 3, 2, 1, 2}, kPlus[7] = {9, 0, 9, 9, 11, 11, 10};
            base += kTimes[k] * x + kPlus[k];
            con += dk_con_fig(c, k) * (hd - 1);
        }
    }
    if (!n) return 1;
    con = static_cast<int16_t>(con & 0xFFFF);
    const int v = con > 0 ? (base + con) / n : base / n;
    return v & 0xFF;
}
static int dk_hp_most(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    const uint8_t* r = c.rec;
    const int former = r[kMultiLevel];
    int total = 0, n = 0;
    for (int k = 0; k < 7; ++k) {
        const int lv = c.level(k), fl = c.old_level(k), hd = t.max_hit_dice(k);
        if (!((lv > 0 && lv > former) || fl > 0)) continue;
        const int fig = dk_con_fig(c, k), sides = f.hp_dice[k];
        int L;
        bool full;
        if (fl > 0) {
            L = fl;
            full = true;
        } else {
            ++n;
            L = lv;
            full = former == 0;
        }
        if (hd > L) {
            if (!full && L > former) {
                L -= former;
                full = true;
            } else if (k == 4) {
                ++L;
            }
            if (full) total += L * (sides + fig);
            continue;
        }
        int past = 0, dice = 0;
        if (!full) {
            if (L <= former) continue;
            full = true;
            if (former >= hd - 1) {
                past = L - former;
            } else {
                dice = ((sides + fig) * (hd - former - 1)) & 0xFF;
                past = L - hd + 1;
            }
        } else {
            past = L - hd + 1;
            dice = ((sides + fig) * (hd - 1)) & 0xFF;
        }
        if (k == 4) dice = (dice + sides + fig) & 0xFF;
        static const int kPer[7] = {2, 0, 3, 3, 2, 1, 2};
        if (k != 1) total += past * kPer[k] + dice;
    }
    total &= 0xFFFF;
    if (n > 0) total /= n;
    else if (former == 0) total = 0;
    return total & 0xFF;
}

// The Dark Queen's Modify bounds (DQK.EXE: the least 0x3DF5E, the most ovl
// 0xB +0x354B = file 0x600FB), its classes in its order (cleric, knight,
// fighter, paladin, ranger, magic-user, thief) with its Constitution figure
// (queen_con; the most its own - below). Least: a point a level (rangers and knights one more) and the
// figure times the levels below the last hit die; past it its fixed figures
// (cleric 2 a level + 9, fighter / paladin 3 + 9, ranger 2 + 11, magic-user
// 1 + 11, thief 2 + 10, the knight none) and the figure times the dice; the
// figures' sum added when above 0, over the classes. Most: each die at its
// highest with the figure (cleric d8 - a good god's a level more -, knight
// d10 a level more, FIGHTER d8 (its code's - the fighter shares the
// neutral cleric's line), paladin d10, ranger d8 + 1, magic-user d4, thief
// d6); past the dice the figure times the dice less one and its fixed
// figures (cleric 2 a level + 72, knight 2 + 100, fighter / paladin 3 + 90,
// ranger 2 + 88, magic-user 1 + 44, thief 2 + 60); a former class's levels
// in its place; over the classes held
static int queen_hp_least(const party::Character& c, const classes::Tables& t)
{
    static const int kOrder[7] = {classes::Cleric, classes::Monk, classes::Fighter, classes::Paladin,
                                  classes::Ranger, classes::MagicUser, classes::Thief};
    int sum = 0, fig = 0, n = 0;
    for (int qi = 0; qi < 7; ++qi) {
        const int k = kOrder[qi], lv = c.level(k), hd = t.max_hit_dice(k);
        if (lv <= 0) continue;
        ++n;
        const int cf = static_cast<int8_t>(queen_con(c, t, k));
        if (lv < hd) {
            sum += lv + (qi == 4 || qi == 1);
            fig += cf * lv;
            continue;
        }
        const int x = (lv - hd + 1) & 0xFF;
        static const int kPer[7] = {2, 0, 3, 3, 2, 1, 2}, kAdd[7] = {9, 0, 9, 9, 11, 11, 10};
        if (qi != 1) sum += x * kPer[qi] + kAdd[qi];
        fig += cf * (hd - 1);
    }
    if (!n) return 1;
    const int v = fig > 0 ? (sum + fig) / n : sum / n;
    return v & 0xFF;
}
// Its own Constitution figure (0x77E:0x20CE; the most hit points' and
// Restoration's): 3 -2, 4-6 -1, 7-14 0, 15 +1, 16 +2, 17 and up +2, or for
// the knight, fighter, paladin and ranger (its order's 1-4) Con - 14
static int queen_most_cf(const party::Character& c, int qi)
{
    const int con = stat_full(c, 4);
    int cf = con <= 3 ? -2 : con <= 6 ? -1 : con <= 14 ? 0 : con == 15 ? 1 : con == 16 ? 2 : 2;
    if (con >= 17 && qi >= 1 && qi <= 4) cf = con - 14;
    return cf;
}
static int queen_hp_most(const party::Character& c, const classes::Tables& t)
{
    static const int kOrder[7] = {classes::Cleric, classes::Monk, classes::Fighter, classes::Paladin,
                                  classes::Ranger, classes::MagicUser, classes::Thief};
    const uint8_t* r = c.rec;
    int sum = 0, n = 0;
    for (int qi = 0; qi < 7; ++qi) {
        const int k = kOrder[qi], lv = c.level(k), former = r[0x111 + k], hd = t.max_hit_dice(k);
        if (!((lv > 0 && lv > r[0xE6]) || former > 0)) continue;
        // (its own figure here - 0x77E:0x20CE: 3 -2, 4-6 -1, 7-14 0, 15 +1,
        // 16 +2, 17-19 +2 or for knights / fighters / paladins / rangers
        // Con - 14; past 19 the code leaves it unset - taken as 17-19's)
        const int cf = queen_most_cf(c, qi);
        int L;
        if (former > 0) {
            L = former;
        } else {
            ++n;
            L = lv;
        }
        // (L - a former class's level in its place - only picks the branch:
        // both figures take the class's own level now, 0xA5 - 0x600FB)
        if (L < hd) {
            switch (qi) {
            case 0: sum += (c.ext[party::kExtGod] <= 4 ? lv + 1 : lv) * (cf + 8); break;
            case 1: sum += (lv + 1) * (cf + 10); break;
            case 2: sum += lv * (cf + 8); break;
            case 3: sum += lv * (cf + 10); break;
            case 4: sum += lv * (cf + 8) + 1; break;
            case 5: sum += lv * (cf + 4); break;
            default: sum += lv * (cf + 6); break;
            }
        } else {
            const int x = (lv - hd + 1) & 0xFF;
            static const int kFig[7] = {9, 10, 9, 9, 11, 11, 10}, kPer[7] = {2, 2, 3, 3, 2, 1, 2},
                             kAdd[7] = {0x48, 0x64, 0x5A, 0x5A, 0x58, 0x2C, 0x3C};
            sum += cf * kFig[qi] + x * kPer[qi] + kAdd[qi];
        }
        sum &= 0xFFFF;
    }
    if (n > 0) sum = sum / n;
    else if (r[0xE6] == 0) sum = 0;
    return sum & 0xFF;
}

int hp_least(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    if (t.lay.queen) return queen_hp_least(c, t);
    if (t.lay.dk) return dk_hp_least(c, t);
    if (t.lay.secret) return secret_hp_least(c);
    if (t.lay.krynn) return krynn_hp_least(c);
    int total = 0, n = 0;
    for (int k = 0; k <= classes::Monk; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        total += lv + f.hp_count[k] - 1;
        ++n;
    }
    if (!n) return 1;
    const int adj = con_hp_adj(c, t);
    int v;
    if (adj < 0) v = total > -adj + n ? (total + adj) / n : 1;
    else v = (total + adj) / n;
    return v < 1 ? 1 : v;
}

int hp_most(const party::Character& c, const classes::Tables& t, const Facts& f)
{
    if (t.lay.queen) return queen_hp_most(c, t);
    if (t.lay.dk) return dk_hp_most(c, t, f);
    if (t.lay.secret) return secret_hp_most(c, t);
    if (t.lay.krynn) return krynn_hp_most(c, t);
    int total = 0, n = 0;
    const int con = stat_full(c, 4);
    if (t.lay.pool) {
        // Pool (create_facts.md 2.6): every die at its highest (rangers and
        // monks a die more), then the Constitution adjustment as at creation
        for (int k = 0; k <= classes::Monk; ++k) {
            const int lv = c.level(k);
            if (lv <= 0) continue;
            ++n;
            total += f.hp_dice[k] * (lv + f.hp_count[k] - 1);
        }
        if (!n) return 1;
        const int adj = con_hp_adj(c, t);
        const int v = adj < 0 ? (total > -adj + n ? (total + adj) / n : 1) : (total + adj) / n;
        return v < 1 ? 1 : v > 255 ? 255 : v;
    }
    for (int k = 0; k <= classes::Monk; ++k) {
        int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        if (lv >= t.max_hit_dice(k)) lv = t.max_hit_dice(k) - 1;     // (no newly made character gets there)
        total += (class_con_bonus(con, k) + f.hp_dice[k]) * (lv + f.hp_count[k] - 1);
    }
    if (!n) return 1;
    const int v = total / n;
    return v < 1 ? 1 : v > 255 ? 255 : v;
}

int g_modify_keep_hp = 0;
constexpr int kConUp = 0x100, kConDown = -0x100;   // (modify_hp: Constitution went up / down)

void modify_hp(party::Character& c, const classes::Tables& t, const Facts& f, int dir)
{
    // The originals' (Curse GAME.OVR 0x231FC, Pool create_facts 5, the Dark
    // Queen 0x3F0E0 / 0x3E8EE): one bound at a time - up: a point more, then
    // no more than the most; down: a point less, then no less than the
    // least. dir 0 (Constitution changed): up - raised to the least only,
    // down (dir 0x100 | -1 below: modify_stat) - lowered to the most only.
    // A figure past the other bound stays (a premade or trained character's)
    uint8_t* r = c.rec;
    int hp = r[kHpMax];
    if (dir > 0 && dir != kConUp) ++hp;
    else if (dir < 0 && dir != kConDown) --hp;
    if (dir > 0) {
        int hi = hp_most(c, t, f);
        if (hi < g_modify_keep_hp) hi = g_modify_keep_hp;
        if (dir == kConUp) {
            const int lo = hp_least(c, t, f);
            if (hp < lo) hp = lo;
        } else if (hp > hi) {
            hp = hi;
        }
    } else if (dir < 0) {
        if (dir == kConDown) {
            int hi = hp_most(c, t, f);
            if (hi < g_modify_keep_hp) hi = g_modify_keep_hp;
            if (hp > hi) hp = hi;
        } else {
            const int lo = hp_least(c, t, f);
            if (hp < lo) hp = lo;
        }
    } else {
        const int lo = hp_least(c, t, f);
        int hi = hp_most(c, t, f);
        if (hi < g_modify_keep_hp) hi = g_modify_keep_hp;
        if (hp > hi) hp = hi;
        if (hp < lo) hp = lo;
    }
    r[kHpMax] = static_cast<uint8_t>(hp);
    r[kHp] = r[kHpMax];
}

void modify_stat(party::Character& c, const classes::Tables& t, const Facts& f, int i, int dir)
{
    if (i < 0 || i > 5 || !dir) return;
    const int race = race_code(c, t), sex = c.sex() ? 1 : 0, cls = c.cls();
    const uint16_t lim = static_cast<uint16_t>(t.lay.stat_limits + t.race_row(race) * 16);
    int lo, hi;
    if (i == 0) {
        lo = t.u8(static_cast<uint16_t>(lim + sex));
        hi = t.u8(static_cast<uint16_t>(lim + 2 + sex));
    } else {
        lo = t.u8(static_cast<uint16_t>(lim + 4 + i * 2));
        hi = t.u8(static_cast<uint16_t>(lim + 5 + i * 2));
    }
    // (the fighter types: fighters, paladins, rangers - and the Krynn games'
    // knights: Champions' fighter / knight / ranger, Death Knights' and the
    // Dark Queen's all four; Tom, 2026-11-18: a knight's 18(8x) lost)
    const bool strong = c.level(classes::Fighter) || c.level(classes::Ranger) || c.level(classes::Paladin) ||
                        (t.lay.krynn && c.level(classes::Monk));
    int v = stat_full(c, i);
    const int was = v;
    if (dir > 0) {
        ++v;
        if (v > hi) v = hi;
        if (v < lo) v = lo;
        set_stat(c, i, v);
        if (i == 0) {
            // Every original (Pool ovr17 +2581, Curse GAME.OVR 0x22F40,
            // Champions 0x2332B, Death Knights 0x17F24, the Dark Queen
            // 0x3E30B): past the race's maximum, at 18, a fighter type's
            // 18/xx goes up instead - so 17 -> 18 first, then 18/01 ... the
            // race's and sex's top
            if (was + 1 > hi && was + 1 > 18 && strong) {
                const int emax = t.u8(static_cast<uint16_t>(lim + 4 + sex));
                if (stat_full(c, 6) < emax) set_stat(c, 6, stat_full(c, 6) + 1);
            }
        }
    } else if (i == 0 && stat_full(c, 6) > 0) {
        set_stat(c, 6, stat_full(c, 6) - 1);         // through the exceptional strength first
    } else {
        --v;
        const int mn = t.u8(static_cast<uint16_t>(t.lay.class_min + cls * 6 + i));
        if (t.lay.pool) {
            if (v < lo || v < mn) v = lo;           // (Pool's program: the race's minimum)
        } else {
            if (v < lo) v = lo;
            if (v < mn) v = mn;
            if (i == 2 && v < 13 && cls >= ClericFighter && cls <= ClericThief) v = 13;
        }
        if (v > hi) v = hi;
        set_stat(c, i, v);
    }
    if (i == 4) modify_hp(c, t, f, dir > 0 ? kConUp : kConDown);     // the hit points' bound follows Constitution
}

void modify_done(party::Character& c, const classes::Tables& t, const Facts& f)
{
    classes::class_bonuses(c, t);
    uint8_t* r = c.rec;
    if (t.lay.dk) {
        // Darkness's Keep (GAME.OVR 0x1740A): the magic-user's book again by
        // its slots; the rolled figure = the maximum less each class's
        // Constitution figure times its dice (rangers' level + 1; past the
        // last die, that die less one) over the classes - in a byte
        if (c.level(classes::MagicUser) > 0) dk_mu_book(c, t, f);
        int sum = 0, n = 0;
        for (int k = 0; k < 7; ++k) {
            const int lv = c.level(k), hd = t.max_hit_dice(k);
            if (lv <= 0) continue;
            ++n;
            const int fig = dk_con_fig(c, k);
            sum += fig * (lv < hd ? lv + (k == 4) : hd - 1);
        }
        const int part = n ? (sum & 0xFF) / n : 0;
        r[kHpRolled] = static_cast<uint8_t>(r[kHpMax] - part);
        return;
    }
    const int con = stat_full(c, 4);
    int base = 0, n = 0;
    for (int k = 0; k <= classes::Monk; ++k) {
        const int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        const int cb = class_con_bonus(con, k);
        if (lv < t.max_hit_dice(k)) base += (k == classes::Ranger ? lv + 1 : lv) * cb;
        else base += (t.max_hit_dice(k) - 1) * cb;
    }
    if (n) base /= n;
    const int rolled = r[kHpMax] - base;
    // (Pool's Keep leaves the rolled figure as made, and sets its "modified"
    // mark, record 0x85; Secret's Modify never touches its rolled figure 0x131)
    if (t.lay.pool) r[0xF8] = 1;
    else if (t.lay.secret) return;
    else r[kHpRolled] = static_cast<uint8_t>(rolled < 0 ? 0 : rolled);
}

// ---- Pools of Darkness
void dk_mu_book(party::Character& c, const classes::Tables& t, const Facts& f)
{
    for (int s = 1; s < t.lay.spell_count && s <= 126; ++s) {
        if (t.spell_class(s) != 2) continue;
        if (s <= 100) c.rec[kSpellBook + s - 1] = 0;
        else if (s <= 117) c.ext[party::kExtBook + s - 101] = 0;
        else c.ext[party::kExtBook2 + s - 118] = 0;
    }
    if (c.level(classes::MagicUser) <= 0) return;
    if (f.mu_given) learn(c, f.mu_given);
    for (int s = 1; s < t.lay.spell_count && s <= 126; ++s)
        if (t.spell_class(s) == 2 && t.spell_level(s) <= f.mu_all_levels) learn(c, s);
    for (int i = 0; f.mu_by_slot && i < f.mu_by_slot_n; ++i)
        if (classes::slots(c, 2, f.mu_by_slot_from + i) > 0)
            for (uint8_t s : f.mu_by_slot[i])
                if (s) learn(c, s);
    if (f.mu_all_slot && classes::slots(c, 2, f.mu_all_slot) > 0)
        for (int s = 1; s < t.lay.spell_count && s <= 126; ++s)
            if (t.spell_class(s) == 2) learn(c, s);
}

int choose_count(const party::Character& c, const Facts& f, int level)
{
    if (level < 1 || level > f.mu_choose || c.level(classes::MagicUser) <= 0) return 0;
    return classes::slots(c, 2, level) * 4 / 3;
}

int dk_kit_kind(const party::Character& c)
{
    if (c.level(classes::Fighter) || c.level(classes::Ranger) || c.level(classes::Paladin)) return 1;
    if (c.level(classes::Thief)) return 2;
    if (c.level(classes::Cleric)) return 3;
    return 4;
}

void dk_kit(party::Character& c, int kind, const uint8_t ids[6], const uint8_t recs[6][17])
{
    uint8_t got[6][party::kItemSize];
    int n = 0;
    for (int j = 1; j <= 6; ++j) {
        const uint8_t* src = recs[j - 1];
        if (!ids[j - 1] || src[0] == 0xFF) continue;
        uint8_t* it = got[n++];
        memset(it, 0, party::kItemSize);
        memcpy(it + 0x2E, src, 17);
        it[0x35] &= 0xF8;                                   // identified
        if ((j == 5 && kind == 1) || (j == 4 && kind == 4)) it[0x39] = 50;
        if (j != 4) it[0x34] = 1;                           // readied (not the 4th)
    }
    // (each one goes to the front of the list: the last given first)
    for (int i = n - 1; i >= 0 && c.n_items < party::kMaxItems; --i) memcpy(c.items[c.n_items++], got[i], party::kItemSize);
}

int dk_con_hp(const party::Character& c, const classes::Tables& t)
{
    const uint8_t* r = c.rec;
    const int con = r[kStats + 4 * 2];                      // (its own value)
    int acc = 0, n = 0;
    auto add = [&](int k, int lvl) {
        const int hd = t.max_hit_dice(k);
        if (hd <= lvl) lvl = hd - 1;
        if (k == 4) ++lvl;
        if (k == 2 || k == 3 || k == 4) {
            if (con >= 15 && con <= 19) acc += lvl * (con - 14);
            else if (con == 20) acc += lvl * 5;
            else if (con >= 21 && con <= 23) acc += lvl * 6;
            else if (con >= 24 && con <= 25) acc += lvl * 7;
        } else if (con > 15) {
            acc += lvl * 2;
        } else if (con == 15) {
            acc += lvl;
        }
        acc &= 0xFF;
    };
    for (int k = 0; k < 7; ++k) {
        if (c.old_level(k) > 0) add(k, c.old_level(k));
        int lv = c.level(k);
        if (lv <= 0) continue;
        ++n;
        if (t.max_hit_dice(k) < lv) lv = t.max_hit_dice(k);
        if (c.race() == 7) {
            if (lv > r[kMultiLevel]) add(k, lv - r[kMultiLevel]);
        } else {
            add(k, lv);
        }
    }
    return (r[kHpRolled] + (n ? acc / n : 0)) & 0xFF;
}

void dk_con_recompute(party::Character& c, const classes::Tables& t)
{
    uint8_t* r = c.rec;
    const int old = r[kHpMax], now = dk_con_hp(c, t);
    r[kHpMax] = static_cast<uint8_t>(now);
    if (now > old) r[kHp] = static_cast<uint8_t>(r[kHp] + now - old);
    else if (now < old) r[kHp] = static_cast<uint8_t>(r[kHp] > old - now ? r[kHp] - (old - now) : 0);
}

// ---- Darkness's level drain (GAME.OVR 0x1CF3B; facts L1 / L2)

// The experience a level of a class starts at (ovr 0x39349): the class
// record's to 11th level, then level 11's and a step a level; 41+: never
int32_t dk_level_exp(const classes::Tables& t, int cls, int level)
{
    level &= 0xFF;                      // (a byte: 0 - 1 is 255)
    if (level >= 41) return 0x7FFFFFFF;
    const uint16_t r = static_cast<uint16_t>(t.lay.class_records + cls * 301);
    if (level < 12) return t.i32(static_cast<uint16_t>(r + level * 4));
    return t.i32(static_cast<uint16_t>(r + 11 * 4)) + (level - 11) * t.i32(static_cast<uint16_t>(t.lay.xp_step + cls * 4));
}

namespace {
uint8_t& dk_ext(party::Character& c, int at) { return c.ext[at]; }
int32_t get32(const uint8_t* p) { return static_cast<int32_t>(p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24); }
void put32(uint8_t* p, int32_t v)
{
    for (int j = 0; j < 4; ++j) p[j] = static_cast<uint8_t>(static_cast<uint32_t>(v) >> (8 * j));
}

// The hit point routine taking a level's HP (ovr 0x26F4B with 0)
void dk_take_hp(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, int held)
{
    uint8_t* r = c.rec;
    if (held <= 0) {
        r[kHp] = r[kHpRolled] = r[kHpMax] = 0;
        return;
    }
    int rolled = 0, con = 0;
    for (int k = 0; k < 7; ++k) {
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 ? 1 : f.hp_count[k];
            const int a = d.roll(f.hp_dice[k], n), b = d.roll(f.hp_dice[k], n);
            rolled = (rolled + (a > b ? a : b)) & 0xFF;
            con = (con + dk_con_fig(c, k) * n) & 0xFF;
        } else if (k == 2 || k == 3) {
            rolled = 3;
        } else if (k == 4 || k == 0 || k == 6) {
            rolled = 2;
        } else if (k == 5) {
            rolled = 1;
        }
    }
    int inc = rolled / held;
    if (inc < 1) inc = 1;
    const int cp = con / held;
    const int lost = (r[kHpMax] - r[kHp]) & 0xFF;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] > inc ? r[kHpRolled] - inc : 0);
    int take = (inc + cp) & 0xFF;
    const int most = dk_hp_most(c, t, f);
    if (r[kHpMax] - take > most) take = (r[kHpMax] - most) & 0xFF;
    r[kHpMax] = static_cast<uint8_t>(take > r[kHpMax] ? 0 : r[kHpMax] - take);
    r[kHp] = static_cast<uint8_t>(lost > r[kHpMax] ? 0 : r[kHpMax] - lost);
}
// Death Knights' own drain (its GAME.OVR 0x1D089; Darkness's shape with the
// knight's eighth class - Tom's play-through 2026-11-23: a spectre's one
// level killed Sir Strongsword, a knight with no other class, as the
// engine counted Darkness's seven classes). Its Constitution figures: the
// hit point routine's (0x26DAE) as Secret's with the knight among the
// fighters; the most hit points' (0x35D99): 3 -2, 4-6 -1, 7-14 0, 15 1,
// 16 2, 17 and up the con - 14 (at most 5) for fighters, paladins, rangers
// and knights, else 2 (above 19 the original leaves it unset: 19's here)
int dkk_con_fig(const party::Character& c, int k)
{
    const int con = stat_full(c, 4);
    return secret_con_fig(con, k == 7 ? 2 : k);
}
int dkk_most_fig(int con, int k)
{
    if (con <= 3) return con == 3 ? -2 : 0;
    if (con <= 6) return -1;
    if (con <= 14) return 0;
    if (con == 15) return 1;
    if (con == 16) return 2;
    if (k == 2 || k == 3 || k == 4 || k == 7) return (con > 19 ? 19 : con) - 14;
    return 2;
}
// The most hit points a character may have (0x270F4): each class held -
// below its last hit die its level (a cleric of a neutral god, the knight
// and the ranger one more) times the figure plus the class's die, past it
// the dice's sum plus a few a level - over the classes held
int dkk_hp_most(const party::Character& c, const classes::Tables& t)
{
    unsigned total = 0, n = 0;
    for (int k = 0; k < 8; ++k) {
        const int lv = static_cast<int8_t>(c.level(k));
        if (lv <= 0) continue;
        const int fig = dkk_most_fig(stat_full(c, 4), k), hd = t.max_hit_dice(k);
        ++n;
        if (lv < hd) {
            static const int kSide[8] = {8, 8, 10, 10, 8, 4, 6, 10};
            const int levels = (k == 0 && c.ext[party::kExtGod] <= 4) || k == 7 || k == 4 ? lv + 1 : lv;
            total += static_cast<unsigned>(levels * (fig + kSide[k]));
        } else {
            const int x = lv - hd + 1;
            static const int kPer[8] = {2, 0, 3, 3, 2, 1, 2, 3}, kTimes[8] = {9, 0, 9, 9, 11, 11, 10, 9},
                             kPlus[8] = {0x48, 0x70, 0x5A, 0x5A, 0x58, 0x2C, 0x3C, 0x5A};
            total += static_cast<unsigned>(kPer[k] * x + kTimes[k] * fig + kPlus[k]);
        }
    }
    return n ? static_cast<int>((total & 0xFFFF) / n) & 0xFF : 0;
}
// A level's hit points taken (the hit point routine 0x26E33 with 0)
void dkk_take_hp(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int mask, int held)
{
    uint8_t* r = c.rec;
    if (held <= 0) {
        r[kHp] = r[kHpRolled] = r[kHpMax] = 0;
        return;
    }
    int rolled = 0, con = 0;
    for (int k = 0; k < 8; ++k) {
        const int lv = static_cast<int8_t>(c.level(k));
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 || (k == 0 && c.ext[party::kExtGod] > 4) ? 1 : f.hp_count[k];
            const int a = d.roll(f.hp_dice[k], n), b = d.roll(f.hp_dice[k], n);
            rolled = (rolled + (a > b ? a : b)) & 0xFF;
            con = (con + dkk_con_fig(c, k) * n) & 0xFF;
        } else if (k == 2 || k == 3 || k == 7) {
            rolled = 3;
        } else if (k == 4 || k == 0 || k == 6) {
            rolled = 2;
        } else if (k == 5) {
            rolled = 1;
        }
    }
    int inc = rolled / held;
    if (inc < 1) inc = 1;
    const int cp = con / held;
    const int lost = (r[kHpMax] - r[kHp]) & 0xFF;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] > inc ? r[kHpRolled] - inc : 0);
    int take = (inc + cp) & 0xFF;
    const int most = dkk_hp_most(c, t);
    if (r[kHpMax] - take > most) take = (r[kHpMax] - most) & 0xFF;
    r[kHpMax] = static_cast<uint8_t>(take > r[kHpMax] ? 0 : r[kHpMax] - take);
    r[kHp] = static_cast<uint8_t>(lost > r[kHpMax] ? 0 : r[kHpMax] - lost);
}
// A class's experience at a level (its row's table, 204 bytes a row)
int32_t dkk_exp(const classes::Tables& t, const party::Character& c, int cls, int level)
{
    const int row = t.xp_row(&c, cls);
    return t.i32(static_cast<uint16_t>(t.lay.class_records + row * 204 + static_cast<int8_t>(level) * 4));   // (its level signed: 0 - 1 reads the dword before)
}
uint8_t& dkk_best(party::Character& c, int cls)
{
    return dk_ext(c, cls == 7 ? party::kExtDkBestKnight : party::kExtBestLevels + cls);
}
DrainResult dkk_drain(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int n)
{
    uint8_t* r = c.rec;
    int cls = 0;                        // (kept from the level before when none is left - as the original's)
    for (int k = 0; k < n; ++k) {
        int held = 0, best = 0;
        for (int j = 0; j < 8; ++j) {
            const int l = static_cast<int8_t>(r[kLevels + j]);
            if (l > 0 || static_cast<int8_t>(dkk_best(c, j)) > 0) ++held;
            if (l > best) {
                best = l;
                cls = j;
            } else if (l == best && best != 0 && dkk_exp(t, c, j, l) > dkk_exp(t, c, cls, best)) {
                cls = j;
            }
        }
        uint8_t& bl = dkk_best(c, cls);
        if (static_cast<int8_t>(bl) <= static_cast<int8_t>(r[kLevels + cls])) bl = r[kLevels + cls];
        if (get32(c.ext + party::kExtBestXp) <= get32(r + kExp)) put32(c.ext + party::kExtBestXp, get32(r + kExp));
        if (dk_ext(c, party::kExtBestHp) <= r[kHpMax]) dk_ext(c, party::kExtBestHp) = r[kHpMax];
        int32_t lo = 0, hi = 0;
        if (best == 2) hi = dkk_exp(t, c, cls, 2);
        else if (best != 1) {
            lo = dkk_exp(t, c, cls, best - 1);
            hi = dkk_exp(t, c, cls, best);
        }
        put32(r + kExp, lo + (hi - lo) / 2);
        --r[kLevels + cls];                                  // (its byte dec, unconditioned: 0 -> 255)
        dkk_take_hp(c, t, f, d, t.u8(static_cast<uint16_t>(t.lay.class_masks + cls)), held);
        // (then its class values, 0x365FF: the hit dice the highest level held)
        int hd = 0;
        for (int j = 0; j < 8; ++j)
            if (static_cast<int8_t>(r[kLevels + j]) > hd) hd = static_cast<int8_t>(r[kLevels + j]);
        r[kHitDice] = static_cast<uint8_t>(hd);
    }
    for (int j = 0; j < 8; ++j)
        if (static_cast<int8_t>(r[kLevels + j]) > 0 && r[kHpMax] != 0) return r[kHp] == 0 ? DrainResult::Collapses : DrainResult::Lives;
    return DrainResult::Dies;
}
} // namespace

// ---- The Dark Queen's level drain (DQK.EXE ovl 9 0x2B3A:0x17DD = file
// 0x4F66D; effects 0x65 / 0x66 one and two levels): Darkness's shape in its
// own record order (cleric, knight, fighter, paladin, ranger, magic-user,
// thief - its best levels 0x9E in that order too), its experience routine
// (ovl 0xB +0x5FDC) and its hit point routine taking (ovl 0xB +0x380E with 0)

// A class's experience at a level (0x62B8C): the level a byte - under 18 the
// row's table, from 18 the 17th's + a step a level, 41 and over never
int32_t queen_level_exp(const classes::Tables& t, const party::Character& c, int cls, int level)
{
    level &= 0xFF;
    if (level >= 41) return 0x7FFFFFFF;
    const int row = t.xp_row(&c, cls);
    const uint16_t r = static_cast<uint16_t>(t.lay.q_xp + row * 76);
    if (level < 18) return t.i32(static_cast<uint16_t>(r + level * 4));
    return static_cast<int32_t>(static_cast<uint32_t>(t.i32(static_cast<uint16_t>(r + 17 * 4))) +
                                static_cast<uint32_t>((level - 17) * t.i32(static_cast<uint16_t>(t.lay.q_xp_step + row * 4))));
}
// A level's hit points taken: queen_hp's sum (the classes in `mask`), the
// rolled hit points less the gain, the most less gain and Constitution's
// part - kept at or under its Modify most (queen_hp_most) - the damage
// taken kept; no class held: none
void queen_take_hp(party::Character& c, const classes::Tables& t, Dice& d, int mask, int held)
{
    uint8_t* r = c.rec;
    if (held <= 0) {
        r[kHp] = r[kHpRolled] = r[kHpMax] = 0;
        return;
    }
    static const uint8_t kPast[11] = {1, 1, 3, 2, 2, 2, 2, 1, 1, 2, 3};
    int rolled = 0, con = 0;
    for (int k : kQueenOrder) {
        const int lv = c.level(k);
        if (lv <= 0 || !(t.u8(static_cast<uint16_t>(t.lay.class_masks + k)) & mask)) continue;
        if (lv < t.max_hit_dice(k)) {
            const int n = lv > 1 ? 1 : t.u8(static_cast<uint16_t>(t.lay.q_hp_count + k));
            const int sides = t.u8(static_cast<uint16_t>(t.lay.q_hp_sides + k));
            const int a = d.roll(sides, n), b = d.roll(sides, n);
            rolled = (rolled + (a > b ? a : b)) & 0xFF;
            con = (con + static_cast<int8_t>(queen_con(c, t, k)) * n) & 0xFF;
        } else {
            const int row = t.xp_row(&c, k);
            rolled = row >= 0 && row < 11 ? kPast[row] : 1;
        }
    }
    int inc = rolled / held;
    if (inc < 1) inc = 1;
    inc &= 0xFF;
    const int cp = (con / held) & 0xFF;
    const int lost = (r[kHpMax] - r[kHp]) & 0xFF;
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] > inc ? r[kHpRolled] - inc : 0);
    int take = (inc + cp) & 0xFF;
    const int most = queen_hp_most(c, t);
    if (r[kHpMax] - take > most) take = (r[kHpMax] - most) & 0xFF;
    r[kHpMax] = static_cast<uint8_t>(take > r[kHpMax] ? 0 : r[kHpMax] - take);
    r[kHp] = static_cast<uint8_t>(lost > r[kHpMax] ? 0 : r[kHpMax] - lost);
}
DrainResult queen_drain(party::Character& c, const classes::Tables& t, Dice& d, int n)
{
    uint8_t* r = c.rec;
    int qc = 0;                         // (its place in the record's order; kept from the level before)
    for (int k = 0; k < n; ++k) {
        int held = 0, best = 0;
        for (int qi = 0; qi < 7; ++qi) {
            const int l = r[kLevels + kQueenOrder[qi]];
            if (l > 0 || dk_ext(c, party::kExtBestLevels + qi) > 0) ++held;
            if (l > best) {
                best = l;
                qc = qi;
            } else if (l == best && best != 0 &&
                       queen_level_exp(t, c, kQueenOrder[qc], l) > queen_level_exp(t, c, kQueenOrder[qi], best)) {
                qc = qi;
            }
        }
        const int cls = kQueenOrder[qc];
        uint8_t& bl = dk_ext(c, party::kExtBestLevels + qc);
        if (bl <= r[kLevels + cls]) bl = r[kLevels + cls];
        if (get32(c.ext + party::kExtBestXp) <= get32(r + kExp)) put32(c.ext + party::kExtBestXp, get32(r + kExp));
        if (dk_ext(c, party::kExtBestHp) <= r[kHpMax]) dk_ext(c, party::kExtBestHp) = r[kHpMax];
        int32_t lo = 0, hi = 0;
        if (best == 2) hi = queen_level_exp(t, c, cls, 2);
        else if (best != 1) {
            lo = queen_level_exp(t, c, cls, best - 1);
            hi = queen_level_exp(t, c, cls, best);
        }
        const int32_t half = static_cast<int32_t>(static_cast<uint32_t>(hi) - static_cast<uint32_t>(lo)) / 2;
        put32(r + kExp, static_cast<int32_t>(static_cast<uint32_t>(half) + static_cast<uint32_t>(lo)));
        if (r[kLevels + cls] > 0) --r[kLevels + cls];
        if (r[kLevels + cls] >= r[kMultiLevel])
            queen_take_hp(c, t, d, t.u8(static_cast<uint16_t>(t.lay.class_masks + cls)), held);
    }                                   // (its class values 0x304E:0x07F1 after each: the caller's, as Darkness's)
    bool any = false;
    for (int qi = 0; qi < 7; ++qi)
        if (r[kLevels + kQueenOrder[qi]] > 0) any = true;
    if (!any || r[kHpMax] == 0) return DrainResult::Dies;
    if (r[kHp] == 0) return DrainResult::Collapses;
    return DrainResult::Lives;
}

// The Dark Queen's Restoration (DQK.EXE overlay w10, file 0x5838C):
// Darkness's in its own order - the classes counted by their best levels,
// the class whose next level starts at the least experience (its routine,
// the later on a tie), the hit points' share less its Constitution figure
// over the classes held below the last hit die, the best experience only
// for the last level lost and only when more, "able to train"
void queen_restore(party::Character& c, const classes::Tables& t)
{
    uint8_t* r = c.rec;
    int held = 0, lost = 0, qc = -1;
    int32_t least = 0x7FFFFFFF;
    for (int qi = 0; qi < 7; ++qi)
        if (dk_ext(c, party::kExtBestLevels + qi) > 0) ++held;
    for (int qi = 0; qi < 7; ++qi) {
        const int k = kQueenOrder[qi], lv = r[kLevels + k], best = dk_ext(c, party::kExtBestLevels + qi);
        if (lv >= best) continue;
        lost = (lost + best - lv) & 0xFF;
        const int32_t e = queen_level_exp(t, c, k, (lv + 1) & 0xFF);
        if (e <= least) {
            least = e;
            qc = qi;
        }
    }
    if (qc >= 0) {
        const int cls = kQueenOrder[qc];
        const int best_hp = c.ext[party::kExtBestHp];
        if (r[kHpMax] < best_hp && lost > 0) {
            const int per = ((best_hp - r[kHpMax]) / lost) & 0xFF;
            int con = 0;
            if (r[kLevels + cls] + 1 < t.max_hit_dice(cls) && held > 0) con = static_cast<int8_t>(queen_most_cf(c, qc)) / held;
            r[kHp] = static_cast<uint8_t>(r[kHp] + per);
            r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + per - (con & 0xFF));
            r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + per);
        }
        ++r[kLevels + cls];
        classes::class_bonuses(c, t);
        if (lost == 1 && get32(r + kExp) < get32(c.ext + party::kExtBestXp)) put32(r + kExp, get32(c.ext + party::kExtBestXp));
        else put32(r + kExp, least);
    }
    c.ext[party::kExtTrain] = trainable(c, t) ? 1 : 0;
}

DrainResult dk_drain(party::Character& c, const classes::Tables& t, const Facts& f, Dice& d, int n)
{
    if (t.lay.queen) return queen_drain(c, t, d, n);
    if (t.lay.dkk) return dkk_drain(c, t, f, d, n);
    uint8_t* r = c.rec;
    // (the class is the original's local, set only when a level is found: a
    // second level drained with none left comes off the first one's class)
    int cls = 0;
    for (int k = 0; k < n; ++k) {
        int held = 0, best = 0;
        for (int j = 0; j < 7; ++j) {
            const int l = r[kLevels + j];
            if (l > 0 || dk_ext(c, party::kExtBestLevels + j) > 0) ++held;
            if (l > best) {
                best = l;
                cls = j;
            } else if (l == best && best != 0 && dk_level_exp(t, cls, l) > dk_level_exp(t, j, best)) {
                cls = j;
            }
        }
        uint8_t& bl = dk_ext(c, party::kExtBestLevels + cls);
        if (bl <= r[kLevels + cls]) bl = r[kLevels + cls];
        if (get32(c.ext + party::kExtBestXp) <= get32(r + kExp)) put32(c.ext + party::kExtBestXp, get32(r + kExp));
        if (dk_ext(c, party::kExtBestHp) <= r[kHpMax]) dk_ext(c, party::kExtBestHp) = r[kHpMax];
        int32_t lo = 0, hi = 0;
        if (best == 2) hi = dk_level_exp(t, cls, 2);
        else if (best != 1) {
            lo = dk_level_exp(t, cls, best - 1);
            hi = dk_level_exp(t, cls, best);
        }
        // (32-bit, as its long arithmetic: a level byte of 0 - 1 reads as 255's)
        const int32_t half = static_cast<int32_t>(static_cast<uint32_t>(hi) - static_cast<uint32_t>(lo)) / 2;
        put32(r + kExp, static_cast<int32_t>(static_cast<uint32_t>(half) + static_cast<uint32_t>(lo)));
        if (r[kLevels + cls] > 0) --r[kLevels + cls];
        if (r[kLevels + cls] >= r[kMultiLevel])
            dk_take_hp(c, t, f, d, t.u8(static_cast<uint16_t>(t.lay.class_masks + cls)), held);
    }
    bool any = false;
    for (int j = 0; j < 7; ++j)
        if (r[kLevels + j] > 0) any = true;
    if (!any || r[kHpMax] == 0) return DrainResult::Dies;
    if (r[kHp] == 0) return DrainResult::Collapses;
    return DrainResult::Lives;
}

// Darkness's Restoration (GAME.OVR 0x2EBEC; facts L6): the levels lost
// (best - now) counted; the class whose next level starts at the least
// experience (a later class on a tie) gets one back; when HP max is under
// the best, (best - max) / levels lost added to HP max and now, that less
// the Constitution's figure over the classes ever held (only while the
// class is below its last hit die) to the rolled hit points; experience:
// one level lost - the best when more, else that level's start. Then the
// class values and "able to train"
void dkk_restore(party::Character& c, const classes::Tables& t);
void queen_restore(party::Character& c, const classes::Tables& t);
void dk_restore(party::Character& c, const classes::Tables& t)
{
    if (rules::adnd(rules::kAdndDrain) && adnd_restore(c, t)) return;   // (AD&D 1E: the drained level back)
    if (t.lay.queen) {
        queen_restore(c, t);
        return;
    }
    if (t.lay.dkk) {
        dkk_restore(c, t);
        return;
    }
    uint8_t* r = c.rec;
    int held = 0, lost = 0, cls = -1;
    int32_t least = 0x7FFFFFFF;
    for (int j = 0; j < 7; ++j)
        if (c.ext[party::kExtBestLevels + j] > 0) ++held;
    for (int j = 0; j < 7; ++j) {
        const int lv = r[kLevels + j], best = c.ext[party::kExtBestLevels + j];
        if (lv >= best) continue;
        lost = (lost + best - lv) & 0xFF;
        const int32_t e = dk_level_exp(t, j, (lv + 1) & 0xFF);
        if (e <= least) {
            least = e;
            cls = j;
        }
    }
    if (cls >= 0) {
        const int best_hp = c.ext[party::kExtBestHp];
        if (r[kHpMax] < best_hp && lost > 0) {
            const int per = ((best_hp - r[kHpMax]) / lost) & 0xFF;
            int con = 0;
            if (r[kLevels + cls] + 1 < t.max_hit_dice(cls) && held > 0)
                con = static_cast<int8_t>(dk_con_fig(c, cls)) / held;
            r[kHp] = static_cast<uint8_t>(r[kHp] + per);
            r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + per - (con & 0xFF));
            r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + per);
        }
        ++r[kLevels + cls];
        classes::class_bonuses(c, t);
        // (the best experience only when one level was lost AND it is more
        // than now; any other way the new level's start - 0x2EDC0)
        if (lost == 1 && get32(r + kExp) < get32(c.ext + party::kExtBestXp)) put32(r + kExp, get32(c.ext + party::kExtBestXp));
        else put32(r + kExp, least);
    }
    c.ext[party::kExtTrain] = trainable(c, t) ? 1 : 0;
}

// Death Knights' Restoration (GAME.OVR 0x2BF32): Darkness's shape over the
// eight classes (the knight's best level its own byte, 0x54 - the eighth of
// the best levels), the levels signed, the experience from its rows (204
// bytes a row, by the class's row - dkk_exp), a class whose next level
// starts past 3,500,000 never chosen (DS 0x7A6C, its first least), its
// most hit points' Constitution figure (0x35D99)
void dkk_restore(party::Character& c, const classes::Tables& t)
{
    uint8_t* r = c.rec;
    int held = 0, lost = 0, cls = -1;
    int32_t least = 3500000;
    for (int j = 0; j < 8; ++j)
        if (static_cast<int8_t>(dkk_best(c, j)) > 0) ++held;
    for (int j = 0; j < 8; ++j) {
        const int lv = static_cast<int8_t>(r[kLevels + j]), best = static_cast<int8_t>(dkk_best(c, j));
        if (lv >= best) continue;
        lost = (lost + best - lv) & 0xFF;
        const int32_t e = dkk_exp(t, c, j, (lv + 1) & 0xFF);
        if (e <= least) {
            least = e;
            cls = j;
        }
    }
    if (cls >= 0) {
        const int best_hp = c.ext[party::kExtBestHp];
        if (r[kHpMax] < best_hp && lost > 0) {
            const int per = ((best_hp - r[kHpMax]) / lost) & 0xFF;
            int con = 0;
            if (r[kLevels + cls] + 1 < t.max_hit_dice(cls) && held > 0)
                con = static_cast<int8_t>(dkk_most_fig(stat_full(c, 4), cls)) / held;
            r[kHp] = static_cast<uint8_t>(r[kHp] + per);
            r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + per - (con & 0xFF));
            r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + per);
        }
        ++r[kLevels + cls];
        classes::class_bonuses(c, t);
        if (lost == 1 && get32(r + kExp) < get32(c.ext + party::kExtBestXp)) put32(r + kExp, get32(c.ext + party::kExtBestXp));
        else put32(r + kExp, least);
    }
    c.ext[party::kExtTrain] = trainable(c, t) ? 1 : 0;
}

// ---- AD&D 1E Level Drain & Restoration (rules::kAdndDrain)

int32_t level_start(const classes::Tables& t, const party::Character& c, int cls, int level)
{
    if (level <= 1) return 0;
    if (t.lay.queen) return queen_level_exp(t, c, cls, level);
    if (t.lay.dkk) return dkk_exp(t, c, cls, level);
    if (t.lay.dk) return dk_level_exp(t, cls, level);
    const int32_t e = t.exp_needed(cls, level - 1, &c);
    return e > 0 ? e : 0;
}

namespace {
// The game's own best level of a class (the Darkness family's drain and
// Restoration bookkeeping); nullptr where the game keeps none
uint8_t* best_ref(party::Character& c, const classes::Tables& t, int k)
{
    if (t.lay.queen) {
        for (int qi = 0; qi < 7; ++qi)
            if (kQueenOrder[qi] == k) return &c.ext[party::kExtBestLevels + qi];
        return nullptr;
    }
    if (t.lay.dkk) return k == 7 ? &c.ext[party::kExtDkBestKnight] : k < 7 ? &c.ext[party::kExtBestLevels + k] : nullptr;
    if (t.lay.dk) return k < 7 ? &c.ext[party::kExtBestLevels + k] : nullptr;
    return nullptr;
}
bool best_kind(const classes::Tables& t) { return t.lay.dk || t.lay.dkk || t.lay.queen; }

struct Fit {
    const party::Character* c;
};
bool drain_fits(const levelbook::Drain& d, void* u)
{
    const party::Character& c = *static_cast<Fit*>(u)->c;
    const int now = d.former ? c.rec[kOldLevels + d.cls] : static_cast<int8_t>(c.level(d.cls));
    return d.cls < 8 && now == d.level - 1;
}
} // namespace

DrainResult adnd_drain(party::Character& c, const classes::Tables& t, int n)
{
    uint8_t* r = c.rec;
    char name[24];
    c.name(name, sizeof name);
    int drained = 0;                    // (the classes drained by this drain: a bit a class)
    int32_t exp_to = 0x7FFFFFFF;
    bool any = false;
    for (int i = 0; i < n; ++i) {
        // The highest level held, current or a dual-classed human's former
        // (DMG p.119: "the highest level he or she has gained"); a class not
        // drained yet first; a tie: the class whose level needs the most
        int cls = -1, lv = 0;
        bool former = false;
        int32_t need = -1;
        for (int pass = 0; pass < 2 && cls < 0; ++pass)
            for (int k = 0; k < 8; ++k)
                for (int o = 0; o < 2; ++o) {
                    const int L = o ? c.old_level(k) : static_cast<int8_t>(c.level(k));
                    if (L <= 0 || (o && k == 7 && !t.lay.queen)) continue;   // (the Dark Queen's knight's former level: 0x118)
                    if (pass == 0 && (drained >> k & 1)) continue;
                    const int32_t e = level_start(t, c, k, L);
                    if (L > lv || (L == lv && e > need)) {
                        cls = k;
                        lv = L;
                        former = o != 0;
                        need = e;
                    }
                }
        if (cls < 0) break;
        // That level's hit points: the book's, else the average a level over
        // every level held now - a dual-classed human's former ones too (its
        // hit points came from them)
        int sum = 0;
        for (int k = 0; k < 8; ++k) {
            if (static_cast<int8_t>(c.level(k)) > 0) sum += c.level(k);
            if (k < 7 || t.lay.queen) sum += c.old_level(k);
        }
        int hp = levelbook::hp(name, cls, lv);
        if (hp < 0) hp = sum > 0 ? r[kHpMax] / sum : r[kHpMax];
        if (hp > r[kHpMax]) hp = r[kHpMax];
        // The game's own bookkeeping, as its drain keeps it
        if (best_kind(t)) {
            if (!former)
                if (uint8_t* b = best_ref(c, t, cls))
                    if (*b < lv) *b = static_cast<uint8_t>(lv);
            if (get32(c.ext + party::kExtBestXp) < get32(r + kExp)) put32(c.ext + party::kExtBestXp, get32(r + kExp));
            if (c.ext[party::kExtBestHp] < r[kHpMax]) c.ext[party::kExtBestHp] = r[kHpMax];
        } else {
            if (rules::lost_levels(r[0xE7]) != r[0xE7]) r[0xE7] = r[0xE8] = 0;
            ++r[0xE7];
            r[0xE8] = static_cast<uint8_t>(r[0xE8] + hp > 255 ? 255 : r[0xE8] + hp);
        }
        // The level, its hit points, the experience to the middle of the level below
        if (former) --r[kOldLevels + cls];
        else --r[kLevels + cls];
        r[kHpMax] = static_cast<uint8_t>(r[kHpMax] - hp);
        r[kHp] = static_cast<uint8_t>(r[kHp] > hp ? r[kHp] - hp : 0);
        r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] > hp ? r[kHpRolled] - hp : 0);
        if (!former) {
            const int32_t lo = level_start(t, c, cls, lv - 1), hi = level_start(t, c, cls, lv);
            const int32_t mid = lo + (hi - lo) / 2;
            if (mid < exp_to) exp_to = mid;
            any = true;
        }
        levelbook::Drain dr;
        dr.cls = static_cast<uint8_t>(cls);
        dr.level = static_cast<uint8_t>(lv);
        dr.hp = static_cast<uint8_t>(hp);
        dr.former = former;
        levelbook::push_drain(name, dr);
        drained |= 1 << cls;
    }
    if (any && get32(r + kExp) > exp_to) put32(r + kExp, exp_to);
    classes::class_bonuses(c, t);
    bool left = false;
    for (int k = 0; k < 8; ++k)
        if (static_cast<int8_t>(c.level(k)) > 0) left = true;
    if (!left || r[kHpMax] == 0) return DrainResult::Dies;
    if (r[kHp] == 0) return DrainResult::Collapses;
    return DrainResult::Lives;
}

bool adnd_restore(party::Character& c, const classes::Tables& t)
{
    char name[24];
    c.name(name, sizeof name);
    Fit fit{&c};
    levelbook::Drain d;
    if (!levelbook::pop_drain(name, drain_fits, &fit, &d)) return false;
    uint8_t* r = c.rec;
    if (d.former) ++r[kOldLevels + d.cls];
    else ++r[kLevels + d.cls];
    r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + d.hp > 255 ? 255 : r[kHpMax] + d.hp);
    r[kHp] = static_cast<uint8_t>(r[kHp] + d.hp > r[kHpMax] ? r[kHpMax] : r[kHp] + d.hp);
    r[kHpRolled] = static_cast<uint8_t>(r[kHpRolled] + d.hp > 255 ? 255 : r[kHpRolled] + d.hp);
    // (PHB p.53: the experience the level needs - never taken below what the
    // character has)
    if (!d.former) {
        const int32_t e = level_start(t, c, d.cls, d.level);
        if (get32(r + kExp) < e) put32(r + kExp, e);
    }
    if (!best_kind(t) && rules::lost_levels(r[0xE7]) > 0) {
        r[0xE8] = static_cast<uint8_t>(r[0xE8] > d.hp ? r[0xE8] - d.hp : 0);
        --r[0xE7];
    }
    classes::class_bonuses(c, t);
    if (best_kind(t)) c.ext[party::kExtTrain] = trainable(c, t) ? 1 : 0;
    return true;
}

bool adnd_drained(const party::Character& c)
{
    char name[24];
    c.name(name, sizeof name);
    // (looked at, not taken: popped and put back would reorder the book)
    struct Seen {
        Fit fit;
        bool any;
    } seen{{&c}, false};
    levelbook::pop_drain(name, [](const levelbook::Drain& d, void* u) {
        Seen* s = static_cast<Seen*>(u);
        if (drain_fits(d, &s->fit)) s->any = true;
        return false;
    }, &seen, nullptr);
    return seen.any;
}

} // namespace create
