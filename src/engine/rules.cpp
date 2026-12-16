#include "rules.h"
#include "bundle.h"
#include "games.h"

#include <cstring>

namespace rules {

namespace {

// Curse record offsets (party.h lists the rest)
constexpr int kStrFull = 0x11, kDexFull = 0x17, kStr00 = 0x1C;
constexpr int kThac0 = 0x73, kAttackLevel = 0xDD, kBaseMove = 0xE4, kMultiLevel = 0xE6;
constexpr int kDiceBase = 0x11E, kSidesBase = 0x120, kBonusBase = 0x122;
constexpr int kBaseAc = 0x124, kUsesStrength = 0x125;
constexpr int kHp = 0x1A4, kHpMax = 0x78, kHealth = 0x195, kInCombat = 0x196;
constexpr int kHands = 0x185, kSaveBonus = 0x186, kWeight = 0x187;
constexpr int kHitBonus = 0x199, kAc = 0x19A, kAcBehind = 0x19B;
constexpr int kDice = 0x19E, kSides = 0x1A0, kBonus = 0x1A2, kMove = 0x1A5;

int u16(const uint8_t* r, int o) { return r[o] | r[o + 1] << 8; }
void put16(uint8_t* r, int o, int v)
{
    r[o] = static_cast<uint8_t>(v);
    r[o + 1] = static_cast<uint8_t>(v >> 8);
}

int str_hit_of(int uses, int group)
{
    if (!uses) return 0;
    const int s = group;
    if (s >= 1 && s <= 3) return -3;
    if (s == 4 || s == 5) return -2;
    if (s == 6 || s == 7) return -1;
    if (s >= 17 && s <= 19) return 1;
    if (s >= 20 && s <= 22) return 2;
    if (s >= 23 && s <= 25) return 3;
    if (s == 26 || s == 27) return 4;
    if (s >= 28 && s <= 30) return s - 23;
    return 0;
}

// Strength as one number (strength_group) from a record
int group_of(int s, int e)
{
    if (s <= 17) return s;
    if (s == 18) {
        if (e == 0) return 18;
        if (e <= 50) return 19;
        if (e <= 75) return 20;
        if (e <= 90) return 21;
        if (e <= 99) return 22;
        return 23;
    }
    if (s <= 25) return s + 5;
    return 0;
}
int group_of(const uint8_t* r) { return group_of(r[kStrFull], r[kStr00]); }

int str_damage_of(int uses, int str_full, int str00)
{
    if (!uses) return 0;
    const int s = group_of(str_full, str00);
    if (s == 1 || s == 2) return -2;
    if (s >= 3 && s <= 5) return -1;
    if (s == 16) return 1;
    if (s >= 17 && s <= 19) return s - 16;
    if (s >= 20 && s <= 29) return s - 17;
    if (s == 30) return 14;
    return 0;
}
int str_damage(const uint8_t* r) { return str_damage_of(r[kUsesStrength], r[kStrFull], r[kStr00]); }

int dex_missile_of(int d)
{
    if (d <= 2) return -4;
    if (d <= 5) return d - 6;
    if (d >= 16 && d <= 18) return d - 15;
    if (d == 19 || d == 20) return 3;
    if (d >= 21 && d <= 23) return 4;
    if (d == 24 || d == 25) return 5;
    return 0;
}

int dex_missile(const party::Character& c) { return dex_missile_of(c.rec[kDexFull]); }
int str_hit(const party::Character& c) { return str_hit_of(c.rec[kUsesStrength], group_of(c.rec)); }

// The fighter level that counts (a human who changed class adds the old
// one once the new class has passed it)
int fighter_level(const party::Character& c)
{
    int lv = c.level(2);
    if (c.race() == 7) {
        int k = 0;
        while (k < 7 && c.level(k) == 0) ++k;
        if (c.level(k) > c.rec[kMultiLevel]) lv += c.old_level(2);
    }
    return lv;
}

constexpr int kPerCopper[5] = {1, 10, 100, 200, 1000};

} // namespace

int strength_group(const party::Character& c) { return group_of(c.rec); }

int thrown_hit_shift(int dex, int uses_strength, int str_full, int str00)
{
    return dex_missile_of(dex) - str_hit_of(uses_strength, group_of(str_full, str00));
}

int strength_damage(const uint8_t* rec) { return str_damage(rec); }
int strength_damage(int uses_strength, int str_full, int str00) { return str_damage_of(uses_strength, str_full, str00); }

int max_encumbrance(const party::Character& c)
{
    const int s = strength_group(c);
    if (s >= 1 && s <= 3) return -350;
    if (s == 4 || s == 5) return -250;
    if (s == 6 || s == 7) return -150;
    if (s == 12 || s == 13) return 100;
    if (s == 14 || s == 15) return 200;
    if (s == 16) return 350;
    if (s >= 17 && s <= 21) return (s - 17) * 250 + 500;
    if (s >= 22 && s <= 26) return (s - 22) * 1000 + 2000;
    if (s == 27) return 7500;
    if (s >= 28 && s <= 30) return (s - 28) * 3000 + 9000;
    return 0;
}

int dex_ac_bonus(const party::Character& c)
{
    const int d = c.rec[kDexFull];
    if (d >= 1 && d <= 3) return -4;
    if (d >= 4 && d <= 6) return d - 7;
    if (d >= 15 && d <= 18) return d - 14;
    if (d == 19 || d == 20) return 4;
    if (d >= 21 && d <= 23) return 5;
    if (d == 24 || d == 25) return 6;
    return 0;
}

namespace {

int find_effect(const party::Character& c, uint8_t type)
{
    if (!type) return -1;
    for (int i = 0; i < c.n_affects; ++i)
        if (c.affects[i][0] == type) return i;
    return -1;
}

// An effect's strength: data 101 or less = 18/(data - 1), else data - 100
void decode_strength(int data, int* str, int* str00)
{
    data &= 0x7F;
    if (data <= 101) {
        *str00 = data - 1;
        *str = 18;
    } else {
        *str = data - 100;
        *str00 = 0;
    }
}

void max_strength(int* a, int* a00, int b, int b00)
{
    if (b > *a || (b == 18 && b00 > *a00)) {
        *a = b;
        *a00 = b00;
    }
}

// Constitution's hit points for `lvl` levels of class `cls` (the original's
// rebuild, curse_finish_facts.md 5.4): fighters, paladins and rangers 15-19
// (Con - 14) a level, 20 five, 21-23 six, 24-25 seven; the rest 15 one, 16+
// two (nothing below 15); the levels stop one under the class's last hit
// die; a ranger who hasn't changed class (or whose old ranger level is the
// changing level) gets one more level's worth
int con_hp(const uint8_t* r, int cls, int lvl, int con, const ItemFacts& f)
{
    if (f.max_hd[cls] <= lvl) lvl = f.max_hd[cls] - 1;
    if (cls == 4 && (r[kMultiLevel] == 0 || r[0x115] == r[kMultiLevel])) ++lvl;
    if (cls == 2 || cls == 3 || cls == 4) {
        if (con >= 15 && con <= 19) return lvl * (con - 14);
        if (con == 20) return lvl * 5;
        if (con >= 21 && con <= 23) return lvl * 6;
        if (con == 24 || con == 25) return lvl * 7;
        return 0;
    }
    return con > 15 ? lvl * 2 : con == 15 ? lvl : 0;
}

// A new Constitution in use: the maximum hit points from the rolled ones
// (record 0x12C) plus Constitution's for every class (old levels too, the
// levels above the changing level), shared by the classes; the current hit
// points move by as much (not below 0)
void con_rebuild(party::Character& c, int con, const ItemFacts& f)
{
    uint8_t* r = c.rec;
    int sum = 0, n = 0;
    // The levels a human had before changing class (0xE6) are counted by the
    // former class alone. A PoolRad character's import leaves its hit dice
    // there with no former class at all (the original's, DOSBox 2026-11-26:
    // a dwarf fighter 8, 56 hit points, readies the Girdle - 40): Game
    // Fixes' Imported Hit Points counts every level then
    int former = r[kMultiLevel];
    if (former && fix(kFixImportHp)) {
        bool had = false;
        for (int k = 0; k < 8; ++k) had = had || r[0x111 + k];
        if (!had) former = 0;
    }
    for (int k = 0; k < 8; ++k) {
        int lv = r[0x111 + k];
        if (lv > 0) sum += con_hp(r, k, lv, con, f);
        lv = r[0x109 + k];
        if (lv > 0) ++n;
        if (f.max_hd[k] < lv) lv = f.max_hd[k];
        if (lv > former) sum += con_hp(r, k, lv - former, con, f);
    }
    if (!n) return;
    sum = (sum & 0xFF) / n;                                 // (a byte, as the original's)
    const int was = r[kHpMax];
    const int now = (r[0x12C] + sum) & 0xFF;
    r[kHpMax] = static_cast<uint8_t>(now);
    if (now > was) r[kHp] = static_cast<uint8_t>(r[kHp] + now - was);
    else if (now < was) r[kHp] = static_cast<uint8_t>(r[kHp] > was - now ? r[kHp] - (was - now) : 0);
}

} // namespace

void stats(party::Character& c, const ItemFacts& f)
{
    uint8_t* r = c.rec;
    for (int s = 0; s < 6; ++s) {
        const int own = r[0x10 + s * 2];
        int v = own, set = 0xFF;
        int str00 = r[0x1D];
        for (int i = 0; i < c.n_items; ++i) {
            const uint8_t* it = c.items[i];
            if (!it[0x34]) continue;
            const items::Passive kind = items::passive(it);
            const int a2 = it[0x3D];
            using items::Passive;
            const bool ioun = kind == Passive::Ioun && own < 18 && a2 == s;
            switch (s) {
            case 0: {
                int b = 0, b00 = 0;
                if (kind == Passive::GiantGirdle && a2 <= 6) {
                    b = a2 == 0 ? 18 : 18 + a2;
                    b00 = a2 == 0 ? 100 : 0;
                } else if (kind == Passive::Ogre1800) {
                    b = 18;                     // (Secret's code 3: 18/00, as the girdle's 0)
                    b00 = 100;
                } else if (ioun) {
                    b = own + 1;
                } else if (kind == Passive::Powerless) {
                    set = 3;
                }
                max_strength(&v, &str00, b, b00);
                break;
            }
            case 1:
                if (ioun) ++v;
                else if (kind == Passive::Stupidity) set = 7;
                else if (kind == Passive::Powerless) set = 3;
                break;
            case 2:
                if (ioun) ++v;
                break;
            case 3:
                if (kind == Passive::Dexterity) v += own <= 6 ? 4 : own <= 13 ? 2 : 1;
                else if (ioun) ++v;
                else if (kind == Passive::Fumbling) v -= 2;
                break;
            case 4:
                if (kind == Passive::Dwarves) ++v;
                else if (ioun) ++v;
                break;
            case 5:
                if (kind == Passive::Dwarves) --v;
                else if (ioun) ++v;
                break;
            }
        }
        if (s == 0) {
            int k = find_effect(c, f.strength_fx);
            if (k >= 0) {
                int b, b00;
                decode_strength(c.affects[k][3], &b, &b00);
                if (v <= 18 && str00 < 100) {
                    b += v;
                    if (b > 18) {
                        const bool fighter = r[0x10B] || r[0x10C] || r[0x10D] ||
                                             (!f.str_fighter_now && (r[0x113] || r[0x114] || r[0x115]));
                        if (fighter) {
                            // (the original adds to the 18/xx in use, so it grows with each
                            // recalculation; the engine recalculates far more often: from what
                            // the items left - SPEC section 12)
                            b00 = str00 + (b - 18) * 10;
                            if (b00 > 100) b00 = 100;
                        }
                        b = 18;
                    }
                }
                max_strength(&v, &str00, b, b00);
            }
            // (all of them: Pool can have several - Ogre Power and the spells)
            const uint8_t more[2] = {f.giant_fx, f.enlarge_fx};
            for (uint8_t t : more)
                for (int j = 0; t && j < c.n_affects; ++j) {
                    if (c.affects[j][0] != t) continue;
                    int b, b00;
                    decode_strength(c.affects[j][3], &b, &b00);
                    max_strength(&v, &str00, b, b00);
                }
            if (set != 0xFF) {
                r[0x11] = static_cast<uint8_t>(set);
                r[0x1C] = 0;
            } else {
                r[0x11] = static_cast<uint8_t>(v < 0 ? 0 : v);
                r[0x1C] = static_cast<uint8_t>(str00);
            }
            continue;
        }
        if ((s == 1 || s == 2) && find_effect(c, f.feeble_fx) >= 0) set = 3;
        if (s == 5) {
            const int k = find_effect(c, f.friends_fx);
            if (k >= 0) {
                v += c.affects[k][3];                // (the original adds; coab sets it)
                if (f.friends_max && v > f.friends_max) v = f.friends_max;
            }
        }
        if (v < 0) v = 0;
        const int was = r[0x11 + s * 2];
        r[0x11 + s * 2] = static_cast<uint8_t>(set != 0xFF ? set : v);
        if (s == 4) {
            // Constitution (the Girdle of the Dwarves, an ioun stone): its hit
            // points follow a change (0 in use: a record not worked out yet);
            // 20 and up heals (an effect, 60 at a time), below it doesn't
            if (was && was != r[0x19] && f.max_hd[0]) con_rebuild(c, r[0x19], f);
            if (f.con_regen_fx) {
                if (r[0x19] >= 20) {
                    if (find_effect(c, f.con_regen_fx) < 0 && c.n_affects < party::kMaxAffects) {
                        uint8_t* a = c.affects[c.n_affects++];
                        memset(a, 0, party::kAffectSize);
                        a[0] = f.con_regen_fx;
                        a[1] = 60;
                        a[3] = 0xFF;
                        a[4] = 1;
                    }
                } else {
                    remove_affects(c, f.con_regen_fx);
                }
            }
        }
    }
}

bool bash_door(const party::Party& p, int state, create::Dice& d, bool* bash_gone)
{
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        const int s = c.rec[0x11], e = c.rec[0x1C];
        bool ok = false;
        if (state == 3) {
            if (s == 18 && e >= 91 && e <= 99) ok = d.roll(6, 1) == 1;
            else if (s == 18 && e == 100) ok = d.roll(6, 1) <= 2;
            else if (s == 19 || s == 20) ok = d.roll(6, 1) <= 3;
            else if (s == 21 || s == 22) ok = d.roll(6, 1) <= 4;
            else if (s == 23) ok = d.roll(6, 1) <= 5;
            else if (s == 24) ok = d.roll(8, 1) <= 7;
            else if (s == 25) ok = true;
            else if (bash_gone) *bash_gone = true;      // too weak for this door
        } else {
            if (s >= 3 && s <= 7) ok = d.roll(6, 1) == 1;
            else if (s >= 8 && s <= 15) ok = d.roll(6, 1) <= 2;
            else if (s == 16 || s == 17) ok = d.roll(6, 1) <= 3;
            else if (s == 18 && e <= 50) ok = d.roll(6, 1) <= 3;
            else if (s == 18 && e <= 99) ok = d.roll(6, 1) <= 4;
            else if (s == 18) ok = d.roll(6, 1) <= 5;
            else if (s == 19 || s == 20) ok = d.roll(8, 1) <= 7;
            else if (s == 21) ok = d.roll(10, 1) <= 9;
            else if (s == 22 || s == 23) ok = d.roll(12, 1) <= 11;
            else if (s == 24) ok = d.roll(20, 1) <= 19;
            else if (s == 25) ok = true;
        }
        if (ok) return true;
    }
    return false;
}

