// The Character Editor (Tom, 2026-11-29: "alter stats, HP, XP, name, add / remove / ready / unready
// equipment, even making magic items available"): the engine's part - the front ends draw the page over
// play::edit_* (play.h; docs/character_editor.md). Part of play.cpp (included inside its anonymous
// namespace, after play_quick.inc).
//
// A session (edit_begin .. edit_end) keeps a copy of the party for Undo All and the game's rule tables
// (Making, as Modify's) for the game limits. Every change goes straight into the party and is followed by
// the game's own recalculation (create::modify_done for the class values, rules::recalc for the figures
// the stats and items give), so the next save writes it as the game would.
//
// Limits (Tom, 2026-11-29): game - the game's own bounds where it has them (stats by Modify's routines; the
// most hit points from Modify's least to what training gives at its best rolls - create::hp_trained_most, levels to the game's last, experience to what that level needs); none - the
// field's storage (a byte 0-255, a word 0-65535, experience 0x7FFFFFFF). Race and class never change.

struct EdState {
    party::Character* undo = nullptr;   // the party as it was (count members)
    int      undo_n = 0;
    Making*  rules = nullptr;           // the game's rule tables (Modify's)
    bool     game = true;               // game limits
    int      keep_hp = 0;               // (create::g_modify_keep_hp as it was)
    // The catalogue: the file's records in name order; the magic ones' places (edit_catalogue(true))
    int      cat_n = 0;
    uint16_t* view = nullptr;           // the list shown: places in the file
    int      view_n = 0;
    // (the file's rows read a page at a time - a list's names came one open of the file each; the code review M6)
    static constexpr int kPageRows = 32;
    uint8_t  page[kPageRows * 17] = {};
    int      page_at = -1;              // the first row in page (-1: none)
    int      page_n = 0;
};
EdState* ed = nullptr;
void ed_end_session(bool keep);

enum EdField : uint8_t {
    kEdStat = 0,                        // 0-5: Str Int Wis Dex Con Cha
    kEdStr00 = 6, kEdHp = 7, kEdHpMax = 8, kEdExp = 9,
    kEdLevel = 10,                      // 10-17: the class's level (cleric 0 ... monk / knight 7)
    kEdCoin = 18,                       // 18-24: the coins (the game's own kinds)
    kEdAge = 25, kEdCond = 26,
};

party::Character* ed_ch(int m) { return ed && pt && m >= 0 && m < pt->count ? &pt->m[m] : nullptr; }

const char* ed_coin_name(int k) { return name_of(d->money[0], 11, 7, k); }

// The fields a member shows (ids), in order
int ed_list(const party::Character& c, uint8_t* out)
{
    int n = 0;
    for (int s = 0; s < 6; ++s) out[n++] = static_cast<uint8_t>(kEdStat + s);
    if (!ed->game) out[n++] = kEdStr00;
    out[n++] = kEdHp;
    out[n++] = kEdHpMax;
    out[n++] = kEdExp;
    for (int k = 0; k < 8; ++k)
        if (c.level(k) > 0) out[n++] = static_cast<uint8_t>(kEdLevel + k);
    for (int k = 0; k < 7; ++k)
        if (ed_coin_name(k)[0]) out[n++] = static_cast<uint8_t>(kEdCoin + k);
    out[n++] = kEdAge;
    out[n++] = kEdCond;
    return n;
}

int ed_id(const party::Character& c, int f)
{
    uint8_t ids[32];
    const int n = ed_list(c, ids);
    return f >= 0 && f < n ? ids[f] : -1;
}

// The class values follow (spell slots, thief skills, saves, the rolled hit points), then the figures
void ed_recompute(party::Character& c)
{
    if (ed->rules) create::modify_done(c, ed->rules->tables, ed->rules->facts);
    rules::recalc(c, *names, d->facts);
}

int32_t ed_get(const party::Character& c, int id)
{
    if (id < 6) return c.rec[0x10 + id * 2];             // (its own value - the in-use one follows it)
    if (id == kEdStr00) return c.rec[0x1D];
    if (id == kEdHp) return c.hp();
    if (id == kEdHpMax) return c.hp_max();
    if (id == kEdExp) return static_cast<int32_t>(c.exp() & 0x7FFFFFFF);
    if (id >= kEdLevel && id < kEdLevel + 8) return c.level(id - kEdLevel);
    if (id >= kEdCoin && id < kEdCoin + 7) return c.money(id - kEdCoin);
    if (id == kEdAge) return c.age();
    if (id == kEdCond) return c.health();
    return 0;
}

void ed_put(party::Character& c, int id, int32_t v)
{
    uint8_t* r = c.rec;
    if (id < 6) {
        r[0x10 + id * 2] = r[0x11 + id * 2] = static_cast<uint8_t>(v);
    } else if (id == kEdStr00) {
        r[0x1C] = r[0x1D] = static_cast<uint8_t>(v);
    } else if (id == kEdHp) {
        r[0x1A4] = static_cast<uint8_t>(v);
    } else if (id == kEdHpMax) {
        const bool full = r[0x1A4] == r[0x78];      // (at full: stays at full, as Modify's)
        r[0x78] = static_cast<uint8_t>(v);
        if (full || r[0x1A4] > r[0x78]) r[0x1A4] = r[0x78];
    } else if (id == kEdExp) {
        for (int i = 0; i < 4; ++i) r[0x127 + i] = static_cast<uint8_t>(static_cast<uint32_t>(v) >> (8 * i));
    } else if (id >= kEdLevel && id < kEdLevel + 8) {
        r[0x109 + id - kEdLevel] = static_cast<uint8_t>(v);
    } else if (id >= kEdCoin && id < kEdCoin + 7) {
        r[0xFB + (id - kEdCoin) * 2] = static_cast<uint8_t>(v);
        r[0xFC + (id - kEdCoin) * 2] = static_cast<uint8_t>(v >> 8);
    } else if (id == kEdAge) {
        r[0x76] = static_cast<uint8_t>(v);
        r[0x77] = static_cast<uint8_t>(v >> 8);
    } else if (id == kEdCond) {
        r[0x195] = static_cast<uint8_t>(v);
        // (back to Okay: at least a hit point, and in the party again)
        if (v == party::Okay && r[0x1A4] == 0) r[0x1A4] = 1;
    }
}

