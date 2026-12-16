#include "spells.h"
#include "combat.h"
#include "magic.h"

#include <cstring>

namespace spells {

namespace {

constexpr int kHp = 0x1A4, kHealth = 0x195, kInCombat = 0x196, kSide = 0x197;
constexpr int kConNow = 0x18, kConFull = 0x19;
constexpr int kReadied = 0x34, kCursed = 0x36;

void remove_at(party::Character& c, int i)
{
    for (int k = i; k + 1 < c.n_affects; ++k) memcpy(c.affects[k], c.affects[k + 1], party::kAffectSize);
    --c.n_affects;
    memset(c.affects[c.n_affects], 0, party::kAffectSize);
}

// Takes an effect away; true if they had it (the games' "is Cured")
bool cure(party::Character& c, int type)
{
    const int i = find_affect(c, type);
    if (i < 0) return false;
    remove_at(c, i);
    return true;
}

// The effect on one target: a running one of the same kind gives way
void give(party::Character& c, int type, int minutes, int data, bool call)
{
    const int i = find_affect(c, type);
    if (i >= 0 && (c.affects[i][1] | c.affects[i][2] << 8) > 0) remove_at(c, i);
    add_affect(c, type, minutes, data, call);
}

struct Out {
    Line* out;
    int   cap, n = 0;
    void say(int who, Said what)
    {
        if (n < cap) out[n++] = Line{static_cast<uint8_t>(who), what};
    }
};

} // namespace

Entry entry(const classes::Tables& t, int s)
{
    Entry e;
    const uint16_t at = t.spell_row(s);
    auto b = [&](int i) { return t.u8(static_cast<uint16_t>(at + i)); };
    e.cls = t.lay.secret || t.lay.krynn ? static_cast<uint8_t>(t.spell_class(s)) : b(0);
    e.level = b(1);
    e.range = static_cast<int8_t>(b(2));
    e.range_level = b(3);
    e.lasts = b(4);
    e.lasts_level = b(5);
    e.targets = b(7);
    // Secret's whole party is 3 (its camp routine GAME.OVR 0x2D949 walks the
    // party list for 3; Curse's 4) - Death Knights' too (its Bless row)
    if ((t.lay.secret || t.lay.dkk) && e.targets == 3) e.targets = kParty;
    e.affect = b(10);
    e.when = b(11);
    e.aim = b(6);
    e.on_save = b(8);
    e.save = b(9);
    e.delay = b(12);
    e.priority = b(13);
    e.foe = b(14);
    e.area = b(15);
    return e;
}

int reach(const classes::Tables& t, int s, int pw)
{
    const Entry e = entry(t, s);
    if (e.range == -1) return 1;
    int r = e.range + e.range_level * pw;
    if (r == 0 && e.aim != 0) r = 1;
    if (r < 0) r = 1;
    return r;
}

namespace {
// Treasures' effect 0x9F (the Potion of Spell Enhancing): + 3 (its caster
// routine, GAME.OVR 0x40DEF - an item's 6 too)
int empowered(const party::Character& c)
{
    const int e = magic::empower();
    return e && find_affect(c, e) >= 0 ? 3 : 0;
}
int base_power(const party::Character& c, const classes::Tables& t, int s);
} // namespace

int power(const party::Character& c, const classes::Tables& t, int s)
{
    if (s <= 0) return 0;
    // (Death Knights, GAME.OVR 0x34EFB: Fireball 15 with the effect)
    const int f15 = magic::fire15();
    if (f15 && s == 0x2F && find_affect(c, f15) >= 0) return 15 + empowered(c);
    return base_power(c, t, s) + empowered(c);
}

namespace {
int base_power(const party::Character& c, const classes::Tables& t, int s)
{
    if (s <= 0) return 0;
    using classes::skill_level;
    // Secret's (GAME.OVR 0x3AFD7) has no paladin in either test - a paladin
    // casts at 6th level; Curse's / PoolRad's paladin - 8 with the switch (not in the 1E books)
    // (Darkness / Treasures - GAME.OVR 0x36C2E / 0x40CC7 - the same, and by
    // their skill levels: the larger of a class's level and its former one)
    const bool pal_rule = !(t.lay.secret || t.lay.dk) || rules::fix(rules::kFixPalCast);
    auto most = [](int a, int b) { return a > b ? a : b; };
    // Champions (GAME.OVR 0x38FA4) and Death Knights (0x34DCA) count their
    // knights (class 7), not paladins: Champions a cleric's spells at
    // max(cleric, knight - 8) skill levels; Death Knights max(cleric,
    // knight) and a mage's max(mage + moon, ranger) - levels, not skill
    // levels; the mage's compared unsigned
    const bool kr = t.lay.krynn && !t.lay.queen;
    const int cl = c.level(classes::Cleric), mu = c.level(classes::MagicUser), ra = c.level(classes::Ranger);
    const int kn = c.level(classes::Monk);
    if (t.lay.queen)
        return combat::queen_power(cl, ra, mu, kn, t.spell_code(s), combat::moon_level(t, c.ext[party::kExtRobe], mu));
    if (kr) {
        if (cl == 0 && mu == 0 && kn < 9 && ra < 8) return 6;
        // (by the game's own code: 0 / 2 a cleric's, 1 a druid's, 3 a magic-user's, 4 the items')
        const int code = t.spell_code(s);
        const int moon = combat::moon_level(t, c.ext[party::kExtRobe], mu);
        if (t.lay.dkk) {
            switch (code) {
            case 0: case 2: return most(cl, kn);
            case 1: return ra > 7 ? ra - 7 : 0;
            case 3: {
                const int m = (mu + moon) & 0xFF;
                return m > ra ? m : ra;
            }
            case 4: return 12;
            default: return 0;
            }
        }
        switch (code) {
        case 0: case 2: return most(skill_level(c, classes::Cleric), skill_level(c, classes::Monk) - 8);
        case 1: return most(skill_level(c, classes::Ranger) - 7, 0);
        case 3: return most(skill_level(c, classes::MagicUser) + moon, skill_level(c, classes::Ranger) - 8);
        case 4: return 12;
        default: return 0;
        }
    }
    if (t.lay.dk) {
        auto sk = [&](int cls) {
            const int lv = c.level(cls);
            if (c.race() != 7) return lv;
            int k = 0;
            while (k < 7 && c.level(k) == 0) ++k;
            const int old = c.level(k) > c.rec[0xE6] ? c.old_level(cls) : 0;
            return lv > old ? lv : old;
        };
        if (sk(classes::Cleric) == 0 && sk(classes::MagicUser) == 0 && (!pal_rule || sk(classes::Paladin) < 9) &&
            sk(classes::Ranger) < 8)
            return 6;
        switch (t.spell_class(s)) {
        case 0: case 4: return most(sk(classes::Cleric), sk(classes::Paladin) - (pal_rule ? 8 : 0));
        case 1: return most(sk(classes::Ranger) - 7, 0);
        case 2: return most(sk(classes::MagicUser), sk(classes::Ranger) - 8);
        case 3: return 12;
        default: return 0;
        }
    }
    if (cl == 0 && mu == 0 && (!pal_rule || c.level(classes::Paladin) < 9) && ra < 8) return 6;
    switch (t.spell_class(s)) {
    case 0:
    case 4:     // (the Dark Queen's god-given spells: a cleric's)
        return most(skill_level(c, classes::Cleric), skill_level(c, classes::Paladin) - (pal_rule ? 8 : 0));
    case 1: return most(skill_level(c, classes::Ranger) - 7, 0);
    case 2:     // (Champions' / Death Knights' robe moons: combat::moon_level)
        return most(skill_level(c, classes::MagicUser) + combat::moon_level(t, c.ext[party::kExtRobe], c.level(classes::MagicUser)),
                    skill_level(c, classes::Ranger) - 8);
    case 3: return 12;
    default: return 0;
    }
}
} // namespace

int item_power(const party::Character& c, const classes::Tables& t, int s)
{
    return t.spell_class(s) == 3 ? power(c, t, s) : 6 + empowered(c);
}

int enlarge_data(int level, bool secret)
{
    if (secret && (level <= 0 || level >= 12)) return 123;
    switch (level) {
    case 1: return 1;          // 18
    case 2: return 2;          // 18/01
    case 3: return 52;         // 18/51
    case 4: return 77;         // 18/76
    case 5: return 92;         // 18/91
    case 6: return 101;        // 18/00
    case 7: return 119;
    case 8: return 120;
    case 9: return 121;
    case 10: case 11: return 122;
    default: return level <= 0 ? 0 : 1;
    }
}

int lasts(const classes::Tables& t, int s, int pw)
{
    const Entry e = entry(t, s);
    return e.lasts + e.lasts_level * pw;
}

int lasts_rolled(const classes::Tables& t, int s, int pw, const Facts& f, create::Dice& d)
{
    for (const Facts::Timed& r : f.timed) {
        if (!r.spell || r.spell != s) continue;
        const int roll = r.n && r.sides ? d.roll(r.sides, r.n) : 0;
        return (roll + r.plus) * (r.mult ? r.mult : 1);
    }
    return lasts(t, s, pw);
}

void add_affect(party::Character& c, int type, int minutes, int data, bool call)
{
    if (c.n_affects >= party::kMaxAffects) return;
    uint8_t* a = c.affects[c.n_affects++];
    memset(a, 0, party::kAffectSize);
    a[0] = static_cast<uint8_t>(type);
    a[1] = static_cast<uint8_t>(minutes);
    a[2] = static_cast<uint8_t>(minutes >> 8);
    a[3] = static_cast<uint8_t>(data);
    a[4] = call ? 1 : 0;
}

int find_affect(const party::Character& c, int type)
{
    for (int i = 0; i < c.n_affects; ++i)
        if (c.affects[i][0] == type) return i;
    return -1;
}

bool can_cast(const party::Character& c) { return c.health() != party::Animated && c.in_combat(); }

int cast(party::Party& p, int caster, int target, const CampSpell& cs, const classes::Tables& t,
         const rules::CureFacts& cures, const Facts& f, create::Dice& d, Line* out, int cap, int pw, int flame)
{
    Out o{out, cap};
    if (caster < 0 || caster >= p.count) return 0;
    party::Character& me = p.m[caster];
    const Entry e = entry(t, cs.spell);
    if (pw <= 0) pw = power(me, t, cs.spell);
    const int minutes = lasts_rolled(t, cs.spell, pw, f, d);

    // Who it's cast on
    int who[party::kMaxParty], n = 0;
    if (e.targets == kParty) {
        for (int i = 0; i < p.count; ++i) who[n++] = i;
    } else if (e.targets == kMember) {
        if (target >= 0 && target < p.count) who[n++] = target;
    } else {
        who[n++] = caster;
    }

    // The effect on each one, said with the spell's word
    auto affect_all = [&](int data, bool call) {
        if (e.affect <= 0) return;
        for (int k = 0; k < n; ++k) {
            give(p.m[who[k]], e.affect, minutes, data, call);
            if (cs.word && (cs.word_fix < 0 || rules::fix(static_cast<rules::Fix>(cs.word_fix))))
                o.say(who[k], Said::Word);
        }
    };

    switch (cs.does) {
    case Does::NotYet: break;
    case Does::GiantStrength: {
        // Strength 21 when that's more than their own ("is stronger"); the
        // effect goes on either way (then with their own Strength - the
        // original leaves its data unset there). Pool (ovr23+2EE5): 21
        // against the Strength in use, the effect's gift 21 either way
        const bool pool = t.lay.pool;
        const int own = me.rec[pool ? 0x11 : 0x10], own00 = me.rec[pool ? 0x1C : 0x1D];
        const bool more = 21 > own;
        const int data = more || pool ? 121 : own == 18 ? own00 + 1 : own + 100;
        if (f.giant) give(me, f.giant, minutes, data, true);
        if (more && cs.word) o.say(caster, Said::Word);
        break;
    }
    case Does::FireShield: {
        // Hot: "is protected"; cold: nothing said (both: data 0; the zap the caster's level)
        const uint8_t shield = flame == 2 ? f.cold : f.hot;
        if (shield) give(me, shield, minutes, 0, false);
        if (f.zap) give(me, f.zap, minutes, pw & 0xFF, false);   // (the caster's level: the zap's resistance roll)
        if (flame != 2 && cs.word) o.say(caster, Said::Word);
        break;
    }
    case Does::Animate: {
        // Pool's Animate Dead in camp - the handler its fights run too
        // (GAME.OVR ovr 23 +0x206F; combat.cpp's SpellDoes::Animate): up to
        // the caster's power, each dead member never animated (0x11A 0) gets
        // up on the caster's side, run by the computer - undead, attack
        // level 0, 6 moves, no spells, control 0xB2 / 0xB3, 0x11A 4 - with
        // the effect (data: its own side x 16 + power) and "is animated";
        // the fight's end lays them down again (play_fight.inc)
        int left = pw;
        for (int k = 0; k < n && left > 0; ++k) {
            party::Character& c = p.m[who[k]];
            if (c.health() != party::Dead || c.rec[0x11A] != 0) continue;
            --left;
            const int side = c.rec[kSide] ? 1 : 0;
            c.rec[kSide] = me.rec[kSide];
            // (its stand-up, GAME.OVR ovr 13 0x2C753 - always on its feet
            // outside a fight: hit points to the most, "gets back up")
            c.rec[kHp] = c.rec[0x78];
            o.say(who[k], Said::GetsUp);
            c.rec[0xE9] = 2;
            c.rec[0xDD] = 0;
            c.rec[0x1A5] = 6;
            for (int s = 0; s < 84; ++s) c.rec[0x1E + s] = 0;
            c.rec[0xF7] = c.rec[0xF7] > 0x7F ? 0xB2 : 0xB3;
            c.rec[0x11A] = 4;
            if (cures.animate_dead) give(c, cures.animate_dead, 0, side << 4 | (pw & 0x0F), true);
            if (cs.word) o.say(who[k], Said::Word);
            c.rec[kHealth] = party::Animated;
        }
        break;
    }
    case Does::Affect: affect_all(pw, false); break;
    case Does::Prayer: affect_all(me.rec[kSide] * 16 + pw, false); break;
    case Does::Mirror:      // (Pool: the images alone; the Dark Queen: in the top three bits - DQK.EXE 0x4E4C6)
        affect_all(t.lay.pool ? d.roll(4, 1) : (d.roll(4, 1) << (t.lay.queen ? 5 : 4)) + pw, false);
        break;
    case Does::Haste: {
        // The first `power` of the party: a slowed one is cured instead
        int left = pw, m = 0;
        for (int k = 0; k < n; ++k) {
            if (left <= 0) break;
            --left;
            if (cure(p.m[who[k]], f.slow)) {
                o.say(who[k], Said::Cured);
                continue;
            }
            who[m++] = who[k];
        }
        n = m;
        affect_all(pw, false);
        break;
    }
    case Does::Heal:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (rules::heal(c, d.roll(cs.sides, cs.n) + cs.plus))
                o.say(who[k], cs.word ? Said::Word : c.hp() >= c.hp_max() ? Said::Fully : Said::Partly);
        }
        break;
    case Does::CureBlind:
        for (int k = 0; k < n; ++k)
            if (cure(p.m[who[k]], cures.blinded)) {
                // (Secret: "can see" alone - 0x2F7DB; Darkness's cure says "is Cured" first, GAME.OVR 0x32E1B)
                if (!t.lay.secret || t.lay.dk) o.say(who[k], Said::Cured);
                o.say(who[k], Said::CanSee);
            }
        break;
    case Does::CureDisease:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            bool any = false;
            for (int i = 0; i < 4; ++i) {
                if (!f.disease[i] || !cure(c, f.disease[i])) continue;
                any = true;
                o.say(who[k], Said::Cured);
                for (uint8_t also : f.disease_with[i])
                    if (also) cure(c, also);
            }
            // (Darkness, GAME.OVR 0x2CC3C: then "is " + "cured")
            if (any && t.lay.dk && cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::Neutralize:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (c.health() == party::Animated) continue;
            if (find_affect(c, cures.poisoned) < 0) {
                o.say(who[k], cs.word2 ? Said::Word2 : Said::Unaffected);     // (Darkness's own "is unaffected")
                continue;
            }
            if (c.hp() == 0) c.rec[kHp] = 1;
            cure(c, cures.poisoned);
            cure(c, cures.slow_poison);
            cure(c, cures.poison_damage);
            c.rec[kInCombat] = 1;
            c.rec[kHealth] = party::Okay;
            o.say(who[k], Said::Unpoisoned);
        }
        break;
    case Does::SlowPoison:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            // (Secret, GAME.OVR 0x2ED24: any poisoned one, and okay again)
            if ((c.health() == party::Animated && !t.lay.secret) || find_affect(c, cures.poisoned) < 0) continue;
            if (c.hp() == 0) c.rec[kHp] = 1;
            if (t.lay.secret) {
                c.rec[kHealth] = party::Okay;
                c.rec[kInCombat] = 1;
            }
            give(c, e.affect, minutes, 0xFF, true);
            if (cs.word) o.say(who[k], Said::Word);
            add_affect(c, cures.poison_damage, 10, 0xFF, true);
        }
        break;
    case Does::RemoveCurse:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            // (Darkness's looks for 0x2B - a disease's - not the curse: facts L6;
            // with Game Fixes the curse)
            // (Game Fixes: the curse as well - what the original lifts stays)
            const uint8_t curse = f.curse_dk ? f.curse_dk : cures.curse;
            bool lifted = cure(c, curse);
            if (curse != cures.curse && rules::fix(rules::kFixRemCurse) && cure(c, cures.curse)) lifted = true;   // (both, not one or the other)
            if (lifted) {
                o.say(who[k], Said::Cured);
                o.say(who[k], Said::Uncursed);
                continue;
            }
            for (int i = 0; i < c.n_items; ++i)
                if (c.items[i][kCursed]) {
                    if (c.items[i][kReadied]) rules::worn(c, i, false);   // its effect comes off too
                    c.items[i][kReadied] = 0;      // it comes off (still cursed)
                    o.say(who[k], Said::ItemUncursed);
                    break;
                }
        }
        break;
    case Does::Enlarge: {
        const int data = enlarge_data(pw, t.lay.secret);
        int str = 18, str00 = 0;
        if (data > 101) str = data - 100;
        else str00 = data - 1;
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            bool more = data && (str > c.stat(0) || (str == 18 && c.stat(0) == 18 && str00 > c.str00()));
            // Secret (GAME.OVR 0x372FC): against the OWN Strength (0x10, its 18/xx 0x1D)
            if (t.lay.secret) more = str > c.rec[0x10] || (str == 18 && str00 > c.rec[0x1D]);
            if (t.lay.pool) {
                // Pool (ovr23+12A5): the effect either way, "is stronger" when it's more
                give(c, e.affect, minutes, data, true);
                if (more && cs.word) o.say(who[k], Said::Word);
                continue;
            }
            if (!more) {
                o.say(who[k], cs.word2 ? Said::Word2 : Said::Unaffected);     // (Darkness's own "is unaffected")
                continue;
            }
            give(c, e.affect, minutes, data, false);
            if (cs.word) o.say(who[k], Said::Word);
        }
        break;
    }
    case Does::Reduce:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (find_affect(c, f.enlarge) < 0) continue;
            // a failed save against spells (the record's own number)
            const int r = d.roll(20, 1);
            const bool saved = r == 20 || (r != 1 && r + static_cast<int8_t>(c.rec[0x186]) >= c.rec[0xE3]);
            if (saved) continue;
            cure(c, f.enlarge);
            if (cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::Hammer:
        // (the hammer itself: rules::keep_hammer, by the caller)
        give(me, f.hammer, pw, pw, true);
        if (cs.word) o.say(caster, Said::Word);
        break;
    case Does::Dispel:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            bool any = false;
            for (int i = 0; i < c.n_affects;) {
                const int data = c.affects[i][3], lvl = data & 0x0F;
                const int chance = pw > lvl ? 50 + 5 * (pw - lvl) : pw < lvl ? 50 - 2 * (lvl - pw) : 50;
                const bool kept = c.affects[i][0] && (c.affects[i][0] == f.dispel_keep[0] || c.affects[i][0] == f.dispel_keep[1]);
                if (data == 0xFF || kept || d.roll(100, 1) > chance) {
                    ++i;
                    continue;
                }
                for (int j = i; j + 1 < c.n_affects; ++j) memcpy(c.affects[j], c.affects[j + 1], party::kAffectSize);
                --c.n_affects;
                memset(c.affects[c.n_affects], 0, party::kAffectSize);
                any = true;
            }
            if (any && cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::Restore:
        for (int k = 0; k < n; ++k) {
            // (AD&D 1E: Restoration cures Feeblemind too - PHB p.53)
            const bool fed = rules::adnd(rules::kAdndDrain) && cures.feeblemind && cure(p.m[who[k]], cures.feeblemind);
            if ((create::restore(p.m[who[k]], t) || fed) && cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::HealOrUnpoison:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (cure(c, cures.poisoned)) {          // (ovr23+2E4D: the poison and Slow Poison go, nothing said)
                cure(c, cures.slow_poison);
                continue;
            }
            if (rules::heal(c, d.roll(cs.sides, cs.n) + cs.plus))
                o.say(who[k], cs.word ? Said::Word : c.hp() >= c.hp_max() ? Said::Fully : Said::Partly);
        }
        break;
    case Does::FullHeal:
        // (Secret's Barkskin with the Game Fixes: AD&D's - no healing, its
        // effect 0x0D (+ 1 to saves not against magic) for 4 + the level
        // rounds; SPEC 12)
        if (t.lay.secret && cs.spell == 0x5A && rules::fix(rules::kFixSBark)) {
            for (int k = 0; k < n; ++k) give(p.m[who[k]], 0x0D, 4 + pw, 0, false);
            break;
        }
        // Secret's Heal (GAME.OVR 0x2F699): disease, blindness, feeblemind
        // cured, then the most hit points less n dice (its Barkskin runs this
        // routine - the handler table's entry - and gives no effect)
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            bool ill = false;
            if (t.lay.dk || f.heal_feeble) {
                // Darkness (GAME.OVR 0x2CA54; Death Knights 0x2D454): its cure says "is Cured" for each
                // effect it takes away (0x32E1B) - the diseases (Cure Disease's
                // helper 0x2C99B), blindness, feeblemind - then the word
                for (int i = 0; i < 4; ++i) {
                    if (!f.disease[i] || !cure(c, f.disease[i])) continue;
                    ill = true;
                    o.say(who[k], Said::Cured);
                    for (uint8_t also : f.disease_with[i])
                        if (also) cure(c, also);
                }
                if (ill && cs.word3) o.say(who[k], Said::Word3);
                if (cures.blinded && cure(c, cures.blinded)) {
                    o.say(who[k], Said::Cured);
                    if (cs.word2) o.say(who[k], Said::Word2);
                }
                const uint8_t fb = f.heal_feeble ? f.heal_feeble : cures.feeblemind;
                bool fed = fb && cure(c, fb);
                if (!fed && f.heal_feeble && rules::fix(rules::kFixKHeal) && cures.feeblemind) fed = cure(c, cures.feeblemind);
                if (fed) {
                    o.say(who[k], Said::Cured);
                    if (cs.word4) o.say(who[k], Said::Word4);
                }
                const int target = c.hp_max() - d.roll(cs.sides, cs.n);
                if (target > c.hp() && rules::heal(c, target - c.hp()) && cs.word) o.say(who[k], Said::Word);
                continue;
            }
            for (uint8_t dz : cures.disease)
                if (dz && cure(c, dz)) ill = true;
            if (ill && cs.word3) o.say(who[k], Said::Word3);
            if (cures.blinded && cure(c, cures.blinded) && cs.word2) o.say(who[k], Said::Word2);
            if (cures.feeblemind && cure(c, cures.feeblemind) && cs.word4) o.say(who[k], Said::Word4);
            const int target = c.hp_max() - d.roll(cs.sides, cs.n);
            if (target > c.hp() && rules::heal(c, target - c.hp()) && cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::Youth:
        // The Elixir of Youth (GAME.OVR 0x30813): its user's age (0x7D38 - not
        // the targets) down by the dice, at least 18 ("is now 18 years old"),
        // else "becomes younger"
        for (int k = 0; k < 1; ++k) {
            party::Character& c = me;
            who[k] = caster;
            int age = c.age() - (d.roll(cs.sides, cs.n) + cs.plus);
            const bool floor = age < 18;
            if (floor) age = 18;
            c.rec[0x76] = static_cast<uint8_t>(age);
            c.rec[0x77] = static_cast<uint8_t>(age >> 8);
            o.say(who[k], floor ? Said::Word2 : Said::Word);
        }
        break;
    case Does::Reading:
        give(me, e.affect, minutes, 0xFF, true);
        if (cs.word) o.say(caster, Said::Word);
        break;
    case Does::Friends:
        give(me, e.affect, minutes, d.roll(4, 2), false);
        if (cs.word) o.say(caster, Said::Word);
        break;
    case Does::Strength:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (t.lay.pool) {
                // Pool (ovr23+1F41): d4 a magic-user, d6 a cleric or thief, d8 a
                // fighter (the last that fits); over 18: 18, a fighter's 18/xx +
                // 10 a point (at most 18/00); the effect gives that whether or not
                // it's more ("is stronger" when it is)
                int die = 0;
                if (c.level(classes::MagicUser) > 0) die = 4;
                if (c.level(classes::Cleric) > 0 || c.level(classes::Thief) > 0) die = 6;
                if (c.level(classes::Fighter) > 0) die = 8;
                if (!die) continue;
                int str = c.stat(0) + d.roll(die, 1), str00 = 0;
                if (str > 18) {
                    if (c.level(classes::Fighter) > 0) {
                        str00 = c.str00() + (str - 18) * 10;
                        if (str00 > 100) str00 = 100;
                    }
                    str = 18;
                }
                const bool more = str > c.stat(0) || (str == 18 && c.stat(0) == 18 && str00 > c.str00());
                give(c, e.affect, minutes, str == 18 ? str00 + 1 : str + 100, true);
                if (more && cs.word) o.say(who[k], Said::Word);
                continue;
            }
            auto had = [&](int cl) { return c.level(cl) > 0 || c.old_level(cl) > 0; };
            int die = 0;
            if (had(classes::MagicUser)) die = 4;
            if (had(classes::Cleric) || had(classes::Thief)) die = 6;
            if (had(classes::Fighter)) die = 8;
            // Gateway (GAME.OVR 0x3798B): d8 a fighter, paladin or ranger, d6 a
            // cleric or thief, d4 anyone else - Curse's (0x30C10) none for a
            // paladin or ranger without those classes
            if (t.lay.gateway())
                die = had(classes::Fighter) || had(classes::Paladin) || had(classes::Ranger) ? 8
                    : had(classes::Cleric) || had(classes::Thief)                            ? 6
                                                                                             : 4;
            if (!die) continue;
            const int bonus = d.roll(die, 1);
            int str = c.stat(0) + bonus, str00 = 0;
            // Secret (GAME.OVR 0x2F546): 18/xx for a fighter or a ranger - not a
            // paladin (AD&D's, with the switch, as Curse's)
            const bool pal = !t.lay.secret || rules::fix(rules::kFixSOwn);
            if (str > 18) {
                if (had(classes::Fighter) || (pal && had(classes::Paladin)) || had(classes::Ranger)) {
                    str00 = c.str00() + (str - 18) * 10;
                    if (str00 > 100) str00 = 100;
                }
                str = 18;
            }
            // (Secret, 0x372FC: more than the OWN Strength, 0x10 / 0x1D; its effect
            // with the handler flag)
            if (t.lay.secret) {
                if (!(str > c.rec[0x10] || (str == 18 && str00 > c.rec[0x1D]))) continue;
                give(c, e.affect, minutes, 100 + bonus, true);
                continue;
            }
            if (!(str > c.stat(0) || (str == 18 && str00 > c.str00()))) continue;
            give(c, e.affect, minutes, 100 + bonus, false);
        }
        break;
    case Does::Raise:
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if ((c.health() != party::Dead && c.health() != party::Animated) || c.rec[kConNow] == 0 ||
                c.race() == f.elf_race)
                continue;
            // Gateway (GAME.OVR 0x3946B): the poison's slowing and its damage
            // go too, and one dead by poison loses no Constitution - Curse's
            // (0x324CF) takes the point either way
            const bool gw = t.lay.gateway();
            const bool by_poison = gw && find_affect(c, cures.poisoned) >= 0;
            cure(c, cures.animate_dead);
            cure(c, cures.poisoned);
            if (gw) {
                cure(c, cures.slow_poison);
                cure(c, cures.poison_damage);
            }
            c.rec[kHealth] = party::Okay;
            c.rec[kInCombat] = 1;
            // (the originals take a point of Constitution; Raising the Dead: none -
            // Tom, 2026-11-27: not for this game, though PHB p.12 has it)
            if (!rules::adnd(rules::kAdndRaise) && !by_poison) {
                if (c.rec[kConFull] == c.rec[kConNow]) --c.rec[kConFull];    // (no item raising it)
                --c.rec[kConNow];
                if (t.lay.dk) create::dk_con_recompute(c, t);          // (Darkness: the Constitution's hit points again)
            }
            c.rec[kHp] = 1;
            o.say(who[k], Said::Raised);
        }
        break;
    case Does::Resurrect:
        // Darkness (GAME.OVR 0x2EF05): the dead only, no Constitution lost,
        // no survival roll (as Raising the Dead wants it - Tom, 2026-11-27)
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (c.health() != party::Dead || c.rec[kConNow] == 0 || c.race() == f.elf_race) continue;
            cure(c, cures.poisoned);
            c.rec[kHealth] = party::Okay;
            c.rec[kInCombat] = 1;
            c.rec[kHp] = c.rec[0x78];
            if (cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::DkRestore:
        for (int k = 0; k < n; ++k) {
            if (rules::adnd(rules::kAdndDrain) && cures.feeblemind) cure(p.m[who[k]], cures.feeblemind);   // (PHB p.53)
            create::dk_restore(p.m[who[k]], t);
        }
        break;
    case Does::ProtFire:
        // Darkness (GAME.OVR 0x2EFEC): a ranger (the casters) its own effect for
        // the caster's level, anyone else Resist Fire's for the spell's time
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (c.level(classes::Ranger) > 0) give(c, e.affect, pw, 0, false);
            else if (f.resist_fire) give(c, f.resist_fire, minutes, 0, false);
            if (cs.word) o.say(who[k], Said::Word);
        }
        break;
    case Does::Unstone:
        // Secret's Stone to Flesh (GAME.OVR 0x32120)
        for (int k = 0; k < n; ++k) {
            party::Character& c = p.m[who[k]];
            if (c.health() != party::Stoned) {
                if (cs.word2) o.say(who[k], Said::Word2);             // (Darkness: nothing said)
                continue;
            }
            c.rec[kHealth] = party::Okay;
            c.rec[kInCombat] = 1;
            c.rec[kHp] = 1;
            o.say(who[k], Said::Word);
        }
        break;
    }
    return o.n;
}