bool pick_lock(const party::Party& p, create::Dice& d)
{
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        const int roll = d.roll(100, 1);
        if (roll <= c.rec[0xEB] && c.rec[0x195] == party::Okay) return true;
    }
    return false;
}

bool has_thief(const party::Party& p)
{
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        if (c.level(classes::Thief) > 0) return true;
        const int old = c.old_level(classes::Thief);
        if (old <= 0) continue;
        for (int k = 0; k < 8; ++k)
            if (k != classes::Thief && c.level(k) > old) return true;
    }
    return false;
}

int knock_member(const party::Party& p, int knock_spell)
{
    for (int i = 0; i < p.count; ++i)
        for (int k = 0; k < 84; ++k)
            if (p.m[i].rec[0x1E + k] == knock_spell) return i;
    return -1;
}

namespace {
bool g_auto_id = false;
bool g_stack_ac = false;
}
void set_stacked_ac(bool on) { g_stack_ac = on; }
bool stacked_ac() { return g_stack_ac; }

void recalc(party::Character& c, const items::Names& names, const ItemFacts& f)
{
    stats(c, f);
    recalc_values(c, names, f);
    c.rec[0x14C] = static_cast<uint8_t>(c.n_items);     // (the record's item count, as the saves write it)
}

int carried_weight(const uint8_t* item)
{
    const items::Item it{item};
    if (bundle::is(item)) {
        // Secret's bundle: its weight word (the count at its last Join /
        // Halve) times the count, as every pile (GAME.OVR 0x3A30B) - a bundle
        // of 10 weighs 100; Bundle Weight: one a scroll. The Enhancement's:
        // its scrolls' weights
        if (bundle::kind() == bundle::Kind::Secret)
            return fix(kFixBundleWeight) ? it.count() : it.weight() * (it.count() > 0 ? it.count() : 1);
        int w = 0;
        for (int k = 0; k < bundle::count(item); ++k) w += carried_weight(bundle::scroll(item, k));
        return w;
    }
    int w = it.weight();
    if (it.count() > 0) w *= it.count();
    return w;
}

void recalc_values(party::Character& c, const items::Names& names, const ItemFacts& f)
{
    uint8_t* r = c.rec;
    // Readied items by slot (0-8; slot 9 holds two), missiles
    const uint8_t* slot[9] = {};
    const uint8_t* rings[2] = {};
    const uint8_t* arrows = nullptr;
    const uint8_t* quarrels = nullptr;
    int weight = 0, hands = 0;
    for (int i = 0; i < c.n_items; ++i) {
        const items::Item it{c.items[i]};
        weight += carried_weight(c.items[i]);
        if (!it.readied()) continue;
        const items::TypeInfo& t = names.type(it.type());
        if (t.slot <= 8) slot[t.slot] = c.items[i];
        else if (t.slot == 9) {
            if (!rings[0]) rings[0] = c.items[i];
            else if (!rings[1]) rings[1] = c.items[i];
        }
        if (it.type() == f.arrow) arrows = c.items[i];
        if (it.type() == f.quarrel) quarrels = c.items[i];
        hands += t.hands;
    }
    for (int m = 0; m < 7; ++m)
        if (m != f.weightless_coin) weight += c.money(m);
    put16(r, kWeight, weight);
    r[kHands] = static_cast<uint8_t>(hands);

    r[kDice] = r[kDiceBase];
    r[kDice + 1] = r[kDiceBase + 1];
    r[kSides] = r[kSidesBase];
    r[kSides + 1] = r[kSidesBase + 1];
    int dmg = static_cast<int8_t>(r[kBonusBase]);
    r[kBonus + 1] = r[kBonusBase + 1];

    int bonus[5] = {};
    // (Darkness's and Treasures' cloaks, Treasures' slot 5: bonuses of their own)
    int cloak = 0, belt = 0;
    bool magic_armour = false;
    r[kSaveBonus] = 0;
    int ac = r[kBaseAc];
    int move = r[kBaseMove];
    int hit = static_cast<int8_t>(r[kThac0]);
    bonus[0] = dex_ac_bonus(c);

    const uint8_t* weapon = slot[items::kSlotWeapon];
    if (!weapon) {
        if (!f.unarmed_no_str_hit) hit += str_hit(c);
        dmg += str_damage(c.rec);
    } else {
        // The weapon's to-hit and damage
        const items::Item it{weapon};
        const items::TypeInfo& t = names.type(it.type());
        hit = static_cast<int8_t>(r[kThac0]);
        // (Thrown Weapons - AD&D 1E Rules, Tom 2026-11-17; the books, 2026-11-27:
        // a hurled weapon takes Dexterity's missile bonus to hit and no
        // Strength - DMG p.64 "Strength Bonus Considerations": Strength's to
        // hit and damage don't apply to missiles; "Dexterity Penalty And
        // Bonus Considerations": the missile's to-hit; PHB p.9: Strength's
        // adjustments are for melee. PoolRad's darts get no Dexterity in the
        // original (thrown-only: flags 0x10 without melee's 4). Thrown
        // Strength - an Enhancement, Tom 2026-11-27: a thrown-only weapon
        // adds Strength's damage. A weapon both melee and thrown keeps the
        // melee figure here (Strength to hit and damage) - the attack changes
        // it for a throw: thrown_hit_shift / strength_damage, combat::attack.
        // SPEC 12)
        const bool thrown_only = (t.flags & 0x10) && !(t.flags & 0x04);
        const bool thrown_1e = thrown_only && adnd(kAdndThrown);
        if ((t.flags & 0x02) || thrown_1e) hit += dex_missile(c);
        dmg = t.bonus;
        if (t.flags & 0x04) {
            hit += str_hit(c);
            dmg += str_damage(c.rec);
        } else if (thrown_only && enh(kEnhThrownStr)) {
            dmg += str_damage(c.rec);
        }
        int plus = it.plus();
        if ((t.flags & 0x80) && quarrels) plus += items::Item{quarrels}.plus();
        if ((t.flags & 0x01) && arrows) plus += items::Item{arrows}.plus();
        dmg += plus;
        // (Secret's program gives it to every race - GAME.OVR 0x382C6, no race
        // test: the original's mistake, kept only with the fixes off)
        if (c.race() == 2 || (f.elf_bonus_any_race && !fix(kFixSOwn)))
            for (uint8_t e : f.elf_bonus)
                if (e && it.type() == e) {
                    ++plus;
                    break;
                }
        if (f.race_weapon[1] && c.race() == f.race_weapon[0] && it.type() == f.race_weapon[1]) plus += f.race_weapon[2];
        hit += plus;
        r[kDice] = t.dice;
        r[kSides] = t.sides;
    }

    for (int i = 0; i < c.n_items; ++i) {
        const items::Item it{c.items[i]};
        if (!it.readied()) continue;
        const items::TypeInfo& t = names.type(it.type());
        // Armour's weight slows the wearer
        if (t.slot == items::kSlotArmour) {
            const int w = it.weight();
            move = w <= 150 ? r[kBaseMove] : w <= 399 ? 9 : 6;
            // (+3 for magic armour only in Secret's routine, GAME.OVR
            // 0x38399 - Curse's own listing tests the plus too, ovr025:027B)
            if (move != 0 && move <= 9 && (!f.light_magic_armour || it.plus() != 0)) move += 3;
        }
        // AC from armour, shields, rings and the like
        if (t.ac > 0x7F) {
            const int v = t.ac & 0x7F;
            if (t.slot == 1) {
                bonus[1] = it.plus() + v;
            } else if (v == 0) {
                // (Stacked AC Bonuses - a cheat: every ring's plus, every cloak's and slot 5's, added together)
                if (t.slot == 9) {
                    if (g_stack_ac) bonus[3] += it.plus();
                    else if (it.plus() > bonus[3]) bonus[3] = it.plus();
                } else if (f.cloak_slot && t.slot == f.cloak_slot) {
                    cloak = g_stack_ac ? cloak + it.plus() : it.plus();   // (the last one readied, not a sum)
                } else if (f.belt_slot && t.slot == f.belt_slot) {
                    belt = g_stack_ac ? belt + it.plus() : it.plus();
                } else {
                    bonus[2] += it.plus();
                }
                r[kSaveBonus] = static_cast<uint8_t>(r[kSaveBonus] + it.r[0x33]);
            } else if (it.plus() + v > bonus[4]) {
                bonus[4] = it.plus() + v;
                if (it.plus() > 0 && t.slot == items::kSlotArmour) magic_armour = true;
            }
        }
    }
    if (magic_armour && !g_stack_ac) {
        // (rings of protection - and Darkness's / Treasures' cloaks, Treasures'
        // slot 5 - give nothing with magic armour on: only a plus is dropped,
        // a cursed one's minus stays - "cmp ...,0 / jng" in each routine)
        if (bonus[3] > 0) bonus[3] = 0;
        if (cloak > 0) cloak = 0;
        if (belt > 0) belt = 0;
    }

    // Carrying too much slows down too
    int over = weight - max_encumbrance(c);
    if (over < 0) over = 0;
    const int can = over <= 0x200 ? move : over <= 0x300 ? 9 : over <= 0x400 ? 6 : 3;
    if (can < move) move = can;
    // Secret's Boots of Speed (effect 0x4A): twice the movement (its
    // movement routine GAME.OVR 0x3A7FC, after haste and slow)
    if (f.speed_fx && c.has_affect(f.speed_fx)) move *= 2;

    if (bonus[4] < ac) bonus[4] = ac;
    ac = 0;
    for (int b : bonus) ac += b;
    ac += cloak + belt;
    r[kAc] = static_cast<uint8_t>(ac);
    r[kAcBehind] = static_cast<uint8_t>(bonus[4] + bonus[2] + bonus[3] + cloak - 2);
    r[kMove] = static_cast<uint8_t>(move);
    r[kHitBonus] = static_cast<uint8_t>(hit);
    r[kBonus] = static_cast<uint8_t>(dmg);
    const int fl = fighter_level(c);
    r[kAttackLevel] = static_cast<uint8_t>(fl > 0 && c.race() > 0 ? fl : 1);
    if (c.health() == party::Animated) {
        // Animated dead keep what Animate Dead gave them: movement 6, attack level 0
        r[kMove] = 6;
        r[kAttackLevel] = 0;
    }
}