// A stat or the maximum hit points a step by the game's own Modify routine (game limits)
bool ed_game_step(party::Character& c, int id, int dir)
{
    const party::Character was = c;
    if (id < 6) {
        // (a step counts only when the stat itself moves - its own value, and Strength's own 18/xx: Modify writes the
        // in-use bytes too, so a member whose in-use Strength differs from its own (a spell, a girdle) had a "step"
        // that changed nothing shown - Tom, 2026-12-12: Demeltina's + lit at her 18/50)
        const auto key = [id](const party::Character& m) {
            // (the bytes the editor shows: the stat's own value, the 18/xx as ed_shown reads it)
            return id == 0 ? m.rec[0x10] * 256 + m.rec[0x1D] : static_cast<int>(m.rec[0x10 + id * 2]);
        };
        const int before = key(c);
        create::modify_stat(c, ed->rules->tables, ed->rules->facts, id, dir);
        // (Modify works from the in-use value: when that was apart, the first call only brings it into line - a
        // second goes on from there)
        if (key(c) == before) create::modify_stat(c, ed->rules->tables, ed->rules->facts, id, dir);
        if (key(c) == before) {
            c = was;
            return false;
        }
        return true;
    }
    create::modify_hp(c, ed->rules->tables, ed->rules->facts, dir);
    return memcmp(was.rec, c.rec, party::kRecordSize) != 0;
}

// No limits' room under each storage (Tom: "drop back ... to give some room")
constexpr int32_t kEdMostHp = 225, kEdMostWord = 60000, kEdMostExp = 2000000000;

// The greatest age the member's race may reach before a fight's end takes them (Secret, Darkness, Treasures -
// old_age_begin's test; 0: the game has none)
int ed_most_age(const party::Character& ch)
{
    const int race = secret_files() ? (party::race_from_secret(ch.ext[party::kExtRace]) == ch.rec[0x74]
                                           ? ch.ext[party::kExtRace] : party::race_to_secret(ch.rec[0x74]))
                                    : party::darkness_byte(ch.rec, ch.ext, ch.n_items, 0xAD);
    return race >= 0 && race < 8 ? d->tr_max_age[race] : 0;
}

// The field's bounds
void ed_bounds(const party::Character& c, int id, int32_t& lo, int32_t& hi)
{
    const bool game = ed->game && ed->rules;
    // No limits (Tom, 2026-11-30, after the limits tests): what the games' own tables cover - stats 3-25,
    // Strength's 18/xx 0-100, levels to the game's last, experience to 2,000,000,000 - and room left under
    // each number's storage for what the game adds itself (Aid's hit points, a hoard's coins): hit points
    // 225 of a byte's 255, coins 60,000 of a word's 65,535, age the race's greatest (or 60,000)
    lo = 0;
    hi = kEdMostHp;
    if (id < 6) lo = 3, hi = 25;
    if (id == kEdStr00) hi = 100;
    if (id == kEdExp) hi = kEdMostExp;
    if (id >= kEdCoin && id < kEdCoin + 7) hi = kEdMostWord;
    if (id == kEdAge) {
        // (ten years under the race's greatest - past it the game's own old age takes the member at a fight's end,
        // Tom, 2026-11-30's tests: a fight's ageing - Haste, a curse - mustn't take them, and
        // the game's "growing old" warning starts there)
        const int most = ed_most_age(c);
        hi = most > 10 ? most - 10 : kEdMostWord;
    }
    if (id >= kEdLevel && id < kEdLevel + 8) lo = 1, hi = ed->rules ? ed->rules->tables.top_level() : 1;
    if (id == kEdCond) hi = 8;
    if (id == kEdHp) hi = c.hp_max() < kEdMostHp ? c.hp_max() : kEdMostHp;
    // (a value already past a bound stays reachable: the bound widens to it)
    {
        const int32_t now = ed_get(c, id);
        if (id != kEdCond && now > hi) hi = now;
        if (now < lo) lo = now;
    }
    if (!game) return;
    const classes::Tables& t = ed->rules->tables;
    if (id == kEdHpMax) {
        // (Tom, 2026-11-30: a 5th-level fighter with Constitution 18 is 5 x (10 + 4) = 70 - Modify's own bound
        // is a new character's, PoolRad's adding Constitution once: 54. Least: Modify's; most: what the
        // game's training could have given at the levels the member has, every roll at its highest)
        party::Character probe = c;
        for (int k = 0; k < 400 && ed_game_step(probe, id, -1); ++k) {}
        lo = ed_get(probe, id);
        // (the rulebook's figure - Tom, 2026-12-12: the game's own training gave a multi-class 5 too few by its
        // per-level fractions, and a cleric 10 too many by Secret's two dice at 1st level; a value already past it
        // stays reachable, below)
        hi = create::hp_rule_most(c, t, ed->rules->facts);
        if (lo > ed_get(c, id)) lo = ed_get(c, id);
        if (hi < ed_get(c, id)) hi = ed_get(c, id);
    } else if (id < 6) {
        // (what Modify's steps reach from here, down and up)
        party::Character probe = c;
        for (int k = 0; k < 400 && ed_game_step(probe, id, -1); ++k) {}
        lo = ed_get(probe, id);
        probe = c;
        for (int k = 0; k < 400 && ed_game_step(probe, id, 1); ++k) {}
        hi = ed_get(probe, id);
        if (lo > ed_get(c, id)) lo = ed_get(c, id);
        if (hi < ed_get(c, id)) hi = ed_get(c, id);
    } else if (id >= kEdLevel && id < kEdLevel + 8) {
        hi = t.top_level();
        if (hi < c.level(id - kEdLevel)) hi = c.level(id - kEdLevel);
    } else if (id == kEdExp) {
        int32_t most = 0;
        // (the most any of its classes' tables asks - past a class's last level they read 0 or less)
        for (int k = 0; k < 8; ++k)
            if (c.level(k) > 0)
                for (int l = 1; l < t.top_level(); ++l) {
                    const int32_t e = t.exp_needed(k, l, &c);
                    if (e > most && e < 0x7FFFFFFF) most = e;
                }
        if (most > 0) hi = most;
        if (hi < ed_get(c, id)) hi = ed_get(c, id);
    }
}