int hp_lost(const party::Party& p)
{
    int n = 0;
    for (int i = 0; i < p.count; ++i) n += p.m[i].hp_max() - p.m[i].hp();
    return n;
}

FixPlan fix_plan(const party::Party& p, const classes::Tables& t, const CampSpell* camp, int n_camp, create::Dice& d)
{
    FixPlan f;
    const int lost = hp_lost(p);
    if (lost <= 0) return f;
    int most = 0, most_heal = 0;
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        if (c.health() != party::Okay) continue;
        // The cure spells held now
        for (int k = 0; k < 84; ++k) {
            const int s = c.rec[0x1E + k];
            if (!s || (s & 0x80)) continue;
            for (int j = 0; j < n_camp; ++j)
                if (camp[j].spell == s && camp[j].does == Does::Heal) f.heal += d.roll(camp[j].sides, camp[j].n) + camp[j].plus;
        }
        // Those memorized again: a day's slots of each cure's level, 15
        // minutes a level each, after 4 hours' start (6 past 2nd level)
        int time = 0, start = 0;
        bool low = false, high = false, top = false;
        for (int j = 0; j < n_camp; ++j) {
            if (camp[j].does != Does::Heal) continue;
            const int cls = t.spell_class(camp[j].spell), lv = t.spell_level(camp[j].spell);
            if (cls < 0 || cls > 2 || lv < 1 || lv > t.slot_levels()) continue;
            const int slots = classes::slots(c, cls, lv);
            if (!slots) continue;
            for (int k = 0; k < slots; ++k) f.heal += d.roll(camp[j].sides, camp[j].n) + camp[j].plus;
            time += slots * lv * 15;
            if (lv <= 2) low = true;
            else high = true;
            if (lv >= 5) top = true;
        }
        if (low) {
            start = 240;
            most_heal += 27;
        }
        if (high) {
            start = 360;
            most_heal += top ? 78 : 34;
        }
        if (time + start > most) most = time + start;
    }
    // Less to heal than the healers can: a shorter rest
    if (lost < most_heal) most /= most_heal / lost;
    f.minutes = most;
    return f;
}