int gold_worth(const int money[7], bool round)
{
    long copper = round ? kPerCopper[3] / 2 : 0;
    for (int m = 0; m < 5; ++m) copper += static_cast<long>(money[m]) * kPerCopper[m];
    return static_cast<int>(copper / kPerCopper[3]);
}

void trade_up(party::Character& c)
{
    for (int m = 0; m < 4; ++m) {
        const int rate = kPerCopper[m + 1] / kPerCopper[m];
        int have = c.money(m), next = c.money(m + 1);
        next += have / rate;
        have %= rate;
        if (next > 0xFFFF) next = 0xFFFF;
        c.rec[0xFB + m * 2] = static_cast<uint8_t>(have);
        c.rec[0xFC + m * 2] = static_cast<uint8_t>(have >> 8);
        c.rec[0xFB + (m + 1) * 2] = static_cast<uint8_t>(next);
        c.rec[0xFC + (m + 1) * 2] = static_cast<uint8_t>(next >> 8);
    }
}

int gold_worth(const party::Character& c, bool round)
{
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    return gold_worth(m, round);
}

void pay(int money[7], int gold)
{
    // From the smallest coins up, over-paying with each; then the change
    // back in the largest coins
    long copper = static_cast<long>(gold) * kPerCopper[3];
    for (int m = 0; m < 5 && copper > 0; ++m) {
        long n = copper / kPerCopper[m] + 1;
        if (money[m] < n) n = money[m];
        copper -= n * kPerCopper[m];
        money[m] -= static_cast<int>(n);
    }
    if (copper < 0) {
        copper = -copper;
        for (int m = 4; m >= 0 && copper > 0; --m) {
            const long n = copper / kPerCopper[m];
            copper -= n * kPerCopper[m];
            money[m] += static_cast<int>(n);
        }
    }
}

void pay(party::Character& c, int gold)
{
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    pay(m, gold);
    for (int i = 0; i < 7; ++i) put16(c.rec, 0xFB + i * 2, m[i] < 0 ? 0 : m[i]);
}

namespace {
int g_worth[5] = {1, 10, 100, 200, 1000};
int g_order[5] = {4, 3, 2, 1, 0};         // (the places, highest worth first)
int g_weightless = -1;
} // namespace

void set_coin_worths(const int* worth, int weightless)
{
    for (int m = 0; m < 5; ++m) {
        g_worth[m] = worth ? worth[m] : kPerCopper[m];
        g_order[m] = m;
    }
    for (int i = 0; i < 5; ++i)                     // (by worth, highest first)
        for (int j = i + 1; j < 5; ++j)
            if (g_worth[g_order[j]] > g_worth[g_order[i]]) {
                const int t = g_order[i];
                g_order[i] = g_order[j];
                g_order[j] = t;
            }
    g_weightless = worth ? weightless : -1;
}

int coin_unit() { return g_worth[3]; }

long copper_worth(const int money[7])
{
    long copper = 0;
    for (int m = 0; m < 5; ++m) copper += static_cast<long>(money[m] > 0 ? money[m] : 0) * g_worth[m];
    return copper;
}

long copper_worth(const party::Character& c)
{
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    return copper_worth(m);
}

void coins_of(long copper, int money[7])
{
    if (copper < 0) copper = 0;
    for (int i = 0; i < 5; ++i) {
        const int m = g_order[i];
        long n = copper / g_worth[m];
        if (n > 0xFFFF) n = 0xFFFF;
        money[m] = static_cast<int>(n);
        copper -= n * g_worth[m];
    }
}

namespace {
int coin_count(const int money[7])
{
    int n = 0;
    for (int m = 0; m < 5; ++m)
        if (m != g_weightless) n += money[m] > 0 ? money[m] : 0;
    return n;
}

// The character's coins set to `money` (0-4), the carried weight following
void set_coins(party::Character& c, const int money[7])
{
    int old[7];
    for (int i = 0; i < 7; ++i) old[i] = c.money(i);
    const int w = u16(c.rec, kWeight) - (coin_count(old) - coin_count(money));
    for (int m = 0; m < 5; ++m) put16(c.rec, 0xFB + m * 2, money[m]);
    put16(c.rec, kWeight, w < 0 ? 0 : w);
}
} // namespace

void coins_up(int money[7])
{
    // (a coin that weighs nothing stays as it is: Champions' coin 0)
    int up[7] = {0, 0, 0, 0, 0, money[5], money[6]}, rest[7];
    for (int m = 0; m < 7; ++m) rest[m] = m == g_weightless ? 0 : money[m];
    coins_of(copper_worth(rest), up);
    if (g_weightless >= 0) up[g_weightless] += money[g_weightless];
    if (coin_count(up) > coin_count(money)) return;         // (never heavier)
    for (int m = 0; m < 5; ++m) money[m] = up[m];
}

void coins_up(party::Character& c)
{
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    coins_up(m);
    set_coins(c, m);
}

bool pay_any(party::Character& c, int* other, int gold)
{
    const long cost = static_cast<long>(gold) * g_worth[3];
    const long mine = copper_worth(c), theirs = other ? copper_worth(other) : 0;
    if (mine + theirs < cost) return false;
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    if (mine >= cost) {
        coins_of(mine - cost, m);
    } else {
        coins_of(0, m);
        coins_of(theirs - (cost - mine), other);
    }
    set_coins(c, m);
    return true;
}

int max_load(const party::Character& c) { return 1500 + max_encumbrance(c); }

namespace {
void add_coins(party::Character& c, int coin, int n)
{
    put16(c.rec, 0xFB + coin * 2, c.money(coin) + n);
    put16(c.rec, kWeight, u16(c.rec, kWeight) + n);
}
} // namespace

void pool(party::Party& p, int money[7])
{
    for (int i = 0; i < p.count; ++i) {
        party::Character& c = p.m[i];
        if (c.npc()) continue;
        for (int m = 0; m < 7; ++m) {
            money[m] += c.money(m);
            add_coins(c, m, -c.money(m));
        }
    }
}

void share(party::Party& p, int money[7])
{
    int pcs = 0;
    for (int i = 0; i < p.count; ++i)
        if (!p.m[i].npc()) ++pcs;
    if (!pcs) return;
    int each[7], rest[7];
    for (int m = 0; m < 7; ++m) {
        each[m] = money[m] > 0 ? money[m] / pcs : 0;
        rest[m] = money[m] > 0 ? money[m] % pcs : 0;
    }
    for (int i = 0; i < p.count; ++i) {
        party::Character& c = p.m[i];
        if (c.npc()) continue;
        for (int m = 6; m >= 0; --m) {
            int room = max_load(c) - c.encumbrance();
            if (room < 0) room = 0;                         // (already over: takes nothing)
            if (c.encumbrance() + each[m] <= max_load(c)) {
                add_coins(c, m, each[m]);
                if (rest[m] > 0 && c.encumbrance() + 1 <= max_load(c)) {
                    add_coins(c, m, 1);
                    --rest[m];
                }
            } else {
                add_coins(c, m, room);
                rest[m] += each[m] - room;
            }
        }
    }
    for (int m = 6; m >= 0; --m) {
        for (int i = 0; i < p.count && rest[m] > 0; ++i) {
            party::Character& c = p.m[i];
            const int room = max_load(c) - c.encumbrance();
            if (room <= 0) continue;
            const int n = rest[m] > room ? room : rest[m];
            add_coins(c, m, n);
            rest[m] -= n;
        }
    }
    for (int m = 0; m < 7; ++m) money[m] = rest[m];
}

bool too_heavy(party::Character& c, const uint8_t* item, const items::Names& names, const ItemFacts& f, bool slots)
{
    recalc(c, names, f);
    if (slots && c.n_items >= party::kMaxItems) return true;
    return u16(c.rec, kWeight) + carried_weight(item) > max_encumbrance(c) + 1500;
}


void set_auto_identify(bool on) { g_auto_id = on; }
bool auto_identify() { return g_auto_id; }

bool add_item(party::Character& c, const uint8_t* item)
{
    if (c.n_items >= party::kMaxItems) return false;
    uint8_t* r = c.items[c.n_items++];
    memcpy(r, item, items::kRecordSize);
    items::fix_item(r);
    if (g_auto_id) r[0x35] &= 0xF8;     // (the hidden words - the shops' Id; the games' own clear the low 3 bits)
    return true;
}

bool fix_items(party::Character& c, bool original)
{
    bool any = false;
    for (int i = 0; i < c.n_items; ++i) {
        uint8_t probe[items::kRecordSize];
        memcpy(probe, c.items[i], sizeof probe);
        if (!items::fix_item(probe, original)) continue;
        const bool on = c.items[i][0x34] != 0;
        if (on) worn(c, i, false);
        memcpy(c.items[i], probe, sizeof probe);
        if (on) worn(c, i, true);
        any = true;
    }
    return any;
}