void ed_label(int id, char* out, size_t cap)
{
    static const char* const kStat[6] = {"Strength", "Intelligence", "Wisdom", "Dexterity", "Constitution", "Charisma"};
    static const char* const kCls[8] = {"Cleric", "Druid", "Fighter", "Paladin", "Ranger", "Magic-User", "Thief", "Monk"};
    if (id < 6) snprintf(out, cap, "%s", kStat[id]);
    else if (id == kEdStr00) snprintf(out, cap, "Strength 18/xx");
    else if (id == kEdHp) snprintf(out, cap, "Hit Points");
    else if (id == kEdHpMax) snprintf(out, cap, "Most Hit Points");
    else if (id == kEdExp) snprintf(out, cap, "Experience");
    else if (id >= kEdLevel && id < kEdLevel + 8) {
        const int k = id - kEdLevel;
        snprintf(out, cap, "%s Level", k == 7 && (krynn_rules() || hl()) ? "Knight" : kCls[k]);
    } else if (id >= kEdCoin && id < kEdCoin + 7) {
        snprintf(out, cap, "%s", ed_coin_name(id - kEdCoin));
        // (the games' own words are capitals: "GOLD" - shown as a word)
        for (size_t i = 1; out[i]; ++i)
            if (out[i] >= 'A' && out[i] <= 'Z' && out[i - 1] != ' ') out[i] = static_cast<char>(out[i] + 32);
    } else if (id == kEdAge) snprintf(out, cap, "Age");
    else snprintf(out, cap, "Condition");
}

void ed_shown(const party::Character& c, int id, char* out, size_t cap)
{
    const int32_t v = ed_get(c, id);
    if (id == 0 && ed->game && v == 18 && c.rec[0x1D] > 0) {
        if (c.rec[0x1D] >= 100) snprintf(out, cap, "18/00");
        else snprintf(out, cap, "18/%02d", c.rec[0x1D]);
        return;
    }
    if (id == kEdCond) {
        static const char* const kHealth[9] = {"Okay", "Animated", "Gone", "Running", "Unconscious", "Dying",
                                               "Dead", "Stoned", "Gone"};
        const char* w = v >= 0 && v < 9 ? name_of(d->health[0], 13, 9, v) : "";
        snprintf(out, cap, "%s", w[0] ? w : v >= 0 && v < 9 ? kHealth[v] : "?");
        for (size_t i = 1; out[i]; ++i)
            if (out[i] >= 'A' && out[i] <= 'Z' && out[i - 1] != ' ') out[i] = static_cast<char>(out[i] + 32);
        return;
    }
    // (thousands apart: 1,250,000)
    char digits[16];
    snprintf(digits, sizeof digits, "%ld", static_cast<long>(v));
    const int n = static_cast<int>(strlen(digits));
    size_t o = 0;
    for (int i = 0; i < n && o + 2 < cap; ++i) {
        out[o++] = digits[i];
        if ((n - 1 - i) % 3 == 0 && i < n - 1 && o + 2 < cap) out[o++] = ',';
    }
    out[o] = 0;
}

// ---- The session

bool ed_begin()
{
    if (!CYD_CHAR_EDITOR || !cheats_ready() || !pt || pt->count <= 0) return false;
    ed_end_session(true);
    ed = new (std::nothrow) EdState;
    if (!ed) return false;
    make_room(16, "the Character Editor");
    ed->undo = new (std::nothrow) party::Character[pt->count];
    if (!ed->undo) {
        delete ed;
        ed = nullptr;
        return false;
    }
    ed->undo_n = pt->count;
    for (int i = 0; i < pt->count; ++i) ed->undo[i] = pt->m[i];
    if (!load_rules(ed->rules)) ed->rules = nullptr;       // (no tables: game limits on the storage's only)
    ed->keep_hp = create::g_modify_keep_hp;
    create::g_modify_keep_hp = 0;
    memlog::note("character editor open");
    plat::log("[play] character editor: %d members, rule tables %s\n", pt->count, ed->rules ? "read" : "missing");
    return true;
}