int hp_lost_living(const party::Party& p)
{
    int n = 0;
    for (int i = 0; i < p.count; ++i)
        if (p.m[i].health() != party::Dead && p.m[i].hp_max() > p.m[i].hp()) n += p.m[i].hp_max() - p.m[i].hp();
    return n;
}

int pending_minutes(const party::Party& p, const classes::Tables& t, const items::Names* names)
{
    int m = 0;
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        // (0x2119F: the statuses of its set cs:0x24EF - okay, animated, unconscious, dying)
        const int h = c.health();
        if (h != party::Okay && h != party::Animated && h != party::Unconscious && h != party::Dying) continue;
        for (int k = 0; k <= 0x50; ++k)
            if (c.rec[0x1E + k] > 0x7F) m += t.spell_level(c.rec[0x1E + k] & 0x7F) * 15;
        // ... and the spells being scribed from its scrolls (types of slot 11-13 - 0x3B275)
        for (int j = 0; names && j < c.n_items; ++j) {
            const int sl = names->type(c.items[j][0x2E]).slot;
            if (sl < 11 || sl > 13) continue;
            for (int k = 1; k <= 3; ++k)
                if (c.items[j][0x3B + k] > 0x80) m += t.spell_level(c.items[j][0x3B + k] & 0x7F) * 15;
        }
    }
    return m;
}