int price(const uint8_t* item, int factor)
{
    int v = items::Item{item}.value();
    if (v == 0) v = 1;
    switch (factor) {
    case 0x01: return v >> 4;
    case 0x02: return v >> 3;
    case 0x04: return v >> 2;
    case 0x08: return v >> 1;
    case 0x20: return v << 1;
    case 0x40: return v << 2;
    case 0x80: return v << 3;
    default: return v;
    }
}

bool keep_hammer(party::Character& c, const items::Names& names, const ItemFacts& f)
{
    if (!f.hammer_type) return false;
    int at = -1;
    for (int i = 0; i < c.n_items; ++i)
        if (c.items[i][0x2E] == f.hammer_type && c.items[i][0x31] == f.hammer_word2) at = i;
    const bool wanted = f.hammer_fx && find_effect(c, f.hammer_fx) >= 0;
    if (!wanted) {
        if (at >= 0) remove_item(c, at);
        return false;
    }
    if (at >= 0 || c.n_items >= party::kMaxItems) return false;
    // The weapon in hand goes back in the pack
    for (int i = 0; i < c.n_items; ++i)
        if (c.items[i][0x34] && names.type(c.items[i][0x2E]).slot == items::kSlotWeapon && !c.items[i][0x36]) {
            c.items[i][0x34] = 0;
            worn(c, i, false);
        }
    uint8_t* it = c.items[c.n_items++];
    memset(it, 0, items::kRecordSize);
    it[0x2E] = f.hammer_type;
    it[0x30] = f.hammer_word;
    it[0x31] = f.hammer_word2;
    it[0x32] = 1;                           // +1
    it[0x34] = 1;                           // readied
    it[0x3D] = f.hammer_fx;
    it[0x3E] = f.hammer_code ? f.hammer_code : 0xA0;     // (Curse 0xA0, Pool 0x89)
    return true;
}

namespace {
uint8_t g_berserk_fx = 0;

// The berserk effect's handler outside a fight (the listing's spl_berzerk):
// given - computer-run (record 0x198) and control 0xB3 (an NPC's, other than
// 0xB3: 0xB2); taken away - control 0xB3 back to 0, the party's side
void berserk(party::Character& c, int type, bool on)
{
    if (!g_berserk_fx || type != g_berserk_fx) return;
    uint8_t* r = c.rec;
    if (on) {
        r[0x198] = 1;
        r[0xF7] = r[0xF7] <= 0x7F || r[0xF7] == 0xB3 ? 0xB3 : 0xB2;
    } else {
        if (r[0xF7] == 0xB3) r[0xF7] = 0;
        r[0x197] = 0;
    }
}
} // namespace

void set_berserk_fx(uint8_t type) { g_berserk_fx = type; }

namespace {
uint8_t g_item_data = 0xFF, g_item_strength = 0;
}

void set_worn_facts(uint8_t effect_data, uint8_t strength_fx)
{
    g_item_data = effect_data;
    g_item_strength = strength_fx;
}

namespace {
int encode_strength(int str, int str00) { return str == 18 ? str00 + 1 : str + 100; }
bool strength_fx(const ItemFacts& f, uint8_t id) { return id && (id == f.giant_fx || id == f.enlarge_fx); }
} // namespace

void pool_stats_in(party::Character& c, const ItemFacts& f)
{
    uint8_t* r = c.rec;
    const int cur = r[0x11], cur00 = r[0x1C];      // (party::from_pool: own = in use = the record's)
    int holder = -1;
    for (int j = 0; j < c.n_affects; ++j) {
        uint8_t* a = c.affects[j];
        if (!strength_fx(f, a[0])) continue;
        if (a[3] < 0x80 && holder < 0) holder = j;
        else a[3] &= 0x7F;
    }
    if (holder >= 0) {
        int str, str00;
        decode_strength(c.affects[holder][3], &str, &str00);
        r[0x10] = static_cast<uint8_t>(str);
        r[0x1D] = static_cast<uint8_t>(str00);
        c.affects[holder][3] = static_cast<uint8_t>(encode_strength(cur, cur00));
    }
    if (f.friends_fx)
        for (int j = 0; j < c.n_affects; ++j) {
            uint8_t* a = c.affects[j];
            if (a[0] != f.friends_fx) continue;
            const int old = a[3], now = r[0x1B];
            r[0x1A] = static_cast<uint8_t>(old);
            a[3] = static_cast<uint8_t>(now > old ? now - old : 0);
            break;
        }
}

void pool_stats_out(const party::Character& c, const ItemFacts& f, uint8_t* pool, uint8_t* fx)
{
    const uint8_t* r = c.rec;
    memcpy(fx, c.affects, static_cast<size_t>(c.n_affects) * party::kAffectSize);
    pool[0x10] = r[0x11];                           // Strength and 18/xx in use
    pool[0x16] = r[0x1C];
    pool[0x15] = r[0x1B];                           // Charisma in use
    const int own = r[0x10], own00 = r[0x1D], now = r[0x11], now00 = r[0x1C];
    const bool more = now > own || (now == 18 && own == 18 && now00 > own00);
    bool held = false;
    for (int j = 0; j < c.n_affects; ++j) {
        uint8_t* a = fx + j * party::kAffectSize;
        if (strength_fx(f, a[0])) {
            int str, str00;
            decode_strength(a[3], &str, &str00);
            if (more && !held && str == now && str00 == now00) {
                held = true;                        // the one in force: what it replaced
                a[3] = static_cast<uint8_t>(encode_strength(own, own00));
            } else {
                a[3] = static_cast<uint8_t>((a[3] & 0x7F) | 0x80);
            }
        } else if (f.friends_fx && a[0] == f.friends_fx) {
            a[3] = r[0x1A];                         // the Charisma it replaced
        }
    }
}

bool worn(party::Character& c, int i, bool on, WornSays* says)
{
    if (says) *says = WornSays::Nothing;
    if (i < 0 || i >= c.n_items) return true;
    uint8_t* it = c.items[i];
    const items::Passive kind = items::passive(it);
    const int v = it[0x3D];
    if (kind == items::Passive::Effect && v) {
        int k = -1;
        for (int j = 0; j < c.n_affects; ++j)
            if (c.affects[j][0] == v) k = j;
        if (on && k < 0 && c.n_affects < party::kMaxAffects) {
            uint8_t* a = c.affects[c.n_affects++];
            memset(a, 0, party::kAffectSize);
            a[0] = static_cast<uint8_t>(v);
            a[3] = g_item_data;             // (Curse 0xFF: Dispel Magic leaves it; the handler on)
            a[4] = 1;
            berserk(c, v, true);
        } else if (!on && k >= 0) {
            for (int j = k; j + 1 < c.n_affects; ++j) memcpy(c.affects[j], c.affects[j + 1], party::kAffectSize);
            --c.n_affects;
            memset(c.affects[c.n_affects], 0, party::kAffectSize);
            berserk(c, v, false);
        }
        return true;
    }
    if (kind == items::Passive::Alignment && on && (v & 0x0F) != c.alignment()) {
        it[0x34] = 0;
        const int hp = c.hp() - (v >> 4);
        c.rec[0x1A4] = static_cast<uint8_t>(hp > 0 ? hp : 0);
        if (hp <= 0) {
            c.rec[0x195] = hp <= -10 ? party::Dead : hp < 0 ? party::Dying : party::Unconscious;
            c.rec[0x196] = 0;
        }
        return false;
    }
    if (kind == items::Passive::OgrePower && g_item_strength) {
        // Pool's handler 0x83 (poolrad_combat_facts.md 2.2): readied, the
        // strength effect for good with 18/00 (the effect's data: the
        // Strength it gives - SPEC 12), "is stronger" when that's more than
        // the Strength in use; put away, one strength effect giving 18/00 goes
        constexpr uint8_t k1800 = 101;
        if (on) {
            const bool more = c.rec[0x11] < 18 || (c.rec[0x11] == 18 && c.rec[0x1C] < 100);
            if (c.n_affects < party::kMaxAffects) {
                uint8_t* a = c.affects[c.n_affects++];
                memset(a, 0, party::kAffectSize);
                a[0] = g_item_strength;
                a[3] = k1800;
                a[4] = 1;
            }
            if (more && says) *says = WornSays::Stronger;
        } else {
            int k = -1;
            for (int j = 0; j < c.n_affects; ++j)
                if (c.affects[j][0] == g_item_strength && (c.affects[j][3] & 0x7F) == k1800) {
                    k = j;
                    if (!c.affects[j][1] && !c.affects[j][2]) break;     // (the one for good first)
                }
            if (k >= 0) {
                for (int j = k; j + 1 < c.n_affects; ++j) memcpy(c.affects[j], c.affects[j + 1], party::kAffectSize);
                --c.n_affects;
                memset(c.affects[c.n_affects], 0, party::kAffectSize);
            }
        }
        return true;
    }
    if (kind == items::Passive::NeedGiant && on && c.rec[0x11] < 19) {
        // Pool's handler 0x87: the Strength in use under 19 - put away again
        it[0x34] = 0;
        if (says) *says = WornSays::NeedGiant;
        return false;
    }
    return true;
}

void remove_item(party::Character& c, int i)
{
    if (i < 0 || i >= c.n_items) return;
    for (int k = i; k + 1 < c.n_items; ++k) memcpy(c.items[k], c.items[k + 1], items::kRecordSize);
    --c.n_items;
    memset(c.items[c.n_items], 0, items::kRecordSize);
}

bool halve(party::Character& c, int i)
{
    if (i < 0 || i >= c.n_items || c.n_items >= party::kMaxItems) return false;
    uint8_t* r = c.items[i];
    if (bundle::is(r)) {
        // A bundle (GAME.OVR 0x29089): its first count / 2 scrolls the new
        // item, after it in the list; one scroll can't be halved
        const int half = bundle::count(r) / 2;
        uint8_t n[items::kRecordSize];
        if (half <= 0 || !bundle::split(r, half, n)) return false;
        memmove(c.items[i + 2], c.items[i + 1], static_cast<size_t>(c.n_items - i - 1) * items::kRecordSize);
        memcpy(c.items[i + 1], n, items::kRecordSize);
        ++c.n_items;
        return true;
    }
    // The new pile (count / 2, not readied) goes right after the item, the
    // item keeps the rest - every game: the DAX games' GAME.OVR Halve links
    // it in after the item (Curse 0x29298, PoolRad 0x2288D, Secret 0x292D4,
    // Darkness 0x2544B, Champions 0x29005, Knights 0x2583C, Gateway 0x2F9BD,
    // Treasures 0x2D8F1); the Dark Queen's the same (DOSBox, 2026-11-28)
    const int half = r[0x39] / 2;
    if (half <= 0) return false;
    memmove(c.items[i + 2], c.items[i + 1], static_cast<size_t>(c.n_items - i - 1) * items::kRecordSize);
    uint8_t* n = c.items[i + 1];
    memcpy(n, r, items::kRecordSize);
    ++c.n_items;
    r[0x39] = static_cast<uint8_t>(r[0x39] - half);
    n[0x39] = static_cast<uint8_t>(half);
    n[0x34] = 0;                       // the new pile isn't readied
    return true;
}

namespace {

// Items that go together in one pile: the same in every way, counted
bool same_pile(const uint8_t* a, const uint8_t* b)
{
    if (a[0x39] == 0 || b[0x39] == 0 || bundle::is(a) || bundle::is(b)) return false;
    static const int kSame[] = {0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x36, 0x37, 0x3C, 0x3D, 0x3E};
    for (int o : kSame)
        if (a[o] != b[o]) return false;
    return a[0x3C] < 2;               // (the games' rule)
}

} // namespace