void ed_end_session(bool keep)
{
    if (!ed) return;
    if (!keep && pt)
        for (int i = 0; i < ed->undo_n && i < pt->count; ++i) pt->m[i] = ed->undo[i];
    if (pt)
        for (int i = 0; i < pt->count; ++i) rules::recalc(pt->m[i], *names, d->facts);
    // (the game screen's party list as the party is now - cheat_end's)
    if (cv && pt && pt->count && screen == Screen::Game && bigpic < 0 && (vm->get(0x4BE6) || pool_overland()))
        draw_party(*cv, 17);
    create::g_modify_keep_hp = ed->keep_hp;
    delete[] ed->undo;
    delete ed->rules;
    free(ed->view);
    plat::log("[play] character editor closed (%s)\n", keep ? "kept" : "undone");
    delete ed;
    ed = nullptr;
    bundle_gc();
}

bool ed_step(int m, int f, int dir)
{
    party::Character* c = ed_ch(m);
    if (!c) return false;
    const int id = ed_id(*c, f);
    if (id < 0) return false;
    if (ed->game && ed->rules && id < 6) {
        if (!ed_game_step(*c, id, dir < 0 ? -1 : 1)) return false;
        ed_recompute(*c);
        return true;
    }
    int32_t lo, hi;
    ed_bounds(*c, id, lo, hi);
    const int32_t v = ed_get(*c, id), nv = v + (dir < 0 ? -1 : 1);
    if (nv < lo || nv > hi) return false;
    ed_put(*c, id, nv);
    ed_recompute(*c);
    return true;
}

bool ed_set(int m, int f, int32_t v)
{
    party::Character* c = ed_ch(m);
    if (!c) return false;
    const int id = ed_id(*c, f);
    if (id < 0) return false;
    int32_t lo, hi;
    ed_bounds(*c, id, lo, hi);
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    if (ed->game && ed->rules && id < 6) {
        // (the game's own steps to it - Strength passes 18/xx on its way, and stops at 18 going down)
        for (int k = 0; k < 400 && ed_get(*c, id) != v; ++k)
            if (!ed_game_step(*c, id, ed_get(*c, id) < v ? 1 : -1)) break;
        ed_recompute(*c);
        return ed_get(*c, id) == v;
    }
    ed_put(*c, id, v);
    ed_recompute(*c);
    return true;
}

// ---- Items

bool ed_ready(party::Character& c, int i, char* why, size_t cap)
{
    uint8_t* r = c.items[i];
    const items::Item it{r};
    if (why && cap) why[0] = 0;
    if (it.readied()) {
        if (it.cursed() && ed->game) {
            if (why) snprintf(why, cap, "%s", d->w_cursed);
            return false;
        }
        r[0x34] = 0;
        rules::worn(c, i, false);
        rules::recalc(c, *names, d->facts);
        return true;
    }
    const items::TypeInfo& ti = names->type(it.type());
    int other = -1;
    if (ti.slot <= 8) other = items::readied_in(c.items, c.n_items, *names, ti.slot);
    if (ti.slot == 9) {
        int k = 0;
        for (int j = 0; j < c.n_items; ++j)
            if (items::Item{c.items[j]}.readied() && names->type(items::Item{c.items[j]}.type()).slot == 9) {
                ++k;
                other = j;
            }
        if (k < 2) other = -1;
    }
    if (it.type() == d->facts.arrow || it.type() == d->facts.quarrel)
        for (int j = 0; j < c.n_items; ++j)
            if (j != i && items::Item{c.items[j]}.readied() && items::Item{c.items[j]}.type() == it.type()) other = j;
    if (ed->game && (c.rec[0x12B] & ti.classes) == 0) {
        if (why) snprintf(why, cap, "%s", d->w_wrong);
        return false;
    }
    if (other >= 0) {
        char nm[48];
        names->name(items::Item{c.items[other]}, nm, sizeof nm);
        if (why) snprintf(why, cap, "%s%s", d->w_already, nm);
        return false;
    }
    if (c.rec[0x185] + ti.hands > 2) {
        if (why) snprintf(why, cap, "%s", d->w_hands);
        return false;
    }
    r[0x34] = 1;
    rules::worn(c, i, true);
    rules::recalc(c, *names, d->facts);
    return true;
}

// ---- An item's magic bonus (Tom, 2026-11-30: "turning Plate Mail into Plate Mail +5"): weapons, shields, armour
bool ed_bonus_ok(const uint8_t* r)
{
    const uint8_t slot = names->type(r[0x2E]).slot;
    // (arrows and quarrels too - Tom, 2026-12-08: "You should be able to add magical plusses to arrows ... The magical
    // enhancement buttons are missing": they go in the quiver's slot, not the weapon's, and had been left out; the
    // games have Arrows +1 / +2 of their own)
    if (r[0x2E] == d->facts.arrow || r[0x2E] == d->facts.quarrel) return true;
    // (and anything whose magic bonus is its armour class - a Ring of Protection, a cloak, bracers: Tom, 2026-12-12, "The
    // Ring of Protection's magical bonus is not editable when it should be")
    return !bundle::is(r) && (slot == items::kSlotWeapon || slot == 1 || slot == items::kSlotArmour ||
                              names->type(r[0x2E]).ac > 0x7F);
}

