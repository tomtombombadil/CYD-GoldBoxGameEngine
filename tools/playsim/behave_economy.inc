// Behaviour checks: money, goods and weight in every game (sweep's `behave
// economy`, -DBEHAVE_ECONOMY, any game - GAME, BOOTSLOT and the rest as the
// fuzzer's; ONLY= weight, armour, carry, sell, buy, id, share, take,
// appraise, cheats, wear, rest). Each part drives the engine's own screens'
// code (Sell / Id / Buy / Share / Take / Appraise) on a booted party and
// checks what the originals' programs do - the routines read in each
// game's GAME.OVR (addresses at each rule) - never the engine's numbers:
//   W1 the carried weight: every item's weight x its count (0: one) and
//      every coin (Curse GAME.OVR 0x38322, Darkness 0x34DBA)
//   A1 readied armour: 150 or less the base movement, 151-399 9, more 6;
//      +3 at 9 or less only for armour with a plus (byte 0x32 not 0)
//   C1 carried past the Strength allowance: 0x200 or less no change, to
//      0x300 9, to 0x400 6, more 3 (Curse 0x37A9A, every game the same)
//   S1 Sell's price (the Selling a Stack fix on: its rule in Curse's family - a pile its count times, arrows /
//      quarrels a twentieth at any count; off the programs'): value / 2; a pile: Curse's family count x / 20 (every
//      pile), Secret / Darkness / Treasures arrows and quarrels / 20, the
//      others x count (Secret's 0x49 one's price); 16-bit products
//   S2 Sell's coins: Curse / Pool / Gateway platinum + the odd gold, the
//      platinum the seller has room for (the rest on the counter);
//      Champions steel; Secret its own (platinum first); Darkness's engine
//      platinum - nothing lost, nobody past the load
//   I1 Id's price: Curse / Pool / Gateway 200 gold, Secret 100 gold,
//      Champions 100 steel, Darkness's engine 20 platinum - the seller's,
//      else the counter's; not enough: nothing changes; the item known
//   B1 Buy's price by the shop's factor (1/16 .. x8, 0 counts 1; Darkness's
//      engine x the count); the item added; nothing when too poor / heavy
//   T1 Share (combat_rules_facts 6.5): coins kept; nobody past the load;
//      even shares (each the same or one more, the odd ones one each);
//      coins left only when nobody has room; NPCs none
//   T2 Take: never more than lies there; too heavy: nothing moves
//   G1 Appraise: a gem / jewel less, its value paid or kept as an item
//   G2 (the Krynn games) Appraise's value for every d100 against the
//      original's code (oracle_appraise_<game>.txt: tools/devkit/oracles/
//      appraise.py - Champions / Death Knights' GAME.OVR chains, the Dark
//      Queen's DQK.EXE case tables)
//   H1 the Cheats tab: the Healer's cures free, the Merchant's prices at
//      a shop's factor (never above the value)
//   R1 items worn and put away: the record and effects as before
//   R2 rest: a point of healing a day; an effect of N minutes gone after N
//   L1 Champions' coin lists: the counter's (GAME.OVR 0x2C61C) its record's
//      coins 0-6 up, coin 0 (0xEB, silver) too; View's Trade / Drop
//      (0x29D75) 6 down to 1 - coin 0 never; K1 its scripts' coin codes
//      (0x9330 read, 0x96AD write): 0xBB + 2i = the record's 0xEB + 2i, i 0-4
//   (Champions' coins are named by their record places, 0xEB + 2i: the
//   engine's place of each found by writing the member out as the game's
//   file - party::to_krynn - and the worths 1 5 10 25 50 read from its
//   program, DS 0x0F46)