// Secret's Join (GAME.OVR 0x2971B): the item picked must be counted; the
// others the same in words, type, plus, saves and cursed with 0x3C under 2
// (its compare of the effects and 0x3C takes the other item's own - always
// the same - and the weight isn't looked at); one with no count joins too
// (nothing added, the item gone - with rules::fixes() it's left be)
static bool secret_pile(const uint8_t* a, const uint8_t* b)
{
    if (a[0x39] == 0 || (b[0x39] == 0 && fix(kFixSOwn)) || bundle::is(a) || bundle::is(b)) return false;
    static const int kSame[] = {0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x36};
    for (int o : kSame)
        if (a[o] != b[o]) return false;
    return b[0x3C] < 2;
}

int join(party::Character& c, int i, bool secret)
{
    if (i < 0 || i >= c.n_items) return 0;
    int joined = 0;
    for (int k = 0; k < c.n_items;) {
        if (k == i || !(secret ? secret_pile(c.items[i], c.items[k]) : same_pile(c.items[i], c.items[k]))) {
            ++k;
            continue;
        }
        const int room = 255 - c.items[i][0x39];
        if (room <= 0) break;
        const int move = c.items[k][0x39] < room ? c.items[k][0x39] : room;
        c.items[i][0x39] = static_cast<uint8_t>(c.items[i][0x39] + move);
        c.items[k][0x39] = static_cast<uint8_t>(c.items[k][0x39] - move);
        ++joined;
        if (c.items[k][0x39] == 0) {
            remove_item(c, k);
            if (k < i) --i;
        } else {
            ++k;
        }
    }
    return joined;
}

BundleJoin join_scrolls(party::Character& c, int i, bool (*is_scroll)(const uint8_t*, const void*), const void* ctx)
{
    if (i < 0 || i >= c.n_items || !bundle::can_make()) return BundleJoin::None;
    auto plain = [&](const uint8_t* x) { return is_scroll(x, ctx) && !bundle::stored(x); };
    if (!bundle::is(c.items[i]) && !plain(c.items[i])) return BundleJoin::None;
    if (c.items[i][0x39] >= bundle::kMax) return BundleJoin::Limit;
    int cand = 0;
    for (int k = 0; k < c.n_items; ++k)
        if ((bundle::is(c.items[k]) && c.items[k][0x39] < bundle::kMax) || plain(c.items[k])) ++cand;
    if (cand < 2 || (!bundle::is(c.items[i]) && !bundle::make(c.items[i]))) return BundleJoin::None;
    auto value = [](const uint8_t* x) { return x[0x3A] | x[0x3B] << 8; };
    for (int k = 0; k < c.n_items;) {
        uint8_t* sel = c.items[i];
        if (sel[0x39] >= bundle::kMax) break;
        uint8_t* x = c.items[k];
        if (k == i) {
            ++k;
            continue;
        }
        if (bundle::is(x) && x[0x39] < bundle::kMax && sel[0x39] + x[0x39] <= bundle::kMax) {
            for (int j = 0; j < bundle::count(x); ++j) bundle::add(sel, bundle::scroll(x, j));
        } else if (!plain(x) || !bundle::add(sel, x)) {
            ++k;
            continue;
        }
        const int v = (value(sel) + value(x)) & 0xFFFF;
        sel[0x3A] = static_cast<uint8_t>(v);
        sel[0x3B] = static_cast<uint8_t>(v >> 8);
        if (bundle::kind() == bundle::Kind::Secret) {
            sel[0x30] = sel[0x39];
            sel[0x37] = sel[0x39];
            sel[0x38] = 0;
        }
        remove_item(c, k);
        if (k < i) --i;
    }
    return BundleJoin::Joined;
}

bool pile_onto(party::Character& c, const uint8_t* item, bool secret)
{
    // (Auto-Identify: the item as it will be once taken - identified - so it joins a known pile of the same, and
    // the pile it joins is known then)
    uint8_t known[items::kRecordSize];
    if (g_auto_id) {
        memcpy(known, item, sizeof known);
        known[0x35] &= 0xF8;
        item = known;
    }
    for (int k = 0; k < c.n_items; ++k) {
        uint8_t* p = c.items[k];
        uint8_t was = p[0x35];
        if (g_auto_id) p[0x35] &= 0xF8;
        if (!(secret ? secret_pile(p, item) && secret_pile(item, p) : same_pile(p, item)) || p[0x39] + item[0x39] > 255) {
            p[0x35] = was;
            continue;
        }
        p[0x39] = static_cast<uint8_t>(p[0x39] + item[0x39]);
        return true;
    }
    return false;
}

int sell_value(const uint8_t* item, const ItemFacts& f)
{
    const items::Item it{item};
    int v = it.value() > 0 ? it.value() / 2 : 0;
    if (bundle::is(item)) return v;     // (a bundle: its value, the scrolls' sum - GAME.OVR 0x29D6E)
    if (it.count() > 1 && f.sell_secret) {
        // Secret (GAME.OVR 0x29D61), Darkness (0x25A98), Treasures: arrows
        // and quarrels the count / 20, the other piles the count; Secret's
        // type 0x49 one's price; 16-bit products
        if (f.sell_keep && it.type() == f.sell_keep) return v;
        if (it.type() == f.arrow || it.type() == f.quarrel) v = ((it.count() * v) & 0xFFFF) / 20;
        else v = (it.count() * v) & 0xFFFF;
    } else if (!f.sell_secret && fix(kFixSellStack) && (it.count() > 1 || it.type() == f.arrow || it.type() == f.quarrel)) {
        // (the Selling a Stack fix - Tom, 2026-12-14; poolrad-decomp's ovl19:1D1A: the test meant arrows and
        // quarrels, whose value is a bundle of 20's): those count / 20 at any count - a halved pile's single
        // arrows no longer sell for the bundle -, any other pile its count times; kept within a word
        const int n = it.count() > 0 ? it.count() : 1;
        const long s = it.type() == f.arrow || it.type() == f.quarrel ? static_cast<long>(n) * v / 20
                                                                       : static_cast<long>(n) * v;
        v = s > 0xFFFF ? 0xFFFF : static_cast<int>(s);
    } else if (it.count() > 1) {
        // Curse's family: every pile the count / 20 (its arrows' test, type
        // 0x49 AND 0x1C, never holds; the value is a bundle of 20's - the
        // shops sell a pile for its value); a 16-bit product
        v = ((it.count() * v) & 0xFFFF) / 20;
    }
    return v;
}

int remove_affects(party::Character& c, uint8_t type)
{
    if (!type) return 0;
    int n = 0;
    for (int i = 0; i < c.n_affects;) {
        if (c.affects[i][0] != type) {
            ++i;
            continue;
        }
        for (int k = i; k + 1 < c.n_affects; ++k) memcpy(c.affects[k], c.affects[k + 1], party::kAffectSize);
        --c.n_affects;
        memset(c.affects[c.n_affects], 0, party::kAffectSize);
        ++n;
    }
    if (n) berserk(c, type, false);         // (its handler on taking it away)
    return n;
}

namespace {


bool any_disease(const party::Character& c, const CureFacts& f)
{
    for (uint8_t t : f.disease)
        if (t && c.has_affect(t)) return true;
    return false;
}

bool cursed_item(const party::Character& c)
{
    for (int i = 0; i < c.n_items; ++i)
        if (c.items[i][0x36]) return true;
    return false;
}

} // namespace

namespace {
uint8_t g_no_heal = 0;
}

void set_no_heal(uint8_t type) { g_no_heal = type; }

bool heal(party::Character& c, int amount)
{
    if (g_no_heal && c.has_affect(g_no_heal)) return false;
    const int h = c.health();
    if (!(h == party::Okay || h == party::Animated || h == party::Unconscious || h == party::Dying)) return false;
    int hp = c.hp() + (amount > 0 ? amount : 0);
    if (hp > c.hp_max()) hp = c.hp_max();
    c.rec[kHp] = static_cast<uint8_t>(hp);
    if (!c.in_combat()) {
        if (c.rec[kHealth] == party::Dying) c.rec[kHealth] = party::Unconscious;
        if (c.rec[kHealth] == party::Unconscious && c.hp() > 0) {
            c.rec[kHealth] = party::Okay;
            c.rec[kInCombat] = 1;
        }
    }
    return true;
}

bool needs_cure(const party::Character& c, Cure cure, const CureFacts& f)
{
    switch (cure) {
    case kCureBlindness: return c.has_affect(f.blinded);
    case kCureDisease: return any_disease(c, f);
    case kNeutralizePoison: return c.has_affect(f.poisoned);
    case kRaiseDead: return c.health() == party::Dead || c.health() == party::Animated;
    case kRemoveCurse: return cursed_item(c) || c.has_affect(f.curse);
    case kStoneToFlesh: return c.health() == party::Stoned;
    default: return true;
    }
}

namespace {
// A repeating effect's clock (it fires each time its time runs out and
// starts again at `period`): how often it fires in `minutes`. Its time is
// left `minutes` longer than what remains, as magic::tick_affects takes
// them afterwards.
int repeat_clock(uint8_t* a, int minutes, int period)
{
    int m = a[1] | a[2] << 8, t = minutes, n = 0;
    if (m == 0 || minutes <= 0) return 0;
    while (t >= m) {
        t -= m;
        ++n;
        m = period;
    }
    m = m - t + minutes;
    a[1] = static_cast<uint8_t>(m);
    a[2] = static_cast<uint8_t>(m >> 8);
    return n;
}
} // namespace

RotStep rot_clock(party::Character& c, int minutes, uint8_t rot, uint8_t clock, int shift)
{
    RotStep out;
    if (minutes <= 0 || !rot) return out;
    const int ck = clock ? find_effect(c, clock) : -1;
    // (the Dark Queen's clock 0xD7 renewing: a hit point each time - 0x52D77,
    // its heal with flag 1)
    const int renew = ck >= 0 ? repeat_clock(c.affects[ck], minutes, 14400) : 0;
    if (shift == 5 && renew > 0) {
        const uint8_t keep = g_no_heal;
        g_no_heal = 0;
        heal(c, renew);
        g_no_heal = keep;
    }
    const int k = find_effect(c, rot);
    if (k < 0) return out;
    for (int n = repeat_clock(c.affects[k], minutes, 43200); n > 0; --n) {
        ++out.rots;
        int cha = c.rec[0x1A];
        cha = cha > 2 ? cha - 2 : 0;
        if (cha < 3) cha = 3;
        c.rec[0x1A] = c.rec[0x1B] = static_cast<uint8_t>(cha);
        uint8_t& data = c.affects[k][3];
        // (the Dark Queen's: months in the top three bits - 0x5163A)
        if ((data >> shift) > 1) {
            data = static_cast<uint8_t>(data - (1 << shift));
            continue;
        }
        out.dies = true;
        remove_affects(c, rot);
        if (c.rec[0x195] != party::Dead && c.rec[0x195] != party::Stoned && c.rec[0x195] != party::Gone) {
            c.rec[0x195] = party::Gone;
            c.rec[0x196] = 0;
            c.rec[0x1A4] = 0;
        }
        break;
    }
    return out;
}