// The game's name word that reads exactly "+n" / "-n" (0: none - the plus can't be named, so isn't offered)
int ed_plus_word(int v)
{
    char want[8];
    snprintf(want, sizeof want, "%+d", v);
    for (int i = 1; i < items::kWords; ++i)
        if (strcmp(names->word(i), want) == 0) return i;
    return 0;
}

bool ed_is_plus_word(int w)
{
    const char* t = w > 0 ? names->word(w) : "";
    if ((t[0] != '+' && t[0] != '-') || !isdigit(static_cast<unsigned char>(t[1]))) return false;
    for (const char* q = t + 1; *q; ++q)
        if (!isdigit(static_cast<unsigned char>(*q))) return false;
    return true;
}

// Secret's stored name (a Pascal string at 0x00): its "+n" / "-n" put right, added at the end, or taken out
void ed_stored_plus(uint8_t* r, int v)
{
    char name[64];
    const int n = r[0] < 0x2D ? r[0] : 0x2D;
    memcpy(name, r + 1, static_cast<size_t>(n));
    name[n] = 0;
    // (the plus word: a space, + or -, digits, then the end or a space)
    char* at = nullptr;
    for (char* q = name; *q; ++q)
        if ((q == name || q[-1] == ' ') && (*q == '+' || *q == '-') && isdigit(static_cast<unsigned char>(q[1]))) {
            char* e = q + 1;
            while (isdigit(static_cast<unsigned char>(*e))) ++e;
            if (*e == 0 || *e == ' ') {
                at = q;
                break;
            }
        }
    char out[96];
    char word[8] = "";
    if (v) snprintf(word, sizeof word, "%+d", v);
    if (at) {
        char* e = at + 1;
        while (isdigit(static_cast<unsigned char>(*e))) ++e;
        *at = 0;
        if (v) snprintf(out, sizeof out, "%s%s%s", name, word, e);
        else {
            size_t l = strlen(name);
            while (l && name[l - 1] == ' ') name[--l] = 0;
            snprintf(out, sizeof out, "%s%s", name, e);
        }
    } else if (v) {
        snprintf(out, sizeof out, "%s %s", name, word);
    } else {
        snprintf(out, sizeof out, "%s", name);
    }
    size_t l = strlen(out);
    if (l > 0x2D) l = 0x2D;
    r[0] = static_cast<uint8_t>(l);
    memcpy(r + 1, out, l);
}

bool ed_plus(party::Character& c, int k, int dir, char* why, size_t cap)
{
    uint8_t* r = c.items[k];
    if (!ed_bonus_ok(r)) {
        if (why && cap) snprintf(why, cap, "Only a weapon, arrows or quarrels, armour, a shield or a protection item has a magic bonus to change.");
        return false;
    }
    const int lo = ed->game ? -5 : -9, hi = ed->game ? 5 : 9;
    const int was = static_cast<int8_t>(r[0x32]);
    int v = was;
    for (;;) {
        v += dir;
        if (v < lo || v > hi) {
            if (why && cap)
                snprintf(why, cap, "%s", dir > 0 ? (ed->game ? "+5 is the most the games give (Game's Limits off goes on)."
                                                             : "No higher bonus the game can name.")
                                                 : (ed->game ? "-5 is the least the games give (Game's Limits off goes on)."
                                                             : "No lower bonus the game can name."));
            return false;
        }
        if (v == 0 || names->stored_names || ed_plus_word(v)) break;
    }
    const bool on = r[0x34] != 0;
    if (on) rules::worn(c, k, false);
    r[0x32] = static_cast<uint8_t>(static_cast<int8_t>(v));
    // (a protection item's saving-throw bonus is its plus too - a Ring of Protection +2 saves at +2: kept in step
    // when it was)
    if ((names->type(r[0x2E]).ac & 0xFF) == 0x80 && static_cast<int8_t>(r[0x33]) == was)
        r[0x33] = static_cast<uint8_t>(static_cast<int8_t>(v));
    if (names->stored_names) {
        ed_stored_plus(r, v);
    } else {
        // (the name's plus word: the one there put right, or put in an empty word before the item's own - the names
        // read word 3, 2, 1: "Long Sword" "+2" "Flame Tongue")
        int at = 0;
        for (int i = 1; i <= 3 && !at; ++i)
            if (ed_is_plus_word(r[0x2E + i])) at = i;
        if (!at && v) at = !r[0x30] ? 2 : !r[0x2F] ? 1 : 0;
        if (at) r[0x2E + at] = static_cast<uint8_t>(v ? ed_plus_word(v) : 0);
    }
    if (on) rules::worn(c, k, true);
    rules::recalc(c, *names, d->facts);
    return true;
}