namespace beco {

using namespace play;
const char* P = "economy";
char w[256];
std::mt19937 r(11);
int rn(int n) { return n > 0 ? static_cast<int>(r() % static_cast<unsigned>(n)) : 0; }

enum Fam { kCurseF, kSecretF, kChampF, kDarkF, kOtherF };
Fam fam()
{
    if (secret_files()) return kSecretF;
    if (dk_ui()) return kDarkF;
    if (krynn()) return kChampF;
    return kCurseF;                     // Curse, Pool, Gateway
}

std::vector<std::vector<uint8_t>> recs;     // the game's own item records

void collect()
{
    recs.clear();
    setenv("ALLITEMS", "1", 1);
    for (const TestItem& t : test_items()) recs.emplace_back(t.rec, t.rec + 63);
    for (int i = 0; i < pt->count; ++i)
        for (int k = 0; k < pt->m[i].n_items; ++k) {
            std::vector<uint8_t> v(pt->m[i].items[k], pt->m[i].items[k] + 63);
            v[0x34] = 0;
            recs.push_back(v);
        }
}

static party::Party saved;
void keep() { saved = *pt; }
void back() { *pt = saved; pt->selected = 0; }

int u16(const uint8_t* p) { return p[0] | p[1] << 8; }
void set_money(party::Character& c, int k, int v)
{
    c.rec[0xFB + k * 2] = static_cast<uint8_t>(v);
    c.rec[0xFC + k * 2] = static_cast<uint8_t>(v >> 8);
}
// A plain member to work on: member 0, no items, no effects, no coins
party::Character& bare()
{
    party::Character& c = pt->m[0];
    pt->selected = 0;
    c.n_items = 0;
    c.n_affects = 0;
    for (int k = 0; k < 7; ++k) set_money(c, k, 0);
    c.rec[0x195] = party::Okay;
    if (c.hp() <= 0) c.rec[0x1A4] = 1;
    rules::recalc(c, *names, d->facts);
    return c;
}
int fails = 0;
void bad(const char* rule, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void bad(const char* rule, const char* fmt, ...)
{
    ++fails;
    static std::map<std::string, int> per;
    if (++per[rule] > 6) return;
    char t[200];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    expect(P, rule, false, "%s", t);
}
void summary(const char* what, int cases, int before)
{
    snprintf(w, sizeof w, "%s (%d cases)", what, cases);
    expect(P, w, cases > 0 && fails == before, "%d wrong", fails - before);
}
bool champ_facts();
long champ_units(const int* m);
long worth(const int* m) { return champ_facts() ? champ_units(m) : rules::copper_worth(m); }
long worth(const party::Character& c)
{
    int m[7];
    for (int i = 0; i < 7; ++i) m[i] = c.money(i);
    return worth(m);
}

// Champions: the engine's money place of each record coin (0xEB + 2i,
// i 0-6), from the save code; its worths (DS 0x0F46, five dwords)
bool champ() { return krynn() && !dk_ui(); }
int  cplace[7] = {-1, -1, -1, -1, -1, -1, -1};
long cworth[5] = {};
bool champ_facts()
{
    if (!champ()) return false;
    if (cplace[0] >= 0) return true;
    party::Character c = pt->m[0];
    for (int k = 0; k < 7; ++k) {
        for (int j = 0; j < 7; ++j) set_money(c, j, j == k ? 1 : 0);
        uint8_t out[party::kKrynnRecordSize];
        party::to_krynn(c, out);
        for (int i = 0; i < 7; ++i)
            if (u16(out + 0xEB + 2 * i) == 1) cplace[i] = k;
    }
    uint8_t b[20] = {};
    if (!program_ds(0x0F46, b, sizeof b)) return false;
    for (int i = 0; i < 5; ++i) cworth[i] = b[4 * i] | b[4 * i + 1] << 8 | static_cast<long>(b[4 * i + 2]) << 16;
    for (int i = 0; i < 7; ++i)
        if (cplace[i] < 0) return false;
    return cworth[4] > 0;
}
// Its worth in the program's units (coins 0-4 x their DS 0x0F46 worths)
long champ_units(const int* m)
{
    long t = 0;
    for (int i = 0; i < 5; ++i) t += m[cplace[i]] * cworth[i];
    return t;
}
// The coins (engine places 0-4) worth `w`, the highest first - AD&D's 1 10 100 200 1000 or Champions' program
// worths (Coin Exchange's "the highest coins": its expectation, not the engine's coins_of)
void coins_for(long w, int* out)
{
    static const long kAdnd[5] = {1, 10, 100, 200, 1000};
    long wv[5];
    int place[5];
    for (int i = 0; i < 5; ++i) {
        place[i] = champ_facts() ? cplace[i] : i;
        wv[i] = champ_facts() ? cworth[i] : kAdnd[i];
        out[place[i]] = 0;
    }
    for (int left = 5; left > 0; --left) {
        int b = -1;
        for (int i = 0; i < 5; ++i)
            if (wv[i] > 0 && (b < 0 || wv[i] > wv[b])) b = i;
        long n = w / wv[b];
        if (n > 0xFFFF) n = 0xFFFF;
        out[place[b]] = static_cast<int>(n);
        w -= n * wv[b];
        wv[b] = 0;
    }
}
// Its worth in steel (GAME.OVR 0x2A18F): coins 0-4 x their worths, / steel's
int champ_steel(const int* m)
{
    long t = 0;
    for (int i = 0; i < 5; ++i) t += m[cplace[i]] * cworth[i];
    return static_cast<int>(t / cworth[4]);
}

// ---- W1
void weight()
{
    const int f0 = fails;
    int cases = 0;
    for (int k = 0; k < 400 && !recs.empty(); ++k) {
        party::Character& c = bare();
        const int n = rn(std::min(party::kMaxItems, 12) + 1);
        long want = 0;
        for (int i = 0; i < n; ++i) {
            rules::add_item(c, recs[rn(static_cast<int>(recs.size()))].data());
            uint8_t* it = c.items[c.n_items - 1];
            if (it[0x39] > 0 && rn(2)) it[0x39] = static_cast<uint8_t>(1 + rn(40));
            const int wt = u16(it + 0x37), cnt = it[0x39];
            want += (cnt > 0 ? (wt * cnt) & 0xFFFF : wt);
        }
        for (int m = 0; m < 7; ++m) {
            const int v = rn(3) ? rn(300) : 0;
            set_money(c, m, v);
            // (Champions: coins 1-6 - GAME.OVR 0x37484 - not coin 0)
            if (!champ() || m != cplace[0]) want += v;
        }
        rules::recalc(c, *names, d->facts);
        ++cases;
        if (c.encumbrance() != (want & 0xFFFF)) bad("W1 the carried weight", "%d, items x count + coins %ld", c.encumbrance(), want);
    }
    back();
    summary("W1 the carried weight: items x count and every coin", cases, f0);
}

// ---- A1 / C1
void armour()
{
    const int f0 = fails;
    int cases = 0;
    const uint8_t* plate = nullptr;
    for (const auto& g : recs)
        if (names->type(g[0x2E]).slot == items::kSlotArmour && (names->type(g[0x2E]).ac & 0x7F)) plate = g.data();
    if (!plate) {
        expect(P, "A1 an armour among the game's items", false);
        return;
    }
    for (int wt : {100, 150, 151, 399, 400, 450, 600})
        for (int plus : {0, 1, 3, -1}) {
            party::Character& c = bare();
            c.rec[0xE4] = 12;
            rules::add_item(c, plate);
            uint8_t* it = c.items[0];
            it[0x34] = 1;
            it[0x36] = 0;
            it[0x37] = static_cast<uint8_t>(wt);
            it[0x38] = static_cast<uint8_t>(wt >> 8);
            it[0x32] = static_cast<uint8_t>(plus);
            it[0x39] = 0;
            rules::recalc(c, *names, d->facts);
            // (a load past the allowance would slow too: the armour's weight alone)
            if (wt - rules::max_encumbrance(c) > 0x200) continue;
            int want = wt <= 150 ? 12 : wt <= 399 ? 9 : 6;
            if (plus != 0 && want <= 9) want += 3;
            ++cases;
            if (c.movement() != want) bad("A1 armour's movement", "weight %d plus %d: %d, the programs' %d", wt, plus, c.movement(), want);
        }
    back();
    summary("A1 armour's movement: by its weight, +3 for magic armour only", cases, f0);
    const int f1 = fails;
    cases = 0;
    for (int over : {0, 1, 0x200, 0x201, 0x300, 0x301, 0x400, 0x401, 0x900}) {
        party::Character& c = bare();
        c.rec[0xE4] = 12;
        const int coins = rules::max_encumbrance(c) + over;
        if (coins < 0 || coins > 0xFFFF) continue;
        set_money(c, dk_ui() ? 4 : 3, coins);
        rules::recalc(c, *names, d->facts);
        const int want = over <= 0x200 ? 12 : over <= 0x300 ? 9 : over <= 0x400 ? 6 : 3;
        ++cases;
        if (c.movement() != want) bad("C1 carrying slows", "%d past the allowance: %d, the programs' %d", over, c.movement(), want);
    }
    back();
    summary("C1 carried past the Strength allowance slows by 0x200 / 0x300 / 0x400", cases, f1);
}

// ---- S1 / S2
int sell_want(const uint8_t* it)
{
    int v = u16(it + 0x3A) / 2;
    const int n = it[0x39], t = it[0x2E];
    const bool dark_rule = d->facts.sell_secret;
    if (!dark_rule && rules::fix(rules::kFixSellStack) && (n > 1 || t == d->facts.arrow || t == d->facts.quarrel)) {
        // (the Selling a Stack fix, Tom 2026-12-14: a pile its count times, arrows / quarrels a twentieth at any
        // count, within a word - not the programs' price, the fix's)
        const long s = t == d->facts.arrow || t == d->facts.quarrel ? static_cast<long>(n > 0 ? n : 1) * v / 20
                                                                    : static_cast<long>(n) * v;
        return s > 0xFFFF ? 0xFFFF : static_cast<int>(s);
    }
    if (n <= 1) return v;
    if (!dark_rule) return ((n * v) & 0xFFFF) / 20;
    if (secret_files() && t == 0x49) return v;
    if (t == d->facts.arrow || t == d->facts.quarrel) return ((n * v) & 0xFFFF) / 20;
    return (n * v) & 0xFFFF;
}
void sell()
{
    const int f0 = fails, f1 = fails;
    int cases = 0;
    const bool fix_was = rules::all_fixes();
    for (int k = 0; k < 600 && !recs.empty(); ++k) {
        rules::set_all(k % 2 == 1);
        party::Character& c = bare();
        ground->clear();
        rules::add_item(c, recs[rn(static_cast<int>(recs.size()))].data());
        uint8_t* it = c.items[0];
        it[0x34] = it[0x36] = 0;
        if (rn(3) == 0) it[0x39] = static_cast<uint8_t>(2 + rn(60));
        if (rn(2)) {
            const int v = rn(4) ? rn(2000) : rn(65536);
            it[0x3A] = static_cast<uint8_t>(v);
            it[0x3B] = static_cast<uint8_t>(v >> 8);
        }
        // a purse, sometimes near the load
        const int coin = dk_ui() ? 4 : krynn() ? 3 : 4;
        set_money(c, coin, rn(3) ? rn(200) : std::max(0, rules::max_load(c) - rn(60) - u16(it + 0x37)));
        rules::recalc(c, *names, d->facts);
        if (c.encumbrance() > rules::max_load(c)) continue;
        const int price = rules::sell_value(it, d->facts);
        const int want = sell_want(it);
        ++cases;
        if (!dk_ui() || d->facts.sell_secret)       // (Death Knights / the Dark Queen: their own code, not read)
            if (price != want && !(dkk() || hl()))
                bad("S1 Sell's price", "type %d count %d value %d: %d, the program's %d", it[0x2E], it[0x39], u16(it + 0x3A), price, want);
        int before[7], ctr[7];
        for (int m = 0; m < 7; ++m) before[m] = c.money(m), ctr[m] = ground->money[m];
        const long w0 = worth(c) + worth(ground->money);
        // what the seller has room for once the item is gone
        party::Character probe = c;
        rules::remove_item(probe, 0);
        rules::recalc(probe, *names, d->facts);
        int room = rules::max_load(probe) - probe.encumbrance();
        if (room < 0) room = 0;
        screen = Screen::Items;
        view_from = Screen::Shop;
        sell_item(0, C);
        items_yes_no(Ask::SellDeal, 'Y', C);
        note_until = 0;
        if (c.n_items != 0) {
            bad("S2 Sell takes the item", "still %d items", c.n_items);
            continue;
        }
        if (rules::all_fixes() && fam() != kChampF && fam() != kDarkF) {
            // (Game Fixes' coins made the highest: the worth counts)
            const long got = worth(c) + worth(ground->money) - w0;
            const long want_c = static_cast<long>(price / 5) * 1000 + (price % 5) * 200;
            if (got != want_c) bad("S2 Sell's coins (Game Fixes)", "worth +%ld copper, the price's %ld", got, want_c);
        } else if (fam() == kCurseF) {
            const int plat = price / 5, g = price % 5;
            const bool over = plat + g > room;
            const int p = over && plat > room ? room : plat;
            if (c.money(4) - before[4] != p || ground->money[4] - ctr[4] != plat - p || c.money(3) - before[3] != g)
                bad("S2 Sell's coins (Curse's family)", "price %d room %d: platinum +%d (counter +%d) gold +%d; the program's %d (%d) %d",
                    price, room, c.money(4) - before[4], ground->money[4] - ctr[4], c.money(3) - before[3], p, plat - p, g);
        } else if (fam() == kChampF) {
            const int p = price > room ? room : price;
            if (c.money(3) - before[3] != p || ground->money[3] - ctr[3] != price - p || c.money(4) != before[4])
                bad("S2 Sell's coins (Champions: steel)", "price %d room %d: steel +%d (counter +%d) platinum +%d; the program's %d (%d)",
                    price, room, c.money(3) - before[3], ground->money[3] - ctr[3], c.money(4) - before[4], p, price - p);
        } else if (fam() == kDarkF) {
            const int p = price > room ? room : price;
            if (c.money(4) - before[4] != p || ground->money[4] - ctr[4] != price - p)
                bad("S2 Sell's coins (platinum)", "price %d room %d: platinum +%d (counter +%d); the program's %d (%d)", price, room,
                    c.money(4) - before[4], ground->money[4] - ctr[4], p, price - p);
        } else {
            const long got = worth(c) + worth(ground->money) - w0;
            const long want_c = static_cast<long>(price / 5) * 1000 + (price % 5) * 200;
            if (got != want_c) bad("S2 Sell's coins (Secret)", "worth +%ld copper, the price's %ld", got, want_c);
        }
        rules::recalc(c, *names, d->facts);
        if (c.encumbrance() > rules::max_load(c) && fam() != kCurseF)
            bad("S2 nobody past the load", "%d of %d after selling for %d", c.encumbrance(), rules::max_load(c), price);
    }
    rules::set_all(fix_was);
    (void)f1;
    back();
    ground->clear();
    summary("S1 / S2 Sell: the price and the coins as the programs pay them", cases, f0);
}

// ---- I1
int id_price() { return dk_ui() ? 20 : secret_files() || krynn() ? 100 : 200; }
void identify()
{
    const int f0 = fails;
    int cases = 0;
    const bool fix_was = rules::all_fixes();
    for (int k = 0; k < 300 && !recs.empty(); ++k) {
        rules::set_all(k % 2 == 1);
        party::Character& c = bare();
        ground->clear();
        rules::add_item(c, recs[rn(static_cast<int>(recs.size()))].data());
        c.items[0][0x35] = dk_ui() ? 5 : 1;
        const int coin = dk_ui() ? 4 : krynn() ? 3 : 4;
        const int cost = id_price();
        // the purse in the game's coin (Champions: steel alone - its other
        // coins' worths aren't the engine's yet)
        const int unit = dk_ui() || krynn() ? cost : cost / 5;       // coins of that kind
        const int have = rn(3) == 0 ? rn(unit) : unit + rn(400);
        set_money(c, coin, have);
        if (rn(3) == 0) ground->money[coin] = rn(3) ? unit + rn(50) : rn(unit);
        if (!dk_ui() && !krynn() && rn(3) == 0) set_money(c, 1, rn(500));      // (silver: the worth rounds)
        // (Champions: its other coins too, half the time - copper, bronze,
        // platinum in the engine's copper / silver / platinum places)
        const bool champ = beco::champ();
        if (champ && rn(2)) {
            // (record coins 0-3: silver, copper, bronze, platinum)
            for (int i = 0; i < 4; ++i) set_money(c, cplace[i], rn(i == 0 ? 600 : i == 3 ? 200 : 300));
            if (rn(2))
                for (int i = 0; i < 4; ++i) ground->money[cplace[i]] = rn(i == 0 ? 600 : i == 3 ? 200 : 300);
        }
        rules::recalc(c, *names, d->facts);
        const long w0 = worth(c), g0 = worth(ground->money);
        const int own0 = c.money(coin), ctr0 = ground->money[coin];
        // Champions' worth in steel (GAME.OVR 0x2A18F: each coin x its worth
        // from DS 0x0F46 - copper 5, bronze 10, platinum 25, steel 50 - summed,
        // / steel's 50, rounded down); its payment (0x2BA47): every coin 0,
        // the steel the worth less the price
        auto steel_worth = [](const int* m) { return champ_steel(m); };
        int om[7], gm[7];
        for (int i = 0; i < 7; ++i) om[i] = c.money(i), gm[i] = ground->money[i];
        screen = Screen::Items;
        view_from = Screen::Shop;
        identify_item(0, C);
        items_yes_no(Ask::IdDeal, 'Y', C);
        note_until = 0;
        items_after_note = false;
        ++cases;
        const bool known = dk_ui() ? !(c.items[0][0x35] & 7) : c.items[0][0x35] == 0;
        if (champ && !coin_fix()) {
            const int ow = steel_worth(om), gw = steel_worth(gm);
            const bool can = ow >= cost || gw >= cost;
            int* pay = ow >= cost ? om : gw >= cost ? gm : nullptr;
            if (pay) {
                const int left = (ow >= cost ? ow : gw) - cost;
                for (int i = 0; i < 5; ++i) pay[cplace[i]] = i == 4 ? left : 0;
            }
            bool same = known == can;
            for (int i = 0; i < 7; ++i) same = same && c.money(i) == om[i] && ground->money[i] == gm[i];
            if (!same)
                bad("I1 Id's price (Champions: all its coins' worth in steel)", "worth %d own / %d counter, price %d: steel %d / %d, copper %d, known %d; the program's steel %d / %d (%d)",
                    ow, gw, cost, c.money(3), ground->money[3], c.money(0), known, om[3], gm[3], can);
            continue;
        }
        if (dk_ui()) {
            const bool can = own0 >= cost || (dk_ui() ? own0 + ctr0 >= cost : ctr0 >= cost);
            int want_own = own0, want_ctr = ctr0;
            if (own0 >= cost) want_own = own0 - cost;
            else if (can && dk_ui()) want_own = 0, want_ctr = ctr0 - (cost - own0);
            else if (can) want_ctr = ctr0 - cost;
            if (c.money(coin) != want_own || ground->money[coin] != want_ctr || known != can)
                bad("I1 Id's price", "%d own %d counter: %d / %d known %d; the program's %d / %d (%d)", own0, ctr0, c.money(coin),
                    ground->money[coin], known, want_own, want_ctr, can);
            continue;
        }
        // gold: the worth (Curse's family rounds it; Game Fixes: exact)
        // (Champions here: Coin Exchange on - every coin by the program's worths, exact change)
        const bool set = !champ && !rules::all_fixes() && (pool_files() || d->prof->game == games::Game::CurseOfTheAzureBonds || gateway());
        const long cw = static_cast<long>(cost) * (champ ? cworth[4] : 200);
        const long own_w = set ? (w0 + 100) / 200 * 200 : w0, ctr_w = set ? (g0 + 100) / 200 * 200 : g0;
        long want_own = w0, want_ctr = g0;
        bool can = true;
        if (champ || rules::all_fixes()) {
            if (w0 >= cw) want_own = w0 - cw;
            else if (w0 + g0 >= cw) want_own = 0, want_ctr = g0 - (cw - w0);
            else can = false;
        } else if (own_w >= cw) {
            want_own = set ? (own_w - cw) / 200 * 200 : w0 - cw;
        } else if (ctr_w >= cw) {
            want_ctr = set ? (ctr_w - cw) / 200 * 200 : g0 - cw;
        } else {
            can = false;
        }
        if (worth(c) != want_own || worth(ground->money) != want_ctr || known != can)
            bad("I1 Id's price", "worths %ld / %ld -> %ld / %ld known %d; the program's %ld / %ld (%d)", w0, g0, worth(c),
                worth(ground->money), known, want_own, want_ctr, can);
    }
    rules::set_all(fix_was);
    back();
    ground->clear();
    summary("I1 Id: the game's price from the seller or the counter, the item known", cases, f0);
}

// ---- B1
void buy_check()
{
    const int f0 = fails;
    int cases = 0;
    const bool fix_was = rules::all_fixes();
    const uint16_t f_was = vm->get(0x7F6D);
    for (int k = 0; k < 400 && !recs.empty(); ++k) {
        rules::set_all(k % 2 == 1);
        party::Character& c = bare();
        ground->clear();
        const int f = 1 << rn(8);
        vm->set(0x7F6D, static_cast<uint16_t>(f));
        memcpy(ground->item[0], recs[rn(static_cast<int>(recs.size()))].data(), 63);
        uint8_t* g = ground->item[0];
        g[0x34] = 0;
        ground->n = 1;
        const int value = u16(g + 0x3A);
        long want = value ? value : 1;
        want = f == 0x10 ? want : f < 0x10 ? want >> (f == 1 ? 4 : f == 2 ? 3 : f == 4 ? 2 : 1) : want << (f == 0x20 ? 1 : f == 0x40 ? 2 : 3);
        if (dk_ui()) {
            if (g[0x39] > 1) want = (want * g[0x39]) & 0xFFFF;      // (one item: the shift's product as it is - its wrap not read)
            if (!want) want = 1;
        }
        const int coin = dk_ui() ? 4 : 3;
        const long per = dk_ui() || krynn() ? 1 : 5;          // coins of that kind for a price unit (gold: platinum)
        const int pcoin = dk_ui() || krynn() ? coin : 4;
        const long need = (want + per - 1) / per;
        const int have = rn(3) == 0 ? static_cast<int>(rn(static_cast<int>(std::min(need, 60000L)) + 1)) : static_cast<int>(std::min(need + rn(100), 60000L));
        set_money(c, pcoin, have);
        rules::recalc(c, *names, d->facts);
        const int n0 = c.n_items;
        const long w0 = worth(c);
        const int own0 = c.money(pcoin);
        const bool heavy = rules::too_heavy(c, g, *names, d->facts);
        const int shown = shop_price(g);
        buy(0, C);
        note_until = 0;
        ++cases;
        if (!dk_ui() && rules::price(g, f) != want) bad("B1 Buy's price", "value %d factor %d: %d, the rule's %ld", value, f, rules::price(g, f), want);
        if (dk_ui() && shown != want) bad("B1 Buy's price", "value %d x %d factor %d: %d, the rule's %ld", value, g[0x39], f, shown, want);
        const bool afford = dk_ui() || krynn() ? own0 >= want : w0 >= want * 200;
        const bool got = c.n_items == n0 + 1;
        if (got != (afford && !heavy)) {
            bad("B1 Buy: bought only when it can be paid and carried", "got %d, afford %d heavy %d (price %ld, %d coins)", got, afford, heavy, want, own0);
            continue;
        }
        if (!got) {
            if (worth(c) != w0) bad("B1 Buy: refused, nothing paid", "worth %ld -> %ld", w0, worth(c));
            continue;
        }
        if (dk_ui() || krynn()) {
            if (c.money(pcoin) != own0 - want) bad("B1 Buy: the price paid", "%d -> %d, price %ld", own0, c.money(pcoin), want);
        } else {
            const bool set = !rules::all_fixes() && (pool_files() || d->prof->game == games::Game::CurseOfTheAzureBonds || gateway());
            const long wantw = set ? ((w0 + 100) / 200 - want) * 200 : w0 - want * 200;
            if (worth(c) != wantw) bad("B1 Buy: the price paid", "worth %ld -> %ld, the program's %ld (price %ld)", w0, worth(c), wantw, want);
        }
        if (memcmp(c.items[n0], g, 0x34) || memcmp(c.items[n0] + 0x35, g + 0x35, 63 - 0x35))
            if (!items::fix_item(g)) bad("B1 Buy: the item as the shop had it", "type %d", g[0x2E]);
    }
    vm->set(0x7F6D, f_was);
    rules::set_all(fix_was);
    back();
    ground->clear();
    summary("B1 Buy: the price by the shop's factor, paid, the item added", cases, f0);
}

// ---- T1 / T2
// T3 Coin Exchange at a paid service (the AD&D 1E Rules - Tom, 2026-11-17:
// "anytime (at a Merchant, Healer, or other service that takes payment) when
// the user Pools their funds. Sharing them out again returns the highest
// denominations"): counter_pool / counter_share as the shop's menu calls
// them. On: the pool in the highest coins worth the same; shared, each
// member's coins the highest worth what they had and got. Off: the coins as
// they were put down, kind for kind (the originals'). The games with five
// coins (play::coin_fix); the others' money is their own
void exchange()
{
    if (!d->prof->ecl_ops || !d->prof->ecl_ops->five_coins) {
        printf("  (economy: no five coins in this game - no Coin Exchange)\n");
        return;
    }
    const int f0 = fails;
    int cases = 0;
    for (int k = 0; k < 400; ++k) {
        const bool on = k & 1;
        rules::set_all(true);
        rules::set_enh(on ? rules::kEnhAll : static_cast<uint8_t>(rules::kEnhAll & ~rules::kEnhCoins));
        back();
        ground->clear();
        const int n = pt->count;
        int sum0[7] = {};
        long w0 = 0;
        for (int i = 0; i < n; ++i) {
            party::Character& c = pt->m[i];
            for (int m = 0; m < 7; ++m) set_money(c, m, rn(3) == 0 ? rn(m >= 5 ? 5 : 400) : 0);
            rules::recalc(c, *names, d->facts);
            if (!c.npc())
                for (int m = 0; m < 7; ++m) sum0[m] += c.money(m);
            if (!c.npc()) w0 += worth(c);
        }
        counter_pool();
        ++cases;
        if (worth(ground->money) != w0) bad("T3 Pool keeps the money's worth", "%ld -> %ld", w0, worth(ground->money));
        if (on) {
            int want[7];
            // (Champions' silver weighs nothing: it stays as it was, the rest made the highest)
            const int sil = champ() ? sum0[cplace[0]] : 0;
            coins_for(w0 - sil * (champ() ? cworth[0] : 0), want);
            if (champ()) want[cplace[0]] += sil;
            bool up = true;
            for (int m = 0; m < 5; ++m) up &= ground->money[m] == want[m];
            if (!up) bad("T3 Coin Exchange: pooled at a shop, the highest coins", "worth %ld", w0);
        } else {
            for (int m = 0; m < 7; ++m)
                if (ground->money[m] != sum0[m]) bad("T3 without Coin Exchange the coins pooled as they were", "kind %d: %d, %d", m, ground->money[m], sum0[m]);
        }
        const long before = worth(ground->money);
        long mem_before = 0;
        for (int i = 0; i < n; ++i) mem_before += worth(pt->m[i]);
        counter_share();
        long mem_after = 0;
        for (int i = 0; i < n; ++i) mem_after += worth(pt->m[i]);
        if (mem_after + worth(ground->money) != mem_before + before)
            bad("T3 Share keeps the money's worth", "%ld -> %ld", mem_before + before, mem_after + worth(ground->money));
        for (int i = 0; on && i < n; ++i) {
            const party::Character& c = pt->m[i];
            int have[7], want[7];
            for (int m = 0; m < 7; ++m) have[m] = c.money(m);
            const int sil = champ() ? have[cplace[0]] : 0;
            coins_for(worth(c) - sil * (champ() ? cworth[0] : 0), want);
            bool up = true;
            for (int m = 0; m < 5; ++m) up &= have[m] <= want[m] || worth(have) != worth(want);
            int coins = 0, wcoins = 0;
            for (int m = 0; m < 5; ++m)
                if (!champ() || m != cplace[0]) coins += have[m], wcoins += want[m];
            if (coins > wcoins && worth(c) <= 65535L * 1000) bad("T3 Coin Exchange: shared out in the highest coins", "member %d: %d coins, %d would do", i, coins, wcoins);
            (void)up;
        }
    }
    rules::set_all(true);
    back();
    ground->clear();
    summary("T3 Coin Exchange: Pool at a shop and Share in the highest coins (on), as put down (off)", cases, f0);
}

void share()
{
    const int f0 = fails;
    int cases = 0;
    for (int k = 0; k < 800; ++k) {
        back();
        const int n = pt->count;
        int pool0[7];
        for (int m = 0; m < 7; ++m) pool0[m] = ground->money[m] = rn(3) ? rn(m >= 5 ? 20 : 3000) : 0;
        int mem0[party::kMaxParty][7];
        for (int i = 0; i < n; ++i) {
            party::Character& c = pt->m[i];
            for (int m = 0; m < 7; ++m) set_money(c, m, rn(4) == 0 ? rn(2000) : 0);
            if (rn(5) == 0) set_money(c, 4, std::max(0, rules::max_load(c) - rn(400)));
            rules::recalc(c, *names, d->facts);
            for (int m = 0; m < 7; ++m) mem0[i][m] = c.money(m);
        }
        int pcs = 0;
        for (int i = 0; i < n; ++i) pcs += !pt->m[i].npc();
        bool roomy = true;
        long tot_free = 0;
        for (int i = 0; i < n; ++i) {
            const party::Character& c = pt->m[i];
            if (c.npc()) continue;
            int sum = 0;
            for (int m = 0; m < 7; ++m) sum += pool0[m] / std::max(pcs, 1) + 1;
            if (c.encumbrance() + sum > rules::max_load(c)) roomy = false;
            tot_free += std::max(0, rules::max_load(c) - c.encumbrance());
        }
        rules::share(*pt, ground->money);
        ++cases;
        for (int m = 0; m < 7; ++m) {
            long sum = ground->money[m];
            for (int i = 0; i < n; ++i) sum += pt->m[i].money(m);
            long sum0 = pool0[m];
            for (int i = 0; i < n; ++i) sum0 += mem0[i][m];
            if (sum != sum0) bad("T1 Share keeps the coins", "kind %d: %ld -> %ld", m, sum0, sum);
        }
        for (int i = 0; i < n; ++i) {
            party::Character& c = pt->m[i];
            rules::recalc(c, *names, d->facts);
            int gain = 0;
            for (int m = 0; m < 7; ++m) gain += c.money(m) - mem0[i][m];
            if (c.npc() && gain) bad("T1 NPCs take no share", "member %d +%d", i, gain);
            if (gain > 0 && c.encumbrance() > rules::max_load(c)) bad("T1 nobody past the load", "member %d %d of %d", i, c.encumbrance(), rules::max_load(c));
        }
        if (roomy && pcs) {
            for (int m = 0; m < 7; ++m) {
                const int each = pool0[m] / pcs;
                int odd = 0;
                for (int i = 0; i < n; ++i) {
                    if (pt->m[i].npc()) continue;
                    const int gain = pt->m[i].money(m) - mem0[i][m];
                    if (gain != each && gain != each + 1) bad("T1 even shares", "kind %d: member %d +%d, each %d", m, i, gain, each);
                    odd += gain - each;
                }
                if (odd != pool0[m] % pcs || ground->money[m]) bad("T1 the odd coins one each", "kind %d: %d given, %d odd; %d left", m, odd, pool0[m] % pcs, ground->money[m]);
            }
        }
        bool left = false;
        for (int m = 0; m < 7; ++m) left |= ground->money[m] > 0;
        // (Champions' share - GAME.OVR 0x2BF2C - weighs coin 0 as it gives
        // it, 0xB945, though the recalculation doesn't: its room that way)
        auto room_of = [](const party::Character& c) {
            return rules::max_load(c) - c.encumbrance() - (champ() ? c.money(cplace[0]) : 0);
        };
        if (left)
            for (int i = 0; i < n; ++i)
                if (!pt->m[i].npc() && room_of(pt->m[i]) > 0)
                    bad("T1 coins left only when nobody has room", "member %d has %d room", i, room_of(pt->m[i]));
    }
    back();
    ground->clear();
    summary("T1 Share: even, odd coins one each, the load kept, nothing lost", cases, f0);
    // T2 Take
    const int f1 = fails;
    cases = 0;
    for (int k = 0; k < 300; ++k) {
        party::Character& c = bare();
        ground->clear();
        const int kind = rn(dk_ui() ? 3 : 7) + (dk_ui() ? 4 : 0);
        ground->money[kind] = 1 + rn(3000);
        if (rn(3) == 0) set_money(c, 4, std::max(0, rules::max_load(c) - rn(100)));
        rules::recalc(c, *names, d->facts);
        const int there = ground->money[kind], own = c.money(kind), room = rules::max_load(c) - c.encumbrance();
        const int ask = rn(2) ? there + rn(50) : 1 + rn(there);
        const long w_before = worth(c) + worth(ground->money);
        take_mode = 0;
        take_coin = kind;
        screen = Screen::Take;
        take_coins(ask, C);
        note_until = 0;
        ++cases;
        if (rules::all_fixes()) {
            // (Game Fixes: the coins made the highest - the worth counts)
            if (kind < 5 && worth(c) + worth(ground->money) != static_cast<long>(own) * 0 + w_before)
                bad("T2 Take keeps the coins (Game Fixes)", "worth %ld -> %ld", w_before, worth(c) + worth(ground->money));
            continue;
        }
        const int took = c.money(kind) - own;
        if (took + ground->money[kind] != there) bad("T2 Take keeps the coins", "%d there, took %d, %d left", there, took, ground->money[kind]);
        if (took > there) bad("T2 never more than lies there", "%d of %d", took, there);
        const int want = std::min(ask, there);
        if (!rules::all_fixes() && took != (want <= room ? want : 0))
            bad("T2 Take: all asked, or nothing when too heavy", "asked %d (%d there, room %d): took %d", ask, there, room, took);
    }
    back();
    ground->clear();
    screen = Screen::Game;
    summary("T2 Take: never more than there, nothing when too heavy", cases, f1);
}

// ---- G1
void appraise()
{
    const int f0 = fails;
    int cases = 0;
    for (int k = 0; k < 200; ++k) {
        party::Character& c = bare();
        ground->clear();
        const int jewel = rn(2);
        set_money(c, 5 + jewel, 1 + rn(3));
        if (rn(4) == 0) set_money(c, 4, std::max(0, rules::max_load(c) - rn(30)));
        rules::recalc(c, *names, d->facts);
        const int g0 = c.money(5 + jewel), n0 = c.n_items;
        const long w0 = worth(c) + worth(ground->money);
        screen = Screen::Appraise;
        appraised = 0;
        appraise_key(jewel ? 'J' : 'G', C);
        const int v = appraised;
        ++cases;
        if (c.money(5 + jewel) != g0 - 1 || v <= 0) {
            bad("G1 a gem / jewel appraised", "count %d -> %d, value %d", g0, c.money(5 + jewel), v);
            continue;
        }
        const bool keep = rn(2) && c.n_items < party::kMaxItems;
        const int steel0 = c.money(3), pool0 = ground->money[3], plat0 = c.money(4), load0 = c.encumbrance();
        appraise_key(keep ? 'K' : 'S', C);
        note_until = 0;
        if (keep && c.n_items == n0 + 1) {
            if (u16(c.items[n0] + 0x3A) != v) bad("G1 kept: an item of its value", "%d, valued %d", u16(c.items[n0] + 0x3A), v);
            continue;
        }
        if (krynn() && !dk_ui()) {
            // Champions (GAME.OVR 0x2D735 -> 0x2BAE4): the value in steel - the
            // seller's room's worth (0x2B95F: its load + the coins past what
            // it may carry: the room left, 0 when past it already), the rest
            // the pool's steel; its gem values 5 25 50 250 500 2500 (0x2D4F1)
            const int room = std::max(0, rules::max_load(c) - load0);
            const int to_own = v > room ? room : v;
            const bool val_ok = jewel || v == 5 || v == 25 || v == 50 || v == 250 || v == 500 || v == 2500;
            if (c.money(3) - steel0 != to_own || ground->money[3] - pool0 != v - to_own || !val_ok || c.money(4) != plat0)
                bad("G1 sold (Champions: steel)", "valued %d room %d: steel +%d (pool +%d) platinum %d -> %d; the program's +%d (+%d)%s", v, room,
                    c.money(3) - steel0, ground->money[3] - pool0, plat0, c.money(4), to_own, v - to_own, val_ok ? "" : ", not one of its gem values");
            continue;
        }
        const long got = worth(c) + worth(ground->money) - w0;
        const long want = dk_ui() ? v * 1000L : (v / 5) * 1000L + (rules::all_fixes() ? (v % 5) * 200 : 0);
        if (got != want && !krynn()) bad("G1 sold: its value", "worth +%ld copper, valued %d (%ld)", got, v, want);
    }
    back();
    ground->clear();
    screen = Screen::Game;
    summary("G1 Appraise: one less, its value paid or kept", cases, f0);
}

// ---- G2 (Krynn: the values by the roll, from oracle_appraise_<game>.txt -
// tools/devkit/oracles/appraise.py reads them from each original's code)
int g2_r = 1, g2_top = 0;
int g2_hook(int n) { return n == 100 ? g2_r - 1 : g2_top ? n - 1 : 0; }
void appraise_values()
{
    const games::Game g = d->prof->game;
    const char* nm = g == games::Game::ChampionsOfKrynn ? "champions" : g == games::Game::DeathKnightsOfKrynn ? "knights"
                   : g == games::Game::DarkQueenOfKrynn ? "queen" : nullptr;
    if (!nm) return;
    char path[300];
    snprintf(path, sizeof path, "%s/oracle_appraise_%s.txt", getenv("ORACLE_DIR") ? getenv("ORACLE_DIR") : "/tmp/claude-0/bt", nm);
    FILE* f = fopen(path, "r");
    if (!f) {
        expect(P, "G2 the oracle (tools/devkit/oracles/appraise.py)", false, "%s", path);
        return;
    }
    int gem[101] = {}, base[101] = {}, span[101] = {};
    char kind[8];
    int r, a, b;
    while (fscanf(f, "%7s %d %d", kind, &r, &a) == 3 && r >= 1 && r <= 100) {
        if (!strcmp(kind, "gem")) gem[r] = a;
        else if (fscanf(f, "%d", &b) == 1) base[r] = a, span[r] = b;
    }
    fclose(f);
    const int f0 = fails;
    int cases = 0;
    create::g_die_hook = g2_hook;
    for (g2_r = 1; g2_r <= 100; ++g2_r)
        for (int jewel = 0; jewel < 2; ++jewel)
            for (g2_top = 0; g2_top < 1 + jewel; ++g2_top) {
                party::Character& c = bare();
                ground->clear();
                set_money(c, 5 + jewel, 1);
                rules::recalc(c, *names, d->facts);
                screen = Screen::Appraise;
                appraised = 0;
                appraise_key(jewel ? 'J' : 'G', C);
                const int want = jewel ? base[g2_r] + (g2_top ? span[g2_r] - 1 : 0) : gem[g2_r];
                ++cases;
                if (appraised != want)
                    bad("G2 Appraise's value by the roll", "%s d100 %d%s: %d, the program's %d", jewel ? "jewel" : "gem", g2_r,
                        jewel ? (g2_top ? " (random at its top)" : " (random 0)") : "", appraised, want);
                appraised = 0;
            }
    create::g_die_hook = nullptr;
    back();
    ground->clear();
    screen = Screen::Game;
    summary("G2 Appraise's gem / jewel values by the d100 (the original's code)", cases, f0);
}

// ---- H1
void cheats()
{
    const int f0 = fails;
    int cases = 0;
    back();
    // Merchant: every good's price at a power-of-two factor no more than the value
    if (cheats_ready() || (CYD_CHEATS && (opts.cheats = true) && cheats_ready())) {
        cheat_open(1, C);
        if (cheat == Cheat::Merchant) {
            const int f = vm->get(0x7F6D) & 0xFF;
            ++cases;
            if (!f || (f & (f - 1)) || f > 0x10) bad("H1 the Merchant's factor", "%d", f);
            for (int i = 0; i < goods_count(); ++i) {
                const uint8_t* g = goods(i);
                const int v = u16(g + 0x3A) ? u16(g + 0x3A) : 1;
                ++cases;
                if (rules::price(g, f) > v) bad("H1 the Merchant's price never above the value", "%d of %d", rules::price(g, f), v);
            }
            cheat_end(C);
        } else {
            expect(P, "H1 the Merchant opens", screen == Screen::Game, "screen %d", (int)screen);
        }
        back();
        // Healer: a cure paid for nothing
        cheat_open(0, C);
        if (cheat == Cheat::Healer && temple) {
            party::Character& c = pt->m[0];
            c.rec[0x1A4] = 1;
            const long w0 = worth(c) + worth(ground->money);
            open_heal(C);
            cure_at = 5;                    // (Heal)
            shop_yes_no(Ask::PayCure, 'Y', C);
            note_until = 0;
            ++cases;
            if (worth(c) + worth(ground->money) != w0) bad("H1 the Healer is free", "worth %ld -> %ld", w0, worth(c) + worth(ground->money));
            if (hw) leave_heal(C);
            cheat_end(C);
        }
    }
    back();
    summary("H1 the Cheats tab: the Merchant's prices, the Healer free", cases, f0);
}

// ---- R1
void wear()
{
    const int f0 = fails;
    int cases = 0;
    for (const auto& g : recs) {
        party::Character& c = bare();
        c.rec[0x12B] = 0xFF;                  // (every class may)
        rules::add_item(c, g.data());
        c.items[0][0x36] = 0;
        // (the Berserker: cursed, it never comes off - its fury stays)
        if (d->facts.berserk_fx && items::passive(c.items[0]) == items::Passive::Effect && c.items[0][0x3D] == d->facts.berserk_fx) continue;
        rules::recalc(c, *names, d->facts);
        static party::Character before;
        before = c;
        screen = Screen::Items;
        view_from = Screen::Game;
        ready_item(0, C);
        note_until = 0;
        if (!c.items[0][0x34]) continue;
        ready_item(0, C);
        note_until = 0;
        rules::recalc(c, *names, d->facts);
        ++cases;
        for (int o = 0; o < party::kRecordSize; ++o)
            if (c.rec[o] != before.rec[o] && !(o >= 0x12D && o <= 0x13B) && !(o >= 0x1E && o < 0x1E + 84)) {
                char nm[48];
                names->name(items::Item{g.data()}, nm, sizeof nm);
                bad("R1 worn and put away: the record as before", "%s: byte %03X %d -> %d", nm, o, before.rec[o], c.rec[o]);
                break;
            }
        if (c.n_affects != before.n_affects) bad("R1 worn and put away: the effects as before", "%d -> %d", before.n_affects, c.n_affects);
    }
    back();
    screen = Screen::Game;
    summary("R1 items worn and put away leave the character as before", cases, f0);
}

// ---- R2
void rest_check()
{
    const int f0 = fails;
    int cases = 0;
    if (!load_magic()) {
        expect(P, "R2 the magic tables", false);
        return;
    }
    for (int days : {1, 2, 3}) {
        back();
        for (int i = 0; i < pt->count; ++i) {
            party::Character& c = pt->m[i];
            c.rec[0x195] = party::Okay;
            c.rec[0x1A4] = 1;
            c.n_affects = 0;
            for (int k = 0; k < magic::kListSize; ++k) c.rec[magic::kListAt + k] &= 0x7F;   // (nothing to learn)
        }
        const int hp0 = pt->m[0].hp(), max0 = pt->m[0].hp_max();
        rest = RestRun{};
        rest.left = days * 1440;
        screen = Screen::Rest;
        rest.running = true;
        magic::begin(rest.r);
        camp_heal_steps = 0;
        cheat = Cheat::Sanctuary;
        for (int t = 0; t < 200000 && rest.running && screen == Screen::Rest; ++t) {
            g_now += 400;
            rest_tick(g_now, C);
        }
        cheat = Cheat::None;
        ++cases;
        const int want = std::min(max0, hp0 + days);
        if (pt->m[0].hp() != want) bad("R2 a point of healing a day", "%d days: HP %d -> %d, %d", days, hp0, pt->m[0].hp(), want);
    }
    // An effect of N minutes: there before, gone after (the clock's 5-minute steps)
    for (int mins : {10, 60, 125}) {
        back();
        party::Character& c = pt->m[0];
        c.n_affects = 0;
        const uint8_t type = d->prof->cures.blinded ? d->prof->cures.blinded : 0x20;
        spells::add_affect(c, type, mins, 0, false);
        rest = RestRun{};
        rest.left = mins - 5;
        screen = Screen::Rest;
        rest.running = true;
        magic::begin(rest.r);
        cheat = Cheat::Sanctuary;
        for (int t = 0; t < 200000 && rest.running; ++t) {
            g_now += 400;
            rest_tick(g_now, C);
        }
        ++cases;
        if (!c.has_affect(type)) bad("R2 an effect lasts its minutes", "%d minutes: gone after %d", mins, mins - 5);
        rest = RestRun{};
        rest.left = 10;
        screen = Screen::Rest;
        rest.running = true;
        magic::begin(rest.r);
        for (int t = 0; t < 200000 && rest.running; ++t) {
            g_now += 400;
            rest_tick(g_now, C);
        }
        cheat = Cheat::None;
        ++cases;
        if (c.has_affect(type)) bad("R2 an effect ends after its minutes", "%d minutes: still there after %d", mins, mins + 5);
    }
    back();
    screen = Screen::Game;
    summary("R2 rest: a point a day, effects end on the clock", cases, f0);
}

// ---- L1 / K1 (Champions)
void champ_coins()
{
    if (!champ()) return;
    const int f0 = fails;
    int cases = 0;
    for (int k = 0; k < 300; ++k) {
        party::Character& c = bare();
        ground->clear();
        int m[7];
        for (int i = 0; i < 7; ++i) {
            m[i] = rn(3) ? 0 : 1 + rn(900);
            set_money(c, cplace[i], m[i]);
            ground->money[cplace[i]] = rn(3) ? 0 : 1 + rn(900);
        }
        // the counter's list: record coins 0-6 up, those there
        int want[7], nw = 0;
        for (int i = 0; i < 7; ++i)
            if (ground->money[cplace[i]] > 0) want[nw++] = cplace[i];
        take_mode = 0;
        list_coins();
        ++cases;
        bool same = take_n == nw;
        for (int i = 0; same && i < nw; ++i) same = take_kind[i] == want[i];
        if (!same) bad("L1 the counter's coins (0x2C61C: coins 0-6 up)", "%d listed, %d wanted (first %d / %d)", take_n, nw, take_n ? take_kind[0] : -1, nw ? want[0] : -1);
        // View's Trade / Drop: record coins 6 down to 1
        nw = 0;
        for (int i = 6; i >= 1; --i)
            if (m[i] > 0) want[nw++] = cplace[i];
        take_mode = 1;
        view_by = 0;
        list_coins();
        ++cases;
        same = take_n == nw;
        for (int i = 0; same && i < nw; ++i) same = take_kind[i] == want[i];
        if (!same) bad("L1 View's coins (0x29D75: coins 6-1 down)", "%d listed, %d wanted (first %d / %d)", take_n, nw, take_n ? take_kind[0] : -1, nw ? want[0] : -1);
        take_mode = 0;
        // the scripts' codes: 0xBB + 2i reads / writes record coin i (i 0-4) - the original's, Coin Exchange off
        // (on, a script's first look at a member's coins finds them made the highest: K2 below)
        uint8_t enh_was = 0;
        for (uint8_t b = 1; b && b <= rules::kEnhAll; b = static_cast<uint8_t>(b << 1))
            if (rules::enh(b)) enh_was = static_cast<uint8_t>(enh_was | b);
        rules::set_enh(static_cast<uint8_t>(enh_was & ~rules::kEnhCoins));
        for (int i = 0; i < 5; ++i) {
            ++cases;
            const uint16_t a = static_cast<uint16_t>(0x7CBB + 2 * i);
            if (vm->get(a) != m[i]) bad("K1 a script reads a coin (0x9330)", "code %02X: %d, record coin %d holds %d", 0xBB + 2 * i, vm->get(a), i, m[i]);
            const uint16_t v = static_cast<uint16_t>(rn(5000));
            vm->set(a, v);
            uint8_t out[party::kKrynnRecordSize];
            party::to_krynn(c, out);
            if (u16(out + 0xEB + 2 * i) != v) bad("K1 a script writes a coin (0x96AD)", "code %02X = %d: record 0x%02X %d", 0xBB + 2 * i, v, 0xEB + 2 * i, u16(out + 0xEB + 2 * i));
        }
        // K2 Coin Exchange on: a script's first read of a coin - the member's coins the highest worth the same,
        // the silver (weighs nothing) as it was (the program's worths, DS 0x0F46)
        rules::set_enh(static_cast<uint8_t>(enh_was | rules::kEnhCoins));
        vm->test_coins_done();
        for (int i = 0; i < 7; ++i) set_money(c, i, i < 5 ? rn(300) : 0);
        rules::recalc(c, *names, d->facts);
        int had[7], want2[7];
        for (int i = 0; i < 7; ++i) had[i] = c.money(i);
        const int sil = had[cplace[0]];
        coins_for(worth(had) - sil * cworth[0], want2);
        want2[cplace[0]] += sil;
        ++cases;
        (void)vm->get(static_cast<uint16_t>(0x7CBB + 2 * rn(5)));
        bool up = true;
        for (int i = 0; i < 5; ++i) up = up && c.money(i) == want2[i];
        if (!up) bad("K2 Coin Exchange: a script's first look at the coins finds them the highest", "worth %ld: places %d %d %d %d %d",
                     worth(had), c.money(0), c.money(1), c.money(2), c.money(3), c.money(4));
        vm->test_coins_done();
        rules::set_enh(enh_was);
    }
    back();
    ground->clear();
    summary("L1 / K1 Champions' coin lists and script codes (coin 0 too)", cases, f0);
}

void run()
{
    if (!monkey_boot() || !pt || !pt->count || !ground) {
        expect(P, "the game booted", false);
        return;
    }
    keep();
    collect();
    printf("  economy: %zu item records, family %d\n", recs.size(), (int)fam());
    if (getenv("ECODUMP")) {
        for (int t : {0x0C, 0x1C, 0x1E, 0x49}) {
            uint8_t it[63] = {};
            it[0x2E] = static_cast<uint8_t>(t);
            char nm[48];
            names->name(items::Item{it}, nm, sizeof nm, true);
            printf("  type %02X: %s (slot %d)\n", t, nm, names->type(t).slot);
        }
        uint8_t b[24] = {};
        if (program_ds(static_cast<uint16_t>(strtol(getenv("ECODUMP"), nullptr, 16)), b, sizeof b)) {
            printf("  DS %s:", getenv("ECODUMP"));
            for (uint8_t x : b) printf(" %02X", x);
            printf("\n");
        }
    }
    const char* only = getenv("ONLY");
    auto want = [&](const char* p) { return !only || strstr(only, p); };
    if (champ() && !champ_facts()) expect(P, "Champions' coin places and worths (to_krynn, DS 0x0F46)", false);
    if (want("weight")) weight();
    if (want("armour")) armour();
    if (want("sell")) sell();
    if (want("id")) identify();
    if (want("buy")) buy_check();
    if (want("share") || want("take")) share();
    if (want("exchange")) exchange();
    if (want("appraise")) appraise();
    if (want("appraise")) appraise_values();
    if (want("cheats")) cheats();
    if (want("wear")) wear();
    if (want("rest")) rest_check();
    if (want("coins")) champ_coins();
}

} // namespace beco

void behave_economy() { beco::run(); }
