#include "magic.h"

#include <cstring>

#include "bundle.h"
#include "rules.h"

namespace magic {

namespace {

constexpr int kInt = 0x13, kWis = 0x15;

// Spell slots (levels 1-5; Secret's 6-7 too)
int cast_count(const party::Character& c, const classes::Tables& t, int cls, int level)
{
    return level <= t.slot_levels() ? classes::slots(c, cls, level) : 0;
}

bool usable(const classes::Tables& t, int s)
{
    return s >= 1 && s < t.lay.spell_count && t.spell_class(s) < 3 && t.spell_level(s) >= 1 &&
           t.spell_level(s) <= t.slot_levels();
}

void sort_by_level(const classes::Tables& t, uint8_t* ids, int n)
{
    for (int i = 1; i < n; ++i)
        for (int j = i; j > 0; --j) {
            const int a = t.spell_level(ids[j - 1]), b = t.spell_level(ids[j]);
            if (a < b || (a == b && ids[j - 1] <= ids[j])) break;
            const uint8_t x = ids[j];
            ids[j] = ids[j - 1];
            ids[j - 1] = x;
        }
}

// The first spell being memorized: its list slot, or -1 (in list order)
int first_learning(const party::Character& c)
{
    for (int i = kListSize - 1; i >= 0; --i)
        if (c.rec[kListAt + i] & 0x80) return i;
    return -1;
}

} // namespace

// A class's level over n, or (a dual-class human past the class before)
// the level it had (Champions' 0xF7:0x48 test with the old levels)
static bool over(const party::Character& c, int cls, int n)
{
    if (c.level(cls) > n) return true;
    return classes::skill_level(c, cls) != c.level(cls) && c.old_level(cls) > n;
}

namespace {
const items::Names* g_fight_names = nullptr;
bool (*g_fighting)() = nullptr;
}
void set_fight_check(const items::Names* names, bool (*fighting)())
{
    g_fight_names = names;
    g_fighting = fighting;
}

// The fight clause of the can-learn routines of Secret (GAME.OVR 0x2C76B),
// Darkness (0x29DED), Treasures (0x32CCE), Death Knights (0x29D23) and the
// Dark Queen (DQK.EXE 0x5A402): in a fight a human (their own race numbers
// 6 / 5 / 5 / 6 / 6) with armour readied can't use magic-user spells -
// unless a ranger past 8th (Secret / Darkness / Treasures: skill levels).
// Champions' (GAME.OVR 0x2DD6B: race 6, the armour pointer 0x14F, fight
// state 0x4B49 = 5) the same, its way out: a ranger past 8th, or one whose
// new class has passed his old (0xF7:0x48) with a former ranger past 8th
// and a magic-user level, now or former
static bool armoured_in_fight(const party::Character& c, const classes::Tables& t)
{
    if (!g_fight_names || !g_fighting || !(t.lay.secret || t.lay.dkk || t.lay.queen || t.lay.krynn) || c.race() != 7 || !g_fighting())
        return false;
    const int ranger = t.lay.dkk || t.lay.queen || t.lay.krynn ? c.level(classes::Ranger) : classes::skill_level(c, classes::Ranger);
    if (ranger > 8) return false;
    if (t.lay.krynn && !t.lay.dkk && !t.lay.queen && classes::skill_level(c, classes::Ranger) != c.level(classes::Ranger) &&
        c.old_level(classes::Ranger) > 8 && (c.level(classes::MagicUser) > 0 || c.old_level(classes::MagicUser) > 0))
        return false;
    for (int k = 0; k < c.n_items; ++k)
        if (c.items[k][0x34] && g_fight_names->type(c.items[k][0x2E]).slot == items::kSlotArmour) return true;
    return false;
}

bool special(const classes::Tables& t, int s)
{
    // (a god's special spell: Champions' / Death Knights' code 2 - spells
    // 101-107; the Dark Queen's class 3, packed as code 5 - 57, 59-64)
    return t.lay.krynn && s >= 1 && s < t.lay.spell_count && t.spell_code(s) == (t.lay.queen ? 5 : 2);
}

int special_room(const party::Character& c, const classes::Tables& t)
{
    // (Champions GAME.OVR 0x1AD6E, Death Knights 0xEBFC, the Dark Queen
    // DQK.EXE 0x44AD8 kind 3: a cleric's god 4 three, god 6 none, any other
    // one, less the specials memorized)
    if (!t.lay.krynn || c.level(classes::Cleric) <= 0) return 0;
    const int god = c.ext[party::kExtGod];
    int r = god == 4 ? 3 : god == 6 ? 0 : 1;
    for (int i = 0; i < kListSize; ++i) {
        const int v = c.rec[kListAt + i] & 0x7F;
        if (v && special(t, v)) --r;
    }
    return r > 0 ? r : 0;
}

bool special_held(const party::Character& c, const classes::Tables& t, int s)
{
    if (!special(t, s)) return false;
    for (int i = 0; i < kListSize; ++i)
        if ((c.rec[kListAt + i] & 0x7F) == s) return true;
    return false;
}

bool can_use(const party::Character& c, const classes::Tables& t, int s)
{
    // (a special: the cleric's - the rooms' test; no armour rule, not a
    // magic-user's spell)
    if (special(t, s) && !t.lay.queen) return c.level(classes::Cleric) > 0;     // (the Dark Queen's: its own test below)
    if (s >= 1 && s < t.lay.spell_count && armoured_in_fight(c, t) &&
        (t.lay.queen ? t.spell_code(s) == 3 : t.spell_class(s) == MagicUser))
        return false;
    if (t.lay.queen && s >= 1 && s < t.lay.spell_count) {
        // The Dark Queen (DQK.EXE ovl 0xA file 0x5A311, by its spell row's
        // class word; levels, no former ones): cleric spells and the gods'
        // specials - Wisdom over 8 and a cleric, a knight past 5th or a
        // paladin past 8th; druid spells - Wisdom over 8 and a ranger past
        // 7th; magic-user spells - Intelligence over 8 and a magic-user or a
        // ranger past 8th (a human magic-user in armour, ranger to 8th, not
        // in fights - armoured_in_fight); the items' none
        constexpr int kKnight = 7;
        switch (t.spell_code(s)) {
        case 0:
        case 5:
            if (t.spell_code(s) == 0 && !usable(t, s)) return false;
            return c.rec[kWis] > 8 && (c.level(classes::Cleric) > 0 || c.level(kKnight) > 5 || c.level(classes::Paladin) > 8);
        case 1: return usable(t, s) && c.rec[kWis] > 8 && c.level(classes::Ranger) > 7;
        case 3:
            return usable(t, s) && c.rec[kInt] > 8 &&
                   (c.level(classes::MagicUser) > 0 || c.level(classes::Ranger) > 8);
        default: return false;
        }
    }
    if (!usable(t, s)) return false;
    if (t.lay.krynn && !t.lay.queen) {
        // Champions (GAME.OVR 0x2DC8E) / Death Knights (0x29C84): clerics,
        // knights past 5th level (Death Knights: paladins past 8th; not
        // Champions'); druid spells rangers past 6th (Death Knights: 7th);
        // magic-user spells as the others' outside fights
        constexpr int kKnight = 7;
        switch (t.spell_class(s)) {
        case Cleric:
            if (t.lay.dkk) return c.rec[kWis] > 8 && (c.level(classes::Cleric) > 0 || c.level(kKnight) > 5 ||
                                                     c.level(classes::Paladin) > 8);
            return c.rec[kWis] > 8 && (over(c, classes::Cleric, 0) || over(c, kKnight, 5));
        case Druid:
            return c.rec[kWis] > 8 && (t.lay.dkk ? c.level(classes::Ranger) > 7 : over(c, classes::Ranger, 6));
        case MagicUser:
            // (Death Knights' 0x29D16: also a magic-user or a ranger past 8th
            // - a human magic-user in armour, ranger to 8th, not in fights:
            // armoured_in_fight; Champions' asks Intelligence alone outside
            // fights, its human magic-users in armour not in them: the same)
            if (t.lay.dkk)
                return c.rec[kInt] > 8 && (c.level(classes::MagicUser) > 0 || c.level(classes::Ranger) > 8);
            return c.rec[kInt] > 8;
        default: return false;
        }
    }
    switch (t.spell_class(s)) {
    case Cleric:
        return c.rec[kWis] > 8 &&
               (classes::skill_level(c, classes::Cleric) > 0 || classes::skill_level(c, classes::Paladin) > 8);
    case Druid: return c.rec[kWis] > 8 && classes::skill_level(c, classes::Ranger) > 6;
    case MagicUser:
        // Secret (GAME.OVR 0x2C71E): a magic-user, or a ranger over 8th level
        // (its human magic-users in armour can't in fights: armoured_in_fight)
        if (t.lay.secret)
            return c.rec[kInt] > 8 && (classes::skill_level(c, classes::MagicUser) > 0 ||
                                       classes::skill_level(c, classes::Ranger) > 8);
        return c.rec[kInt] > 8;
    default: return false;
    }
}

int held(const party::Character& c, const classes::Tables& t, int cls, int level)
{
    int n = 0;
    for (int i = 0; i < kListSize; ++i) {
        const int s = c.rec[kListAt + i] & 0x7F;
        if (s && t.spell_class(s) == cls && t.spell_level(s) == level) ++n;
    }
    return n;
}

namespace {
int g_moons[3] = {};
}

void set_moons(int white, int red, int black)
{
    g_moons[0] = white;
    g_moons[1] = red;
    g_moons[2] = black;
}

int moon(int i) { return i >= 0 && i < 3 ? g_moons[i] : 0; }

namespace {
int g_empower = 0;
}
void set_empower(int type) { g_empower = type; }
int empower() { return g_empower; }
namespace { int g_fire15 = 0; }
void set_fire15(int type) { g_fire15 = type; }
int fire15() { return g_fire15; }

// (the levels the extras are counted over: Champions 1-5, Death Knights
// 1-8 - GAME.OVR 0xF180's loop - the Dark Queen 1-9)
int moon_levels(const classes::Tables& t) { return t.lay.queen ? 9 : t.lay.dkk ? 8 : 5; }

int moon_bonus(const party::Character& c, const classes::Tables& t)
{
    // (Champions' memorizing, GAME.OVR 0x1B31A: a mage's moon - the robe's
    // - one phase from full gives 1 more spell, full 2, among levels 1-5;
    // what is already over the slots there is taken from it, all of it
    // when more). The Dark Queen's (DQK.EXE 0x4501C memorize, 0x4F41D the
    // rest's): the same, but over levels 1-9 and for a mage spell of any level
    if (!t.lay.krynn || c.level(classes::MagicUser) <= 0) return 0;
    const int robe = c.ext[party::kExtRobe];
    if (robe < 1 || robe > 3) return 0;
    const int ph = g_moons[robe - 1];
    int bonus = ph == 1 ? 1 : ph == 2 ? 2 : 0;
    for (int lv = 1; lv <= moon_levels(t) && bonus > 0; ++lv) {
        const int over = held(c, t, MagicUser, lv) - cast_count(c, t, MagicUser, lv);
        if (over <= 0) continue;
        bonus = over > bonus ? 0 : bonus - over;
    }
    return bonus;
}

int slot_room(const party::Character& c, const classes::Tables& t, int cls, int level)
{
    const int r = cast_count(c, t, cls, level) - held(c, t, cls, level);
    return r > 0 ? r : 0;
}

int room(const party::Character& c, const classes::Tables& t, int cls, int level)
{
    int r = slot_room(c, t, cls, level);
    // (the extras: Champions' at levels with slots; the Dark Queen's at any
    // level - its memorize, DQK.EXE 0x45519: no room there (0x44AD8, slots
    // less memorized) and a magic-user spell with extras left - no level or
    // slot asked; its list, mode 1 0x5AF2D, is every known spell it may use)
    // (Death Knights' memorize, GAME.OVR 0xF600: no room, then a magic-user
    // spell while extras are left - any level, as the Dark Queen's)
    if (cls == MagicUser && level <= moon_levels(t) && (t.lay.queen || t.lay.dkk || cast_count(c, t, cls, level) > 0))
        r += moon_bonus(c, t);
    return r;
}

bool any_room(const party::Character& c, const classes::Tables& t)
{
    if (special_room(c, t) > 0) return true;
    for (int cls = 0; cls < 3; ++cls)
        for (int lv = 1; lv <= t.slot_levels(); ++lv)
            if (cast_count(c, t, cls, lv) > 0) return true;
    return false;
}

int in_memory(const party::Character& c, const classes::Tables& t, bool learning, uint8_t* ids, int cap)
{
    int n = 0;
    for (int i = kListSize - 1; i >= 0 && n < cap; --i) {
        const uint8_t v = c.rec[kListAt + i];
        if (!v || ((v & 0x80) != 0) != learning) continue;
        // (the Dark Queen's god-given spells: memorized, cast from a level of
        // their own, "Special" - spell_class 4; its can-learn takes them as
        // a cleric's)
        if (!can_use(c, t, v & 0x7F)) continue;
        ids[n++] = v & 0x7F;
    }
    sort_by_level(t, ids, n);
    return n;
}

int known(const party::Character& c, const classes::Tables& t, uint8_t* ids, int cap)
{
    int n = 0;
    for (int s = 1; s < t.lay.spell_count && n < cap; ++s)
        if (classes::in_book(c, s) && can_use(c, t, s)) ids[n++] = static_cast<uint8_t>(s);
    sort_by_level(t, ids, n);
    return n;
}

int learnable(const party::Character& c, const classes::Tables& t, uint8_t* ids, int cap)
{
    int n = 0;
    if (t.lay.queen && t.lay.q_mu_lists) {
        // The Dark Queen's (its list mode 5, ovl 0xA +0x41C0 - queen_facts_4.md
        // 8): for each spell level with magic-user slots, the spells of its
        // robe's list (White's, else the Red / Black one) not yet known
        const int list = c.ext[party::kExtRobe] == 1 ? 0 : 1;
        for (int lv = 1; lv <= 9 && n < cap; ++lv) {
            if (cast_count(c, t, 2, lv) <= 0) continue;
            for (int i = 0; i < 10 && n < cap; ++i) {
                const int s = t.u8(static_cast<uint16_t>(t.lay.q_mu_lists + list * 90 + (lv - 1) * 10 + i));
                if (!s) break;
                if (!classes::in_book(c, s)) ids[n++] = static_cast<uint8_t>(s);
            }
        }
        return n;
    }
    if (t.lay.mu_lists) {
        // Secret / Champions / Death Knights: the magic-user's lists (classes::Layout)
        const bool krynn = t.lay.krynn;
        const int levels = krynn ? (t.lay.dkk ? 8 : 4) : 7, per = krynn ? 10 : 11;
        const int base = t.lay.mu_lists + (krynn ? (c.ext[party::kExtRobe] == 1 ? 2 : 3) * (t.lay.dkk ? 80 : 40) : 0);
        for (int lv = 1; lv <= levels && n < cap; ++lv) {
            if (cast_count(c, t, MagicUser, lv) <= 0) continue;
            for (int i = 1; i <= per && n < cap; ++i) {
                const int s = t.u8(static_cast<uint16_t>(base + lv * per + i));
                if (!s) break;
                if (!classes::in_book(c, s)) ids[n++] = static_cast<uint8_t>(s);
            }
        }
        return n;
    }
    // PoolRad (GAME.OVR 0x276CA): spells 1-56 of a class and level with
    // slots, not known; Curse / Gateway (0x356F2): 1-100, also one the
    // character can learn; Darkness / Treasures (0x2A8BE, 0x337FC): 1-126,
    // magic-user spells only, of a level with magic-user slots, not known
    const int top = t.lay.dk ? 126 : t.lay.pool ? 56 : 100;
    for (int s = 1; s < t.lay.spell_count && s <= top && n < cap; ++s) {
        if (t.lay.pool && t.spell_level(s) > 3 && (t.spell_class(s) == Cleric || t.spell_class(s) == MagicUser) &&
            !classes::in_book(c, s)) {
            // (PoolRad's 0x276CA reads its record's 0xB1 + 3 x class + level
            // as the slot count for any level - spell 56, a 7th-level
            // cleric's, reads 0xB8: past the slots, Pool's 0xB8-0xBC kept at
            // the engine's 0x13C-0x140 - party.cpp kPoolRuns - the low byte of
            // its experience value as a monster: the original's mistake, kept;
            // with the Game Fixes no 7th-level spell, as AD&D's Pool levels)
            if (rules::fix(rules::kFixPTrain56)) continue;
            const int o = 0xB1 + 3 * (t.spell_class(s) == Cleric ? 0 : 1) + t.spell_level(s);
            if (o >= 0xB8 && o <= 0xBC && c.rec[0x13C + (o - 0xB8)] > 0) ids[n++] = static_cast<uint8_t>(s);
            continue;
        }
        if (!usable(t, s) || classes::in_book(c, s)) continue;
        if (t.lay.dk ? t.spell_class(s) == MagicUser && cast_count(c, t, MagicUser, t.spell_level(s)) > 0
                     : cast_count(c, t, t.spell_class(s), t.spell_level(s)) > 0 && (t.lay.pool || can_use(c, t, s)))
            ids[n++] = static_cast<uint8_t>(s);
    }
    sort_by_level(t, ids, n);
    return n;
}

void learn(party::Character& c, int s) { classes::to_book(c, s); }

bool add(party::Character& c, const classes::Tables& t, int s)
{
    if (special(t, s)) {
        if (special_room(c, t) <= 0 || special_held(c, t, s)) return false;
    } else if (!usable(t, s) || room(c, t, t.spell_class(s), t.spell_level(s)) <= 0) {
        return false;
    }
    for (int i = kListSize - 1; i >= 0; --i)
        if (!c.rec[kListAt + i]) {
            c.rec[kListAt + i] = static_cast<uint8_t>(s | 0x80);
            return true;
        }
    return false;
}

void cancel(party::Character& c)
{
    for (int i = 0; i < kListSize; ++i)
        if (c.rec[kListAt + i] & 0x80) c.rec[kListAt + i] = 0;
    c.rec[kToLearnAt] = 0;
}

bool memorizing(const party::Character& c) { return first_learning(c) >= 0; }

bool remove(party::Character& c, int s, bool relearn)
{
    for (int i = 0; i < kListSize; ++i)
        if (c.rec[kListAt + i] == s) {
            c.rec[kListAt + i] = static_cast<uint8_t>(relearn ? s | 0x80 : 0);
            return true;
        }
    return false;
}

bool reads_spell(const party::Character& c, const classes::Tables& t, int s)
{
    if (!usable(t, s)) return false;
    using classes::skill_level;
    switch (t.spell_class(s)) {
    case Cleric:
        return c.rec[kWis] > 8 && (skill_level(c, classes::Cleric) > 0 || skill_level(c, classes::Paladin) > 8);
    case Druid: return c.rec[kWis] > 8 && skill_level(c, classes::Ranger) > 6;
    case MagicUser:
        return c.rec[kInt] > 8 && (skill_level(c, classes::MagicUser) > 0 || skill_level(c, classes::Ranger) > 8 ||
                                   skill_level(c, classes::Thief) > 10);
    default: return false;
    }
}

bool is_scroll(const Scrolls& sc, const uint8_t* it)
{
    if (sc.types[0]) return it[0x2E] == sc.types[0] || it[0x2E] == sc.types[1];
    if (!sc.names) return false;
    const int slot = sc.names->type(it[0x2E]).slot;
    return slot >= 11 && slot <= 13;
}

namespace {
// Every scroll the character holds in the list's order, a bundle's scrolls
// in its place (Secret's Scribe list, marks, rest time and cancel walk them
// so - GAME.OVR 0x2D0AD, 0x1B10C, 0x1A088, 0x1A671): fn(record, item, k)
// with k the bundle's scroll (-1: the item itself); true from fn stops
template <class F>
bool each_scroll(const party::Character& c, const Scrolls& sc, F fn)
{
    for (int i = 0; i < c.n_items; ++i) {
        uint8_t* it = const_cast<uint8_t*>(c.items[i]);
        if (bundle::is(it)) {
            for (int k = 0; k < bundle::count(it); ++k)
                if (fn(bundle::scroll(it, k), i, k)) return true;
        } else if (is_scroll(sc, it) && fn(it, i, -1)) {
            return true;
        }
    }
    return false;
}

// A scroll's spells as its reader may list them (identified, Read Magic on
// them, or a cleric with a clerics' scroll - which makes them known)
int list_scroll(party::Character& c, const classes::Tables& t, const Scrolls& sc, uint8_t* it, bool scribing,
                bool any, uint8_t* ids, int cap)
{
    const bool cleric = classes::skill_level(c, classes::Cleric) > 0;
    if ((sc.read_magic && c.has_affect(sc.read_magic)) || (cleric && sc.names->type(it[0x2E]).slot == 12))
        it[0x35] = 0;                       // read: its spells are known
    if (it[0x35]) return 0;
    int n = 0;
    for (int k = 0; k < 3 && n < cap; ++k) {
        const uint8_t v = it[kScrollAt + k];
        if (!(v & 0x7F) || (sc.readers && !reads_spell(c, t, v & 0x7F))) continue;
        if (any || (scribing ? v > 0x80 : v > 0)) ids[n++] = v & 0x7F;
    }
    return n;
}
}  // namespace

int scroll_spells(party::Character& c, const classes::Tables& t, const Scrolls& sc, bool scribing, uint8_t* ids,
                  int cap)
{
    int n = 0;
    each_scroll(c, sc, [&](uint8_t* it, int, int) {
        n += list_scroll(c, t, sc, it, scribing, false, ids + n, cap - n);
        return n >= cap;
    });
    if (!sc.unsorted) sort_by_level(t, ids, n);
    return n;
}

Scribe scribe(party::Character& c, const classes::Tables& t, const Scrolls& sc, int s)
{
    if (classes::in_book(c, s)) return Scribe::Known;
    if (each_scroll(c, sc, [&](uint8_t* it, int, int) {
            for (int k = 0; k < 3; ++k)
                if (it[kScrollAt + k] == (s | 0x80)) return true;
            return false;
        }))
        return Scribe::Already;
    if (cast_count(c, t, t.spell_class(s), t.spell_level(s)) <= 0) return Scribe::Cannot;
    if (each_scroll(c, sc, [&](uint8_t* it, int, int) {
            for (int k = 0; k < 3; ++k)
                if (it[kScrollAt + k] == s) {
                    it[kScrollAt + k] = static_cast<uint8_t>(s | 0x80);
                    return true;
                }
            return false;
        }))
        return Scribe::Ok;
    return Scribe::Cannot;
}

bool scribing(const party::Character& c, const Scrolls& sc)
{
    return each_scroll(c, sc, [](uint8_t* it, int, int) {
        for (int k = 0; k < 3; ++k)
            if (it[kScrollAt + k] > 0x80) return true;
        return false;
    });
}

bool scribing_from(const uint8_t* item)
{
    if (!bundle::is(item)) {
        for (int k = 0; k < 3; ++k)
            if (item[kScrollAt + k] > 0x7F) return true;
        return false;
    }
    for (int j = 0; j < bundle::count(item); ++j)
        for (int k = 0; k < 3; ++k)
            if (bundle::scroll(item, j)[kScrollAt + k] > 0x7F) return true;
    return false;
}

bool parting_asks(const Scrolls& sc, const uint8_t* item)
{
    if (bundle::is(item)) return rules::fix(rules::kFixBundleScribe) && scribing_from(item);
    return is_scroll(sc, item) && scribing_from(item);
}

void cancel_scribes(party::Character& c, const Scrolls& sc)
{
    each_scroll(c, sc, [](uint8_t* it, int, int) {
        for (int k = 0; k < 3; ++k) it[kScrollAt + k] &= 0x7F;
        return false;
    });
}

void scribed(party::Character& c, const Scrolls& sc, int i, int k)
{
    if (i < 0 || i >= c.n_items || k < 0 || k > 2) return;
    uint8_t* it = c.items[i];
    classes::to_book(c, it[kScrollAt + k] & 0x7F);
    it[kScrollAt + k] = 0;
    it[sc.count_at] = static_cast<uint8_t>(it[sc.count_at] - 1);
    if (it[sc.count_at] < sc.one_spell) {
        // Used up
        for (int j = i; j + 1 < c.n_items; ++j) memcpy(c.items[j], c.items[j + 1], party::kItemSize);
        --c.n_items;
        memset(c.items[c.n_items], 0, party::kItemSize);
    }
}

namespace {
void remove_at(party::Character& c, int i)
{
    for (int j = i; j + 1 < c.n_items; ++j) memcpy(c.items[j], c.items[j + 1], party::kItemSize);
    --c.n_items;
    memset(c.items[c.n_items], 0, party::kItemSize);
}
} // namespace

bool usable(const Scrolls& sc, const uint8_t* it)
{
    return !is_scroll(sc, it) && it[0x3D] != 0 && it[0x3E] < 0x80;
}

bool use_charge(uint8_t* it)
{
    if (it[0x3C] == 0) return false;            // never runs out
    if (it[0x39] > 1) {
        --it[0x39];
        return false;
    }
    --it[0x3C];
    return it[0x3C] == 0;
}

void used(party::Character& c, int i)
{
    if (i < 0 || i >= c.n_items) return;
    if (use_charge(c.items[i])) remove_at(c, i);
}

int scroll_list(party::Character& c, const classes::Tables& t, const Scrolls& sc, int i, uint8_t* ids, int cap)
{
    if (i < 0 || i >= c.n_items) return 0;
    uint8_t* it = c.items[i];
    int n = 0;
    if (bundle::is(it)) {
        // A bundle: each of its scrolls' spells, as one scroll's ("in
        // Bundle" - GAME.OVR 0x2D040)
        for (int k = 0; k < bundle::count(it) && n < cap; ++k)
            n += list_scroll(c, t, sc, bundle::scroll(it, k), false, true, ids + n, cap - n);
    } else if (is_scroll(sc, it)) {
        n = list_scroll(c, t, sc, it, false, true, ids, cap);
    }
    sort_by_level(t, ids, n);
    return n;
}

ScrollReader scroll_reader(const party::Character& c, const classes::Tables& t)
{
    // PoolRad (GAME.OVR 0x22B30): the scroll's spell cast with no test
    if (t.lay.pool) return kReads;
    // Darkness (0x257E5) / Treasures (0x2E2B6): skill levels - magic-user or
    // cleric, else a thief's over 9th and the d100
    if (t.lay.dk) {
        if (classes::skill_level(c, classes::MagicUser) > 0 || classes::skill_level(c, classes::Cleric) > 0) return kReads;
        return classes::skill_level(c, classes::Thief) > 9 ? kD100 : kOops;
    }
    // Curse (0x29613), Secret, Gateway, Champions, Death Knights: the class
    // (or the class before) a magic-user or cleric, else a thief over 9th
    if (reads_scroll(c, 100)) return kReads;
    return c.level(classes::Thief) >= 10 ? kD100 : kOops;
}

bool reads_scroll(const party::Character& c, int d100)
{
    if (c.level(classes::Cleric) > 0 || c.level(classes::MagicUser) > 0 || c.old_level(classes::Cleric) > 0 ||
        c.old_level(classes::MagicUser) > 0)
        return true;
    return c.level(classes::Thief) >= 10 && d100 <= 75;
}

void scroll_used(party::Character& c, const Scrolls& sc, int i, int spell)
{
    if (i < 0 || i >= c.n_items) return;
    uint8_t* it = c.items[i];
    if (bundle::is(it)) {
        // (off the first of its scrolls with it - GAME.OVR 0x32ACA)
        bundle::remove_spell(it, spell, sc.count_at, sc.one_spell);
        return;
    }
    int line = -1;
    for (int k = 0; k < 3; ++k)
        if ((it[kScrollAt + k] & 0x7F) == spell) line = k;
    if (line < 0) return;
    it[kScrollAt + line] = 0;
    it[sc.count_at] = static_cast<uint8_t>(it[sc.count_at] - 1);
    if (it[sc.count_at] < sc.one_spell) remove_at(c, i);
}

// The next spell to scribe (item, the bundle's scroll or -1, slot) in the
// games' order, or false
static bool next_scribe(const party::Character& c, const Scrolls& sc, int* item, int* slot, int* in = nullptr)
{
    return each_scroll(c, sc, [&](uint8_t* it, int i, int j) {
        for (int k = 0; k < 3; ++k)
            if (it[kScrollAt + k] > 0x80) {
                *item = i;
                *slot = k;
                if (in) *in = j;
                return true;
            }
        return false;
    });
}
// That spell's byte
static uint8_t scribe_byte(const party::Character& c, int item, int in, int slot)
{
    const uint8_t* it = in >= 0 ? bundle::scroll(c.items[item], in) : c.items[item];
    return it ? it[kScrollAt + slot] : 0;
}

// A memorized spell's level for the rest's time (a level-0 spell - the
// gods' specials: Champions / Death Knights count it 1 (GAME.OVR 0x1A6EF /
// 0xE62C), the Dark Queen by its own table - 57 four, 59 two, 61 three, any
// other one (DQK.EXE 0x6CC9; DOSBox: Maigureigne's special Remove Curse
// 6:45, Bless 4:15); a scroll's as it is)
static int rest_level(const classes::Tables& t, int s)
{
    const int lv = t.spell_level(s);
    if (lv || !t.lay.krynn) return lv;
    return t.lay.queen ? (s == 57 ? 4 : s == 61 ? 3 : s == 59 ? 2 : 1) : 1;
}

int rest_minutes(party::Character& c, const classes::Tables& t, const Scrolls& sc)
{
    int max_level = 0, total = 0;
    for (int i = 0; i < kListSize; ++i) {
        const uint8_t v = c.rec[kListAt + i];
        if (!(v & 0x80)) continue;
        const int lv = rest_level(t, v & 0x7F);
        if (lv > max_level) max_level = lv;
        total += lv;
    }
    each_scroll(c, sc, [&](uint8_t* it, int, int) {
        for (int k = 0; k < 3; ++k) {
            const uint8_t v = it[kScrollAt + k];
            if (v <= 0x80) continue;
            const int lv = t.spell_level(v & 0x7F);
            if (lv > max_level) max_level = lv;
            total += lv;
        }
        return false;
    });
    int hours = 0;
    if (total > 0) hours = 4;
    if (max_level > 2) hours = 6;
    c.rec[kToLearnAt] = static_cast<uint8_t>(hours);
    return hours * 60 + total * 15;
}

void begin(Rest& r) { r = Rest{}; }

int tick_affects(party::Character& c, int minutes, uint8_t paladin_cure)
{
    int ended = 0;
    for (int i = 0; i < c.n_affects;) {
        uint8_t* a = c.affects[i];
        const int m = a[1] | a[2] << 8;
        if (m == 0) {
            ++i;
            continue;
        }
        if (m > minutes) {
            const int left = m - minutes;
            a[1] = static_cast<uint8_t>(left);
            a[2] = static_cast<uint8_t>(left >> 8);
            ++i;
            continue;
        }
        if (paladin_cure && a[0] == paladin_cure && c.level(3) > 0)
            c.rec[0x191] = static_cast<uint8_t>((c.level(3) - 1) / 5 + 1);
        for (int k = i; k + 1 < c.n_affects; ++k) memcpy(c.affects[k], c.affects[k + 1], party::kAffectSize);
        --c.n_affects;
        memset(c.affects[c.n_affects], 0, party::kAffectSize);
        ++ended;
    }
    return ended;
}

// The level of what comes next (a spell to scribe first, then one to
// memorize), 0: nothing
static int next_level(const party::Character& c, const classes::Tables& t, const Scrolls& sc)
{
    int i, k, j;
    if (next_scribe(c, sc, &i, &k, &j)) return t.spell_level(scribe_byte(c, i, j, k) & 0x7F);
    const int next = first_learning(c);
    return next >= 0 ? rest_level(t, c.rec[kListAt + next] & 0x7F) : 0;
}

Step step(Rest& r, party::Party& p, const classes::Tables& t, const Scrolls& sc, bool tick)
{
    Step st;
    for (int& l : st.learnt) l = 0;
    for (int& l : st.scribed) l = 0;
    // A day's rest heals a point
    if (++r.steps >= 8 * 36) {
        r.steps = 0;
        for (int i = 0; i < p.count; ++i) rules::heal(p.m[i], 1);
        st.healed = true;
    }
    // Spells come one after another once the start has passed: each
    // takes 3 steps a level
    for (int i = 0; i < p.count; ++i) {
        party::Character& c = p.m[i];
        if (r.wait[i] > 0) --r.wait[i];
        if (r.wait[i] == 0 && c.rec[kToLearnAt] == 0) {
            int item, slot, in;
            const int at = first_learning(c);
            if (next_scribe(c, sc, &item, &slot, &in)) {
                st.scribed[i] = scribe_byte(c, item, in, slot) & 0x7F;
                if (in >= 0) {
                    // A bundle's scroll: into the book, the spell off the first
                    // of its scrolls with it (GAME.OVR 0x2C11E / 0x32ACA)
                    classes::to_book(c, st.scribed[i]);
                    bundle::remove_spell(c.items[item], st.scribed[i], sc.count_at, sc.one_spell);
                } else {
                    scribed(c, sc, item, slot);
                }
                r.wait[i] = next_level(c, t, sc) * 3;
            } else if (at >= 0) {
                const int s = c.rec[kListAt + at] & 0x7F;
                c.rec[kListAt + at] = static_cast<uint8_t>(s);
                st.learnt[i] = s;
                r.wait[i] = next_level(c, t, sc) * 3;
            }
        }
    }
    // An hour: the start counts down
    if (++r.hour >= 12) {
        r.hour = 0;
        for (int i = 0; i < p.count; ++i) {
            party::Character& c = p.m[i];
            if (c.rec[kToLearnAt] > 0 && --c.rec[kToLearnAt] == 0) r.wait[i] = next_level(c, t, sc) * 2;
        }
    }
    for (int i = 0; tick && i < p.count; ++i) tick_affects(p.m[i], 5, r.paladin_cure);
    return st;
}

} // namespace magic