bool ed_item_act(int m, int k, ItemAct a, char* why, size_t cap)
{
    party::Character* c = ed_ch(m);
    if (why && cap) why[0] = 0;
    if (!c || k < 0 || k >= c->n_items) return false;
    uint8_t* r = c->items[k];
    switch (a) {
    case ItemAct::Ready:
        return ed_ready(*c, k, why, cap);
    case ItemAct::Remove:
        if (r[0x34]) {
            r[0x34] = 0;
            rules::worn(*c, k, false);
        }
        rules::remove_item(*c, k);
        rules::recalc(*c, *names, d->facts);
        return true;
    case ItemAct::Identify:
        r[0x35] &= 0xF8;
        return true;
    case ItemAct::Uncurse:
        if (!r[0x36]) return false;
        r[0x36] = 0;
        rules::recalc(*c, *names, d->facts);
        return true;
    case ItemAct::More:
        // (a pile only: a count of 0 is a single item - a long sword never piles; 1 would make it "1 Long Sword")
        if (r[0x39] == 0) {
            if (why && cap) snprintf(why, cap, "It isn't an item that piles up.");
            return false;
        }
        if (r[0x39] >= 255) return false;
        ++r[0x39];
        rules::recalc(*c, *names, d->facts);
        return true;
    case ItemAct::Less:
        if (r[0x39] <= 1) {
            if (why && cap) snprintf(why, cap, "%s", r[0x39] ? "One is the fewest - Remove takes it away." : "It isn't an item that piles up.");
            return false;
        }
        --r[0x39];
        rules::recalc(*c, *names, d->facts);
        return true;
    case ItemAct::PlusUp:
    case ItemAct::PlusDown:
        return ed_plus(*c, k, a == ItemAct::PlusUp ? 1 : -1, why, cap);
    case ItemAct::ChargeUp:
    case ItemAct::ChargeDown: {
        const magic::Scrolls sc = scroll_facts();
        if (bundle::is(r) || !magic::usable(sc, r)) {
            if (why && cap) snprintf(why, cap, "It has no charges - only a wand, a staff or the like used for a spell.");
            return false;
        }
        if (r[0x3C] == 0) {
            if (why && cap) snprintf(why, cap, "It never runs out of charges.");
            return false;
        }
        if (a == ItemAct::ChargeUp ? r[0x3C] >= 255 : r[0x3C] <= 1) {
            if (why && cap) snprintf(why, cap, "%s", a == ItemAct::ChargeUp ? "255 is the most it holds." : "One is the fewest - Remove takes it away.");
            return false;
        }
        r[0x3C] = static_cast<uint8_t>(r[0x3C] + (a == ItemAct::ChargeUp ? 1 : -1));
        return true;
    }
    case ItemAct::Duplicate: {
        if (c->n_items >= party::kMaxItems) {
            if (why && cap) snprintf(why, cap, "No room: %d items already.", party::kMaxItems);
            return false;
        }
        uint8_t* nr = c->items[c->n_items];
        memcpy(nr, r, party::kItemSize);
        nr[0x34] = 0;                           // (not readied)
        ++c->n_items;
        rules::recalc(*c, *names, d->facts);
        return true;
    }
    }
    return false;
}

// ---- The catalogue: _CYD/<folder>/ITEMCAT.BIN - "ICT3" (ICT2 until 0.273.3: read wrongly in Darkness, Treasures, Death Knights), u16 count, then the items in name order, 17 bytes
// each (a record's 0x2E-0x3E: type, words, pluses, readied, hidden, cursed, weight, count, value, effects -
// the name is made from the words; ~5 KB in memory while it is made)

constexpr uint32_t kCatHead = 6;
constexpr int kCatRow = 17;
constexpr int kCatAt = 0x2E;

bool ed_cat_path(char* out, size_t cap)
{
    if (!d->cache_dir[0]) return false;
    snprintf(out, cap, "%s/ITEMCAT.BIN", d->cache_dir);
    return true;
}

// A magic item (or one worth listing as such): a plus, a plus against, a curse, spells / an effect, oil
bool ed_cat_magic(const uint8_t* r)
{
    return static_cast<int8_t>(r[0x32]) != 0 || r[0x33] || r[0x36] || r[0x3C] || r[0x3D] || r[0x3E] ||
           r[0x2E] == names->flask();
}

struct CatBuild {
    uint8_t* row = nullptr;
    int n = 0, cap = 0;
    // one record in (as the game's treasures hand it: not readied, identified), unless the same is in
    void add(const uint8_t* src)
    {
        uint8_t r[kCatRow];
        memcpy(r, src + kCatAt, sizeof r);
        if (!r[0] || r[0] == 0xFF) return;
        if (r[0] >= items::kTypes) return;          // (no such type: a block read the wrong way - 2026-12-08)
        // (a block that isn't a treasure's reads as nonsense: words the game hasn't, a count past any pile's)
        if (r[0x39 - kCatAt] > 100) return;
        int words = 0;
        for (int w = 1; w <= 3; ++w)
            if (r[w]) {
                if (!names->word(r[w])[0]) return;
                ++words;
            }
        if (!words) return;
        r[0x34 - kCatAt] = 0;
        r[0x35 - kCatAt] &= 0xF8;
        for (int i = 0; i < n; ++i) {
            const uint8_t* o = row + i * kCatRow;
            // (the same item: type, words, pluses, curse and effects - weight, count and value aside)
            if (memcmp(o, r, 6) == 0 && o[0x36 - kCatAt] == r[0x36 - kCatAt] && memcmp(o + 0x3C - kCatAt, r + 0x3C - kCatAt, 3) == 0)
                return;
        }
        if (n == cap) {
            const int nc = cap ? cap * 2 : 128;
            uint8_t* g = static_cast<uint8_t*>(realloc(row, static_cast<size_t>(nc) * kCatRow));
            if (!g) return;
            row = g;
            cap = nc;
        }
        memcpy(row + n * kCatRow, r, sizeof r);
        ++n;
    }
    // row i as a whole record (the bytes before 0x2E zero)
    void record(int i, uint8_t* out) const
    {
        memset(out, 0, items::kRecordSize);
        memcpy(out + kCatAt, row + i * kCatRow, kCatRow);
    }
};

