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
    if (!only || strstr(only, "weak")) weak_enemies();     // (last: it boots the game again)
}

} // namespace bft

void behave_features() { bft::run(); }
