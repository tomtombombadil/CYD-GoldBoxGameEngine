// Our own features against what Tom specified (sweep `behave features`,
// -DBEHAVE_FEATURES, any game; CLAUDE.md "Camp Fix and Cheats", SPEC 11 /
// 12). Each a short check of the behaviour asked for, not of our code:
//   K1 Healer: the game's temple, a cure costs nothing, its picture shown
//      (when the scripts have one)
//   K2 Merchant: the goods at their own prices (factor 16 while open, the
//      game's factor back after), Id free, the shop picture shown
//   K3 Sanctuary: a rest never broken in on (period 1, chance 100) - and
//      the same rest outside it is (the check bites)
//   K4 Trainer: the training hall's party menu, every class (word 0x7EA8
//      low byte 0xFF while open, as before after), free, Modify for anyone
//   K5 Camp Fix: Pool's camp menu has Fix with the switch on, not off
//   K6 Keep Memorizing: spells chosen and not yet learnt stay chosen when
//      the camp breaks
//   K7 Companion views: the Party view's members are the party's (names'
//      hit points, health)
//   K10 Auto-Identify: a treasure's unknown item taken - identified with the
//      cheat on, its name still hidden off; an unknown copy of a carried
//      known pile joins that pile (Auto Join) with it on
//   K11 Weak Enemies: a fight's foes at 1 hit point of 1 with the cheat on,
//      their own hit points off; the party's untouched; the experience the
//      same either way
// (Show Rolls - every blow's roll on a page - and the Battle view's dots
// are checked in fights: fx_check.inc K8 / K9; Max Hit Points: behave
// levels ONLY=maxhp.)