__attribute__((noinline)) void ed_cat_dax(CatBuild& b)
{
    // (the DAX games' treasures: ITEMn.DAX's and MONnITM.DAX's blocks, 63-byte records - but Darkness's and
    // Treasures' monsters' items are 17-byte rows, as read_monster_items reads them, and the rows file's block 1
    // (Darkness, Treasures, Death Knights: ITEM0.DAX) is ed_cat_rows' - read as records they made "13 Club Long
    // Sword", "88 Club Leather Armors", types past the table: Tom, 2026-12-08, the armour class review)
    const char* rows_file = d->prof->items.rows_file;
    const bool monster_rows = darkness_files() && !dkk();
    for (int pass = 0; pass < 2; ++pass)
        for (int area = 0; area <= 9; ++area) {
            char name[16];
            snprintf(name, sizeof name, pass ? "MON%dITM.DAX" : "ITEM%d.DAX", area);
            const bool rows = pass == 1 && monster_rows;
            plat::File f;
            if (!open_dax(name, f)) continue;
            {
                plat::FileSource src(f);
                for (int e = 0; e < d->idx.count; ++e) {
                    if (!pass && rows_file && d->idx.entries[e].id == 1 && strcasecmp(name, rows_file) == 0) continue;
                    dax::RleReader r(src, d->idx, d->idx.entries[e]);
                    uint8_t rec[items::kRecordSize];
                    if (rows) {
                        uint8_t row[kCatRow];
                        while (r.read(row, sizeof row) == sizeof row) {
                            memset(rec, 0, sizeof rec);
                            memcpy(rec + kCatAt, row, sizeof row);
                            b.add(rec);
                        }
                    } else {
                        while (r.read(rec, sizeof rec) == sizeof rec) b.add(rec);
                    }
                }
            }
            f.close();
        }
}

__attribute__((noinline)) void ed_cat_rows(CatBuild& b)
{
    // (Darkness-type games: the rows file's block 1, 17 bytes a row - dk_add_rows')
    const auto& pi = d->prof->items;
    if (!pi.rows_file) return;
    plat::File f;
    if (!open_dax(pi.rows_file, f)) return;
    const dax::Entry* e = d->idx.find(1);
    if (e) {
        plat::FileSource src(f);
        dax::RleReader r(src, d->idx, *e);
        uint8_t row[17];
        while (r.read(row, 17) == 17) {
            if (row[0] == 0xFF) continue;
            uint8_t it[items::kRecordSize] = {};
            memcpy(it + kCatAt, row, 17);
            b.add(it);
        }
    }
    f.close();
}

__attribute__((noinline)) void ed_cat_queen(CatBuild& b)
{
    // (the Dark Queen: ITEM.DAT, 17-byte rows)
    plat::File f;
    if (!open_hl("ITEM.DAT", f)) return;
    {
        plat::FileSource src(f);
        uint8_t row[17];
        for (uint32_t at = 0; src.read_at(at, row, 17) == 17; at += 17) {
            if (row[0] == 0xFF) continue;
            uint8_t it[items::kRecordSize];
            party::queen_item_in(row, it);
            b.add(it);
        }
    }
    f.close();
}

// An item's words for the A-Z order: a leading count and plus left out ("10 Arrows +1", "+2 Two-Handed Sword")
const char* ed_cat_words(const char* t)
{
    for (;;) {
        const char* q = t;
        if (*q == '+' || *q == '-') ++q;
        const char* digits = q;
        while (*q >= '0' && *q <= '9') ++q;
        if (q == digits || *q != ' ') return t;
        t = q + 1;
    }
}

// The catalogue there, in this version's form
bool ed_cat_file_ok(const char* path)
{
    plat::File f = plat::open(path, "r");
    if (!f) return false;
    uint8_t head[kCatHead] = {};
    const bool ok = f.read(head, kCatHead) == static_cast<int>(kCatHead) && !memcmp(head, "ICT3", 4);
    f.close();
    return ok;
}
bool ed_cat_ready()
{
    char path[200];
    return ed_cat_path(path, sizeof path) && ed_cat_file_ok(path);
}

// Made by the card scan only (play::prepare_game - Tom's rule: nothing made on demand)
bool ed_cat_make()
{
    char path[200];
    if (!ed_cat_path(path, sizeof path) || !names) return false;
    if (ed_cat_file_ok(path)) return true;     // (made before: kept)
    CatBuild b;
    if (hl()) {
        ed_cat_queen(b);
    } else {
        ed_cat_rows(b);
        ed_cat_dax(b);
    }
    // (records without a name of their own - the games' blanks - left out)
    {
        int kept = 0;
        for (int i = 0; i < b.n; ++i) {
            uint8_t r[items::kRecordSize];
            char nm[48];
            b.record(i, r);
            names->name(items::Item{r}, nm, sizeof nm, true);
            const char* w = nm;
            while (*w == ' ' || (*w >= '0' && *w <= '9')) ++w;
            if (!*w) continue;
            if (kept != i) memcpy(b.row + kept * kCatRow, b.row + i * kCatRow, kCatRow);
            ++kept;
        }
        b.n = kept;
    }
    if (!b.n) {
        free(b.row);
        return false;
    }
    // (by name, A-Z)
    uint16_t* order = static_cast<uint16_t*>(malloc(sizeof(uint16_t) * static_cast<size_t>(b.n)));
    bool ok = order != nullptr;
    if (ok) {
        for (int i = 0; i < b.n; ++i) order[i] = static_cast<uint16_t>(i);
        std::sort(order, order + b.n, [&](uint16_t x, uint16_t y) {
            uint8_t rx[items::kRecordSize], ry[items::kRecordSize];
            char a[48], c2[48];
            b.record(x, rx);
            b.record(y, ry);
            names->name(items::Item{rx}, a, sizeof a, true);
            names->name(items::Item{ry}, c2, sizeof c2, true);
            const int k = strcmp(ed_cat_words(a), ed_cat_words(c2));
            return k ? k < 0 : strcmp(a, c2) < 0;
        });
        plat::mkdir(d->cache_dir);
        plat::File f = plat::open(path, "w");
        ok = static_cast<bool>(f);
        if (ok) {
            const uint8_t head[kCatHead] = {'I', 'C', 'T', '3', static_cast<uint8_t>(b.n), static_cast<uint8_t>(b.n >> 8)};
            ok = f.write(head, kCatHead) == kCatHead;
            for (int i = 0; ok && i < b.n; ++i) ok = f.write(b.row + order[i] * kCatRow, kCatRow) == kCatRow;
            f.close();
            if (!ok) plat::remove(path);
        }
    }
    plat::log("[play] item catalogue: %d items%s\n", b.n, ok ? "" : " (not written)");
    {
        char line[48];
        snprintf(line, sizeof line, "item catalogue: %d items%s", b.n, ok ? "" : " (not written)");
        memlog::note(line);
    }
    free(order);
    free(b.row);
    return ok;
}

