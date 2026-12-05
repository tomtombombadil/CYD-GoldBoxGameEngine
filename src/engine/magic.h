// Spells in a character's memory, memorizing them, scribing scrolls and
// resting (Curse first): the list in the character record, how many of
// each level a character may hold, scrolls' spells copied into the spell
// book, the time a rest needs, and the rest itself, five minutes a step
// (healing, spells scribed and memorized one after another, effects
// running out). Plain C++, host-tested. Rules learned from coab (the Curse
// reimplementation); own code.
#pragma once

#include <cstdint>

#include "classes.h"
#include "items.h"
#include "party.h"

namespace magic {

constexpr int kListAt = 0x1E;       // the memorized list: 84 spell numbers (+ 0x80 while being memorized)
constexpr int kListSize = 84;
constexpr int kToLearnAt = 0x72;    // hours of rest before the first spell comes

enum SpellClass { Cleric = 0, Druid = 1, MagicUser = 2 };

// Whether the character can use spells of this one (the games' rule:
// clerics Wis 9+, druid spells for rangers past 6th level, magic-users'
// Int 9+)
bool can_use(const party::Character& c, const classes::Tables& t, int spell);
// Whether a fight runs and the item types (for the armour readied; nullptr:
// never asked): Secret's, Darkness's, Treasures', Death Knights' and the
// Dark Queen's can-learn keeps an armoured human's magic-user spells out of
// a fight
void set_fight_check(const items::Names* names, bool (*fighting)());

// Spells in the list: kind and level counted (learnt and being learnt)
int held(const party::Character& c, const classes::Tables& t, int cls, int level);
// How many more of that kind and level they may memorize
// Champions' / Death Knights' special spells (101-107: their rows' class
// code 2, level 0 - "Special"): a cleric's, as many as the god gives
// (Champions GAME.OVR 0x1AD6E, Death Knights 0xEBFC: god 4 three, god 6
// none, any other one), less those memorized
bool special(const classes::Tables& t, int s);
int special_room(const party::Character& c, const classes::Tables& t);
// A special already in the memorized list (memorized or being learnt): each
// is memorized once - the originals' grimoire lists it no more (DOSBox,
// 2026-12-05: Champions' KAL and the Dark Queen's Maigureigne, Mishakal's
// three - Remove Curse gone once picked, two specials still left)
bool special_held(const party::Character& c, const classes::Tables& t, int s);
int room(const party::Character& c, const classes::Tables& t, int cls, int level);
// The room at a level from its slots alone (the moon's extras left out -
// the Krynn games show those on a line of their own)
int slot_room(const party::Character& c, const classes::Tables& t, int cls, int level);
// Champions: the moons' phases (white, red, black - its area words
// 0x4CF9-0x4CFB) and a mage's extra spells by its moon (0: none)
void set_moons(int white, int red, int black);
int moon(int i);                    // (0 white, 1 red, 2 black: its phase)
// Treasures: the effect that gives a caster 3 levels more (0x9F; 0: none -
// set from the game's profile when Play starts)
void set_empower(int type);
int empower();
// Death Knights: Fireball (0x2F) cast at 15th level by one with this effect
// (GAME.OVR 0x34EFB; profile variant.fire15); 0: none
void set_fire15(int type);
int fire15();
int moon_bonus(const party::Character& c, const classes::Tables& t);
// The spell levels the moon's extra spells count over (Champions 1-5, the
// Dark Queen 1-9)
int moon_levels(const classes::Tables& t);
bool any_room(const party::Character& c, const classes::Tables& t);

// The spells in memory (learning = false) or being memorized (true), by
// level then number; how many
int in_memory(const party::Character& c, const classes::Tables& t, bool learning, uint8_t* ids, int cap);
// The spells they know and can use (the spell book), by level then number
int known(const party::Character& c, const classes::Tables& t, uint8_t* ids, int cap);

// A new spell to learn (training a magic-user): the spells of levels
// they have slots for, that they can use and don't know yet
int learnable(const party::Character& c, const classes::Tables& t, uint8_t* ids, int cap);
void learn(party::Character& c, int spell);

// Starts memorizing a spell (false: no room)
bool add(party::Character& c, const classes::Tables& t, int spell);
// Forgets the spells being memorized
void cancel(party::Character& c);
bool memorizing(const party::Character& c);
// Takes a memorized spell out (cast); false if it isn't there
// (relearn: the Dark Queen's - the spell stays, marked to be memorized again
// at the next rest; its resident 0xAF26)
bool remove(party::Character& c, int spell, bool relearn = false);

// ---- Scrolls: up to three spells in an item's effect bytes (0x3C-0x3E;
// + 0x80 while being scribed); the item's second name word counts them
// ("With 1 Spell" ... - the scroll is used up below the first)
constexpr int kScrollAt = 0x3C;
struct Scrolls {
    const items::Names* names = nullptr;    // the item types (slots 11-13 are scrolls)
    uint8_t one_spell = 0;                  // the word "With 1 Spell"
    uint8_t read_magic = 0;                 // Read Magic's effect: scrolls can be read
    // Secret of the Silver Blades (GAME.OVR 0x32A8B, 0x2CF28, 0x32ACA): its
    // scrolls are item types (its mage's and clerics' scrolls - not by slot),
    // their spell count is name word 1 (0x2F; Curse's word 2), and a scroll
    // shows only the spells its reader could cast from it (reads_spell)
    uint8_t types[2] = {};
    uint8_t count_at = 0x30;
    bool    readers = false;
    // Pool (START ovr16's Scribe list): the scrolls' spells in the items'
    // order, each scroll's in its own - not sorted by level (a level's
    // heading again wherever the level changes; DOSBox)
    bool    unsorted = false;
};
// Secret's test for a spell on a scroll (GAME.OVR 0x2C64B with its scroll
// flag): clerics' spells Wisdom 9+ and a cleric or a paladin past 8th level;
// druids' Wisdom 9+ and a ranger past 7th; magic-users' Intelligence 9+ and
// a magic-user, a ranger past 8th or a thief past 10th (the levels are
// classes::skill_level's: a changed human's old ones)
bool reads_spell(const party::Character& c, const classes::Tables& t, int spell);
bool is_scroll(const Scrolls& sc, const uint8_t* item);
// The spells on their scrolls they can read (identified, Read Magic on
// them, or a cleric with a clerics' scroll - which makes them known), or
// only those being scribed; by level then number
int scroll_spells(party::Character& c, const classes::Tables& t, const Scrolls& sc, bool scribing, uint8_t* ids,
                  int cap);
enum class Scribe : uint8_t { Ok, Known, Already, Cannot };
// Marks a scroll's spell for scribing (the first scroll holding it)
Scribe scribe(party::Character& c, const classes::Tables& t, const Scrolls& sc, int spell);
bool scribing(const party::Character& c, const Scrolls& sc);
void cancel_scribes(party::Character& c, const Scrolls& sc);
// A spell on the scroll (or one of the bundle's scrolls) being scribed
bool scribing_from(const uint8_t* item);
// Secret's parting test (GAME.OVR 0x28222): a scroll with a spell being
// scribed asks "is it Okay to lose it?"; a bundle never (the original looks
// at the bundle's own bytes) - with Bundle Scribe Warning as a scroll
bool parting_asks(const Scrolls& sc, const uint8_t* item);
// The spell scribed: into the spell book, off the scroll (used up: gone)
void scribed(party::Character& c, const Scrolls& sc, int item, int slot);

// ---- Using items (Use on the items screen; fights too)
// A magic item that casts a spell: not a scroll, its spell in the second
// effect byte (0x3D, & 0x7F), the third under 0x80 (0x80 and up: it works
// while readied instead); the first (0x3C) its charges, 0: it never runs out
bool usable(const Scrolls& sc, const uint8_t* item);
// (Pool keeps its items' own spells 0x17 higher - 0x50 the Potion of Speed
// for spell 0x39 ...: its item use takes 0x17 off ids over 0x38, ovr20+1B28)
inline int item_spell(const uint8_t* item, bool pool = false)
{
    const int s = item[0x3D] & 0x7F;
    return pool && s > 0x38 ? s - 0x17 : s;
}
// A use taken off the item: one of the stack (count 0x39 over 1), else a
// charge; true when it's used up
bool use_charge(uint8_t* item);
// ... and off a character's item (used up: gone)
void used(party::Character& c, int item);
// The spells they can read on one scroll (as scroll_spells), by level
int scroll_list(party::Character& c, const classes::Tables& t, const Scrolls& sc, int item, uint8_t* ids, int cap);
// Can they read a scroll's spell: clerics and magic-users (either kind of
// scroll), thieves of 10th level and up 3 times in 4 (else "oops!") - the
// d100 rolled only for those thieves, as the originals do; Darkness /
// Treasures by skill levels; PoolRad no test (its list holds only what the
// class reads)
enum ScrollReader { kOops = 0, kReads = 1, kD100 = 2 };   // (kD100: a d100 of 75 or less reads)
ScrollReader scroll_reader(const party::Character& c, const classes::Tables& t);
bool reads_scroll(const party::Character& c, int d100);    // (Curse's rule, a d100 given)
// A spell read off a scroll: gone from it (the last line holding it); the
// scroll is used up below "With 1 Spell"
void scroll_used(party::Character& c, const Scrolls& sc, int item, int spell);

// The rest needed for what's being memorized and scribed (minutes): an
// hour's start (4 hours, 6 for spells past 2nd level) and 15 minutes a
// spell level; sets the record's hours-before-the-first-spell
int rest_minutes(party::Character& c, const classes::Tables& t, const Scrolls& sc = Scrolls{});

// ---- A rest, five minutes a step
struct Rest {
    uint8_t paladin_cure = 0;       // the paladin's weekly cure effect (its end gives the cures back)
    int  steps = 0;                 // since the last healing (a day: 288 steps)
    int  hour = 0;                  // steps in this hour (12)
    int  wait[party::kMaxParty] = {};   // steps until the next spell
};

// What one step did
struct Step {
    bool healed = false;            // a day's rest: everyone 1 HP
    int  learnt[party::kMaxParty];  // a spell memorized this step (0: none)
    int  scribed[party::kMaxParty]; // a spell scribed this step (0: none)
};

// Starts a rest (the waits cleared)
void begin(Rest& r);
// Five minutes of rest for the party
// (`tick`: the effects' 5 minutes taken here - false: the caller's own clock
// takes them, with the repeating effects: poison, Constitution's healing)
Step step(Rest& r, party::Party& p, const classes::Tables& t, const Scrolls& sc = Scrolls{}, bool tick = true);

// Effects running out: `minutes` off each timed one (those at 0 last);
// how many ended. `paladin_cure`: when that effect ends a paladin has
// (paladin level - 1) / 5 + 1 cures of disease again (the record's 0x191;
// coab's PaladinCastCureRefresh)
int tick_affects(party::Character& c, int minutes, uint8_t paladin_cure = 0);

} // namespace magic