FixPlan fix_plan_gw(const party::Party& p, const classes::Tables& t, const CampSpell* camp, int n_camp, create::Dice& d,
                    const uint8_t ill[3], const items::Names* names)
{
    FixPlan f;
    const int lost = hp_lost_living(p);
    // (0x21018: those who know Cure Disease - okay - against the diseased)
    int healers = 0, sick = 0;
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        if (c.health() == party::Okay && c.rec[0x79 + 39 - 1]) ++healers;
        bool ill_now = false;
        for (int k = 0; k < 3; ++k)
            for (int a = 0; ill[k] && a < c.n_affects; ++a)
                if (c.affects[a][0] == ill[k]) ill_now = true;
        if (ill_now) ++sick;
    }
    const int cure_time = !healers || !sick ? 0 : sick <= healers ? 45 : ((sick - 1) / healers + 1) * 45;
    f.cure_disease = healers > 0;
    const int mem = pending_minutes(p, t, names);
    if (!lost && !mem && !cure_time) {
        f.nothing = true;
        return f;
    }
    // The healers' time and healing as Curse's (fix_plan), but with the dead's
    // lost points left out and the time scaled in proportion
    int most = 0, most_heal = 0;
    for (int i = 0; i < p.count; ++i) {
        const party::Character& c = p.m[i];
        if (c.health() != party::Okay) continue;
        for (int k = 0; k <= 0x50; ++k) {
            const int s = c.rec[0x1E + k];
            if (!s || (s & 0x80)) continue;
            for (int j = 0; j < n_camp; ++j)
                if (camp[j].spell == s && camp[j].does == Does::Heal) f.heal += d.roll(camp[j].sides, camp[j].n) + camp[j].plus;
        }
        int time = 0, start = 0;
        bool low = false, high = false, top = false;
        for (int j = 0; j < n_camp; ++j) {
            if (camp[j].does != Does::Heal) continue;
            const int cls = t.spell_class(camp[j].spell), lv = t.spell_level(camp[j].spell);
            if (cls < 0 || cls > 2 || lv < 1 || lv > t.slot_levels()) continue;
            const int slots = classes::slots(c, cls, lv);
            if (!slots) continue;
            for (int k = 0; k < slots; ++k) f.heal += d.roll(camp[j].sides, camp[j].n) + camp[j].plus;
            time += slots * lv * 15;
            if (lv <= 2) low = true;
            else high = true;
            if (lv >= 5) top = true;
        }
        if (low) {
            start = 240;
            most_heal += 27;
        }
        if (high) {
            start = 360;
            most_heal += top ? 78 : 34;
        }
        if (time + start > most) most = time + start;
    }
    if (!most && !mem) {
        f.minutes = 1440;                   // (0x21420: [0x8894] = 1 - a day)
        return f;
    }
    if (most_heal && lost < most_heal) most = static_cast<int>(static_cast<long>(most) * lost / most_heal);
    f.minutes = most + mem + cure_time;
    return f;
}

int fix_heal(party::Party& p, int heal)
{
    for (int i = 0; i < p.count && heal > 0; ++i) {
        party::Character& c = p.m[i];
        int need = c.hp_max() - c.hp();
        if (need <= 0) continue;
        if (need > heal) need = heal;
        if (rules::heal(c, need)) heal -= need;
    }
    return heal;
}

} // namespace spells