ManualStep manual_clock(party::Character& c, int minutes, uint8_t reading, uint8_t training, const ItemFacts& f)
{
    ManualStep out;
    if (minutes <= 0 || !reading || !training) return out;
    // (expiry: the effect's minutes left all used up now; magic::tick_affects
    // takes `minutes` off after this - the new times allow for that)
    auto runs_out = [&](uint8_t* a, int* over) {
        const int left = a[1] | a[2] << 8;
        if (left <= 0 || minutes < left) return false;
        *over = minutes - left;
        return true;
    };
    int k = find_effect(c, reading), over = 0;
    if (k >= 0 && runs_out(c.affects[k], &over)) {
        // "starts to train": training for 30 days, from when the reading ended
        uint8_t* a = c.affects[k];
        int t = 43200 - over;
        if (t < 1) t = 1;
        t += minutes;
        a[0] = training;
        a[1] = static_cast<uint8_t>(t);
        a[2] = static_cast<uint8_t>(t >> 8);
        a[3] = 0xFF;
        a[4] = 1;
        out.trains = true;
    }
    k = find_effect(c, training);
    if (k >= 0 && runs_out(c.affects[k], &over)) {
        out.hardier = true;
        remove_affects(c, training);
        uint8_t* r = c.rec;
        const int con = r[0x18] + 1;                        // (its own Constitution)
        r[0x18] = static_cast<uint8_t>(con);
        r[0x19] = static_cast<uint8_t>(r[0x19] + 1);
        if (con >= 20) {
            if (f.con_regen_fx && find_effect(c, f.con_regen_fx) < 0 && c.n_affects < party::kMaxAffects) {
                uint8_t* a = c.affects[c.n_affects++];
                memset(a, 0, party::kAffectSize);
                a[0] = f.con_regen_fx;
                a[1] = 60;
                a[3] = 0xFF;
                a[4] = 1;
            }
        } else if (con >= 15) {
            const uint8_t extra = static_cast<uint8_t>(r[kHpMax] - r[0x12C]);
            uint8_t per = 0;
            for (int cls = 0; cls < 8; ++cls) {
                const int lv = r[0x109 + cls];
                if (lv <= 0 || lv >= 0x80) continue;
                if (cls == 2) per = static_cast<uint8_t>(per + lv * (con - 15));
                else if (con > 15) per = static_cast<uint8_t>(per + lv * 2);
                else per = static_cast<uint8_t>(per + lv);
            }
            if (!per) per = 1;
            const uint8_t add = static_cast<uint8_t>(extra / per);
            const int fighter = r[0x109 + 2];
            if (con < 17 || (fighter > 0 && fighter < 0x80)) {
                r[kHpMax] = static_cast<uint8_t>(r[kHpMax] + add);
                r[kHp] = static_cast<uint8_t>(r[kHp] + add);
            }
        }
    }
    return out;
}

int con_regen(party::Character& c, int minutes, const ItemFacts& f)
{
    if (!f.con_regen_fx) return 0;
    const int k = find_effect(c, f.con_regen_fx);
    if (k < 0) return 0;
    int healed = 0;
    for (int n = repeat_clock(c.affects[k], minutes, 60); n > 0; --n)
        if (c.hp() < c.hp_max() && heal(c, 1)) ++healed;
    return healed;
}

bool death_clock(party::Character& c, int minutes, uint8_t type)
{
    if (minutes <= 0 || !type) return false;
    const int k = find_effect(c, type);
    if (k < 0) return false;
    const int left = c.affects[k][1] | c.affects[k][2] << 8;
    if (left <= 0 || minutes < left) return false;
    remove_affects(c, type);
    if (c.rec[0x195] == party::Dead || c.rec[0x195] == party::Stoned || c.rec[0x195] == party::Gone) return false;
    c.rec[0x1A4] = 0;
    c.rec[0x195] = party::Dead;
    c.rec[0x196] = 0;
    return true;
}

bool poison_clock(party::Character& c, int minutes, const CureFacts& f)
{
    if (minutes <= 0 || !f.slow_poison) return false;
    const int sp = find_effect(c, f.slow_poison);
    if (sp < 0) return false;
    const int left = c.affects[sp][1] | c.affects[sp][2] << 8;
    const bool over = left > 0 && minutes >= left;
    const int pd = f.poison_damage ? find_effect(c, f.poison_damage) : -1;
    const int span = over ? left - 1 : minutes;
    if (pd >= 0 && f.poison_renew && f.poison_renew != f.poison_damage && !fix(kFixPoison)) {
        // (Secret / Darkness / Treasures: one point, then the other effect for 10)
        uint8_t* a = c.affects[pd];
        const int m = a[1] | a[2] << 8;
        if (m > 0 && span >= m) {
            if (c.rec[0x1A4] > 1) --c.rec[0x1A4];
            a[0] = f.poison_renew;
            const int t = 10 - (minutes - m) + minutes;      // (magic::tick_affects takes `minutes`)
            const int v = t > minutes ? t : minutes;
            a[1] = static_cast<uint8_t>(v);
            a[2] = static_cast<uint8_t>(v >> 8);
        }
    } else if (pd >= 0) {
        // (when Slow Poison runs out, only the minutes before it count)
        for (int n = repeat_clock(c.affects[pd], span, 10); n > 0; --n)
            if (c.rec[0x1A4] > 1) --c.rec[0x1A4];
    }
    if (!over || find_effect(c, f.poisoned) < 0) return false;
    remove_affects(c, f.slow_poison);
    remove_affects(c, f.poison_damage);
    c.rec[0x1A4] = 0;
    c.rec[0x195] = party::Dead;
    c.rec[0x196] = 0;
    return true;
}

DiseaseStep disease_clock(party::Character& c, int minutes, const CureFacts& f)
{
    DiseaseStep out;
    if (minutes <= 0 || !f.ill || !f.weak || !f.sick) return out;
    auto helpless = [&]() {
        if (!f.helpless || find_effect(c, f.helpless) >= 0 || c.n_affects >= party::kMaxAffects) return;
        uint8_t* a = c.affects[c.n_affects++];
        memset(a, 0, party::kAffectSize);
        a[0] = f.helpless;
        a[3] = 0xFF;                            // (for good)
        out.helpless = true;
    };
    auto weaken = [&]() {
        if (c.rec[0x11] > 3) {
            --c.rec[0x11];                      // (the Strength in use: a recalculation gives it back, as the original)
            ++out.weakened;
        } else {
            helpless();
        }
    };
    auto sicken = [&]() {
        if (c.rec[0x1A4] > 1) {
            --c.rec[0x1A4];
            ++out.hurt;
        } else {
            helpless();
        }
    };
    // The disease running out: the course begins (its minutes after that on the new clocks)
    const int k = find_effect(c, f.ill);
    if (k >= 0) {
        const int left = c.affects[k][1] | c.affects[k][2] << 8;
        if (left > 0 && minutes >= left) {
            const uint8_t data = c.affects[k][3];
            remove_affects(c, f.ill);
            const int rest = minutes - left;
            const uint8_t types[2] = {f.weak, f.sick};
            const int period[2] = {60, 10};
            for (int t = 0; t < 2; ++t) {
                if (c.n_affects >= party::kMaxAffects) break;
                uint8_t* a = c.affects[c.n_affects++];
                memset(a, 0, party::kAffectSize);
                a[0] = types[t];
                a[1] = static_cast<uint8_t>(period[t]);
                a[2] = static_cast<uint8_t>(period[t] >> 8);
                a[3] = data;
                a[4] = 1;
                if (t == 0) weaken();
                else sicken();
                // its own minutes from here on; then the tick's `minutes` taken back
                for (int n = repeat_clock(a, rest, period[t]); n > 0; --n) t == 0 ? weaken() : sicken();
                const int m = (a[1] | a[2] << 8) + left;
                a[1] = static_cast<uint8_t>(m);
                a[2] = static_cast<uint8_t>(m >> 8);
            }
            return out;
        }
    }
    // The course: weakness every 60 minutes, sickness every 10
    const int w = find_effect(c, f.weak);
    if (w >= 0)
        for (int n = repeat_clock(c.affects[w], minutes, 60); n > 0; --n) weaken();
    const int s = find_effect(c, f.sick);
    if (s >= 0)
        for (int n = repeat_clock(c.affects[s], minutes, 10); n > 0; --n) sicken();
    return out;
}

void apply_cure(party::Character& c, Cure cure, const CureFacts& f, create::Dice& d)
{
    switch (cure) {
    case kCureBlindness: remove_affects(c, f.blinded); break;
    case kCureDisease:
        for (uint8_t t : f.disease) remove_affects(c, t);
        break;
    case kCureLight: heal(c, d.roll(8, 1)); break;
    case kCureSerious: heal(c, d.roll(8, 2) + 1); break;
    case kCureCritical: heal(c, d.roll(8, 3) + 3); break;
    case kHealCure:
        heal(c, c.hp_max() - c.hp() - d.roll(4, 1));
        remove_affects(c, f.blinded);
        for (uint8_t t : f.disease) remove_affects(c, t);
        remove_affects(c, f.feeblemind);
        break;
    case kNeutralizePoison:
        remove_affects(c, f.poisoned);
        remove_affects(c, f.slow_poison);
        remove_affects(c, f.poison_damage);
        break;
    case kRaiseDead:
        if (!needs_cure(c, cure, f)) break;
        remove_affects(c, f.animate_dead);
        remove_affects(c, f.poisoned);
        c.rec[kHp] = 1;
        c.rec[kHealth] = party::Okay;
        c.rec[kInCombat] = 1;
        // The original's price: a point of Constitution and a cut of the
        // maximum hit points. Raising the Dead (Tom, 2026-11-17 / 11-27): none -
        // for the game's sake, though PHB p.12 takes a point
        if (f.temple_raise && !adnd(kAdndRaise)) {
            uint8_t* r = c.rec;
            if (f.temple_raise == 2 && r[0x18] > 0) --r[0x18];       // (PoolRad's one Constitution)
            if (r[0x19] > 0) --r[0x19];
            const int con = r[0x19];
            int loss = r[kHpMax] > r[0x12C] ? (r[kHpMax] - r[0x12C]) & 0xFF : 0;
            if (con < 14) break;
            int w = 0;
            for (int k = 0; k < 8; ++k) {
                const int lv = static_cast<int8_t>(r[0x109 + k]);
                if (lv <= 0) continue;
                if (k == 2) w += lv * (con - 14);
                else if (con > 15) w += lv * 2;
                else w += lv;
                w &= 0xFF;
            }
            if (w > 0) loss = (loss / w) & 0xFF;
            bool cut = con < 17 || static_cast<int8_t>(r[0x10B]) > 0;
            if (!cut) {
                if (f.temple_raise == 1) cut = static_cast<int8_t>(r[0x10B]) > static_cast<int8_t>(r[0xE6]);
                else if (f.temple_raise == 3) cut = r[0x74] == 7 && static_cast<int8_t>(r[0x113]) > 0;
            }
            if (cut) r[kHpMax] = static_cast<uint8_t>(r[kHpMax] - loss);
        }
        break;
    case kRemoveCurse:
        if (remove_affects(c, f.curse)) break;
        for (int i = 0; i < c.n_items; ++i)
            if (c.items[i][0x36]) {
                if (c.items[i][0x34]) worn(c, i, false);    // its effect comes off too
                c.items[i][0x34] = 0;          // it comes off (still cursed)
                break;
            }
        break;
    case kStoneToFlesh:
        if (c.health() != party::Stoned) break;
        c.rec[kHealth] = party::Okay;
        c.rec[kInCombat] = 1;
        c.rec[kHp] = 1;
        break;
    default: break;
    }
    (void)kHpMax;
}

int gem_value(int r, int div)
{
    if (div < 1) div = 1;
    return (r <= 25 ? 10 : r <= 50 ? 50 : r <= 70 ? 100 : r <= 90 ? 500 : r <= 99 ? 1000 : r == 100 ? 5000 : 0) / div;
}