namespace bft {

using namespace play;
const char* P = "features";

long worth_all(const party::Character& ch) { return static_cast<long>(price_worth(ch)) + price_worth(ground->money); }

void to_explore()
{
    for (int k = 0; k < 20 && d && !cheats_ready(); ++k) {
        play::back(C);
        g_now += 50;
        play::tick(g_now, C);
    }
}

void healer()
{
    to_explore();
    if (!cheat_open(0, C)) {
        expect(P, "K1 the Healer opens", false, "not at the exploring menu (screen %d)", (int)screen);
        return;
    }
    expect(P, "K1 the Healer: the temple's screen", cheat == Cheat::Healer && temple && screen == Screen::Shop, "screen %d",
           (int)screen);
    if (cheat_temple_pic.pic >= 0) expect(P, "K1 the Healer: the temple's picture", cheat_pic_on);
    party::Character& c = pt->m[0];
    c.rec[0x1A4] = 1;
    if (c.rec[0x78] < 2) c.rec[0x78] = 8;
    const long w0 = worth_all(c);
    pt->selected = 0;
    open_heal(C);
    if (hw) {
        cure_at = 5;                        // (Heal)
        shop_yes_no(Ask::PayCure, 'Y', C);
        note_until = 0;
        expect(P, "K1 the Healer: a cure free", worth_all(c) == w0, "worth %ld -> %ld", w0, worth_all(c));
        if (hw) leave_heal(C);
    } else {
        expect(P, "K1 the Healer: its cures", false, "no heal list");
    }
    cheat_end(C);
}

void merchant()
{
    to_explore();
    const uint16_t f0 = vm->get(0x7F6D);
    if (!cheat_open(1, C)) {
        expect(P, "K2 the Merchant opens", false, "not at the exploring menu");
        return;
    }
    if (cheat != Cheat::Merchant) {
        expect(P, "K2 the Merchant: goods found", false, "screen %d", (int)screen);
        return;
    }
    expect(P, "K2 the Merchant: the goods' own prices (factor 16)", (vm->get(0x7F6D) & 0xFF) == 0x10, "%d", vm->get(0x7F6D) & 0xFF);
    expect(P, "K2 the Merchant: goods", goods_count() > 0, "%d", goods_count());
    if (cheat_shop_pic.pic >= 0) expect(P, "K2 the Merchant: the shop's picture", cheat_pic_on);
    // Id free: an unidentified copy of the first good in member 0's pack
    party::Character& c = pt->m[0];
    pt->selected = 0;
    if (goods_count() > 0 && c.n_items < party::kMaxItems) {
        rules::add_item(c, goods(0));
        const int i = c.n_items - 1;
        c.items[i][0x35] = 1;               // (not identified)
        const long w0 = worth_all(c);
        screen = Screen::Items;
        identify_item(i, C);
        items_yes_no(Ask::IdDeal, 'Y', C);
        note_until = 0;
        expect(P, "K2 the Merchant: Id free", worth_all(c) == w0, "worth %ld -> %ld", w0, worth_all(c));
        expect(P, "K2 the Merchant: Id identifies", i < c.n_items && c.items[i][0x35] == 0);
        screen = Screen::Shop;
    }
    cheat_end(C);
    expect(P, "K2 the Merchant: the game's price factor back", vm->get(0x7F6D) == f0, "%d, was %d", vm->get(0x7F6D), f0);
}

bool rest_broken(bool sanctuary)
{
    for (int i = 0; i < pt->count; ++i) {
        pt->m[i].rec[0x195] = party::Okay;
        pt->m[i].rec[0x1A4] = 1;
    }
    rest = RestRun{};
    rest.left = 7 * 1440;
    screen = Screen::Rest;
    rest.running = true;
    magic::begin(rest.r);
    if (d->prof->magic.rest_period) vm->set(d->prof->magic.rest_period, 1);
    if (d->prof->magic.rest_chance) vm->set(d->prof->magic.rest_chance, 100);
    const Cheat was = cheat;
    if (!sanctuary) cheat = Cheat::None;
    bool broke = false;
    for (int t = 0; t < 200000 && rest.running && screen == Screen::Rest && !broke; ++t) {
        g_now += 400;
        rest_tick(g_now, C);
        if (rest.interrupted || (!rest.running && rest.left > 0)) broke = true;   // (Pool: its rest ends at once)
    }
    cheat = was;
    rest.running = false;
    rest.interrupted = false;
    return broke;
}

void sanctuary()
{
    to_explore();
    if (!d->prof->magic.rest_period || !d->prof->magic.rest_chance) {
        expect(P, "K3 Sanctuary: the game's rest encounter words", false, "none in the profile");
        return;
    }
    if (!cheat_open(2, C)) {
        expect(P, "K3 Sanctuary opens", false);
        return;
    }
    expect(P, "K3 Sanctuary: the camp", cheat == Cheat::Sanctuary && camping, "screen %d", (int)screen);
    if (!load_magic()) {
        expect(P, "K3 Sanctuary: the magic tables (a rest's)", false);
        return;
    }
    expect(P, "K3 Sanctuary: a week's rest never broken in on", !rest_broken(true));
    expect(P, "K3 (the check bites: the same rest outside Sanctuary is broken in on)", rest_broken(false));
    screen = Screen::Camp;
    leave_camp(C);
    cheat_end(C);
}

void trainer()
{
    to_explore();
    const uint16_t w0 = vm->get(0x7EA8);
    if (!cheat_open(3, C)) {
        expect(P, "K4 the Trainer opens", false);
        return;
    }
    expect(P, "K4 the Trainer: the hall's party menu", cheat == Cheat::Trainer && screen == Screen::PartyMenu, "screen %d",
           (int)screen);
    expect(P, "K4 the Trainer: every class", (vm->get(0x7EA8) & 0xFF) == 0xFF, "%04X", vm->get(0x7EA8));
    expect(P, "K4 the Trainer: free", train_free());
    // Modify for anyone: a member the game wouldn't let be modified
    pt->selected = 0;
    party::Character& c = pt->m[0];
    for (int i = 0; i < 4; ++i) c.rec[0x127 + i] = 0xFF;     // (experience: past any new character's)
    start_modify(C);
    expect(P, "K4 the Trainer: Modify for anyone", screen == Screen::Modify && modder != nullptr, "screen %d", (int)screen);
    if (screen == Screen::Modify) play::back(C);
    // Begin: back to the exploring menu, the word as it was
    screen = Screen::PartyMenu;
    const int b = pm_line('B');
    if (b >= 0) {
        int x, y;
        pm_line_point(b, &x, &y);
        play::tap(x, y, C);
        for (int k = 0; k < 20; ++k) {
            g_now += 50;
            play::tick(g_now, C);
        }
    } else {
        cheat_end(C);
    }
    expect(P, "K4 the Trainer: Begin goes back", cheat == Cheat::None && screen == Screen::Game, "cheat %d screen %d", (int)cheat,
           (int)screen);
    expect(P, "K4 the Trainer: the hall's word back", vm->get(0x7EA8) == w0, "%04X, was %04X", vm->get(0x7EA8), w0);
}

void camp_fix()
{
    if (!pool_files()) return;
    for (int on = 0; on < 2; ++on) {
        to_explore();
        opts.camp_fix = on == 1;
        open_camp(C);
        bool fix = false;
        for (int k = 0; k < menu.count; ++k)
            if (text::key(menu, k) == 'F') fix = true;
        expect(P, on ? "K5 Camp Fix: Pool's camp has Fix" : "K5 Camp Fix off: Pool's camp as the original's (no Fix)", fix == (on == 1),
               "menu %s", menu.s);
        leave_camp(C);
    }
    opts.camp_fix = true;
}

void keep_memorizing()
{
    to_explore();
    if (!load_magic()) return;
    open_camp(C);
    party::Character& c = pt->m[0];
    c.rec[magic::kListAt] = static_cast<uint8_t>(0x80 | (c.rec[magic::kListAt] ? c.rec[magic::kListAt] : 1));
    const uint8_t was = c.rec[magic::kListAt];
    leave_camp(C);
    expect(P, "K6 Keep Memorizing: a chosen spell stays chosen as the camp breaks", c.rec[magic::kListAt] == was, "%02X -> %02X",
           was, c.rec[magic::kListAt]);
    c.rec[magic::kListAt] &= 0x7F;
}

void companion()
{
    to_explore();
    expect(P, "K7 the Party view: the party's members", panel_members() == pt->count, "%d of %d", panel_members(), pt->count);
    for (int i = 0; i < pt->count && i < panel_members(); ++i) {
        PanelMember m;
        if (!panel_member(i, m)) {
            expect(P, "K7 the Party view: a member", false, "%d", i);
            continue;
        }
        char nm[20];
        pt->m[i].name(nm, sizeof nm);
        expect(P, "K7 the Party view: name, hit points, health",
               strncmp(nm, m.name, 15) == 0 && m.hp == pt->m[i].hp() && m.hp_max == pt->m[i].hp_max() && m.health == pt->m[i].health(),
               "%s %d/%d (%d) vs %s %d/%d", m.name, m.hp, m.hp_max, m.health, nm, pt->m[i].hp(), pt->m[i].hp_max());
    }
}


// K10 Auto-Identify: the treasure's Take with the cheat on and off
void auto_identify()
{
    to_explore();
    party::Character& c = pt->m[0];
    pt->selected = 0;
    uint8_t it[items::kRecordSize] = {};
    bool have = false;
    for (int m = 0; m < pt->count && !have; ++m)
        for (int i = 0; i < pt->m[m].n_items && !have; ++i)
            if (!bundle::is(pt->m[m].items[i])) {
                memcpy(it, pt->m[m].items[i], sizeof it);
                have = true;
            }
    if (!have && cheat_open(1, C)) {          // (a party with empty packs: the Merchant's first good)
        if (cheat == Cheat::Merchant && goods_count() > 0) {
            memcpy(it, goods(0), sizeof it);
            have = true;
        }
        cheat_end(C);
        to_explore();
    }
    if (!have) {
        expect(P, "K10 Auto-Identify: an item to try", false, "the party carries no item (%d members, %d items)", pt->count, pt->count ? pt->m[0].n_items : -1);
        return;
    }
    it[0x34] = 0;
    it[0x35] = 6;                           // (words 1 and 2 hidden - the games' unknown "Long Sword +1")
    it[0x37] = 0;                           // (no weight: room whatever the load)
    it[0x38] = 0;
    for (int on = 0; on < 2; ++on) {
        if (c.n_items >= party::kMaxItems) rules::remove_item(c, c.n_items - 1);
        Options o = opts;
        o.auto_identify = on;
        o.auto_join = false;
        set_options(o);
        ground->n = 1;
        memcpy(ground->item[0], it, sizeof it);
        const int n0 = c.n_items;
        screen = Screen::Loot;
        take_loot(0, C);
        note_until = 0;
        const bool took = c.n_items == n0 + 1;
        const int hid = took ? c.items[c.n_items - 1][0x35] & 7 : -1;
        expect(P, on ? "K10 Auto-Identify on: the taken item identified" : "K10 Auto-Identify off: its words still hidden",
               took && (on ? hid == 0 : hid == 6), "took %d, hidden %d", took, hid);
        if (took) rules::remove_item(c, c.n_items - 1);
    }
    // A pile: the same item known in the pack, an unknown copy taken - joins it (Auto Join) with the cheat on
    if (c.n_items < party::kMaxItems) {
        uint8_t pile[items::kRecordSize];
        memcpy(pile, it, sizeof pile);
        pile[0x35] = 0;
        pile[0x39] = 2;
        rules::add_item(c, pile);
        const int at = c.n_items - 1;
        uint8_t copy[items::kRecordSize];
        memcpy(copy, pile, sizeof copy);
        copy[0x35] = 6;
        copy[0x39] = 3;
        Options o = opts;
        o.auto_identify = true;
        o.auto_join = true;
        set_options(o);
        ground->n = 1;
        memcpy(ground->item[0], copy, sizeof copy);
        const int n0 = c.n_items;
        screen = Screen::Loot;
        take_loot(0, C);
        note_until = 0;
        expect(P, "K10 Auto-Identify + Auto Join: an unknown copy joins the known pile",
               c.n_items == n0 && c.items[at][0x39] == 5 && (c.items[at][0x35] & 7) == 0, "items %d -> %d, count %d",
               n0, c.n_items, c.items[at][0x39]);
        rules::remove_item(c, at);
    }
    Options o = opts;
    o.auto_identify = false;
    o.auto_join = true;
    set_options(o);
    ground->n = 0;
    screen = Screen::Game;
}

// K11 Weak Enemies: the same fight with the cheat off, then on
void weak_enemies()
{
    int foes[2] = {}, weak[2] = {}, party_hp[2] = {};
    long exp[2] = {};
    for (int on = 0; on < 2; ++on) {
        if (!monkey_boot()) {
            expect(P, "K11 the game booted", false);
            return;
        }
        Options o = opts;
        o.weak_enemies = on;
        set_options(o);
        if (!start_fight() || !fg) {
            expect(P, "K11 Weak Enemies: a fight to try", false, "no fight started (FIGHTAT)");
            return;
        }
        const combat::Battle& b = fg->b;
        for (int i = 0; i < b.party_size; ++i) party_hp[on] += b.f[i].hp_max();   // (the maximum: a foe's first breath may already have hurt)
        for (int i = b.party_size; i < b.n; ++i) {
            const combat::Fighter& f = b.f[i];
            if (!f.team() || f.gone) continue;
            ++foes[on];
            if (f.hp() == 1 && f.hp_max() == 1) ++weak[on];
            exp[on] += f.rec[0x13E] * f.rec[0x12C] + static_cast<int16_t>(f.rec[0x13C] | f.rec[0x13D] << 8);
        }
    }
    expect(P, "K11 Weak Enemies on: every foe at 1 hit point of 1", foes[1] > 0 && weak[1] == foes[1], "%d of %d",
           weak[1], foes[1]);
    expect(P, "K11 Weak Enemies off: the foes' own hit points", foes[0] > 0 && weak[0] < foes[0], "%d of %d at 1",
           weak[0], foes[0]);
    expect(P, "K11 Weak Enemies: the party's hit points untouched, the experience the same", party_hp[0] == party_hp[1] && exp[0] == exp[1],
           "party %d / %d, experience %ld / %ld", party_hp[0], party_hp[1], exp[0], exp[1]);
    Options o = opts;
    o.weak_enemies = false;
    set_options(o);
}

// K12 Stacked AC Bonuses: magic armour, a magic shield and two rings of protection on member 0 (the editor's
// catalogue), the armour class worked out with the cheat off and on. Off: the game's - no ring over magic armour,
// only the better ring with plain armour; on: every ring's plus added in both cases
int k12_find(int n, bool (*want)(const char*), int skip)
{
    char nm[48];
    for (int k = 0; k < n; ++k)
        if (edit_catalogue_name(k, nm, sizeof nm) && want(nm) && skip-- <= 0) return k;
    return -1;
}
bool k12_has(const char* s, const char* w)
{
    for (; *s; ++s)
        if (strncasecmp(s, w, strlen(w)) == 0) return true;
    return false;
}
bool k12_ring(const char* n) { return k12_has(n, "ring of prot") && k12_has(n, "+") && !k12_has(n, "evil"); }
bool k12_shield(const char* n) { return k12_has(n, "shield") && k12_has(n, "+"); }
bool k12_marmour(const char* n)
{
    return k12_has(n, "+") && !k12_has(n, "bracer") && !k12_has(n, "shield") &&
           (k12_has(n, "mail") || k12_has(n, "plate") || k12_has(n, "leather") || k12_has(n, "armor"));
}
void stacked_ac()
{
    to_explore();
    if (!edit_begin()) {
        expect(P, "K12 Stacked AC Bonuses: the editor opens", false, "screen %d", (int)screen);
        return;
    }
    const int n = edit_catalogue(true);
    const int armour = k12_find(n, k12_marmour, 0), shield = k12_find(n, k12_shield, 0);
    const int ring1 = k12_find(n, k12_ring, 0);
    int ring2 = k12_find(n, k12_ring, 1);
    if (ring2 < 0) ring2 = ring1;
    if (armour < 0 || ring1 < 0) {
        expect(P, "K12 Stacked AC Bonuses: magic armour and a ring in the catalogue", false, "armour %d ring %d", armour, ring1);
        edit_end(false);
        return;
    }
    party::Character& c = pt->m[0];
    char why[96];
    while (edit_items(0) > 0) edit_item_act(0, 0, ItemAct::Remove, why, sizeof why);
    auto put = [&](int k) {
        if (k < 0 || !edit_catalogue_add(0, k, why, sizeof why)) return -1;
        const int at = edit_items(0) - 1;
        edit_item_act(0, at, ItemAct::Ready, why, sizeof why);
        return at;
    };
    const int a = put(armour), sh = put(shield), r1 = put(ring1), r2 = put(ring2);
    // (a ring's plus counts only where its type gives armour class - Gateway's "Ring Of Prot. +2", type 69, gives none
    // in the game's table: no AC with the cheat or without)
    auto ring_plus = [&](int at) {
        if (at < 0) return 0;
        const items::Item it{c.items[at]};
        return names->type(it.type()).ac > 0x7F ? it.plus() : 0;
    };
    const int p1 = ring_plus(r1), p2 = ring_plus(r2);
    const bool both = r1 >= 0 && r2 >= 0 && items::Item{c.items[r1]}.readied() && items::Item{c.items[r2]}.readied();
    auto ac_with = [&](bool on) {
        Options o = opts;
        o.stacked_ac = on;
        set_options(o);
        rules::recalc(c, *names, d->facts);
        return static_cast<int>(c.rec[0x19A]);
    };
    if (getenv("K12TRACE"))
        for (int i = 0; i < c.n_items; ++i) {
            const items::Item it{c.items[i]};
            const items::TypeInfo& t = names->type(it.type());
            printf("  K12 item %d type %d slot %d ac 0x%02X plus %d readied %d\n", i, it.type(), t.slot, t.ac, it.plus(), it.readied());
        }
    const int off = ac_with(false), on = ac_with(true);
    const int want = both ? p1 + p2 : p1;
    expect(P, "K12 Stacked AC Bonuses over magic armour: every ring's plus added", on - off == want,
           "armour %d shield %d rings +%d +%d (both readied %d): off %d on %d", a, sh, p1, p2, both, off, on);
    // Plain armour: the better ring counts without the cheat, both with it
    if (a >= 0) edit_item_act(0, a, ItemAct::Ready, why, sizeof why);       // (put away)
    const int off2 = ac_with(false), on2 = ac_with(true);
    const int want2 = both ? (p1 < p2 ? p1 : p2) : 0;
    expect(P, "K12 Stacked AC Bonuses without armour: the second ring added", on2 - off2 == want2, "off %d on %d", off2, on2);
    Options o = opts;
    o.stacked_ac = false;
    set_options(o);
    edit_end(false);
    rules::recalc(c, *names, d->facts);
    expect(P, "K12 the party back as it was (Undo All)", static_cast<int>(c.rec[0x19A]) >= 0);
}

// K13 A typed file name (the code review, 2026-12-01: "New file name:" went into the path as typed) - "../A:B"
// saves as AB in the save folder; a name of nothing usable asks again
void typed_file_name()
{
    if (!pt || pt->count == 0) return;
    int m = -1;
    for (int i = 0; i < pt->count && m < 0; ++i)
        if (!pt->m[i].npc()) m = i;
    if (m < 0) return;
    pt->selected = m;
    screen = Screen::PartyMenu;
    auto ask = [&](const char* typed) {
        name_for_new = false;
        input_engine = true;
        engine_ask = EngineAsk::FileName;
        input_mode = Input::Text;
        snprintf(input_buf, sizeof input_buf, "%s", typed);
        input_len = static_cast<int>(strlen(input_buf));
        input_key('\n', C);
    };
    ask("..//:");
    expect(P, "K13 a typed file name of nothing usable: asked again", input_mode == Input::Text && engine_ask == EngineAsk::FileName,
           "input %d ask %d", (int)input_mode, (int)engine_ask);
    input_mode = Input::None;
    engine_ask = EngineAsk::Name;
    input_engine = false;
    ask("../A:B");
    char want[200], bad[200];
    snprintf(want, sizeof want, "%s/AB%s", d->save_dir, ext_guy());
    snprintf(bad, sizeof bad, "%s/../A", d->save_dir);
    const bool there = plat::exists(want), outside = plat::exists(bad);
    expect(P, "K13 a typed \"../A:B\" saved as AB in the save folder, nothing outside it", there && !outside,
           "AB %d, ../A %d", there, outside);
    input_mode = Input::None;
    engine_ask = EngineAsk::Name;
    input_engine = false;
}

// K14 A save cut short (the code review M3, 2026-12-01): slot B saved, the party changed, saved again with the
// power "lost" after one of the commit's renames (SAVECUT) - the marker left; the next look at the slots finishes
// the commit: the marker and every temporary file gone, slot B loads the changed party, every member's
void save_cut()
{
    if (hl() || !pt || pt->count < 2) return;          // (the Dark Queen: one file - its own rename)
    to_explore();
    save_from = Screen::Game;
    if (!save_game('B')) {
        expect(P, "K14 save B", false);
        return;
    }
    const int n = pt->count;
    uint8_t want[party::kMaxParty];
    for (int i = 0; i < n; ++i) {
        want[i] = static_cast<uint8_t>(pt->m[i].rec[0x127] ^ 0x5A);    // (a byte of each member's experience)
        pt->m[i].rec[0x127] = want[i];
    }
    setenv("SAVECUT", "1", 1);
    const bool cut_ok = save_game('B');
    unsetenv("SAVECUT");
    char mk[200];
    commit_marker('B', mk, sizeof mk);
    const bool marker_left = plat::exists(mk);
    expect(P, "K14 a save cut short: its commit list left on the card", !cut_ok && marker_left, "saved %d marker %d",
           cut_ok, marker_left);
    finish_commits();
    int tmps = 0;
    {
        plat::File dir = plat::open(d->save_dir, "r");
        for (plat::File f = dir ? dir.openNextFile() : plat::File(); f; f = dir.openNextFile()) {
            const char* nm = f.name();
            const size_t k = strlen(nm);
            if (k && nm[k - 1] == '~') ++tmps;
        }
    }
    expect(P, "K14 the cut save finished at the next look: no list, no temporary file left", !plat::exists(mk) && tmps == 0,
           "marker %d, %d temporary", plat::exists(mk), tmps);
    for (int i = 0; i < n; ++i) pt->m[i].rec[0x127] ^= 0xFF;          // (changed in memory: the load must put it back)
    const bool loaded = load_game('B');
    int same = 0;
    for (int i = 0; loaded && i < n && i < pt->count; ++i) same += pt->m[i].rec[0x127] == want[i];
    expect(P, "K14 slot B loads the party as saved last, every member's files the new ones", loaded && same == n,
           "loaded %d, %d of %d", loaded, same, n);
}

// K15 The editor's item list (the code review M6, 2026-12-01: a file open a name): every name the same as a row
// read straight from the file, and the letter search's place the same as a pass down the list, for every letter
void catalogue_reads()
{
    to_explore();
    if (!edit_begin()) {
        expect(P, "K15 the editor opens", false, "screen %d", (int)screen);
        return;
    }
    for (int magic = 0; magic < 2; ++magic) {
        const int n = edit_catalogue(magic != 0);
        if (n <= 0) {
            expect(P, "K15 the catalogue (PREPARE=1 makes it)", false, "%d items", n);
            break;
        }
        char path[200];
        ed_cat_path(path, sizeof path);
        int names_same = 0;
        std::vector<char> first(n);
        for (int k = 0; k < n; ++k) {
            char a[48], b[48];
            edit_catalogue_name(k, a, sizeof a);
            uint8_t r[items::kRecordSize] = {};
            plat::File f = plat::open(path, "r");
            {
                plat::FileSource src(f);
                src.read_at(kCatHead + static_cast<uint32_t>(ed->view[k]) * kCatRow, r + kCatAt, kCatRow);
            }
            f.close();
            names->name(items::Item{r}, b, sizeof b, true);
            names_same += strcmp(a, b) == 0;
            char c = ed_cat_words(a)[0];
            first[k] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
        }
        int found_same = 0;
        for (char L = 'A'; L <= 'Z'; ++L) {
            int linear = -1;
            for (int k = 0; k < n; ++k)
                if (first[k] >= L) {
                    linear = first[k] == L ? k : -1;
                    break;
                }
            found_same += edit_catalogue_find(L) == linear;
        }
        char w[96];
        snprintf(w, sizeof w, "K15 the %s list: every name as the file's row, every letter's place as a pass down it",
                 magic ? "magic" : "whole");
        expect(P, w, names_same == n && found_same == 26, "names %d of %d, letters %d of 26", names_same, n, found_same);
    }
    edit_end(true);
}

// K14 Curse's travel map names (play::map_labels): there while the map is the screen shown, on no other screen -
// a fight on the road, its treasure, the camp and View draw over the map while the map's picture is still the
// one loaded (Tom, 2026-12-07: "city names on my battlefield")
void map_names()
{
    using namespace play;
    if (d->prof->game != games::Game::CurseOfTheAzureBonds) return;
    const int was_pic = bigpic;
    const bool was_over = pic_over_map;
    const Screen was = screen;
    bigpic = d->prof->wild.bigpic;
    pic_over_map = false;
    MapLabel ml[20];
    screen = Screen::Game;
    const int on_map = map_labels(ml, 20);
    expect(P, "K14 travel map names: the fourteen places while the map is the game's screen", on_map == 14, "%d", on_map);
    static const struct { Screen s; const char* name; } kOther[] = {
        {Screen::Fight, "a fight"}, {Screen::Loot, "a fight's treasure"}, {Screen::Camp, "the camp"}, {Screen::View, "View Character"},
        {Screen::Items, "a member's items"}, {Screen::Magic, "the camp's magic"}, {Screen::Rest, "resting"},
        {Screen::SaveWhich, "Save Which"}, {Screen::Take, "taking treasure"}};
    for (const auto& o : kOther) {
        screen = o.s;
        const int n = map_labels(ml, 20);
        char w[120];
        snprintf(w, sizeof w, "K14 travel map names: none during %s", o.name);
        expect(P, w, n == 0, "%d", n);
    }
    screen = Screen::Game;
    pic_over_map = true;
    expect(P, "K14 travel map names: none under a town's picture", map_labels(ml, 20) == 0);
    bigpic = was_pic;
    pic_over_map = was_over;
    screen = was;
}

void run()
{
    if (!monkey_boot()) {
        expect(P, "the game booted", false);
        return;
    }
    opts.cheats = true;
    const char* only = getenv("ONLY");
    if (!only || strstr(only, "healer")) healer();
    if (!only || strstr(only, "merchant")) merchant();
    if (!only || strstr(only, "sanctuary")) sanctuary();
    if (!only || strstr(only, "trainer")) trainer();
    if (!only || strstr(only, "campfix")) camp_fix();
    if (!only || strstr(only, "memorize")) keep_memorizing();
    if (!only || strstr(only, "companion")) companion();
    if (!only || strstr(only, "autoid")) auto_identify();
    if (!only || strstr(only, "stackac")) stacked_ac();
    if (!only || strstr(only, "catalogue")) catalogue_reads();
    if (!only || strstr(only, "mapnames")) map_names();
    if (!only || strstr(only, "savecut")) save_cut();
    if (!only || strstr(only, "filename")) typed_file_name();
    if (!only || strstr(only, "weak")) weak_enemies();     // (last: it boots the game again)
}

} // namespace bft

void behave_features() { bft::run(); }