// The catalogue's item `place` as a whole record
bool ed_cat_read(int place, uint8_t* r)
{
    static_assert(sizeof(EdState::page) == EdState::kPageRows * kCatRow, "the page: rows of the catalogue's size");
    if (!ed || place < 0) return false;
    memset(r, 0, items::kRecordSize);
    if (ed->page_at < 0 || place < ed->page_at || place >= ed->page_at + ed->page_n) {
        char path[200];
        if (!ed_cat_path(path, sizeof path)) return false;
        plat::File f = plat::open(path, "r");
        if (!f) return false;
        const int first = place - place % EdState::kPageRows;
        int got = 0;
        if (f.seek(kCatHead + static_cast<uint32_t>(first) * kCatRow)) got = f.read(ed->page, sizeof ed->page);
        f.close();
        ed->page_n = got > 0 ? got / kCatRow : 0;
        ed->page_at = ed->page_n ? first : -1;
        if (place >= first + ed->page_n) return false;
    }
    memcpy(r + kCatAt, ed->page + (place - ed->page_at) * kCatRow, kCatRow);
    return true;
}

int ed_cat_open(bool magic_only)
{
    if (!ed || !ed_cat_ready()) return 0;      // (not made: the scan makes it - Rescan Card)
    char path[200];
    ed_cat_path(path, sizeof path);
    plat::File f = plat::open(path, "r");
    if (!f) return 0;
    {
        plat::FileSource src(f);
        uint8_t head[kCatHead];
        ed->cat_n = src.read_at(0, head, kCatHead) == kCatHead && !memcmp(head, "ICT3", 4) ? head[4] | head[5] << 8 : 0;
        ed->page_at = -1;
        free(ed->view);
        ed->view = static_cast<uint16_t*>(malloc(sizeof(uint16_t) * static_cast<size_t>(ed->cat_n ? ed->cat_n : 1)));
        ed->view_n = 0;
        uint8_t r[items::kRecordSize] = {};
        for (int i = 0; ed->view && i < ed->cat_n; ++i)
            if (src.read_at(kCatHead + static_cast<uint32_t>(i) * kCatRow, r + kCatAt, kCatRow) == kCatRow &&
                (!magic_only || ed_cat_magic(r)))
                ed->view[ed->view_n++] = static_cast<uint16_t>(i);
    }
    f.close();
    return ed->view_n;
}

bool ed_cat_name(int k, char* out, size_t cap)
{
    out[0] = 0;
    if (!ed || !ed->view || k < 0 || k >= ed->view_n) return false;
    uint8_t r[items::kRecordSize];
    if (!ed_cat_read(ed->view[k], r)) return false;
    names->name(items::Item{r}, out, cap, true);
    return true;
}

int ed_cat_find(char letter)
{
    if (!ed || !ed->view) return -1;
    if (letter >= 'a' && letter <= 'z') letter = static_cast<char>(letter - 32);
    // (the list is in name order - ed_cat_make: a bisection for the first name at or past the letter; a name read
    // costs a page of the file at most, not a pass down the list)
    auto first_of = [&](int k) {
        char nm[48];
        if (!ed_cat_name(k, nm, sizeof nm)) return static_cast<char>(0);
        char c = ed_cat_words(nm)[0];
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        return c;
    };
    int lo = 0, hi = ed->view_n;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (first_of(mid) < letter) lo = mid + 1;
        else hi = mid;
    }
    return lo < ed->view_n && first_of(lo) == letter ? lo : -1;
}

bool ed_cat_add(int m, int k, char* why, size_t cap)
{
    party::Character* c = ed_ch(m);
    if (why && cap) why[0] = 0;
    if (!c || !ed->view || k < 0 || k >= ed->view_n) return false;
    if (c->n_items >= party::kMaxItems) {
        if (why) snprintf(why, cap, "No room: %d items already.", party::kMaxItems);
        return false;
    }
    // (through rules::add_item as any item a member gets: Magic Items' Flame Tongue and Auto-Identify apply -
    // the record copied in raw kept PoolRad's sword the original's with the rule on; 2026-12-05)
    uint8_t r[items::kRecordSize];
    if (!ed_cat_read(ed->view[k], r) || !rules::add_item(*c, r)) return false;
    rules::recalc(*c, *names, d->facts);
    return true;
}