int jewel_value(int r, create::Dice& d, int div, int span41)
{
    if (div < 1) div = 1;
    if (r < 1 || r > 100) return 0;
    if (r <= 10) return d.random(900 / div) + 100 / div;
    if (r <= 20) return d.random(1000 / div) + 200 / div;
    if (r <= 40) return d.random(1500 / div) + 300 / div;
    if (r <= 50) return d.random(span41 > 0 ? span41 : 2500 / div) + 500 / div;
    if (r <= 70) return d.random(5000 / div) + 1000 / div;
    if (r <= 90) return d.random(6000 / div) + 2000 / div;
    return d.random(10000 / div) + 2000 / div;
}

namespace {
FixSet g_fixes_off;             // (bit k: Fix k switched off)
uint16_t g_adnd = kAdndAll;
uint8_t g_enh = kEnhAll;

constexpr uint16_t G(games::Game g) { return static_cast<uint16_t>(1u << static_cast<int>(g)); }
constexpr uint16_t kPool = G(games::Game::PoolOfRadiance), kCurse = G(games::Game::CurseOfTheAzureBonds),
                   kSecret = G(games::Game::SecretOfTheSilverBlades), kDark = G(games::Game::PoolsOfDarkness),
                   kChamp = G(games::Game::ChampionsOfKrynn), kKnights = G(games::Game::DeathKnightsOfKrynn),
                   kQueen = G(games::Game::DarkQueenOfKrynn), kGate = G(games::Game::GatewayToTheSavageFrontier),
                   kTreas = G(games::Game::TreasuresOfTheSavageFrontier);
constexpr uint16_t kAll = kPool | kCurse | kSecret | kDark | kChamp | kKnights | kQueen | kGate | kTreas;

// (in Fix's order - fix_info checks it)
const FixInfo kFixes[kFixCount] = {
    {kFixSaves, "Saving Throws", kAll,
     "A saving throw whose total falls below 0 is failed (the originals wrap it round to a save made - a 2 "
     "rolled while blinded saved), and no save gets worse for a level gained (the originals' tables have such "
     "rows: a paladin's 8th level, Darkness's and Treasures' 19th-level thief)."},
    {kFixThief, "Thief Skills", kAll,
     "A thief skill that a low Dexterity takes below 0% stays at 0%. The originals wrap it round: Dexterity 9 "
     "at 1st level gave Move Silently 251%, never failing."},
    {kFixHeld, "Held Mid-Step", kAll,
     "A fighter put to sleep, held or stunned by the free attack of the foe it steps away from stays where it "
     "is, its turn over. The originals still take that step."},
    {kFixBolt, "Bounced Bolt Length", kAll,
     "A lightning bolt (and the breath and item bolts) goes exactly its length from the square aimed at, "
     "bounces included. The originals' count after a bounce made it shorter, longer, or bounce for ever."},
    {kFixHpLevel, "Hit Points a Level", kSecret | kDark | kTreas | kChamp | kKnights | kQueen,
     "Every level gained gives at least 1 hit point, and a low Constitution's minus is counted as a minus. "
     "The originals could give none, or read the minus as a large gain for a multi-class character."},
    {kFixHarm, "Harm", kSecret | kDark | kTreas | kKnights | kQueen,
     "Harm takes its victim down to 1d4 hit points and no lower. The originals' sum wraps round when the "
     "victim has fewer, killing it outright."},
    {kFixPRace, "Race Checks", kPool,
     "PoolRad's scripts see each character's race: Podol Plaza's patrols stop parties with humans more often, "
     "and elves and half-elves find the Temple of Bane's trap doors. The original never gives its scripts "
     "the race, so neither ever happens."},
    {kFixPSpell, "Who Has It Memorized", kPool,
     "PoolRad's scripts that look for a character with a spell memorized (Knock at Kovel's mansion) find "
     "one. The original's search never runs and always takes the first character."},
    {kFixPTrain56, "Training New Spells", kPool,
     "PoolRad's training offers no 7th-level cleric spell. The original reads a stray byte as the slots for "
     "spell 56."},
    {kFixPShare, "NPCs' Coin Share", kPool,
     "A hired NPC in PoolRad takes its whole share of a treasure's coins. The original cuts each share to "
     "255."},
    {kFixPLoad, "Loaded Game's Area", kPool,
     "Loading a PoolRad save keeps what had happened in that part of the map. The original forgets it when "
     "the save was made in another block than the one in play."},
    {kFixPCharm, "Charm After a Fight", kPool,
     "In PoolRad a charm ends with the fight, and an NPC brought in from a monster record has no lost levels "
     "(the original counts its 255 as levels drained)."},
    {kFixPClock, "Script Clock", kPool,
     "When a PoolRad script says time passes (the nomads' escort), the clock moves. The original's never "
     "does."},
    {kFixHealDead, "Healing the Dead", kPool | kCurse,
     "A computer-run caster's Cure Light Wounds goes to its own side's hurt, not to a body lying on the "
     "field (the originals cure either side's bodies)."},
    {kFixCFormer, "Former Clerics", kCurse,
     "A human who changed class from cleric turns undead by the cleric level held. The original uses "
     "column 0 of the table - nearly never turning."},
    {kFixSBark, "Barkskin", kSecret,
     "Barkskin gives its own protection (+1 to saves not against magic) for 4 rounds plus the caster's "
     "level. The original runs Heal for it instead."},
    {kFixPoison, "Poison", kSecret | kDark | kTreas,
     "A slowed poison costs a hit point every 10 minutes until it's cured. The originals take one point and "
     "then no more."},
    {kFixDiff, "Difficulty To-Hit", kSecret | kKnights,
     "The difficulty setting changes both sides' to-hit rolls, as in the other games. These originals "
     "compare against a fixed value and never apply it."},
    {kFixSOwn, "Secret's Own List", kSecret | kDark | kTreas,
     "Secret's small mistakes: the elves' +1 with their weapons for elves only, dwarves' and gnomes' -4 "
     "against giants, the Constitution bonus to their saves, Blink and Invisibility at the attack roll, "
     "Displacement working, the Periapt of Health against disease, Strength 18/xx for paladins. Darkness and "
     "Treasures share two of them: Invisibility at the attack roll and Displacement."},
    {kFixPalCast, "Paladins' Casting", kSecret | kDark | kTreas,
     "A paladin casts at its paladin level less 8, as Curse and PoolRad do (the 1st edition books give no "
     "casting level for paladins). These originals leave the paladin out and cast its spells at a fixed level."},
    {kFixRaceAdj, "Race Adjustments", kAll & ~kQueen,
     "A new character's rolls get its race's ability adjustments (an elf Dex +1 Con -1, a dwarf Con +1 Cha -1, a "
     "halfling Str -1 Dex +1 ...), held to the race's limits. These originals test the race list's last line "
     "instead of the race picked, so they never add them."},
    {kFixClericXp, "Cleric's Experience Bonus", kSecret | kDark | kTreas,
     "A cleric gets the 10% experience bonus from Wisdom 16. The original asks for more."},
    {kFixRemCurse, "Remove Curse", kDark | kTreas | kKnights | kQueen,
     "Remove Curse takes off a bestowed curse. The originals look for another effect, so the curse stays."},
    {kFixPwBlind, "Power Word Blind", kDark | kTreas,
     "Power Word Blind lasts the time it works out. The original blinds for good."},
    {kFixDragonFear, "Dragon Fear", kDark | kTreas,
     "A dragon's fear ends with the fight. The original keeps its -2 for ever."},
    {kFixBulette, "Bulette's Leap", kDark | kTreas,
     "The bulette leaps one round in four (8 attacks). The original sets the leap and writes over it at "
     "once, so it never leaps."},
    {kFixSummon, "Monster Summoning", kDark,
     "A summoned big monster gets the room it needs on the field. The original places it on one square."},
    {kFixVault, "New Game's Vault", kDark | kTreas | kGate,
     "A new game starts with an empty vault. The originals leave the last game's money and items there."},
    {kFixTBoots, "Jumping Boots", kTreas,
     "The boots' jump lands on any free square in reach, as Dimension Door. The original only lands where "
     "nobody - and no wall - stands in the way."},
    {kFixGHolds, "Stirge and Squid", kGate,
     "The stirge drinks blood and the squid squeezes the one they hold. In the original their holds do "
     "nothing."},
    {kFixGSounds, "Missing Sounds", kGate,
     "A magic hit and a sling's shot get sounds of their own. The original plays the miss sound for them."},
    {kFixThiefRace, "Thief Skills by Race", kChamp | kKnights,
     "A thief's skills use its own race's row. The originals read the row for another race."},
    {kFixKSaves, "Knights' Saves", kChamp,
     "A knight's saving throws come from its own level. The original gives every knight the 0-level row "
     "when that's lower."},
    {kFixBozak, "Bozak Stun", kChamp,
     "A bozak's stun ends with the fight. The original's lasts until something removes it."},
    {kFixPalHp, "Paladins' Hit Points", kChamp | kKnights,
     "A paladin gets a fighter's Constitution bonus and its gain past the hit dice. These originals give "
     "both to the knights instead."},
    {kFixStench, "The Stench", kChamp | kKnights | kQueen,
     "A ghast's stench gives -2 to hit to the one who fails the save. The originals give it to the ghast."},
    {kFixKFeeble, "Feeblemind", kKnights,
     "Feeblemind does what the spell says. The original gives a level drain's effect instead."},
    {kFixKHeal, "Heal Cures Feeblemind", kKnights,
     "Heal cures Feeblemind. The original's Heal cures another effect."},
    {kFixQAnemone, "Anemone", kQueen,
     "The anemone squirts the one it hit. The original squirts whoever was attacking - often itself."},
    {kFixQDamage, "DAMAGE Saves", kQueen,
     "A script's damage that allows a save gives it on the right side. The original swaps its branches."},
    {kFixQHooks, "To-Hit Hooks", kQueen,
     "Invisible to Animals, the giants' and gnomes' bonuses, Dispel Evil and the like count at the attack "
     "roll. The original works them out and drops them."},
    {kFixQItemDmg, "Dawnshine's Damage", kQueen,
     "The damage worked out by Dawnshine's effect counts. The original works it out and throws it away."},
    {kFixQSaves18, "Saves Past 18th", kQueen,
     "Past 18th level the saving throws keep the 18th level's row. The original's rows there are empty, so "
     "every save is made."},
    {kFixQWis13, "Wisdom 13", kQueen,
     "A multi-class cleric needs Wisdom 13, and creation gives it. The original's rule never fires."},
    {kFixTrainAll, "Training Every Class", kCurse | kGate,
     "A multi-class character with the experience for a level in two classes gains both at one training, and "
     "keeps the experience its other classes still need. The originals train one class a visit and cut the "
     "experience, so the level waiting in the other class could be lost."},
    {kFixHp255, "Hit Points Past 255", kDark | kTreas,
     "A level's hit points stop at 255. The original adds them to a byte that wraps round: a character near "
     "255 who trains may come back with a handful of hit points, or none."},
    {kFixImportHp, "Imported Hit Points", kCurse,
     "A character brought over from PoolRad keeps the hit points its Constitution gave when an item changes "
     "that Constitution (the Girdle of the Dwarves, an ioun stone). The original counts none of the levels "
     "the character arrived with, so its hit points drop to the dice rolled."},
    {kFixPoisonSave, "Poison Save Bonus", kAll & ~kPool,
     "Dwarves and halflings save against poison better for their Constitution, +1 to +5 (Players Handbook "
     "pp. 15, 17), and so does a Constitution of 19 or more. The originals add that bonus to the number the "
     "roll must reach, which makes the save harder instead."},
    {kFixBundleWeight, "Bundle Weight", kSecret,
     "A bundle of scrolls weighs one for each scroll in it. The original multiplies the bundle's weight by "
     "its count again, so a bundle of 10 weighs 100 - and after a scroll is used up the weight still counts "
     "the scrolls it held at the last Join or Halve."},
    {kFixBundleScribe, "Bundle Scribe Warning", kSecret,
     "Dropping, selling or depositing a bundle with a spell on one of its scrolls picked for scribing asks "
     "\"Okay to lose it?\" first, as a single scroll does. The original's test looks at the bundle itself, "
     "never at its scrolls, so the bundle goes without a word."},
    {kFixFireRing, "Fire Ring Damage", kSecret,
     "A ring of fire resistance takes 2 a die off magic fire's damage, leaving at least 1 a die. The "
     "original works it in a single byte, so a one-die fire that did 1 point comes out as 255 damage."},
    {kFixSThiefSaves, "Thieves' Saves", kSecret,
     "Saving throws come from the class tables, and a human who changed class keeps the saves of the class he "
     "left at the level he left it. The original's check for that former class looks at the thief instead, "
     "so every thief gets the table's empty first row - 10 7 5 9 6, far better than a thief's - and former "
     "classes count for nothing."},
    {kFixAiItems, "Monsters' Items", kDark | kTreas | kKnights | kQueen,
     "Monsters, NPCs and Quick characters use their wands, rings and other magic items in a fight, as in "
     "the earlier games: a d7 of tries, the readied items that cast a spell, the first one with a use. In "
     "these games the original's item routine never picks one, so the computer carries its wands and never "
     "uses them."},
    {kFixKBlink, "Blink's Words", kKnights,
     "Blink cast in camp says \"is blinking\", as every other spell that leaves an effect says what it did. The "
     "original casts it silently."},
    {kFixSPal15, "Paladin's 15th Level", kSecret,
     "A paladin reaches 15th level at 2,450,001 experience, 350,000 after 14th as every level from 12th (PHB "
     "p.24). The original's table asks 2,460,001."},
    {kFixQPalSpells, "Paladin's Spells Past 18th", kQueen,
     "A paladin's 4th-level cleric spells go on past 18th level: two at 19th, three at 20th and after (PHB p.24, "
     "Paladins Table II). The original stops at one."},
    {kFixMagicRes, "Magic Resistance", kPool | kCurse | kSecret | kChamp | kKnights | kGate,
     "A creature's magic resistance is 5% more for each level the caster is below 11th and 5% less for each above, "
     "kept between 0% and 100%. These originals keep the sum in a byte, so a caster of a high enough level wraps "
     "round to always resisted; PoolRad also takes the 5% the wrong way, which wraps a low-level caster."},
    {kFixPMirror, "Mirror Image Blows", kPool | kCurse,
     "A mirror image can take a weapon's blow as well as a spell: d(images + 1) over 1 and the blow strikes an "
     "image. PoolRad's and Curse's originals let the images take spells only."},
    {kFixPGiants, "Giants vs Dwarves, Gnomes", kPool,
     "Ogres, trolls and giants are -4 to hit a dwarf or gnome. PoolRad's original tested the name of the "
     "dwarf's own target instead of the attacker, so any big humanoid got the -4 while that target was a giant."},
    {kFixTrainXp, "Training's Experience", kAll,
     "Experience over the level after next is taken only once you answer Yes to training. The originals take it "
     "as Train opens, so saying No - or the wrong hall - still costs it."},
    {kFixSheetMove, "Haste / Slow on the Sheet", kPool | kCurse | kGate,
     "The character sheet shows a hasted character's movement doubled and a slowed one's halved. These originals "
     "show them the wrong way round."},
    {kFixSellStack, "Selling a Stack", kPool | kCurse | kChamp | kGate,
     "A pile sells for its count times one item's price; arrows and quarrels, priced by the bundle of 20, a "
     "twentieth each at any count. The originals offer a twentieth for every pile, and single arrows split off a "
     "pile sell for a whole bundle's price."},
    {kFixPTreasure, "Random Treasure", kPool,
     "PoolRad's random treasure as meant: a wand can be the Wand of Lightning and is never blank, a potion is never "
     "blank, the Javelin of Lightning can drop (the original's roll gave an item called \"of\"), and two rolls no "
     "longer repeat the item before."},
    {kFixPExtraHeal, "Extra Healing's Name", kPool,
     "A random Extra Healing potion is named \"Potion Extra Healing\", as the placed ones are. PoolRad's original "
     "names it \"Potion of Extra\"."},
    {kFixPBracers, "Bracers AC 2", kPool,
     "The nomad shaman's Bracers AC 2 give AC 2. Its pair in the game's files carries the AC 4 pair's bonus; a pair "
     "already carried in a saved game keeps it."},
    {kFixPRand, "Script Dice", kPool | kQueen,
     "A script's roll of 0 to 255 can come up 255. These originals stop at 254 (the Dark Queen's scripts roll it in "
     "four places)."},
    {kFixPDamage, "Script Damage Flags", kPool,
     "A PoolRad script's damage without a saving throw reads its whole-party and no-roll flags as such. The "
     "original counts them as hits - 64 or more. No script of the game uses them; for anyone's own scripts."},
    {kFixMirrorCount, "Mirror Image's Count", kCurse | kChamp | kKnights,
     "Each blow or spell an image takes costs one image. These originals take one off the caster's level kept "
     "beside the count instead, so the images last many times as long as they should."},
    {kFixMrSpread, "Resist Confusion/Cloudkill", kSecret | kDark | kTreas | kChamp | kKnights | kQueen,
     "A creature's own magic resistance stops Confusion and Cloudkill as it stops other spells. These originals "
     "let both through it."},
    {kFixAreaImages, "Area Spells Hit Images", kAll,
     "A spell that covers an area (a Fireball, a Stinking Cloud) strikes every mirror image at once: they are all "
     "gone, and the caster is still harmed by it. The originals' images only ever stop spells aimed at one creature."},
};

const AdndInfo kAdnd[kAdndCount] = {
    {kAdndMissile, "Magic Missile", kPool,
     "One missile for every two levels, rounding up - (level + 1) / 2 - as AD&D 1st edition. PoolRad's "
     "original rounds down: a 1st-level magic-user's missile does nothing. (The other games already round up.)"},
    {kAdndMultiHp, "Multi-Class Hit Points", kAll,
     "Each class gains the hit points a single class of it would (its die and Constitution bonus, a "
     "fighter's more from 17), added up and divided by the classes - AD&D 1st edition. The originals share "
     "one sum: PoolRad, Curse and Gateway add the Constitution bonus for every class held and never give a "
     "multi-class fighter its 17+ bonus; the later games split the dice and the bonus separately."},
    {kAdndThrown, "Thrown Weapons", kAll,
     "A thrown weapon gets Dexterity's missile bonus to hit and no Strength bonus (DMG p.64, PHB p.9) - "
     "Strength's damage only with the Thrown Strength enhancement. PoolRad's darts get no Dexterity in the "
     "original. A dagger, hand axe or spear uses Strength to hit and to damage in melee; thrown, Dexterity to "
     "hit in place of Strength's."},
    {kAdndItems, "Magic Items", kPool,
     "Magic items as AD&D 1st edition has them: PoolRad's Flame Tongue is the AD&D sword - +1, +2 against "
     "regenerating creatures, +3 against cold-using and +4 against undead. The original's is a plain +1 "
     "sword."},
    {kAdndAge, "Age with Time", kSecret | kDark | kTreas,
     "Everyone grows a year older for each year of game time. The originals' clock ages nobody until a "
     "hundred years have passed."},
    {kAdndPwk, "Power Word Kill", kDark | kTreas,
     "Power Word Kill as AD&D 1st edition: by hit points - one creature of 11-60, or those of 10 or less up "
     "to 120 in all. The original goes by maximum hit points."},
    {kAdndProtEvil, "Protection from Evil", kAll,
     "An evil attacker is -2 to hit one protected (good for Protection from Good), and the 10' radius "
     "version wards those next to its holder. The originals keep only the +2 to the holder's saves."},
    {kAdndDrain, "Level Drain & Restoration", kPool | kCurse | kGate | kDark | kTreas | kKnights | kQueen,
     "Level drain and Restoration as AD&D 1st edition (DMG p.119, PHB p.53). A drain takes the highest level "
     "(on a tie the class needing the most experience; two levels from a multi-class, one from each class; a "
     "dual-classed human's former class too), the hit points that level gave, and the experience down to the "
     "middle of the level below. Restoration gives back the level drained with its hit points, the experience "
     "at least that level's start, and cures Feeblemind. The hit points of each level and each drain are kept "
     "by the engine (LEVELS.TXT) from now on; older characters use their average a level. The originals "
     "differ game by game (which class, how many hit points, the experience)."},
    {kAdndRaise, "Raising the Dead", kAll,
     "Raise Dead and Resurrection always work and cost the one raised nothing - no Constitution, no hit "
     "points, no limit on how often. (The 1st edition books take a point of Constitution and allow a survival "
     "roll; left out for the game's sake.) The originals take a point for Raise Dead, by spell or at a temple, "
     "and some temples cut the maximum hit points too."},
    {kAdndFaerie, "Faerie Fire", kSecret | kDark | kTreas,
     "A creature outlined by Faerie Fire can be seen, so an invisible one outlined is attacked with no "
     "penalty (AD&D 1st edition's Faerie Fire shows invisible creatures). The originals keep the -4 to hit an invisible creature even when it is outlined."},
};
} // namespace

void set_fixes(bool on) { g_fixes_off = on ? FixSet{} : FixSet::all(); }
void set_fixes_off(const FixSet& off) { g_fixes_off = off; }
FixSet fixes_off() { return g_fixes_off; }
#ifdef CYD_TEST_HOOKS
namespace test {
FixSet seen_fix, off_fix;
uint16_t seen_adnd = 0, off_adnd = 0;
uint8_t seen_enh = 0, off_enh = 0;
}
bool fix(Fix f)
{
    test::seen_fix.set(f, true);
    return !g_fixes_off.has(f) && !test::off_fix.has(f);
}
bool adnd(uint16_t rule)
{
    test::seen_adnd |= rule;
    return (g_adnd & ~test::off_adnd & rule) != 0;
}
bool enh(uint8_t e)
{
    test::seen_enh |= e;
    return (g_enh & ~test::off_enh & e) != 0;
}
#else
bool fix(Fix f) { return !g_fixes_off.has(f); }
bool adnd(uint16_t rule) { return (g_adnd & rule) != 0; }
bool enh(uint8_t e) { return (g_enh & e) != 0; }
#endif
const FixInfo& fix_info(int k) { return kFixes[k >= 0 && k < kFixCount ? k : 0]; }
void set_adnd(uint16_t bits) { g_adnd = bits; }
uint16_t adnd_bits() { return g_adnd; }
const AdndInfo& adnd_info(int k) { return kAdnd[k >= 0 && k < kAdndCount ? k : 0]; }
bool all_fixes() { return !g_fixes_off.any(); }
FixSet fix_mask(const char* hex)
{
    FixSet s;
    if (!hex || !*hex) return s;
    if (!strcmp(hex, "all")) return FixSet::all();
    int n = 0;
    while (hex[n]) ++n;
    for (int i = 0; i < n; ++i) {
        const char c = hex[n - 1 - i];
        const int v = c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1;
        if (v < 0 || i >= 32) break;
        s.w[i / 16] |= static_cast<uint64_t>(v) << (4 * (i % 16));
    }
    return s;
}
void set_enh(uint8_t bits) { g_enh = bits; }
void set_all(bool on)
{
    set_fixes(on);
    set_adnd(on ? kAdndAll : 0);
    set_enh(on ? kEnhAll : 0);
}

int lost_levels(uint8_t lost) { return fix(kFixPCharm) && lost >= 0x80 ? 0 : lost; }

} // namespace rules

