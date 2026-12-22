#include "ecl_vm.h"
#include "magic.h"
#include "rules.h"

#include <cstdlib>
#include <new>
#include <cstdio>
#include <cstring>

namespace ecl {
#ifdef CYD_TEST_HOOKS
void (*g_insn_hook)(unsigned at, int op, unsigned a, unsigned b) = nullptr;
#endif

namespace {

constexpr uint16_t kBase = 0x8000;
constexpr int kBudget = 50000;      // instructions a run may take (scripts that never stop)

char unpack_char(int v)
{
    // 1-26 = A-Z, 27-31 = [ \ ] ^ _, 32-63 = ASCII 32-63
    return static_cast<char>(v <= 0x1F ? v + 0x40 : v);
}

// Clock slots (area words 0x4BC6 on) and how far each counts
const uint8_t kClockScale[7] = {10, 10, 6, 24, 30, 12, 0};   // 0 = 256

} // namespace

uint32_t Vm::game_delay() const
{
    // The games' delay: Turbo Pascal Delay(speed x 100 ms) - Pool's x 225
    // (START.EXE 0x7E4E); speed 0 waits nothing (each program's own routine)
    const int speed = get(0x4BFC) & 0xFF;
    return static_cast<uint32_t>(speed) * (set_.pool_map ? 225 : 100);
}

// Darkness / Treasures (GAME.OVR 0x69BA / 0x77AF): where the place has no 3D
// view - and on Treasures' overland (game byte 0x3F = 1) - the party sees 2
// squares AND the encounter's own range becomes 2, whatever the script gave
bool Vm::open_ground() const
{
    if (!set_.byte_map || set_.curse_bytes || set_.no_prefix) return false;   // (not Death Knights, not the Dark Queen: unread)
    return s_.area1[0x21] == 0 || (set_.tr_ops && s_.area1[0x3F] == 1);
}

int Vm::sight() const
{
    if (open_ground()) return 2;
    if (!get(0x4BE6)) return 2;
    int x = s_.x, y = s_.y, n = 0;
    while (n < 2 && h_.wall_type(x, y, s_.dir) == 0) {
        ++n;
        x = (x + (s_.dir == 2 ? 1 : s_.dir == 6 ? -1 : 0)) & 15;
        y = (y + (s_.dir == 4 ? 1 : s_.dir == 0 ? -1 : 0)) & 15;
    }
    return n;
}

// Pool keeps the encounter's range and distance in game words 0x7EC0 /
// 0x7EC1 (its 0x6DC0 / 0x6DC1: START ovr4 +0x3D9 / +0x400, APPROACH +0x82A),
// which its scripts read and set and its fight's placement uses (ovr11
// +0x1A44)
void Vm::pool_enc_words()
{
    if (!set_.pool_map) return;
    set(0x7EC0, static_cast<uint16_t>(enc_.max));
    set(0x7EC1, static_cast<uint16_t>(enc_.distance));
}

void Vm::reset_encounter()
{
    enc_.sprite_on = enc_.pic_on = enc_.pic_due = false;
}

// The monsters as the party sees them: their sprite in the 3D view (0-2
// squares away), and once they are next to the party their picture (not
// while the encounter menu is up). True when the picture should follow
// after a moment, so the sprite is seen first
bool Vm::show_encounter()
{
    const bool dungeon = get(0x4BE6) != 0;
    bool drew_sprite = false;
    // (OpSet::enc_none - Darkness, Treasures, Death Knights: sprite 0xFF is no
    // sprite - the view isn't drawn again - and picture 0xFF no picture; with
    // no sprite the picture comes at any distance. Treasures GAME.OVR 0x7858:
    // Siulajia's "GUARDS! GUARDS!" keeps the sorceress's picture, SETUP MONSTER
    // FF 0 FF 3 under it - Tom 2026-12-08, DOSBox)
    const bool no_sprite = set_.enc_none && enc_.sprite == 0xFF;
    if (!enc_.pic_on && dungeon && !no_sprite) {
        h_.sprite(enc_.sprite, enc_.distance);
        enc_.sprite_on = drew_sprite = sprite_up_ = true;
    } else if (!enc_.pic_on && set_.pool_map) {
        // Pool's wilderness (ovr8 +0x54E, view mode > 1): the sprite's
        // middle frame over the map as it is - the first time; again, the
        // view (map and rider) redrawn first (DOSBox: the merchants)
        h_.sprite(enc_.sprite, enc_.sprite_on ? 1 : 1 | kSpriteOver);
        enc_.sprite_on = drew_sprite = sprite_up_ = true;
    }
    const uint8_t head = static_cast<uint8_t>(get(0x7EE1) & 0xFF);
    // Pool: the ENCOUNTER MENU itself shows the picture next to the party
    // (its ovr8 +0x54E: drawn at distance 0 in a dungeon unless the menu's
    // flag 0x84E9 is up and Monster pictures - DS 0x49F6, here area word
    // 0x4BFF bit 1 - are off), straight after the sprite, no pause
    const bool pool_now = set_.pool_map && enc_.in_menu && (get(0x4BFF) & 2);
    const bool pic_none = set_.enc_none && enc_.pic == 0xFF;
    if ((!enc_.pic_on || enc_.head != head) && (enc_.distance == 0 || no_sprite) && !pic_none && dungeon &&
        (!enc_.in_menu || pool_now)) {
        enc_.head = head;
        enc_.pic_on = true;
        if (drew_sprite && !pool_now) {
            enc_.pic_due = true;
            return true;
        }
        h_.picture(enc_.pic, head);
    }
    return false;
}

// The encounter menu's steps: the text for the distance, then the menu
Stop Vm::encounter_step()
{
    if (enc_phase_ == EncPhase::Note) {
        if (!enc_again_) {
            enc_phase_ = EncPhase::None;
            enc_.in_menu = false;
            return Stop::Running;
        }
        enc_phase_ = EncPhase::Text;
    }
    const bool dungeon = get(0x4BE6) != 0;
    if (enc_phase_ == EncPhase::Text) {
        // The text for this distance, else the next one round that has text
        enc_phase_ = EncPhase::Menu;
        const int d = enc_.distance < 0 ? 0 : enc_.distance > 2 ? 2 : enc_.distance;
        const char* t = "";
        for (int k = 0; k < 3 && !*t; ++k) t = enc_text_[(d + k) % 3] ? enc_text_[(d + k) % 3] : "";
        if (*t) {
            text_ = t;
            clear_ = dungeon;
            return wait_for(Wait::Print);
        }
    }
    static const char* const kNear[4] = {"Combat", "Wait", "Flee", "Parlay"};
    static const char* const kFar[4] = {"Combat", "Wait", "Flee", "Advance"};
    const bool near = enc_.distance == 0 || !dungeon;
    n_items_ = 4;
    for (int i = 0; i < 4; ++i) item_[i] = near ? kNear[i] : kFar[i];
    prompt_ = "";
    return wait_for(Wait::Menu);
}

void Vm::advance_clock(int slot, int amount)
{
    if (amount > 0 && slot >= 0 && slot < 5) {
        int m = amount;
        for (int k = 2; k <= slot; ++k) m *= kClockScale[k - 1];
        if (minutes_ < 100000) minutes_ += m;
#ifdef CYD_TEST_HOOKS
        minutes_all_ += m;
#endif
    }
    for (int carry = amount; slot >= 0 && slot < 7 && carry; ++slot) {
        if (slot == 6) {
            // The years (every DAX game's clock routine - Secret's GAME.OVR
            // 0x2B912, Treasures' ovl 0xCB +0x1F6, Darkness's ovr 0x279E0):
            // kept below the game's limit (100 in Secret / Darkness /
            // Treasures, 256 the others) - reaching it ages every member a
            // year (and the next fight's end looks at old age); so the clock
            // never ages anyone in a game. Age with Time (AD&D 1E Rule): a
            // year older each year that passes.
            const int lim = set_.byte_map ? 100 : set_.year_limit ? set_.year_limit : 256;
            int v = get(0x4BCC) + carry;
            const int ages = lim == 100 && rules::adnd(rules::kAdndAge) ? carry : v / lim;   // (the rule's games)
            v %= lim;
            set(0x4BCC, static_cast<uint16_t>(v));
            if (ages) h_.age_party(ages);
            break;
        }
        const int scale = kClockScale[slot] ? kClockScale[slot] : 256;
        const int v = get(static_cast<uint16_t>(0x4BC6 + slot)) + carry;
        set(static_cast<uint16_t>(0x4BC6 + slot), static_cast<uint16_t>(v % scale));
        carry = v / scale;
        if (slot == 3 && set_.moons)
            for (int day = 0; day < carry && day < 64; ++day) {
                static const uint8_t kAt[3] = {8, 1, 6};
                for (int m = 0; m < 3; ++m) {
                    // (the Dark Queen - byte_map: its game block's bytes 0x1FA-0x1FC
                    // the phases, 0x1FD-0x1FF the counters - DQK.EXE 0x5D6E, called
                    // by its clock's carry routine 0x60C8 once for each day)
                    const uint16_t ctr = static_cast<uint16_t>((set_.byte_map ? 0x1FD : 0x4CFC) + m),
                                   ph = static_cast<uint16_t>((set_.byte_map ? 0x1FA : 0x4CF9) + m);
                    if (get(ctr) >= kAt[m]) {
                        set(ph, static_cast<uint16_t>(get(ph) >= 3 ? 0 : get(ph) + 1));
                        set(ctr, 0);
                    } else {
                        set(ctr, static_cast<uint16_t>(get(ctr) + 1));
                    }
                }
            }
    }
}

void unpack_string(const uint8_t* p, size_t n, char* out, size_t cap)
{
    size_t o = 0;
    auto put = [&](int v) {
        if (v && o + 1 < cap) out[o++] = unpack_char(v);
    };
    for (size_t i = 0; i + 1 <= n; i += 3) {
        const int b0 = p[i], b1 = i + 1 < n ? p[i + 1] : 0, b2 = i + 2 < n ? p[i + 2] : 0;
        put(b0 >> 2);
        if (i + 1 < n) put(((b0 & 3) << 4) | (b1 >> 4));
        if (i + 2 < n) {
            put(((b1 & 0xF) << 2) | (b2 >> 6));
            put(b2 & 0x3F);
        }
    }
    if (cap) out[o] = 0;
}

bool rune_word(const uint8_t* code, uint32_t len, const OpSet& set, const uint8_t* cells, int n, char map[128],
               char* out, size_t cap)
{
    if (n <= 0 || !cap) return false;
    char best[16] = {};
    char best_map[128];
    int found = 0;
    for (uint32_t at = 0; at + 3 < len;) {
        Insn in;
        if (!decode(code, len, at, set, in)) {
            ++at;
            continue;
        }
        at = in.next;
        if (in.op != 0x09 || in.count < 1 || in.ops[0].code != 0x80) continue;
        char w[48];
        unpack_string(code + in.at + 3, in.ops[0].low, w, sizeof w);
        const int wl = static_cast<int>(strlen(w));
        bool letters = wl >= 2 && wl < static_cast<int>(sizeof best) && n % wl == 0 && n / wl <= 3;
        for (int i = 0; letters && i < wl; ++i) letters = w[i] >= 'A' && w[i] <= 'Z';
        if (!letters) continue;
        // The same rune always the same letter, two runes never one letter
        char m[128];
        memcpy(m, map, sizeof m);
        const int k = n / wl;
        bool fits = true;
        for (int i = 0; fits && i < wl; ++i) {
            const int g = cells[i * k] - 0x40;
            if (g < 0 || g >= 128) {
                fits = false;
                break;
            }
            if (m[g]) {
                fits = m[g] == w[i];
                continue;
            }
            for (int j = 0; j < 128 && fits; ++j)
                if (m[j] == w[i]) fits = false;
            m[g] = w[i];
        }
        if (!fits) continue;
        if (found && strcmp(best, w) == 0) continue;
        if (++found > 1) return false;          // (two words fit: none said)
        memcpy(best, w, static_cast<size_t>(wl) + 1);
        memcpy(best_map, m, sizeof best_map);
    }
    if (found != 1) return false;
    memcpy(map, best_map, sizeof best_map);
    snprintf(out, cap, "%s", best);
    return true;
}

// ---- the game state with room for a bigger script ----------------------------

GameState* new_game_state(uint32_t cap)
{
    if (cap < kCodeSize) cap = kCodeSize;
    const size_t bytes = offsetof(GameState, code) + cap;
    void* m = malloc(bytes < sizeof(GameState) ? sizeof(GameState) : bytes);
    if (!m) return nullptr;
    GameState* g = new (m) GameState;
    memset(code_of(*g), 0, cap);
    g->code_cap = cap;
    return g;
}

void free_game_state(GameState* g)
{
    if (!g) return;
    g->~GameState();
    free(g);
}

// ---- memory -----------------------------------------------------------------

static uint16_t word_at(const uint8_t* a, uint32_t off) { return static_cast<uint16_t>(a[off] | a[off + 1] << 8); }
static void word_to(uint8_t* a, uint32_t off, uint16_t v)
{
    a[off] = static_cast<uint8_t>(v);
    a[off + 1] = static_cast<uint8_t>(v >> 8);
}

// ---- Darkness's memory (darkness_facts.md S3, S4) ----------------------------

uint16_t Vm::dk_addr(uint16_t a)
{
    // The engine's own calls name Curse's places; Darkness's scripts use its
    // own (1-0x5FE, the script) and pass through
    if (a < 0x4B00 || (a >= kBase && a < 0xC000)) return a;
    if (a >= 0x4BC6 && a <= 0x4BCC) return static_cast<uint16_t>(0x05 + (a - 0x4BC6));     // the clock
    switch (a) {
    case 0x4BF2: return 0x16;           // the block the party is in
    case 0x4BC5: return 0x13;           // the map loaded
    case 0x4BE5: return 0x02;           // no spells / items' Use in this area
    case 0x4BE6: return 0x22;           // in 3D
    case 0x4BF0: return 0x17;           // the last square
    case 0x4BF1: return 0x18;
    case 0x4BFB: return 0x1A;           // no Area map here
    case 0x4BFC: return 0x12;           // game speed
    case 0x4CF4: return 0x27;           // difficulty (1-5)
    case 0x7EC9: return 0x03;           // the step blocked
    case 0x7ED5: return 0x21;           // the step goes off the map's edge (block +0x20: Darkness
                                        // GAME.OVR 0xD597-0xD612, Treasures 0xE89D - 0 each step,
                                        // 1 past an edge; Phlan's step script swaps its two maps by it)
    case 0x7ECA: return 0x19;           // Search / Look
    case 0x7ECB: return 0x2E;           // surprise
    case 0x7EC6: return 0x1B;           // the monsters' morale (its fight's morale, GAME.OVR 0xAD85)
    case 0x7EE2: return 0x14;           // COMBAT: the temple
    case 0x7F6D: return 0x28;           // the shop's prices in 16ths
    case 0x7EA8: return 0x30;           // the training hall's classes (SAVE 127, then PROGRAM 0)
    case 0x7ED2: return 0x2B;           // resting's encounters
    case 0x7ED3: return 0x2C;
    case 0x7F3E: return 0x20;           // the party's size
    case 0x7F3F: return 0x29;           // DIVIDE's remainder
    case 0xC04B: return 0x34;           // x, y, facing
    case 0xC04C: return 0x35;
    case 0xC04D: return 0x11;
    case 0xC04E: return 0x32;           // the wall ahead
    case 0xC04F: return 0x2D;           // the square's flags
    }
    return 0;                           // (nothing there)
}

// ---- Death Knights' memory (deathknights_facts.md 3) --------------------------

uint16_t Vm::dkk_addr(uint16_t a)
{
    // (the places Darkness's game block keeps what Curse's addresses hold -
    // dk_addr's list the other way round; its own bytes have none here)
    if (a >= 0x05 && a <= 0x0B) return static_cast<uint16_t>(0x4BC6 + (a - 0x05));
    switch (a) {
    case 0x16: return 0x4BF2;
    case 0x13: return 0x4BC5;
    case 0x02: return 0x4BE5;
    case 0x22: return 0x4BE6;
    case 0x17: return 0x4BF0;
    case 0x18: return 0x4BF1;
    case 0x1A: return 0x4BFB;
    case 0x12: return 0x4BFC;
    case 0x27: return 0x4CF4;
    case 0x03: return 0x7EC9;
    case 0x19: return 0x7ECA;
    case 0x2E: return 0x7ECB;
    case 0x1B: return 0x7EC6;
    case 0x14: return 0x7EE2;
    case 0x28: return 0x7F6D;
    case 0x30: return 0x7EA8;
    case 0x2B: return 0x7ED2;
    case 0x2C: return 0x7ED3;
    case 0x20: return 0x7F3E;
    case 0x29: return 0x7F3F;
    case 0x34: return 0xC04B;
    case 0x35: return 0xC04C;
    case 0x11: return 0xC04D;
    case 0x32: return 0xC04E;
    case 0x2D: return 0xC04F;
    }
    return 0;
}

uint16_t Vm::dkk_read(uint16_t a, int size) const
{
    // (a character code is one field, whatever the operand's size: the
    // loader returns the field's value - a word for the age and the coins)
    if (a >= 0x7C00 && a <= 0x7FFF && (sel_rec() || (party_ && party_->sel()))) {
        uint16_t v;
        const uint16_t off = static_cast<uint16_t>(a - 0x7C00);
        if (!(a == 0x7D00 && not_found_)) {
            if (const uint8_t* mr = sel_rec()) {
                if (party::script_value_dkk(mr, nullptr, (party_ ? party_->count : 0) + sel_mon_, off, &v)) return v;
            } else if (party::script_value_dkk(*party_, off, &v)) {
                return v;
            }
        }
    }
    if (size == 2) return static_cast<uint16_t>(dkk_read(a, 1) | dkk_read(static_cast<uint16_t>(a + 1), 1) << 8);
    // (033D is its own, as Curse's: the facing - its loader's "else" part,
    // GAME.OVR 0x7A33, [0xC075]; 03DE is nothing there, so 0)
    if (a == 0x03DE) return 0;
    if (a && a <= 0x400 && a != 0x033D) a = dkk_addr(a);
    if (a == 0) return 0;
    if (a >= 0x4B00 && a <= 0x4EFF) return s_.area1[a - 0x4B00];
    if (a >= 0x7A00 && a <= 0x7BFF) return s_.table[a - 0x7A00];
    if (a >= 0x7C00 && a <= 0x7FFF) {
        // (its operand loader, GAME.OVR 0x72E2: the character codes read the
        // selected one's fields - a loaded monster's when LOAD CHARACTER chose
        // one - the rest the block itself)
        uint16_t v;
        const uint16_t off = static_cast<uint16_t>(a - 0x7C00);
        if (a == 0x7D00 && not_found_) {
            not_found_ = false;
            return 0;
        }
        if (const uint8_t* mr = sel_rec()) {
            if (party::script_value_dkk(mr, nullptr, (party_ ? party_->count : 0) + sel_mon_, off, &v)) return v & 0xFF;
        } else if (party_ && party_->sel() && party::script_value_dkk(*party_, off, &v)) {
            return v & 0xFF;
        }
        if (a == 0x7F12) return s_.game_area;
        return s_.area2[off];
    }
    if (a >= kBase && a < kBase + s_.code_cap) return code_of(s_)[a - kBase];
    switch (a) {
    case 0x033D: return static_cast<uint16_t>(s_.dir);
    case 0xC04B: return static_cast<uint16_t>(s_.x);
    case 0xC04C: return static_cast<uint16_t>(s_.y);
    case 0xC04D: return static_cast<uint16_t>(s_.dir / 2);
    case 0xC04E: return s_.wall_ahead;
    case 0xC04F: return s_.roof;
    }
    return 0;
}

void Vm::dkk_write(uint16_t a, uint16_t v, int size)
{
    if (probe_ && ((a >= 0x7C00 && a < 0x7EB0) || a == 0x7F12 || a >= 0x8000)) {
        probe_bad_ = true;              // (a dry run: a character's field, the area, the code)
        return;
    }
    if (size == 2 && a >= 0x7C00 && a <= 0x7FFF) {
        // (a character field takes the whole value; the block its bytes)
        const uint16_t off = static_cast<uint16_t>(a - 0x7C00);
        s_.area2[off] = static_cast<uint8_t>(v);
        if (off + 1 < 0x400) s_.area2[off + 1] = static_cast<uint8_t>(v >> 8);
        if (off == 0) cleared_name_ = true;             // (its write switch: offset 0 sets the flag, any value)
        if (uint8_t* mr = sel_rec()) party::script_set_dkk(mr, nullptr, off, v);
        else if (party_ && party_->sel()) party::script_set_dkk(*party_->sel(), off, v);
        if (a == 0x7F12) s_.game_area = static_cast<uint8_t>(v);
        return;
    }
    if (size == 2) {
        dkk_write(a, v & 0xFF, 1);
        dkk_write(static_cast<uint16_t>(a + 1), v >> 8, 1);
        return;
    }
    if (a && a <= 0x400) a = dkk_addr(a);      // (033D / 03DE: nothing - its writer has neither)
    if (a == 0) return;
    const uint8_t b = static_cast<uint8_t>(v);
    if (a >= 0x4B00 && a <= 0x4EFF) {
        s_.area1[a - 0x4B00] = b;
        return;
    }
    if (a >= 0x7A00 && a <= 0x7BFF) {
        s_.table[a - 0x7A00] = b;
        return;
    }
    if (a >= 0x7C00 && a <= 0x7FFF) {
        // (the block, then its write switch GAME.OVR 0x7642: the selected
        // character's fields)
        const uint16_t off = static_cast<uint16_t>(a - 0x7C00);
        s_.area2[off] = b;
        // (its write switch GAME.OVR 0x7642: offset 0 sets the name flag
        // [0xDB61] whatever the value; LOAD CHARACTER's removal (0xB5A) also
        // wants [0xDB60], which nothing in the program ever sets - so, as the
        // original, no member leaves this way: cleared_status_ stays false)
        if (a == 0x7C00) cleared_name_ = true;
        if (uint8_t* mr = sel_rec()) party::script_set_dkk(mr, nullptr, off, b);
        else if (party_ && party_->sel()) party::script_set_dkk(*party_->sel(), off, b);
        if (a == 0x7F12) s_.game_area = b;
        return;
    }
    if (a >= kBase && a < kBase + s_.code_cap) {
        code_of(s_)[a - kBase] = b;
        return;
    }
    switch (a) {
    case 0xC04B: s_.x = b & pos_mask(); s_.moved = true; break;
    case 0xC04C: s_.y = b & pos_mask(); s_.moved = true; break;
    case 0xC04D: s_.dir = (b % 4) * 2; s_.moved = true; break;
    case 0xC04F: if (set_.pool_map) s_.roof = b; break;      // (Pool: its DS 0x6AB1, a plain variable)
    default: break;
    }
}

uint16_t Vm::dk_read(uint16_t a, int size) const
{
    if (set_.curse_bytes) return dkk_read(a, size);
    if (size == 2) return static_cast<uint16_t>(dk_read(a, 1) | dk_read(static_cast<uint16_t>(a + 1), 1) << 8);
    if (a == 0) return 0;
    if (a <= 0x400) {
        const bool three_d = s_.area1[0x21] != 0;
        switch (a) {
        case 0x10: {                    // a member detecting magic (effect 5)
            for (int i = 0; party_ && i < party_->count; ++i)
                if (party_->m[i].has_affect(5)) return 1;
            return 0;
        }
        case 0x11: return static_cast<uint16_t>(three_d ? s_.dir / 2 : s_.dir);
        case 0x23: return static_cast<uint16_t>(s_.dir);
        case 0x2D: return s_.roof;
        case 0x32: return s_.wall_ahead;
        case 0x34: return static_cast<uint16_t>(s_.x);
        case 0x35: return static_cast<uint16_t>(s_.y);
        case 0x3D: if (set_.queen_sq) return s_.sq_bits; break;
        }
        return s_.area1[a - 1];
    }
    if (a <= 0x5FE) {
        // the selected character's own record (a loaded monster's: no ext)
        const uint16_t off = static_cast<uint16_t>(a - 0x401);
        if (const uint8_t* mr = sel_rec()) return party::darkness_byte(mr, nullptr, 0, off);
        if (party_ && party_->sel()) {
            const party::Character& c = *party_->sel();
            if (off == 0xAD && set_.krynn_race) return c.ext[party::kExtRace];
            return party::darkness_byte(c.rec, c.ext, c.n_items, off);
        }
        return 0;
    }
    if (a >= kBase && a < kBase + s_.code_cap) return code_of(s_)[a - kBase];
    return 0;
}

void Vm::dk_write(uint16_t a, uint16_t v, int size)
{
    if (set_.curse_bytes) {
        dkk_write(a, v, size);
        return;
    }
    if (size == 2) {
        dk_write(a, v & 0xFF, 1);
        dk_write(static_cast<uint16_t>(a + 1), v >> 8, 1);
        return;
    }
    const uint8_t b = static_cast<uint8_t>(v);
    if (a == 0) return;
    if (probe_ && (a > 0x400 || a == 0x3A || a == 0x41)) {
        probe_bad_ = true;              // (a dry run: a character's record, the code, the frame / season)
        return;
    }
    if (a <= 0x400) {
        switch (a) {
        case 0x11:                      // facing (0-3 in 3D, 0-7 outside)
            s_.dir = s_.area1[0x21] ? (b % 4) * 2 : b & 7;
            s_.moved = true;
            return;
        case 0x34: s_.x = b & pos_mask(); s_.moved = true; return;
        case 0x35: s_.y = b & pos_mask(); s_.moved = true; return;
        case 0x3A:                      // the frame's style: BORDERS block (4: 0)
            if (b < 5 && b != s_.area1[0x39]) {
                s_.area1[0x39] = b;
                h_.style(b == 4 ? 0 : b);
            }
            return;
        }
        s_.area1[a - 1] = b;
        // (Treasures: a write to 0x41 reads the season's colours, game
        // byte 0x41 - its operand loader ovr 0x7D28 -> o144+0x9F3)
        if (a == 0x41 && set_.tr_ops) h_.season();
        return;
    }
    if (a <= 0x5FE) {
        if (party_ && party_->sel() && sel_mon_ < 0) party::darkness_script_set(*party_->sel(), static_cast<uint16_t>(a - 0x401), b);
        return;
    }
    if (a >= kBase && a < kBase + s_.code_cap) code_of(s_)[a - kBase] = b;
}

void Vm::put(const Op& o, uint16_t v)
{
    if (set_.byte_map) dk_write(o.word(), v, o.code == 1 ? 1 : 2);
    else set(o.word(), v);
}

uint16_t Vm::get(uint16_t a) const
{
    if (set_.byte_map) return a == 0x7EE1 ? 0xFF : dk_read(set_.curse_bytes ? a : dk_addr(a), 1);    // (no head pictures)
    if (a >= 0x4B00 && a <= 0x4EFF) return word_at(s_.area1, (a - 0x4B00u) * 2);
    if (a >= 0x7A00 && a <= 0x7BFF) return word_at(s_.table, (a - 0x7A00u) * 2);
    if (a >= 0x7C00 && a <= 0x7FFF) {
        // The selected character's fields
        uint16_t v;
        if (a == 0x7D00 && not_found_) {
            not_found_ = false;                            // LOAD CHARACTER found no one
            return 0;
        }
        const uint16_t off = krynn_coin_code(static_cast<uint16_t>(a - 0x7C00));
        coins_touch(a, false);
        // Champions' field switch (GAME.OVR 0x93DE): code 0xCD is the knight's level (record 0x100 - its levels
        // from 0xF9, the knight last; the engine's 0x109 + 7). Sir Dargaard's tomb asks it ("ONLY A KNIGHT CAN
        // PASS THE TESTS", ECL2 block 67) - Secret's switch has no such code
        if (set_.krynn_coins && off == 0xCD) {
            const uint8_t* r = sel_rec();
            if (!r && party_ && party_->sel()) r = party_->sel()->rec;
            if (r) return r[0x109 + 7];
        }
        if (const uint8_t* mr = sel_rec()) {
            // a loaded monster LOAD CHARACTER chose (its place: after the party)
            const int at = (party_ ? party_->count : 0) + sel_mon_;
            if (set_.secret_fields ? party::script_value_secret(mr, nullptr, at, off, &v)
                                   : party::script_value(mr, at, off, &v, set_.pool_map))
                return v;
        } else if (party_ && (set_.secret_fields ? party::script_value_secret(*party_, off, &v)
                                                 : party::script_value(*party_, off, &v, set_.pool_map))) {
            return v;
        }
        if (a == 0x7D00) return 0;                         // "no character loaded"
        if (a == 0x7F12) return s_.game_area;
        return word_at(s_.area2, (a - 0x7C00u) * 2);
    }
    if (a >= kBase && a < kBase + s_.code_cap) return code_of(s_)[a - kBase];
    if (set_.facing_alias && a == set_.facing_alias) a = 0xC04D;
    switch (a) {
    case 0x033D: return static_cast<uint16_t>(s_.dir);
    case 0x03DE: return sound_kind_;
    case 0xC04B: return static_cast<uint16_t>(s_.x);
    case 0xC04C: return static_cast<uint16_t>(s_.y);
    case 0xC04D: return static_cast<uint16_t>(s_.dir / 2);
    case 0xC04E: return s_.wall_ahead;
    case 0xC04F: return s_.roof;
    case 0xC059: return view_bytes_[0];
    case 0xC05F: return view_bytes_[1];
    }
    return 0;
}

void Vm::set(uint16_t a, uint16_t v)
{
    if (probe_) {
        // (a dry run: only the scripts' own memory - nothing that reaches a character, the map, the walls or
        // the code)
        const bool ok = (a >= 0x4B00 && a <= 0x4EFF) || (a >= 0x7A00 && a <= 0x7BFF) ||
                        (a >= 0x7EB0 && a <= 0x7FFF && a != 0x7F12 && !(a >= 0x7F22 && a <= 0x7F26)) || a == 0x7EC9 ||
                        (a >= 0xC04B && a <= 0xC04D);      // (the party's square and facing: put back by probe_restore)
        if (!set_.byte_map && !ok) {        // (Darkness's family: dk_write / dkk_write guard their own)
            probe_bad_ = true;
            return;
        }
    }
    if (set_.byte_map) {
        dk_write(set_.curse_bytes ? a : dk_addr(a), v, 1);
        return;
    }
    if (a >= 0x4B00 && a <= 0x4EFF) {
        word_to(s_.area1, (a - 0x4B00u) * 2, v);
        return;
    }
    if (a >= 0x7A00 && a <= 0x7BFF) {
        word_to(s_.table, (a - 0x7A00u) * 2, v);
        return;
    }
    if (a >= 0x7C00 && a <= 0x7FFF) {
        coins_touch(a, true);
        word_to(s_.area2, (a - 0x7C00u) * 2, v);
        if (a == 0x7C00 && v == 0) cleared_name_ = true;
        if (a == 0x7D00 && v == 0) cleared_status_ = true;
        const uint16_t off = krynn_coin_code(static_cast<uint16_t>(a - 0x7C00));
        if (uint8_t* mr = sel_rec()) {
            if (a < 0x7EB0) {
                if (set_.secret_fields) party::script_set_secret(mr, off, v);
                else party::script_set(mr, off, v);
            }
        } else if (party_ && a < 0x7EB0) {
            if (set_.secret_fields) party::script_set_secret(*party_, off, v);
            else party::script_set(*party_, off, v);
        }
        if (a == 0x7F12) s_.game_area = static_cast<uint8_t>(v);
        if ((a == 0x7F22 || a == 0x7F24 || a == 0x7F26) && v > 0x80) h_.load_walls(1 + (a - 0x7F22) / 2, v & 0x7F);
        return;
    }
    if (a >= kBase && a < kBase + s_.code_cap) {
        code_of(s_)[a - kBase] = static_cast<uint8_t>(v);
        return;
    }
    if (set_.facing_alias && a == set_.facing_alias) a = 0xC04D;
    switch (a) {
    case 0x03DE: sound_kind_ = v; break;
    case 0xC04B: s_.x = static_cast<int8_t>(v) & pos_mask(); s_.moved = true; break;
    case 0xC04C: s_.y = static_cast<int8_t>(v) & pos_mask(); s_.moved = true; break;
    case 0xC04D: s_.dir = (v % 4) * 2; s_.moved = true; break;
    case 0xC04F: if (set_.pool_map) s_.roof = static_cast<uint8_t>(v); break;   // (Pool: its DS 0x6AB1, a plain variable)
    case 0xC059: view_bytes_[0] = static_cast<uint8_t>(v); break;     // (seen at the next redraw)
    case 0xC05F: view_bytes_[1] = static_cast<uint8_t>(v); break;
    default: break;
    }
}

// Strings in memory: a character a word (a byte in the script), 0 ends
void Vm::store_string(uint16_t a, const char* t)
{
    const uint16_t name_at = set_.byte_map && !set_.curse_bytes ? 0x401 : 0x7C00;      // (Darkness: its record's name)
    uint8_t* mr = a == name_at ? sel_rec() : nullptr;
    if (a == name_at && (mr || (party_ && party_->sel()))) {
        // The selected character's name
        uint8_t* r = mr ? mr : party_->sel()->rec;
        size_t n = strlen(t);
        if (n > party::kNameMax) n = party::kNameMax;
        r[0] = static_cast<uint8_t>(n);
        memcpy(r + 1, t, n);
        return;
    }
    for (;; ++t) {
        set(a, static_cast<uint8_t>(*t));
        a = static_cast<uint16_t>(a + 1);
        if (!*t) break;
    }
}

void Vm::read_string(uint16_t a, char* out, size_t cap) const
{
    if (a == (set_.byte_map && !set_.curse_bytes ? 0x401 : 0x7C00)) {
        const uint8_t* r = sel_rec();
        if (!r && party_ && party_->sel()) r = party_->sel()->rec;
        if (r) {                                // the selected character's name
            size_t n = r[0] < party::kNameMax ? r[0] : party::kNameMax;
            if (cap && n > cap - 1) n = cap - 1;
            if (cap) {
                memcpy(out, r + 1, n);
                out[n] = 0;
            }
            return;
        }
    }
    size_t o = 0;
    for (; o + 1 < cap; ++o, a = static_cast<uint16_t>(a + 1)) {
        const uint16_t c = get(a) & 0xFF;
        if (!c) break;
        out[o] = static_cast<char>(c);
    }
    if (cap) out[o] = 0;
}

// ---- operands -----------------------------------------------------------------

void Vm::add_string(const char* src, size_t n, bool packed)
{
    if (n_slots_ >= kMaxStrings) return;
    char* dst = arena_ + arena_used_;
    const size_t room = sizeof arena_ - arena_used_;
    if (room < 2) return;
    if (packed) {
        unpack_string(reinterpret_cast<const uint8_t*>(src), n, dst, room);
    } else {
        const size_t k = n < room - 1 ? n : room - 1;
        memcpy(dst, src, k);
        dst[k] = 0;
    }
    arena_used_ += strlen(dst) + 1;
    slot_[n_slots_++] = dst;
}

// Reads n operands after position pc_ (the opcode, or the last operand byte
// when continuing a list); pc_ ends on the last byte read + 1
// Pool's addresses where the engine keeps them (ecl::vm_address)
void Vm::to_map(Op& o) const
{
    const uint16_t a = vm_address(set_, o.word());
    o.low = static_cast<uint8_t>(a);
    o.high = static_cast<uint8_t>(a >> 8);
}

// A jump's target: a plain number is a code address too
uint16_t Vm::target(const Op& o) const { return o.code == 2 ? vm_address(set_, o.word()) : o.word(); }

bool Vm::operands(int n, Op* out)
{
    uint32_t p = pc_;
    for (int i = 0; i < n; ++i) {
        Op o{};
        o.code = byte_at(p + 1);
        o.low = byte_at(p + 2);
        p += 2;
        if (o.code == 1 || o.code == 2 || o.code == 3) {
            o.high = byte_at(++p);
            if (o.code != 2) to_map(o);
        } else if (o.code == 0x80) {
            if (p + o.low >= s_.code_cap) return false;
            o.str = n_slots_;
            add_string(reinterpret_cast<const char*>(code_of(s_) + p + 1), o.low, true);
            p += o.low;
        } else if (o.code == 0x81) {
            o.high = byte_at(++p);
            to_map(o);
            o.str = n_slots_;
            char tmp[256];
            read_string(o.word(), tmp, sizeof tmp);
            add_string(tmp, strlen(tmp), false);
        }
        if (p >= s_.code_cap) return false;
        out[i] = o;
    }
    pc_ = p + 1;
    return true;
}

uint16_t Vm::value(const Op& o) const
{
    switch (o.code) {
    case 0: return o.low;
    case 1:
    case 3: return set_.byte_map ? dk_read(o.word(), o.code == 1 ? 1 : 2) : get(o.word());
    case 2:
    case 0x81: return o.word();
    }
    return 0;
}

const char* Vm::string_of(const Op& o) const
{
    if (o.str >= 0 && o.str < n_slots_) return slot_[o.str];
    return "";
}

// ---- running ------------------------------------------------------------------

bool Vm::init_script(bool reload)
{
    uint32_t e[5];
    if (!entries(code_of(s_), s_.code_len, set_, e)) return false;
    for (int i = 0; i < 5; ++i) entry_[i] = static_cast<uint16_t>(e[i] == 0xFFFFFFFFu ? 0 : kBase + e[i]);
    sp_ = 0;
    view_set_ = false;
    for (bool& f : flags_) f = false;
    cleared_name_ = cleared_status_ = false;
    sel_mon_ = -1;
    n_runes_ = 0;
    memset(rune_map_, 0, sizeof rune_map_);
    reset_encounter();
    enc_phase_ = EncPhase::None;
    enc_.in_menu = false;
    set(0x7EE1, 0xFF);                 // no head picture
    view_bytes_[0] = 0x41;             // (Pool: the view's colours as each area starts)
    view_bytes_[1] = 0x09;
    set(0x7ED2, 0);
    set(0x7ED3, 0);
    if (set_.curse_bytes) {
        // Death Knights (its operand loader GAME.OVR 0x6E50): Curse's
        // per-block bytes 0x4C00-0x4C1F and 0x7F79-0x7F82 cleared but in the
        // block a saved game was loaded in
        if (!reload) {
            memset(s_.area1 + 0x100, 0, 0x20);
            memset(s_.area2 + 0x379, 0, 10);
        }
        return true;
    }
    if (set_.byte_map) {
        // Darkness: each block's variables (0x97-0xC8) cleared at its start
        // but in the block a saved game was loaded in; the mode stays
        if (!reload) memset(s_.area1 + 0x96, 0, 50);
        return true;
    }
    if (!reload) {
        // (Pool: 0x4C00-0x4C1F - DOSBox, a load in the city's block 14: its
        // 0x4C20 kept)
        const uint16_t last = set_.pool_map ? 0x4C1F : 0x4C20;
        for (uint16_t a = 0x4C00; a <= last; ++a) set(a, 0);
        for (uint16_t a = 0x7F79; a <= 0x7F82; ++a) set(a, 0);
    }
    set(0x4BE6, 1);                    // in a 3D area unless the script says
    // The area's "no spells / no items' Use" word cleared as each script starts, with 0x7ED2 / 0x7ED3 above - the
    // same routine in PoolRad (GAME.OVR 0x771B), Curse (0x8352), Secret (0x92B8), Gateway (0x970E) and Champions
    // (0x8CBB): a script that wants it sets it again (PoolRad's lizard men's keep, ECL8 block 16, the only one).
    // Not cleared before 0.280.1: the keep's no-magic followed the party everywhere after it (a player's report).
    // (Death Knights' and Darkness's scripts clear their own; those two programs don't.)
    set(0x4BE5, 0);
    return true;
}

void Vm::stop_script()
{
    stop_ = true;
    sp_ = 0;
    reset_encounter();
}

void Vm::restore_selected()
{
    if (!restore_) return;
    restore_ = false;
    sel_mon_ = -1;
    not_found_ = false;                 // (the member selected again: a LOAD CHARACTER past the party is forgotten)
    if (party_ && start_sel_ >= 0 && start_sel_ < party_->count) party_->selected = start_sel_;
}

// Game Fixes: a member's coins (0x7CBB copper ... 0x7CC3 platinum) as the
// script first looks at them are the highest coins worth the same - a price
// in platinum then takes gold, electrum ... (the original compares the
// platinum alone: Phlan's inn refused a member with 30 gold). A first
// write only marks them (a script setting a coin outright keeps the rest).
uint16_t Vm::krynn_coin_code(uint16_t off) const
{
    if (!set_.krynn_coins) return off;
    switch (off) {
    case 0xBB: return 0xBF;                    // coin 0 (silver): electrum's place
    case 0xBD: return 0xBB;                    // copper
    case 0xBF: return 0xBD;                    // bronze: silver's
    case 0xC1: return 0xC3;                    // platinum
    case 0xC3: return 0xC1;                    // steel: gold's
    default:   return off;
    }
}

void Vm::coins_touch(uint16_t a, bool write) const
{
    if (!set_.five_coins || a < 0x7CBB || a > 0x7CC3 || ((a - 0x7CBB) & 1) || !rules::enh(rules::kEnhCoins)) return;
    if (sel_mon_ >= 0 || !party_ || !party_->sel() || party_->selected >= 16) return;
    const uint16_t bit = static_cast<uint16_t>(1u << party_->selected);
    if (coins_seen_ & bit) return;
    coins_seen_ |= bit;
    if (!write) rules::coins_up(*party_->sel());
}

// The script ended: the coins it touched made the highest (a reward in
// copper becomes gold and platinum)
void Vm::coins_done()
{
    for (int i = 0; coins_seen_ && party_ && i < party_->count && i < 16; ++i)
        if (coins_seen_ & (1u << i)) rules::coins_up(party_->m[i]);
    coins_seen_ = 0;
}

void Vm::party_size()
{
    if (party_) set(0x7F3E, static_cast<uint16_t>(party_->count));
}

// 0 .. n - 1 (n > 0): every random number the scripts use
uint32_t Vm::rnd(uint32_t n)
{
    if (create::g_tp_seed) {
        const int r = create::tp_random(static_cast<int>(n));
#ifdef CYD_TEST_HOOKS
        if (create::g_die_hook && n > 0) {
            const int v = create::g_die_hook(static_cast<int>(n));
            if (v >= 0) return static_cast<uint32_t>(v) < n ? static_cast<uint32_t>(v) : n - 1;
        }
#endif
        return static_cast<uint32_t>(r);
    }
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
#ifdef CYD_TEST_HOOKS
    if (create::g_die_hook && n > 0) {
        const int v = create::g_die_hook(static_cast<int>(n));
        if (v >= 0) return static_cast<uint32_t>(v) < n ? static_cast<uint32_t>(v) : n - 1;
    }
#endif
    return n ? rng_ % n : 0;
}

int queen_target_hooks(party::Character& tg, const party::Character& sel, bool fixes, bool* miss, int roll, int rounds)
{
    // (DQK.EXE's handlers for event 0x10, the effect numbers its own:
    // Invisible 0x19 - 0x4E3DA; Invisible to Animals 0x45 - 0x4EDC3, the
    // holder's own flags & 0x45 (the attacker's with the Game Fixes); 0x2F
    // - 0x4E842, the attacker's flags & 4; the Magical Cloak 0x59 - 0x4F183,
    // the first a miss, marked in its data (& 0x10); blinking 0x25 needs
    // the fight's record - nothing here; Sees Invisible 0x18)
    int h = 0;
    *miss = false;
    if (tg.has_affect(0x19) && !sel.has_affect(0x18)) h -= 4;
    if (tg.has_affect(0x45)) {
        const party::Character& w = fixes ? sel : tg;
        if ((w.rec[0x14B] & 0x45) && !w.has_affect(0x18)) h -= 4;
    }
    if (tg.has_affect(0x2F) && (sel.rec[0x14B] & 4)) h -= 4;
    // (0x4F183: [0xAE4C] 0 and the roll byte [0xBEC5] 0 - the data's high
    // nibble cleared, the blow goes on; else unused - a miss, marked)
    for (int k = 0; k < tg.n_affects; ++k)
        if (tg.affects[k][0] == 0x59) {
            if ((rounds & 0xFF) == 0 && ((roll + h) & 0xFF) == 0) tg.affects[k][3] &= 0x0F;
            else if (!(tg.affects[k][3] & 0x10)) {
                tg.affects[k][3] |= 0x10;
                *miss = true;
            }
            break;
        }
    // 0xCF (0x528F8): one off, after the cloak
    if (tg.has_affect(0xCF)) --h;
    return h;
}

int queen_damage(bool made, int flags, int dmg, bool swapped, bool fixes)
{
    if (swapped && !fixes) return made ? ((flags & 0x10) ? dmg : -1) : dmg >> 1;    // (0x42650 / 0x4272A)
    return made ? ((flags & 0x10) ? dmg >> 1 : -1) : dmg;                          // (0x426BC)
}

uint8_t Vm::roll(int sides, int n)
{
    int t = 0;
    for (int k = 0; k < n; ++k) t += sides > 0 ? static_cast<int>(rnd(static_cast<uint32_t>(sides))) + 1 : 0;
    return static_cast<uint8_t>(t);             // (the games' dice: a byte)
}

// DAMAGE's lines one at a time (each on a line of its own), then "press
// <enter>"; the whole party killed: "The entire party is killed!"
Stop Vm::damage_step()
{
    if (dmg_at_ < 0) return Stop::Running;
    if (dmg_pending_ >= 0) {
        // (Pool: the line just printed - its hit taken off now)
        const DmgLine& l = dmg_[dmg_pending_];
        dmg_pending_ = -1;
        if (party_ && l.who < party_->count) {
            party::Character& c = party_->m[l.who];
            c.rec[0x1A4] = l.hp;
            c.rec[0x195] = l.st;
            c.rec[0x196] = l.inc;
            h_.party_changed();
        }
    }
    if (dmg_at_ < 2 * n_dmg_) {
        // (Pool: no new line - each line is printed from column 38, where
        // its two spaces wrap it to the window's left; START ovr8 +0x20CC;
        // DOSBox, Stojanow Gate's volley of rocks)
        if (set_.pool_map && !(dmg_at_ & 1)) ++dmg_at_;
        const int k = dmg_at_++;
        text_ = "\n";
        if (k & 1) {
            const DmgLine& l = dmg_[k / 2];
            char nm[20] = {};
            if (party_ && l.who < party_->count) party_->m[l.who].name(nm, sizeof nm);
            const char* ind = "  ";
            if (l.dies) {
                snprintf(dmg_text_, sizeof dmg_text_, "%s%s%s", ind, nm, word(kWDies));
                h_.sound(5);                                // (the death sound)
            }
            else snprintf(dmg_text_, sizeof dmg_text_, "%s%s%s%d%s", ind, nm, word(kWIsHitFor), l.amount, word(kWPointsOfDamage));
            text_ = dmg_text_;
            if (dmg_stepwise_) dmg_pending_ = k / 2;
        }
        clear_ = false;
        return wait_for(Wait::Print);
    }
    if (dmg_killed_ && dmg_at_ == 2 * n_dmg_) {
        ++dmg_at_;
        text_ = word(kWPartyKilled);
        clear_ = true;
        return wait_for(Wait::Print);
    }
    if (dmg_at_ == 2 * n_dmg_ + (dmg_killed_ ? 1 : 0)) {
        ++dmg_at_;
        return wait_for(Wait::Key);
    }
    dmg_at_ = -1;
    if (dmg_killed_) {
        dmg_killed_ = false;
        h_.party_killed();
    }
    return Stop::Running;
}

void Vm::compare(uint16_t a, uint16_t b)
{
    flags_[0] = a == b;
    flags_[1] = a != b;
    flags_[2] = a < b;
    flags_[3] = a > b;
    flags_[4] = a <= b;
    flags_[5] = a >= b;
}

void Vm::skip_next()
{
    Insn in;
    if (decode(code_of(s_), s_.code_len, pc_, set_, in)) pc_ = in.next;
    else ++pc_;
}

Stop Vm::wait_for(Wait w)
{
    wait_ = w;
    return Stop::Waiting;
}

Stop Vm::run(uint16_t address)
{
    if (address < kBase) return Stop::Stopped;
    pc_ = address - kBase;
    stop_ = new_script_ = false;
    if (address == entry_[1]) sprite_up_ = false;     // (after a step the view is drawn anew)
    if (wait_ == Wait::Combat) {
        // A fight never resumed (lost - the party menu after it, a load or a
        // new game next): its monsters are gone as after any fight, or the
        // next COMBAT (a shop, the vault, a treasure) would take them for a fight
        monsters_ = false;
        duel_ = false;
        sel_mon_ = -1;
    }
    wait_ = Wait::None;
    budget_ = kBudget;
    if (party_) start_sel_ = party_->selected;
    coins_done();                                      // (one left by a script never finished)
    return resume();
}

Stop Vm::resume()
{
    if (wait_ == Wait::Combat) {
        monsters_ = false;                              // the fight's monsters are gone
        duel_ = false;                                 // (and its arena flag: ovr4 +0x18AC)
        sel_mon_ = -1;
    }
    if (shop_goods_) {
        // SHOP n is left: its goods are no treasure. They stayed on the list and came up in the next fight's
        // treasure - the whole stock, free (Treasures' Ruathym, the PortMaster session's play-through,
        // 2026-11-23; the original, DOSBox from the same save: the shop, then the guards' fight - their own
        // items only)
        shop_goods_ = false;
        if (ground_) ground_->clear();
    }
    wait_ = Wait::None;
    n_runes_ = 0;
    budget_ = kBudget;                                  // (each stretch between waits has its own)
    if (enc_.pic_due) {
        // The monster's picture, after its sprite was seen for a moment
        enc_.pic_due = false;
        h_.picture(enc_.pic, enc_.head);
    }
    if (enc_phase_ != EncPhase::None) {
        const Stop r = encounter_step();
        if (r != Stop::Running) return r;
    }
    if (dmg_at_ >= 0) {
        const Stop r = damage_step();
        if (r != Stop::Running) return r;
    }
    if (xp_pause_) {
        xp_pause_ = false;
        pause_ms_ = game_delay();
        return wait_for(Wait::Pause);
    }
    if (dk_then_ != Wait::None) {
        const Wait w = dk_then_;
        dk_then_ = Wait::None;
        return wait_for(w);
    }
    while (!stop_) {
        if (--budget_ <= 0) {
            h_.log("script ran too long; stopped");
            stop_script();
            coins_done();
            return Stop::Error;
        }
        const Stop r = step();
        if (r != Stop::Running) {
            if (r != Stop::Waiting) coins_done();
            return r;
        }
    }
    coins_done();
    return new_script_ ? Stop::NewScript : Stop::Stopped;
}

// ---- the dry run (probe) ----------------------------------------------------------

struct Vm::ProbeSave {
    uint8_t  area1[sizeof(GameState::area1)], area2[sizeof(GameState::area2)], table[sizeof(GameState::table)];
    int      x, y, dir;
    uint8_t  wall_ahead, roof, sq_bits, game_area, script;
    bool     moved;
    uint32_t pc;
    uint32_t stack[32];
    int      sp, budget;
    bool     flags[6], stop, new_script;
    Wait     wait;
    uint32_t rng;
    uint16_t sound_kind, coins_seen;
    uint8_t  view_bytes[2];
    bool     not_found;
    char     arena[sizeof(Vm::arena_)];
    size_t   arena_used;
    int      n_slots;
    char*    slot[kMaxStrings];
    // (a walking probe's prints and menus: what the screen's text and menu were)
    const char* text;
    const char* prompt;
    const char* item[kMaxStrings];
    int      n_items;
    bool     clear;
    uint8_t  op;
    uint16_t dest;
    int      dest_size;
};

bool Vm::probe_safe(uint8_t op) const
{
    // (both families: GOTO, GOSUB, COMPARE, the arithmetic, RANDOM, SAVE, RETURN, COMPARE AND, the IFs, ON
    // GOTO / GOSUB, GETTABLE, AND, OR, SAVE TABLE; EXIT / RETURN with nothing to return to / Darkness's END
    // are the end, handled by probe)
    switch (op) {
    case 0x01: case 0x02: case 0x03: case 0x04: case 0x05: case 0x06: case 0x07: case 0x08: case 0x09:
    case 0x13: case 0x14: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: case 0x1B:
    case 0x25: case 0x26: case 0x2A: case 0x2F: case 0x30: case 0x35:
        return true;
    }
    return false;
}

bool Vm::begin_probe()
{
    if (probe_ || wait_ != Wait::None) return false;
    probe_ = new (std::nothrow) ProbeSave;
    if (!probe_) return false;
    ProbeSave& p = *probe_;
    memcpy(p.area1, s_.area1, sizeof p.area1);
    memcpy(p.area2, s_.area2, sizeof p.area2);
    memcpy(p.table, s_.table, sizeof p.table);
    p.x = s_.x; p.y = s_.y; p.dir = s_.dir;
    p.wall_ahead = s_.wall_ahead; p.roof = s_.roof; p.sq_bits = s_.sq_bits; p.game_area = s_.game_area; p.script = s_.script;
    p.moved = s_.moved;
    p.pc = pc_;
    memcpy(p.stack, stack_, sizeof p.stack);
    p.sp = sp_; p.budget = budget_;
    memcpy(p.flags, flags_, sizeof p.flags);
    p.stop = stop_; p.new_script = new_script_; p.wait = wait_;
    p.rng = rng_; p.sound_kind = sound_kind_; p.coins_seen = coins_seen_;
    memcpy(p.view_bytes, view_bytes_, sizeof p.view_bytes);
    p.not_found = not_found_;
    memcpy(p.arena, arena_, sizeof p.arena);
    p.arena_used = arena_used_; p.n_slots = n_slots_;
    memcpy(p.slot, slot_, sizeof p.slot);
    p.text = text_; p.prompt = prompt_; memcpy(p.item, item_, sizeof p.item); p.n_items = n_items_; p.clear = clear_;
    p.op = op_; p.dest = dest_; p.dest_size = dest_size_;
    return true;
}

void Vm::probe_restore()
{
    if (!probe_) return;
    const ProbeSave& p = *probe_;
    memcpy(s_.area1, p.area1, sizeof p.area1);
    memcpy(s_.area2, p.area2, sizeof p.area2);
    memcpy(s_.table, p.table, sizeof p.table);
    s_.x = p.x; s_.y = p.y; s_.dir = p.dir;
    s_.wall_ahead = p.wall_ahead; s_.roof = p.roof; s_.sq_bits = p.sq_bits; s_.game_area = p.game_area; s_.script = p.script;
    s_.moved = p.moved;
    pc_ = p.pc;
    memcpy(stack_, p.stack, sizeof p.stack);
    sp_ = p.sp; budget_ = p.budget;
    memcpy(flags_, p.flags, sizeof p.flags);
    stop_ = p.stop; new_script_ = p.new_script; wait_ = p.wait;
    rng_ = p.rng; sound_kind_ = p.sound_kind; coins_seen_ = p.coins_seen;
    memcpy(view_bytes_, p.view_bytes, sizeof p.view_bytes);
    not_found_ = p.not_found;
    memcpy(arena_, p.arena, sizeof arena_);
    arena_used_ = p.arena_used; n_slots_ = p.n_slots;
    memcpy(slot_, p.slot, sizeof slot_);
    text_ = p.text; prompt_ = p.prompt; memcpy(item_, p.item, sizeof item_); n_items_ = p.n_items; clear_ = p.clear;
    op_ = p.op; dest_ = p.dest; dest_size_ = p.dest_size;
    probe_bad_ = false;
}

void Vm::end_probe()
{
    if (!probe_) return;
    probe_restore();
    delete probe_;
    probe_ = nullptr;
}

int Vm::probe(uint16_t address, bool walk)
{
    if (!probe_ || address < kBase) return -1;
    pc_ = address - kBase;
    sp_ = 0;
    stop_ = false;
    probe_bad_ = false;
    probe_said_ = 0;
    probe_stop_op_ = 0;
    for (int n = 0; n < 2000; ++n) {
        if (pc_ >= s_.code_len) return -1;
        const uint8_t op = code_of(s_)[pc_];
        // (the end: EXIT, a RETURN with nothing to return to, Darkness's END)
        if (op == 0x00 || (op == 0x13 && sp_ == 0) || (set_.byte_map && op == 0x23))
            return (get(0x7EC9) & 0xFF) == 0xFF ? 1 : 0;
        // (walk: a print passed over as read, a menu's first answer taken - "THERE IS A STAIRWAY HERE. DO YOU WISH
        // TO GO UP?" Yes; the screen's text and menu put back by probe_restore)
        const bool talk = walk && (op == 0x11 || op == 0x12 || op == 0x15 || op == 0x2B);
        // (walk: CALL too - the step ahead / a redraw / a frame, done dry by the CALL's probe branch; not Gateway's
        // CALL 0x80C, a question; the byte-map games' alone - the others' CALL draws)
        const bool call = walk && op == 0x2D && set_.byte_map;
        if (!talk && !call && !probe_safe(op)) {
            probe_stop_op_ = op;
#ifdef CYD_TEST_HOOKS
            if (getenv("PORTALDEBUG")) { char b[48]; snprintf(b, sizeof b, "probe stop: op %02X at %04X", op, pc_ + kBase); fprintf(stderr, "%s\n", b); }
#endif
            return -1;
        }
        const Stop r = step();
#ifdef CYD_TEST_HOOKS
        if (probe_bad_ && getenv("PORTALDEBUG")) fprintf(stderr, "probe stop: a bad write, op %02X\n", op);
#endif
        if (probe_bad_) return -1;
        if (talk && r == Stop::Waiting && wait_ == Wait::Print && text_) {
            // (what it said of stairs: "... DO YOU WISH TO GO " "UP" / "DOWN" - for the map's symbol)
            for (const char* q = text_; *q; ++q) {
                const bool start = q == text_ || q[-1] == ' ';
                if (start && strncmp(q, "UP", 2) == 0 && (q[2] == 0 || q[2] == ' ' || q[2] == '?' || q[2] == '.')) probe_said_ |= 1;
                if (start && strncmp(q, "DOWN", 4) == 0) probe_said_ |= 2;
                if (strncmp(q, "STAIR", 5) == 0) probe_said_ |= 4;
            }
        }
        if (talk && r == Stop::Waiting) {
            if (wait_ == Wait::Menu || wait_ == Wait::ListMenu) {
                if (set_.byte_map) dk_write(dest_, 0, dest_size_);
                else set(dest_, 0);
            }
            wait_ = Wait::None;
            continue;
        }
        if (r != Stop::Running) {
#ifdef CYD_TEST_HOOKS
            if (getenv("PORTALDEBUG")) { char b[48]; snprintf(b, sizeof b, "probe stop: r %d op %02X wait %d", (int)r, op, (int)wait_); fprintf(stderr, "%s\n", b); }
#endif
            return -1;
        }
    }
    return -1;                                       // (it never ended)
}

Stop Vm::answer(int v)
{
    if (enc_phase_ == EncPhase::Menu) {
        // The encounter menu: Combat, Wait, Flee, then Advance (seen from
        // afar) or Parlay (close by / outdoors). What each leads to comes
        // from the script; the result word: 0 the monsters flee, 1 combat,
        // 2 the party flees, 3 parlay
        const bool near = enc_.distance == 0 || !get(0x4BE6);
        int sel = v;
        if (near && sel == 3) sel = 4;
        if (sel < 0 || sel > 4) sel = 1;
        // The party's slowest and fastest movement (no party: 12, a person on
        // foot): every member, out of action too, doubled when hasted, halved
        // when slowed (coab's facts: calc_group_inituative, a byte each)
        int party_min = 12, party_max = 12;
        if (party_ && party_->count) {
            party_min = 255;
            party_max = 0;
            for (int i = 0; i < party_->count; ++i) {
                const party::Character& c = party_->m[i];
                int mv = c.movement();
                if (haste_ && c.has_affect(haste_)) mv = (mv * 2) & 0xFF;
                else if (slow_ && c.has_affect(slow_)) mv >>= 1;
                if (mv < party_min) party_min = mv;
                if (mv > party_max) party_max = mv;
            }
        }
        auto result = [&](int r) {
            set(enc_dest_, static_cast<uint16_t>(r));
            enc_again_ = false;
        };
        auto note = [&](const char* t, bool again) {
            text_ = t;
            clear_ = true;
            enc_again_ = again;
            enc_phase_ = EncPhase::Note;
            return wait_for(Wait::Print);
        };
        auto approach = [&]() {
            if (enc_.distance > 0) {
                --enc_.distance;
                pool_enc_words();
                show_encounter();
                enc_again_ = true;
                return true;
            }
            return false;
        };
        enc_again_ = false;
        switch (enc_result_[sel]) {
        case 0:
            if (sel != 2) result(1);
            else result(party_min >= enc_flee_ ? 2 : 1);
            break;
        case 1:
            if (sel == 0) result(1);
            else if (sel == 1) return note(word(kWBothWait), true);
            else if (sel == 2) result(2);
            else if (sel == 3) {
                if (!approach()) return note(word(kWBothWait), true);
            } else if (!approach()) result(3);
            break;
        case 2:
            if (sel == 0 && enc_monster_speed_ <= party_max) {
                result(1);
                break;
            }
            result(0);
            return note(word(kWMonstersFlee), false);
        case 3:
            if (sel == 0) result(1);
            else if (sel == 1 || sel == 3) {
                if (!approach()) return note(word(kWBothWait), true);
            } else if (sel == 2) result(2);
            else if (!approach()) result(3);
            break;
        default:
            if (sel == 0) result(1);
            else if (sel == 2) result(2);
            else if (!approach()) result(3);
            break;
        }
        if (enc_again_) {
            enc_phase_ = EncPhase::Text;
            const Stop r = encounter_step();
            if (r != Stop::Running) return r;
        } else {
            enc_phase_ = EncPhase::None;
            enc_.in_menu = false;
        }
        return resume();
    }
    if (set_.byte_map) {
        // Darkness: the answer where its operand says (its size); YES NO's
        // and the menus' flags
        switch (op_) {
        case 0x15:
        case 0x2B:
        case 0x31: dk_write(dest_, static_cast<uint16_t>(v & 0xFF), dest_size_); break;
        case 0x0F: dk_write(dest_, static_cast<uint16_t>(v), dest_size_); break;
        case 0x22:                      // YES NO: "=" Yes, "<>" No
            for (bool& f : flags_) f = false;
            flags_[v == 0 ? 0 : 1] = true;
            break;
        case 0x39:
            if (party_ && v >= 0 && v < party_->count) party_->selected = v;
            break;
        default: break;
        }
        return resume();
    }
    switch (op_) {
    case 0x15:                          // VERTICAL MENU: the index
    case 0x2B:                          // HORIZONTAL MENU: the index (a byte)
        set(dest_, static_cast<uint16_t>(v & 0xFF));
        break;
    case 0x29:                          // ENCOUNTER MENU
        set(dest_, static_cast<uint16_t>(v));
        break;
    case 0x2C:                          // PARLAY: the value given for that answer
        if (v >= 0 && v < 5) set(dest_, answer_values_[v]);
        break;
    case 0x0F:
        set(dest_, static_cast<uint16_t>(v));
        break;
    case 0x39:                          // WHO: that member is selected
        if (party_ && v >= 0 && v < party_->count) {
            party_->selected = v;
            sel_mon_ = -1;
            not_found_ = false;
        }
        break;
    case 0x2D:                          // (Gateway's CALL 0x80C: Yes 0, No 1)
        set(dest_, static_cast<uint16_t>(v ? 1 : 0));
        // its scripts test the answer with the IF right after the call:
        // "=" on No, "<>" on Yes (every use in the game's blocks reads so -
        // "WOULD YOU LIKE TO REST" / IF = / leave)
        for (bool& f : flags_) f = false;
        flags_[v ? 0 : 1] = true;
        break;
    default: break;
    }
    return resume();
}

Stop Vm::answer_string(const char* t)
{
    if (op_ == 0x10) store_string(dest_, t && *t ? t : " ");
    return resume();
}

// Darkness's opcodes that differ from Curse's (darkness_facts.md S2), and
// those that write a result (its size from the operand). False: the common
// handler does it.
bool Vm::dk_step(Stop& r)
{
    Op o[kMaxOps];
    auto need = [&](int n) {
        if (operands(n, o)) return true;
        h_.log("bad operands");
        stop_script();
        r = Stop::Error;
        return false;
    };
    // n more operands into o[first..] (the rest read past)
    auto more = [&](int first, int n) {
        for (int k = 0; k < n; ++k) {
            Op t{};
            --pc_;
            if (!operands(1, &t)) return false;
            if (first + k < kMaxOps) o[first + k] = t;
        }
        return true;
    };
    auto size_of = [](const Op& op) { return op.code == 1 || op.code == 0 ? 1 : 2; };
    r = Stop::Running;
    switch (op_) {
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07: {                                // ADD SUBTRACT DIVIDE MULTIPLY: op3's size
        if (!need(3)) return true;
        const uint16_t a = value(o[0]), b = value(o[1]);
        uint16_t v = 0;
        if (op_ == 0x04) v = static_cast<uint16_t>(a + b);
        if (op_ == 0x05) v = static_cast<uint16_t>(b - a);
        if (op_ == 0x06) {
            v = b ? static_cast<uint16_t>(a / b) : 0;
            dk_write(0x29, b ? static_cast<uint16_t>(a % b) : 0, 1);
        }
        if (op_ == 0x07) v = static_cast<uint16_t>(a * b);
        put(o[2], v);
        return true;
    }
    case 0x08: {                                // RANDOM: 0 .. v
        if (!need(2)) return true;
        int max = value(o[0]) & 0xFF;
        if (max < 0xFF) ++max;
        put(o[1], static_cast<uint16_t>(max ? rnd(static_cast<uint32_t>(max)) : 0));
        return true;
    }
    case 0x09:                                  // SAVE: op2's size; a string as bytes + 0
        if (!need(2)) return true;
        if (o[0].code < 0x80) put(o[1], value(o[0]));
        else store_string(o[1].word(), string_of(o[0]));
        return true;
    case 0x0C: {                                // SETUP MONSTER: sprite, how far, picture, sides
        if (!need(4)) return true;
        enc_.sprite = static_cast<uint8_t>(value(o[0]));
        enc_.max = value(o[1]) & 0xFF;
        enc_.pic = static_cast<uint8_t>(value(o[2]));
        enc_.sides = static_cast<uint8_t>(value(o[3]));
        // (the original's sight routine sets the range itself on open ground,
        // after SETUP read the script's - so a range of 0 there is 2: DOSBox,
        // Treasures' overland "ENEMIES ATTACK!", the foes 12 squares off)
        if (open_ground()) enc_.max = 2;
        enc_.distance = sight();
        if (enc_.distance > enc_.max) enc_.distance = enc_.max;
        if (show_encounter()) {
            pause_ms_ = game_delay();
            r = wait_for(Wait::Pause);
        }
        return true;
    }
    case 0x0F:                                  // INPUT NUMBER
        if (!need(2)) return true;
        dest_ = o[1].word();
        dest_size_ = size_of(o[1]);
        r = wait_for(Wait::Number);
        return true;
    case 0x15: {                                // VERTICAL MENU
        if (!need(3)) return true;
        const int n = value(o[2]) & 0xFF;
        if (!more(3, n)) return true;
        dest_ = o[0].word();
        dest_size_ = size_of(o[0]);
        prompt_ = string_of(o[1]);
        n_items_ = 0;
        for (int i = 0; i < n && 3 + i < kMaxOps && n_items_ < kMaxStrings; ++i) item_[n_items_++] = string_of(o[3 + i]);
        r = wait_for(Wait::ListMenu);
        return true;
    }
    case 0x1D:                                  // PRESS KEY
        if (!need(0)) return true;
        prompt_ = word(kWDkPressKey);
        r = wait_for(Wait::Key);
        return true;
    case 0x1E:                                  // CHECKPARTY: read, nothing done (its program)
        need(6);
        return true;
    case 0x1F: {                                // JOURNAL n: the sentence, then a key
        if (!need(1)) return true;
        const int n = value(o[0]);
        snprintf(dk_text_, sizeof dk_text_, "%s%d%s", word(kWDkJournal), n, word(kWDkJournalEnd));
        h_.journal(n);
        text_ = dk_text_;
        clear_ = false;
        prompt_ = word(kWDkPressKey);
        dk_then_ = Wait::Key;
        r = wait_for(Wait::Print);
        return true;
    }
    case 0x21: {                                // LOAD FILES: map, look
        if (set_.curse_bytes) {
            // (Death Knights, its interpreter +0xDAA: the map alone - not 0xFF
            // / 0x7F, in 3D; the other two read and left)
            if (!need(3)) return true;
            const int a = value(o[0]) & 0xFF;
            if (a != 0xFF && a != 0x7F && get(0x4BE6)) {
                set(0x4BC5, static_cast<uint16_t>(a));
                h_.load_map(a);
                set(0x7EC9, 0);
            }
            return true;
        }
        if (!need(2)) return true;
        const int a = value(o[0]) & 0xFF, b = value(o[1]) & 0xFF;
        if (a < 0x7F && s_.area1[0x21]) {
            set(0x4BC5, static_cast<uint16_t>(a));
            h_.load_map(a);
            set(0x7EC9, 0);
        }
        if (b != 0xFF) h_.load_look(b);
        return true;
    }
    case 0x22:                                  // YES NO
        if (!need(0)) return true;
        dk_items_[0] = "Yes";
        dk_items_[1] = "No";
        {
            // ("Yes No" - its own words when the profile gives them)
            const char* w = word(kWDkYesNo);
            static char yes[8], no[8];
            if (*w && sscanf(w, "%7s %7s", yes, no) == 2) {
                dk_items_[0] = yes;
                dk_items_[1] = no;
            }
        }
        n_items_ = 2;
        item_[0] = dk_items_[0];
        item_[1] = dk_items_[1];
        prompt_ = "";
        r = wait_for(Wait::Menu);
        return true;
    case 0x23:                                  // END: the text window clear, the view back, EXIT
        if (!need(0)) return true;
        if (set_.tr_ops) h_.clear_text();       // (Treasures: the text window empty - DOSBox)
        h_.redraw();
        restore_selected();
        stop_script();
        return true;
    case 0x27: {                                // TREASURE: platinum, gems, jewelry, n items
        if (!need(4)) return true;
        const int n = value(o[3]) & 0xFF;
        if (ground_) {
            ground_->money[4] += value(o[0]);       // (added to what lies there: its program)
            ground_->money[5] += value(o[1]);
            ground_->money[6] += value(o[2]);
        }
        // (the items one at a time: there may be more than kMaxOps - the
        // debug block's 87)
        for (int k = 0; k < n; ++k) {
            Op t{};
            --pc_;
            if (!operands(1, &t)) return true;
            if (ground_) h_.item_row(value(t) & 0xFF, *ground_);
        }
        return true;
    }
    case 0x29:                                  // nothing (its program)
        need(0);
        return true;
    case 0x2A:                                  // GET TABLE: op3's size
        if (!need(3)) return true;
        put(o[2], dk_read(static_cast<uint16_t>(o[0].word() + (value(o[1]) & 0xFF)), size_of(o[2])));
        return true;
    case 0x2B:                                  // HORIZONTAL MENU
    case 0x31: {                                // WHAT MENU: "what do you do?", then the menu
        if (!need(2)) return true;
        const int n = value(o[1]) & 0xFF;
        if (!more(2, n)) return true;
        dest_ = o[0].word();
        dest_size_ = size_of(o[0]);
        n_items_ = 0;
        for (int i = 0; i < n && 2 + i < kMaxOps && n_items_ < kMaxStrings; ++i) item_[n_items_++] = string_of(o[2 + i]);
        prompt_ = "";
        if (op_ == 0x31) {
            text_ = word(kWDkWhatDo);
            clear_ = false;
            dk_then_ = Wait::Menu;
            r = wait_for(Wait::Print);
        } else {
            r = wait_for(Wait::Menu);
        }
        return true;
    }
    case 0x2C: {                                // SOUND: 2-14 an effect, 0x80 + n music
        if (!need(1)) return true;
        const int v = value(o[0]) & 0xFF;
        if (v > 0x7F) {
            h_.music(v & 0x7F);
        } else if (set_.music_ids && v >= set_.music_ids && v < set_.music_ids + 8) {
            h_.music(v - set_.music_ids + 1);
        } else if (v >= 2 && v <= 14) {
            h_.game_sound(v);
        }
        return true;
    }
    case 0x2D: {                                // CALL 1 / 2 / 3
        if (!need(1)) return true;
        // (the scripts write it as an address - CALL [0001] - and the
        // number is that address, as a jump's: not what memory holds there.
        // Treasures' inns: No puts the party back a square, CALL 1, and the
        // step script runs again on the square it is back on - DOSBox)
        const int w = o[0].code == 1 || o[0].code == 3 ? o[0].word() : value(o[0]);
        if (probe_) {
            // (a dry run - map_portal's: the step ahead taken, nothing drawn, no pause - the Flying Citadel's stairs
            // step the party with CALL 2 before their level's move)
            if (w == (set_.curse_bytes ? 0xC01E : 2)) {
                s_.x = (s_.x + (s_.dir == 2 ? 1 : s_.dir == 6 ? -1 : 0)) & pos_mask();
                s_.y = (s_.y + (s_.dir == 4 ? 1 : s_.dir == 0 ? -1 : 0)) & pos_mask();
                s_.moved = true;
            }
            return true;
        }
        if (set_.curse_bytes) {
            // (Death Knights' own CALL, GAME.OVR 0x2AB1: Curse-style
            // addresses - 0xC01E a step ahead (0x8519: x / y by the facing,
            // round 0-15, the square's flags and the wall ahead again, the
            // "moved" flag), 0x2DCB the square's flags and, when something
            // moved, the 3D view again (0x8981); 0xC018 the wall ahead)
            if (w == 0xC01E) {
                s_.x = (s_.x + (s_.dir == 2 ? 1 : s_.dir == 6 ? -1 : 0)) & pos_mask();
                s_.y = (s_.y + (s_.dir == 4 ? 1 : s_.dir == 0 ? -1 : 0)) & pos_mask();
                s_.moved = true;
                h_.square();
            } else if (w == 0x2DCB) {
                h_.square();
                if (s_.moved) h_.redraw();
            } else if (w == 0xC018) {
                h_.square();
            }
            return true;
        }
        if (w == 1) {
            h_.redraw();
        } else if (w == 2) {                    // a step ahead
            s_.x = (s_.x + (s_.dir == 2 ? 1 : s_.dir == 6 ? -1 : 0)) & pos_mask();
            s_.y = (s_.y + (s_.dir == 4 ? 1 : s_.dir == 0 ? -1 : 0)) & pos_mask();
            s_.moved = true;
            h_.redraw();
        } else if (w == 3) {                    // the picture's next frame
            h_.anim_step();
            pause_ms_ = game_delay();
            r = wait_for(Wait::Pause);
        }
        return true;
    }
    case 0x2F:
    case 0x30: {                                // AND / OR
        if (!need(3)) return true;
        const uint16_t v = static_cast<uint8_t>(op_ == 0x2F ? (value(o[0]) & value(o[1])) : (value(o[0]) | value(o[1])));
        compare(0, v);
        put(o[2], v);
        return true;
    }
    case 0x35:                                  // SAVE TABLE: op1's size
        if (!need(3)) return true;
        dk_write(static_cast<uint16_t>(o[1].word() + value(o[2])), value(o[0]), size_of(o[0]));
        return true;
    case 0x37: {                                // FIND NPC: a name's place in the party (0xFF none; +0x80 not okay)
        if (set_.curse_bytes) {
            // (Death Knights: LOAD PIECES - the look of each wall slot, 0xFF
            // / 0x7F none; its scripts give slot 1 alone: the look's WALLDEF
            // block of three sets with its tiles and background)
            if (!need(3)) return true;
            const int b = value(o[0]) & 0xFF;
            if (b != 0xFF && b != 0x7F) h_.load_look(b);
            return true;
        }
        if (!need(2)) return true;
        const char* nm = string_of(o[0]);
        int place = 0xFF;
        for (int i = 0; party_ && i < party_->count && place == 0xFF; ++i) {
            const party::Character& c = party_->m[i];
            char n[20];
            c.name(n, sizeof n);
            if (c.rec[0xF7] >= 0x80 && !strcmp(n, nm)) place = i | (c.health() == party::Okay ? 0 : 0x80);
        }
        dk_write(o[1].word(), static_cast<uint16_t>(place), o[0].code >= 0x80 ? 2 : size_of(o[0]));
        return true;
    }
    case 0x3A:                                  // DELAY: 600 ms
        if (!need(0)) return true;
        pause_ms_ = 600;
        r = wait_for(Wait::Pause);
        return true;
    case 0x3C: {                                // SHOP n (1-11; Treasures 1-16)
        if (!need(1)) return true;
        int n = value(o[0]) & 0xFF;
        if (n < 1 || n > set_.shops) n = 1;
        if (ground_) {
            ground_->clear();
            h_.shop_items(n, *ground_);
            shop_goods_ = true;
        }
        r = wait_for(Wait::Shop);
        return true;
    }
    case 0x41: {                                // EXPERIENCE: who (0 the selected), amount x 100
        if (!need(2)) return true;
        const bool all = value(o[0]) != 0;
        // (Death Knights, its interpreter +0x25F1: the amount itself, shared
        // by the classes held - the knight's too)
        const uint32_t amount = static_cast<uint32_t>(value(o[1])) * (set_.curse_bytes ? 1u : 100u);
        const int kinds = set_.curse_bytes ? 8 : 7;
        for (int i = 0; party_ && i < party_->count; ++i) {
            if (!all && i != party_->selected) continue;
            party::Character& c = party_->m[i];
            if (c.health() != party::Okay) continue;
            int classes = 0;
            for (int k = 0; k < kinds; ++k) classes += c.rec[0x109 + k] > 0;
            if (!classes) classes = 1;
            uint32_t xp = party::exp_plus(c.exp(), amount / static_cast<uint32_t>(classes));
            for (int k = 0; k < 4; ++k) c.rec[0x127 + k] = static_cast<uint8_t>(xp >> (8 * k));
        }
        h_.party_changed();
        return true;
    }
    case 0x42: {                                // Treasures: LOAD 3D - the map, the wall slots' blocks
        if (!set_.tr_ops) return false;
        if (!need(4)) return true;
        const int a = value(o[0]) & 0xFF;
        if (a < 0x7F && s_.area1[0x21]) {
            set(0x4BC5, static_cast<uint16_t>(a));
            h_.load_map(a);
            set(0x7EC9, 0);
        }
        // (each slot its block - one of 3 sets fills the slots from it on;
        // 0 or 0xFF empties the slot: ov43+0xF2D)
        for (int slot = 0; slot < 3; ++slot) {
            const int b = value(o[1 + slot]) & 0xFF;
            h_.load_slot(slot, b == 0 || b == 0xFF ? -1 : b);
        }
        h_.slots_done();
        return true;
    }
    case 0x43:                                  // Treasures: FIND ITEM - type (0 any), the name words
    case 0x44: {                                // DESTROY ITEM: the first such item (ov43+0x1BDC, +0x2764)
        if (!set_.tr_ops) return false;
        if (!need(4)) return true;
        find_item_words(o, op_ == 0x44);
        return true;
    }
    default:
        return false;
    }
}

// FIND ITEM / DESTROY ITEM by the item type (0 any) and three name words
// (Treasures' 0x43 / 0x44, Gateway's 0x32 / 0x40): the party's items in
// order; destroying takes the first such item only
void Vm::find_item_words(const Op* o, bool destroy)
{
    {
        const int type = value(o[0]) & 0xFF;
        // (the three words compared as the program does: the item's 0x2F-0x31
        // against the 4th, 3rd and 2nd operands; the 2nd 0: any words)
        const uint8_t w[3] = {static_cast<uint8_t>(value(o[3])), static_cast<uint8_t>(value(o[2])),
                              static_cast<uint8_t>(value(o[1]))};
        bool found = false;
        for (int i = 0; party_ && i < party_->count && !found; ++i) {
            party::Character& c = party_->m[i];
            for (int k = 0; k < c.n_items && !found; ++k) {
                const uint8_t* it = c.items[k];
                if (type && it[0x2E] != type) continue;
                if (w[2] && (it[0x2F] != w[0] || it[0x30] != w[1] || it[0x31] != w[2])) continue;
                found = true;
                if (destroy) {
                    if (it[0x34]) rules::worn(c, k, false);
                    rules::remove_item(c, k);
                    h_.party_changed();
                }
            }
        }
        if (!destroy) {
            for (bool& f : flags_) f = false;
            flags_[0] = found;
            flags_[1] = !found;
        }
    }
}

Stop Vm::step()
{
    arena_used_ = 0;
    n_slots_ = 0;
    if (pc_ >= s_.code_len) {
        h_.log("script ran off its end");
        stop_script();
        return Stop::Error;
    }
    op_ = code_of(s_)[pc_];
    Op o[kMaxOps];
    char line[96];
    auto need = [&](int n) {
        if (!operands(n, o)) {
            h_.log("bad operands");
            stop_script();
            return false;
        }
        return true;
    };
    // A list of n more after `first` operands: as many as o holds, the rest
    // read past (so the next instruction is where it should be); `keep`:
    // that one of the list also into *kept, wherever it is
    auto more = [&](int first, int n, int keep = -1, Op* kept = nullptr) {
        const int fit = n > kMaxOps - first ? kMaxOps - first : n;
        --pc_;
        if (!operands(fit, o + first)) return false;
        if (kept && keep >= 0 && keep < fit) *kept = o[first + keep];
        for (int k = fit; k < n; ++k) {
            Op t{};
            --pc_;
            if (!operands(1, &t)) return false;
            if (kept && k == keep) *kept = t;
        }
        return true;
    };
    auto stub = [&](int n, const char* what) {
        if (!need(n)) return Stop::Error;
        snprintf(line, sizeof line, "%s (not in the engine yet)", what);
        h_.log(line);
        return Stop::Running;
    };

#ifdef CYD_TEST_HOOKS
    const unsigned insn_at = static_cast<unsigned>(pc_ + kBase);
    if (g_insn_hook && op_ != 0x03) g_insn_hook(insn_at, op_, 0, 0);
#endif
    if (set_.byte_map) {
        Stop r = Stop::Running;
        if (dk_step(r)) return r;
    }
    switch (op_) {
    case 0x00:                                  // EXIT
        ++pc_;
        restore_selected();
        stop_script();
        return Stop::Running;
    case 0x01:                                  // GOTO
        if (!need(1)) return Stop::Error;
        pc_ = target(o[0]) - kBase;
        return Stop::Running;
    case 0x02:                                  // GOSUB
        if (!need(1)) return Stop::Error;
        if (sp_ < 32) stack_[sp_++] = pc_;
        pc_ = target(o[0]) - kBase;
        return Stop::Running;
    case 0x03:                                  // COMPARE
        if (!need(2)) return Stop::Error;
        if (o[0].code >= 0x80 || o[1].code >= 0x80) {
            const int c = strcmp(string_of(o[0]), string_of(o[1]));
            flags_[0] = c == 0;
            flags_[1] = c != 0;
            flags_[2] = c < 0;
            flags_[3] = c > 0;
            flags_[4] = c <= 0;
            flags_[5] = c >= 0;
        } else {
            compare(value(o[0]), value(o[1]));
#ifdef CYD_TEST_HOOKS
            if (g_insn_hook) g_insn_hook(insn_at, 3, value(o[0]), value(o[1]));
#endif
        }
        return Stop::Running;
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07: {                                // ADD SUBTRACT DIVIDE MULTIPLY
        if (!need(3)) return Stop::Error;
        const uint16_t a = value(o[0]), b = value(o[1]);
        uint16_t r = 0;
        if (op_ == 0x04) r = static_cast<uint16_t>(a + b);
        if (op_ == 0x05) r = static_cast<uint16_t>(b - a);
        if (op_ == 0x06) {
            r = b ? static_cast<uint16_t>(a / b) : 0;
            set(0x7F3F, b ? static_cast<uint16_t>(a % b) : 0);
        }
        if (op_ == 0x07) r = static_cast<uint16_t>(a * b);
        set(o[2].word(), r);
        return Stop::Running;
    }
    case 0x08: {                                // RANDOM: 0 .. v inclusive
        if (!need(2)) return Stop::Error;
        int max = value(o[0]) & 0xFF;
        // (PoolRad's range a byte: RAND 255 rolls 0 - 254; with the Script Dice fix 0 - 255 - poolrad-decomp
        // ovl03:024D, Tom 2026-12-14; the Dark Queen's the same - DQK.EXE 0x320A3, 2026-12-15 - and its scripts
        // use it, ECL.GLB 46, 50, 63)
        if (max < 0xFF || ((set_.pool_map || set_.queen_damage) && rules::fix(rules::kFixPRand))) ++max;
        set(o[1].word(), static_cast<uint16_t>(max ? rnd(static_cast<uint32_t>(max)) : 0));
        return Stop::Running;
    }
    case 0x09:                                  // SAVE
        if (!need(2)) return Stop::Error;
        if (o[0].code < 0x80) set(o[1].word(), value(o[0]));
        else store_string(o[1].word(), string_of(o[0]));
        return Stop::Running;
    case 0x0A: {                                // LOAD CHARACTER
        if (!need(1)) return Stop::Error;
        const int v = value(o[0]) & 0xFF, i = v & 0x7F;
        restore_ = true;
        const int members = party_ ? party_->count : 0;
        if (party_ && i < members) {
            party_->selected = i;
            sel_mon_ = -1;
            not_found_ = false;
        } else if (h_.monster_record(i - members)) {
            // past the party: the monsters loaded for the next fight (the
            // original's list goes on into them; coab's facts, LOAD MONSTER)
            sel_mon_ = i - members;
            not_found_ = false;
        } else {
            not_found_ = true;
        }
        if ((v & 0x80) && cleared_name_ && cleared_status_ && party_ && party_->count && sel_mon_ < 0) {
            // The selected member leaves the party
            const int gone = party_->selected;
            if (gone == start_sel_) restore_ = false;
            else if (gone < start_sel_) --start_sel_;       // (the step's member moves up a place)
            party::remove(*party_, gone);
            party_size();
            h_.party_changed();
            cleared_name_ = cleared_status_ = false;
        }
        return Stop::Running;
    }
    case 0x0B:                                  // LOAD MONSTER: monster id, copies, icon block
        if (!need(3)) return Stop::Error;
        monsters_ = true;
        h_.load_monster(value(o[0]) & 0xFF, value(o[1]) & 0xFF, value(o[2]) & 0xFF);
        return Stop::Running;
    case 0x0C: {                                // SETUP MONSTER: sprite, how far, picture
        if (!need(3)) return Stop::Error;
        enc_.sprite = static_cast<uint8_t>(value(o[0]));
        enc_.max = value(o[1]) & 0xFF;
        enc_.pic = static_cast<uint8_t>(value(o[2]));
        enc_.distance = sight();
        if (enc_.distance > enc_.max) enc_.distance = enc_.max;
        pool_enc_words();
        if (show_encounter()) {
            pause_ms_ = game_delay();
            return wait_for(Wait::Pause);
        }
        return Stop::Running;
    }
    case 0x0D:                                  // APPROACH: the monsters come a square closer
        ++pc_;
        if (enc_.distance > 0) {
            --enc_.distance;
            pool_enc_words();
            if (show_encounter()) {
                pause_ms_ = game_delay();
                return wait_for(Wait::Pause);
            }
        }
        return Stop::Running;
    case 0x0E: {                                // PICTURE
        if (!need(1)) return Stop::Error;
        const int id = value(o[0]) & 0xFF;
        // (PICTURE 0xFF takes a sprite away too - the view redrawn: coab's
        // CMD_Picture, spriteChanged; DOSBox, Pool's slums: "The monsters
        // flee." then the goblins' sprite gone)
        const bool sprite = id == 0xFF && set_.pool_map && enc_.sprite_on && !enc_.pic_on;
        if (id == 0xFF) {
            reset_encounter();
            sprite_up_ = false;
        }
        // (Pool: a picture counts as the encounter's picture shown - START
        // ovr4 +0x8AD sets [0x84C9], so a following ENCOUNTER MENU leaves it
        // up while the head (0x7EE1) is the one last drawn; DOSBox, Podol's
        // auction: "THE MONSTERS STAND READY" over the auctioneer)
        else if (set_.pool_map) enc_.pic_on = true;
        h_.picture(id, get(0x7EE1) & 0xFF);
        if (sprite) h_.redraw();
        return Stop::Running;
    }
    case 0x0F:                                  // INPUT NUMBER
    case 0x10:                                  // INPUT STRING
        if (!need(2)) return Stop::Error;
        dest_ = o[1].word();
        return wait_for(op_ == 0x0F ? Wait::Number : Wait::String);
    case 0x11:                                  // PRINT
    case 0x12:                                  // PRINTCLEAR
        if (!need(1)) return Stop::Error;
        if (o[0].code >= 0x80) {
            text_ = string_of(o[0]);
        } else {
            snprintf(num_, sizeof num_, "%u", static_cast<unsigned>(value(o[0])));
            text_ = num_;
        }
        clear_ = op_ == 0x12;
        return wait_for(Wait::Print);
    case 0x13:                                  // RETURN
        ++pc_;
        if (sp_ > 0) pc_ = stack_[--sp_];
        else {
            restore_selected();                 // nothing to return to: an EXIT (coab's facts)
            stop_script();
        }
        return Stop::Running;
    case 0x14:                                  // COMPARE AND
        if (!need(4)) return Stop::Error;
        for (bool& f : flags_) f = false;
        if (value(o[0]) == value(o[1]) && value(o[2]) == value(o[3])) flags_[0] = true;
        else flags_[1] = true;
        return Stop::Running;
    case 0x15: {                                // VERTICAL MENU
        if (!need(3)) return Stop::Error;
        const int n = value(o[2]) & 0xFF;
        if (!more(3, n)) return Stop::Error;
        dest_ = o[0].word();
        prompt_ = string_of(o[1]);
        n_items_ = 0;
        for (int i = 0; i < n && 3 + i < kMaxOps && n_items_ < kMaxStrings; ++i) item_[n_items_++] = string_of(o[3 + i]);
        return wait_for(Wait::ListMenu);
    }
    case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: case 0x1B:   // IF
        ++pc_;
        if (!flags_[op_ - 0x16]) skip_next();
        return Stop::Running;
    case 0x1C:                                  // CLEARMONSTERS: and the treasure
        ++pc_;
        monsters_ = false;
        sel_mon_ = -1;
        h_.clear_monsters();
        if (ground_) ground_->clear();
        return Stop::Running;
    case 0x1D: {                                // PARTYSTRENGTH: a byte sum over everyone
        if (!need(1)) return Stop::Error;
        uint8_t sum = 0;
        for (int i = 0; party_ && i < party_->count; ++i) {
            const uint8_t* r = party_->m[i].rec;
            int cur = 0;
            for (int k = 0; k < 7 && !cur; ++k) cur = r[0x109 + k];
            const bool dual = r[0x74] == 7 && cur > r[0xE6];
            const int hp = r[0x1A4], a = r[0x19A] > 60 ? r[0x19A] - 60 : 0, h = r[0x199] > 39 ? r[0x199] - 39 : 0;
            const int mu = r[0x10E] + (dual ? r[0x116] : 0), cl = r[0x109] + (dual ? r[0x111] : 0);
            sum = static_cast<uint8_t>(sum + (hp + 5 * a + 5 * h + 8 * mu + 4 * cl) / 10);
        }
        set(o[0].word(), sum);
        return Stop::Running;
    }
    case 0x1E: {                                // CHECKPARTY: what (0: an effect; a thief skill; movement)
        if (!need(6)) return Stop::Error;
        const uint16_t what = o[0].code == 1 ? o[0].word() : value(o[0]);
        const int w = static_cast<int16_t>(static_cast<uint16_t>(what - 0x7FFF));
        const int fx = value(o[1]) & 0xFF;
        const uint16_t A = o[2].word(), B = o[3].word(), C = o[4].word(), D = o[5].word();
        const int n = party_ ? party_->count : 0;
        if (what == 0) {
            bool found = false;
            for (int i = 0; i < n; ++i)
                if (party_->m[i].has_affect(static_cast<uint8_t>(fx))) found = true;
            set(A, 0);
            set(B, 0);
            set(C, 0);
            set(D, found ? 1 : 0);
        } else if ((w >= 0xA5 && w <= 0xAC) || w == 0x9F) {
            // (as the games compare: signed, so other values write nothing)
            int lo = 0xFF, hi = 0, total = 0;
            for (int i = 0; i < n; ++i) {
                const int v = w == 0x9F ? party_->m[i].rec[0x1A5] : party_->m[i].rec[0xE9 + (w - 0xA4)];
                if (v < lo) lo = v;
                if (v > hi) hi = v;
                total += v;
            }
            set(A, static_cast<uint16_t>(lo));
            set(B, static_cast<uint16_t>(hi));
            set(C, static_cast<uint16_t>(n ? total / n : 0));
            set(D, 0);
        }
        return Stop::Running;
    }
    case 0x20: {                                // NEWECL
        if (!need(1)) return Stop::Error;
        const int block = value(o[0]) & 0xFF;
        set(0x4BF2, s_.script);
        s_.script = static_cast<uint8_t>(block);
        if (!h_.load_script(block, code_of(s_), &s_.code_len) || !init_script()) {
            snprintf(line, sizeof line, "NEWECL %d: script not found", block);
            h_.log(line);
            stop_script();
            return Stop::Error;
        }
        stop_ = true;
        new_script_ = true;
        // (the new block starts with the selection as it is: the one to put
        // back at an EXIT forgotten - Pool's area start, ovr4 +0x3308 clears
        // [0x4430]; coab's sub_29758 clears restore_player_ptr)
        restore_ = false;
        if (party_) start_sel_ = party_->selected;
        return Stop::Running;
    }
    case 0x21:                                  // LOAD FILES
    case 0x37: {                                // LOAD PIECES
        if (!need(3)) return Stop::Error;
        view_set_ = true;
        const int a = value(o[0]) & 0xFF, b = value(o[1]) & 0xFF, c = value(o[2]) & 0xFF;
        const bool dungeon = get(0x4BE6) != 0;
        if (op_ == 0x21) {
            if (a != 0xFF && a != 0x7F && (dungeon || set_.files_outdoors)) {
                set(0x4BC5, static_cast<uint16_t>(a));
                h_.load_map(a);
                set(0x7EC9, 0);
            }
            if (c != 0xFF && !dungeon) h_.picture(0x79, 0xFF);
        } else if (a == 0x7F) {
            // Pool's program: block 0 into set 1 (Phlan's WALLDEF3 block 0,
            // three parts: all three sets); Curse has no block 0 - none
            h_.load_walls(1, set_.pool_map ? 0 : -1);
        } else if (get(0x4BE7) && get(0x4BE8)) {
            if (a != 0xFF) h_.load_walls(1, a);
            if (c != 0xFF) h_.load_walls(3, c);
        } else {
            h_.load_walls(1, a == 0xFF ? -1 : a);
            h_.load_walls(2, b == 0xFF ? -1 : b);
            h_.load_walls(3, c == 0xFF ? -1 : c);
        }
        if (set_.pool_map) {
            // (Pool, ovr4 +0xDBF: both kinds run since the main loop's start
            // with its redraw still to do - the screen redrawn by its state)
            pool_lf_ |= op_ == 0x21 ? 1 : 2;
            if (pool_lf_ == 3 && pool_redraw_) {
                pool_redraw_ = false;
                h_.redraw_by_state();
            }
        }
        return Stop::Running;
    }
    case 0x22: {                                // PARTY SURPRISE: a ranger (or cleric / ranger) in the party
        if (!need(2)) return Stop::Error;
        bool ranger = false;
        for (int i = 0; party_ && i < party_->count; ++i)
            if (party_->m[i].rec[0x75] == 4 || party_->m[i].rec[0x75] == 10) ranger = true;
        set(o[0].word(), ranger ? 1 : 0);
        set(o[1].word(), 0);
        return Stop::Running;
    }
    case 0x23: {                                // SURPRISE: two d6 against (d + 2 - a) and (b + 2 - c)
        if (!need(4)) return Stop::Error;
        const int a = value(o[0]) & 0xFF, b = value(o[1]) & 0xFF, c = value(o[2]) & 0xFF, dd = value(o[3]) & 0xFF;
        const int r1 = roll(6, 1), r2 = roll(6, 1);
        int result = 0;
        if (r1 <= dd + 2 - a) result = 1;               // the party surprised
        if (r2 <= b + 2 - c) result = 2;                // the monsters (the games: this wins over both)
        // ... and nothing more: the original writes the result to address
        // 0x2CB, which its memory map drops (the listing's sub_2771E and
        // cmd_table01 / sub_30723: below 0x4B00 and not one of its special
        // addresses), so the fight's surprise word (0x7ECB) is the scripts'
        // own to set. Pool's (START.EXE ovr4 +0x16C9) writes it to its
        // surprise word (its 0x6DCB = Curse's 0x7ECB): its wandering
        // monsters' "You are surprised by" / "You have surprised"
        if (set_.pool_map) set(0x7ECB, static_cast<uint16_t>(result));
        return Stop::Running;
    }
    case 0x24:                                  // COMBAT
        ++pc_;
        if (!monsters_ && !duel_) {
            // No monsters (and no duel - its copy is the other side): a shop or temple the script opened, or the
            // treasure after a fight (Secret: first its vault)
            if (set_.vault_word && get(set_.vault_word) == 1) {
                set(set_.vault_word, 0);
                return wait_for(Wait::Vault);
            }
            if (get(0x7F6C) == 1) {
                set(0x7F6C, 0);
                return wait_for(Wait::Shop);
            }
            if (get(0x7EE2) == 1) {
                set(0x7EE2, 0);
                return wait_for(Wait::Temple);
            }
            // (Pool: its fight's end counts the monsters beaten into game
            // word 0x7EC8 before the treasure - none here; START ovr6
            // +0x11AC; DOSBox: Ohlo's reward)
            if (set_.pool_map) set(0x7EC8, 0);
            if (set_.treasure_flags) {
                // (the fight's end routine: "=" unless the party fled - a member running and
                // none okay or animated; play_fight.inc end_fight has the addresses)
                bool ran = false, stands = false;
                for (int i = 0; party_ && i < party_->count; ++i) {
                    const uint8_t st = party_->m[i].rec[0x195];
                    if (st == party::Running) ran = true;
                    if (st == party::Okay || st == party::Animated) stands = true;
                }
                fight_flags(!(ran && !stands));
            }
            return wait_for(Wait::Treasure);
        }
        // (Pool: after a fight the encounter's picture is no longer up - the
        // next SETUP MONSTER / APPROACH shows it again; DOSBox, Kuto's Well
        // 7,8: "A BAND OF KOBOLDS CLIMBS FROM THE WELL" over the picture)
        if (set_.pool_map) {
            reset_encounter();
            // (Pool's COMBAT, ovr4 +0x17DB: the distance its scripts left in
            // 0x7EC1 no further than the party sees from where it stands -
            // DOSBox, Sokal Keep's frogs at 13,7 W: the script's table set 2,
            // a wall ahead, the frogs placed next to the party)
            const int s = sight();
            if (s < get(0x7EC1)) set(0x7EC1, static_cast<uint16_t>(s));
        }
        return wait_for(Wait::Combat);
    case 0x25:                                  // ON GOTO
    case 0x26: {                                // ON GOSUB
        if (!need(2)) return Stop::Error;
        const int i = value(o[0]) & 0xFF, n = value(o[1]) & 0xFF;
        Op to{};
        if (!more(2, n, i, &to)) return Stop::Error;
        if (i < n) {
            if (op_ == 0x26 && sp_ < 32) stack_[sp_++] = pc_;
            pc_ = target(to) - kBase;
        }
        return Stop::Running;
    }
    case 0x27: {                                // TREASURE: 7 coin amounts, ITEM<area> block
        if (!need(8)) return Stop::Error;
        if (ground_) {
            for (int m = 0; m < 7; ++m) ground_->money[m] = value(o[m]);
            const int block = value(o[7]) & 0xFF;
            if (block < 0x80) h_.load_items(block, *ground_);
            else if (block != 0xFF) h_.random_items(block - 0x80, *ground_);
        }
        return Stop::Running;
    }
    case 0x28: {                                // ROB: who (0 the selected, else all), % of money, item chance
        if (!need(3)) return Stop::Error;
        const int who = value(o[0]) & 0xFF, pct = value(o[1]) & 0xFF, chance0 = value(o[2]) & 0xFF;
        if (!party_ || !party_->count) return Stop::Running;
        for (int i = 0; i < party_->count; ++i) {
            if (who == 0 && i != party_->selected) continue;
            party::Character& c = party_->m[i];
            for (int m = 0; m < 7; ++m) {
                const int at = 0xFB + m * 2;
                const long have = c.rec[at] | c.rec[at + 1] << 8;
                const long left = pct >= 100 ? 0 : have * (100 - pct) / 100;
                c.rec[at] = static_cast<uint8_t>(left);
                c.rec[at + 1] = static_cast<uint8_t>(left >> 8);
            }
            // Each item at the chance (cut for heavy items, and from then on)
            int ch = chance0;
            for (int k = 0; k < c.n_items;) {
                const int wt = c.items[k][0x37] | c.items[k][0x38] << 8;
                if (wt > 255) ch = ch > 90 ? ch - 90 : 0;
                else if (wt > 24) ch = ch > 50 ? ch - 50 : 0;
                if (roll(100, 1) <= ch) {
                    if (c.items[k][0x34]) rules::worn(c, k, false);
                    for (int j = k; j + 1 < c.n_items; ++j) memcpy(c.items[j], c.items[j + 1], party::kItemSize);
                    --c.n_items;
                    memset(c.items[c.n_items], 0, party::kItemSize);
                } else {
                    ++k;
                }
            }
        }
        h_.party_changed();
        return Stop::Running;
    }
    case 0x29: {                                // ENCOUNTER MENU
        // sprite, how far, picture, result word, 5 results, 3 texts (near,
        // middle, far), the speed the party needs to flee, the monsters' speed
        if (!need(14)) return Stop::Error;
        enc_.sprite = static_cast<uint8_t>(value(o[0]));
        enc_.max = value(o[1]) & 0xFF;
        enc_.pic = static_cast<uint8_t>(value(o[2]));
        enc_dest_ = o[3].word();
        for (int i = 0; i < 5; ++i) enc_result_[i] = static_cast<uint8_t>(value(o[4 + i]));
        for (int i = 0; i < 3; ++i) enc_text_[i] = o[9 + i].code >= 0x80 ? string_of(o[9 + i]) : "";
        enc_flee_ = static_cast<uint8_t>(value(o[12]));
        enc_monster_speed_ = static_cast<uint8_t>(value(o[13]));
        enc_.in_menu = true;
        enc_.distance = sight();
        if (enc_.distance > enc_.max) enc_.distance = enc_.max;
        pool_enc_words();
        show_encounter();
        enc_phase_ = EncPhase::Text;
        return encounter_step();
    }
    case 0x2A:                                  // GETTABLE
        if (!need(3)) return Stop::Error;
        set(o[2].word(), get(static_cast<uint16_t>(o[0].word() + (value(o[1]) & 0xFF))));
        return Stop::Running;
    case 0x2B: {                                // HORIZONTAL MENU
        if (!need(2)) return Stop::Error;
        const int n = value(o[1]) & 0xFF;
        if (!more(2, n)) return Stop::Error;
        dest_ = o[0].word();
        n_items_ = 0;
        for (int i = 0; i < n && 2 + i < kMaxOps && n_items_ < kMaxStrings; ++i) item_[n_items_++] = string_of(o[2 + i]);
        prompt_ = "";
        return wait_for(Wait::Menu);
    }
    case 0x2C: {                                // PARLAY
        if (!need(6)) return Stop::Error;
        for (int i = 0; i < 5; ++i) answer_values_[i] = value(o[i]);
        dest_ = o[5].word();
        static const char* const kItems[5] = {"Haughty", "Sly", "Nice", "Meek", "Abusive"};
        n_items_ = 5;
        for (int i = 0; i < 5; ++i) item_[i] = kItems[i];
        prompt_ = set_.parlay_space ? " " : "";
        return wait_for(Wait::Menu);
    }
    case 0x2D: {                                // CALL
        if (!need(1)) return Stop::Error;
        const uint16_t w = o[0].word();
        if (w == set_.redraw_call) {
            // (Pool, START ovr4 +0x2CFE: first the square's flags - DS 0x6AB1,
            // C04F - from the map where the party stands, always; DOSBox:
            // Stojanow Gate's ettins, a Flee's move then the room's test)
            if (set_.pool_map) {
                const uint8_t wa = s_.wall_ahead;
                h_.square();
                s_.wall_ahead = wa;
            }
            // (Pool, START ovr4 +0x2CFE: only after the block's LOAD FILES /
            // LOAD PIECES - [0x4431]; a save loaded in the nomads' camp,
            // whose first run skips them, walks to the hut unseen - DOSBox)
            if (!set_.pool_map || view_set_) {
                h_.redraw();
                sprite_up_ = false;
            }
        } else if (w == 0x6803) {
            // The event picture's next frame, then the game's delay
            h_.anim_step();
            pause_ms_ = game_delay();
            return wait_for(Wait::Pause);
        } else if (w == set_.sound_call && set_.sound_word) {
            // Gateway: the effect 0x03DE names (its own number); 0x80 up music
            if (sound_kind_ < 0x80) h_.game_sound(sound_kind_);
            else h_.music(sound_kind_ & 0x7F);
        } else if (w == set_.sound_call) {
            h_.sound(sound_kind_ == 10 ? 0x0B : 0x0A);         // a step; 10: the fireball's roar
        } else if (set_.press_call && w == set_.press_call) {
            // Gateway: "Press Enter to continue." and a key
            prompt_ = word(kWDkPressKey);
            return wait_for(Wait::Key);
        } else if (set_.yes_no_call && w == set_.yes_no_call) {
            // Gateway: Yes / No (the answer into 0x7F79: 0 Yes, 1 No)
            static char yes[8] = "Yes", no[8] = "No";
            char yn[24];
            int k = 0;
            for (const char* q = word(kWDkYesNo); *q && k < 23; ++q)
                if (*q != '~') yn[k++] = *q;            // (its marks)
            yn[k] = 0;
            if (*yn) sscanf(yn, "%7s %7s", yes, no);
            n_items_ = 2;
            item_[0] = yes;
            item_[1] = no;
            prompt_ = "";
            dest_ = 0x7F79;
            return wait_for(Wait::Menu);
        } else if (set_.change_call && w == set_.change_call) {
            // Gateway: the selected member's coins traded up (its scripts then
            // pay the price in platinum)
            if (party_ && party_->count && party_->sel()) {
                rules::trade_up(*party_->sel());
                h_.party_changed();
            }
        } else if (w == 0xC018) {
            // The wall type ahead (worked out anyway; Pool works it out only
            // here and at a step / turn - its ovr4 0x2DAF)
            if (set_.pool_map) h_.square();
        } else if (w == 0xC01E) {
            s_.x = (s_.x + (s_.dir == 2 ? 1 : s_.dir == 6 ? -1 : 0)) & pos_mask();
            s_.y = (s_.y + (s_.dir == 4 ? 1 : s_.dir == 0 ? -1 : 0)) & pos_mask();
            s_.moved = true;
            if (set_.step_square) h_.square();
        } else if (w == 0xC01A && set_.step_square) {
            h_.square();
        } else if (set_.duels && (w == 0x8000 || w == 0x8001)) {
            // The arena (Pool ovr4 +0x2D5D -> ovr8 +0x1A6F, Curse ovr8
            // +0x1BA0): the next COMBAT is a fight of the selected member
            // alone; game word 0x7EE6 = 1 for a duel with its copy
            duel_ = true;
            set(0x7EE6, w == 0x8000 ? 1 : 0);
            h_.duel(w == 0x8000);
        } else if (!set_.pool_map) {
            // (Pool's program does nothing for addresses it doesn't know)
            snprintf(line, sizeof line, "CALL %04X (not in the engine yet)", w);
            h_.log(line);
        }
        return Stop::Running;
    }
    case 0x2E: {                                // DAMAGE: flags / attacks, dice, sides, bonus, save type / to-hit
        if (!need(5)) return Stop::Error;
        const int f = value(o[0]) & 0xFF, n = value(o[1]) & 0xFF, sd = value(o[2]) & 0xFF;
        const int p = value(o[3]) & 0xFF, t = value(o[4]) & 0xFF;
        if (!party_ || !party_->count) return Stop::Running;
        const int before = party_->selected;
        n_dmg_ = 0;
        // (Pool: each hit's line is printed, then that hit taken off and the
        // party list drawn again - START ovr8 +0x20CC -> 0xBA:0x2228, 0x767;
        // DOSBox, Stojanow Gate's volley: the HP go down line by line)
        uint8_t was[8][3] = {};
        bool all_kept = true;
        for (int i = 0; i < party_->count && i < 8; ++i) {
            was[i][0] = party_->m[i].rec[0x1A4];
            was[i][1] = party_->m[i].rec[0x195];
            was[i][2] = party_->m[i].rec[0x196];
        }
        auto hurt = [&](int i, int dmg) {
            party::Character& c = party_->m[i];
            if (c.health() == party::Dead) return;
            const int line = n_dmg_ < kMaxDamageLines ? n_dmg_ : -1;
            if (line < 0) all_kept = false;
            if (n_dmg_ < kMaxDamageLines)
                dmg_[n_dmg_++] = DmgLine{static_cast<uint8_t>(i), static_cast<uint8_t>(dmg), dmg > c.hp() + 10};
            const int hp = c.hp();
            int over = 0, now = hp - dmg;
            if (now < 0) {
                over = -now;
                now = 0;
            }
            int st = c.health();
            if (over > 9 || (now == 0 && st == party::Animated)) st = party::Dead;
            else if (over > 0) st = party::Dying;
            else if (now == 0) st = party::Unconscious;
            c.rec[0x195] = static_cast<uint8_t>(st);
            if (st == party::Okay || st == party::Animated) {
                c.rec[0x1A4] = static_cast<uint8_t>(now);
            } else {
                c.rec[0x1A4] = 0;
                c.rec[0x196] = 0;
            }
            if (line >= 0) {
                dmg_[line].hp = c.rec[0x1A4];
                dmg_[line].st = c.rec[0x195];
                dmg_[line].inc = c.rec[0x196];
            }
        };
        auto saves = [&](int i, int type, int bonus) {
            const party::Character& c = party_->m[i];
            const int r = roll(20, 1);
            if (r == 1) return false;
            if (r == 20) return true;
            return r + bonus + static_cast<int8_t>(c.rec[0x186]) >= c.rec[0xDF + (type > 4 ? 4 : type)];
        };
        // (Gateway's one DAMAGE - the Kraken cell's grating, ECL2 block 2 0x88B4: 1, 0x81, 1, 1, 0x64 -
        // has 0x80 on the dice count: the SELECTED member takes dice + bonus, no roll to hit. The
        // original in DOSBox, 2026-11-16: "BRON IS HIT FOR 2 POINTS OF DAMAGE.", the climber, 54 -> 52)
        const bool on_selected = !(f & 0x80) && (n & 0x80);
        const int nd = on_selected ? n & 0x7F : n;
        int dmg = roll(sd, nd) + p;
        const int count = party_->count;
        const int random = (f & 0x40) ? 0 : roll(count, 1) - 1;
        if ((f & 0x80) && set_.queen_damage) {
            // The Dark Queen's (DQK.EXE 0x42619-0x4275B): bonus f & 0x0F;
            // everyone (f & 0x40; 0x20: no save) or a random one, else (t &
            // 0x80) the selected one, type 0 no save (type - 1 the save's)
            const int bonus = f & 0x0F, type = t & 7;
            auto one = [&](int i, bool save, int ty, bool swapped) {
                const int got = save ? queen_damage(saves(i, ty, bonus), f, dmg, swapped, rules::fix(rules::kFixQDamage)) : dmg;
                if (got >= 0) hurt(i, got & 0xFF);
            };
            if (f & 0x40) {
                for (int i = 0; i < count; ++i) one(i, !(f & 0x20), type, true);
            } else if (t & 0x80) {
                one(party_->selected, type != 0, type - 1, false);
            } else {
                one(random, true, type, true);
            }
        } else if (f & 0x80) {
            const int bonus = f & 0x1F, type = t & 7;
            auto one = [&](int i, bool save, int ty) {
                if (!save || !saves(i, ty, bonus) || (f & 0x10)) hurt(i, dmg & 0xFF);
            };
            if (f & 0x40) {
                for (int i = 0; i < count; ++i) one(i, !(f & 0x20), type);
            } else if (t & 0x80) {
                one(party_->selected, type != 0, type - 1);
            } else {
                one(random, true, type);
            }
        } else if (on_selected) {
            if (party_->selected >= 0 && party_->selected < count) hurt(party_->selected, dmg & 0xFF);
        } else if (set_.pool_map && rules::fix(rules::kFixPDamage)) {
            // (PoolRad, bit 7 clear: the original counts every bit as a hit - 0x40 is 64 hits -; with the Script
            // Damage Flags fix the low five bits the hits, bit 6 each member one, bit 5 no roll to hit - as the
            // saving-throw mode reads them: poolrad-decomp ovl03:2775, Tom 2026-12-14; no shipped script's DAMAGE
            // has them)
            auto beats = [&](int i) {
                const party::Character& c = party_->m[i];
                int r = roll(20, 1);
                if (r == 20) r = 100;
                return r > 1 && r + t > c.rec[0x19A];
            };
            if (f & 0x40) {
                for (int i = 0; i < count; ++i) {
                    if ((f & 0x20) || beats(i)) hurt(i, dmg & 0xFF);
                    dmg = roll(sd, n) + p;
                }
            } else {
                for (int k = 0; k < (f & 0x1F); ++k) {
                    const int i = roll(count, 1) - 1;
                    if ((f & 0x20) || beats(i)) hurt(i, dmg & 0xFF);
                    dmg = roll(sd, n) + p;
                }
            }
        } else {
            for (int k = 0; k < f; ++k) {
                const int i = roll(count, 1) - 1;
                const party::Character& c = party_->m[i];
                int r = roll(20, 1);
                if (r == 20) r = 100;
                if (r > 1 && set_.queen_damage) {
                    // The Dark Queen's roll (DQK.EXE 0x83D0, round 16): the
                    // target's hooks (event 0x10) change it - under 0 (or
                    // made 0xFF) a miss -, then roll + bonus over the AC; the
                    // selected one ([0xAD67]) stands as the attacker
                    bool miss = false;
                    const int sel = before >= 0 && before < count ? before : i;
                    const int q =
                        static_cast<int8_t>(r + queen_target_hooks(party_->m[i], party_->m[sel], rules::fix(rules::kFixQHooks), &miss, r, q_rounds_));
                    if (!miss && q >= 0 && q + t > c.rec[0x19A]) hurt(i, dmg & 0xFF);
                } else if (r > 1 && r + t > c.rec[0x19A]) {
                    hurt(i, dmg & 0xFF);
                }
                dmg = roll(sd, n) + p;
            }
        }
        bool any = false;
        for (int i = 0; i < count; ++i)
            if (party_->m[i].in_combat()) any = true;
        party_->selected = before;
        dmg_stepwise_ = set_.pool_map && all_kept && n_dmg_ > 0 && party_->count <= 8;
        if (dmg_stepwise_)
            for (int i = 0; i < party_->count; ++i) {
                party_->m[i].rec[0x1A4] = was[i][0];
                party_->m[i].rec[0x195] = was[i][1];
                party_->m[i].rec[0x196] = was[i][2];
            }
        h_.party_changed();
        dmg_killed_ = !any;
        dmg_at_ = 0;
        if (!any) stop_script();
        return damage_step();
    }
    case 0x2F:                                  // AND
    case 0x30: {                                // OR
        if (!need(3)) return Stop::Error;
        const uint16_t r = static_cast<uint8_t>(op_ == 0x2F ? (value(o[0]) & value(o[1])) : (value(o[0]) | value(o[1])));
        compare(0, r);                          // (the original: 0 against the result)
        set(o[2].word(), r);
        return Stop::Running;
    }
    case 0x31:                                  // SPRITE OFF
        ++pc_;
        // (Pool, START ovr4 +0x2AA9: the view redrawn only while a sprite
        // is up - [0x84E3]; a picture alone stays. DOSBox, the nomads' camp:
        // the headman's picture over "HERE YOU MAY REST" the second night)
        if (set_.pool_map && !sprite_up_) return Stop::Running;
        sprite_up_ = false;
        if (set_.pool_map) {
            // (Pool: the view drawn again where the party stands now - after
            // a script's move back the new square's; DOSBox: Valjevo's
            // sleeping giants, "Sneak out quietly")
            h_.redraw();
            return Stop::Running;
        }
        h_.picture(0xFF, 0xFF);
        return Stop::Running;
    case 0x32:                                  // FIND ITEM: anyone carries one of that type
    case 0x3F: {                                // FIND SPECIAL: the selected character has that effect
        if (op_ == 0x32 && set_.item_words) {
            // (Gateway: the type and three name words - GAME.OVR overlay 0xAB8 +0x29BD)
            if (!need(4)) return Stop::Error;
            find_item_words(o, false);
            return Stop::Running;
        }
        if (!need(1)) return Stop::Error;
        const int v = value(o[0]) & 0xFF;
        bool found = false;
        if (party_ && party_->count) {
            if (op_ == 0x32) {
                for (int i = 0; i < party_->count && !found; ++i)
                    for (int k = 0; k < party_->m[i].n_items; ++k)
                        if (party_->m[i].items[k][0x2E] == v) found = true;
            } else {
                found = party_->sel()->has_affect(static_cast<uint8_t>(v));
            }
        }
        for (bool& f : flags_) f = false;
        flags_[0] = found;
        flags_[1] = !found;
        return Stop::Running;
    }
    case 0x33:                                  // PRINT RETURN
        ++pc_;
        text_ = "\n";
        clear_ = false;
        return wait_for(Wait::Print);
    case 0x34:                                  // ECL CLOCK
        if (set_.sizes[0x34] == 1) {
            // Pool's: one operand, the clock's slot 1 (its program's handler)
            if (!need(1)) return Stop::Error;
            // (Pool's handler, START ovr4 +0x2AC1, fetches the operand by an
            // index it never sets - [bp-1], left by the GOSUB before it - and
            // the clock doesn't move: DOSBox, the nomads' escort to the hut
            // (ECL7 block 17, its only use) leaves it at 22:48. Game Fixes:
            // the minutes the script asks for)
            if (set_.pool_map && !rules::fix(rules::kFixPClock)) return Stop::Running;
            advance_clock(1, value(o[0]) & 0xFF);
            return Stop::Running;
        }
        if (!need(2)) return Stop::Error;
        advance_clock(value(o[1]) & 0xFF, value(o[0]) & 0xFF);
        return Stop::Running;
    case 0x35:                                  // SAVE TABLE
        if (!need(3)) return Stop::Error;
        set(static_cast<uint16_t>(o[1].word() + value(o[2])), value(o[0]));
        return Stop::Running;
    case 0x36: {                                // ADD NPC: MON<area> block, morale
        if (!need(2)) return Stop::Error;
        const int id = value(o[0]) & 0xFF, morale = value(o[1]) & 0xFF;
        if (party_ && party_->count < party::kMaxParty && h_.add_npc(id) && party_->sel()) {
            party_->sel()->rec[0xF7] = static_cast<uint8_t>(0x80 | (morale >> 1));
            // (Pool, ovr4 +0x2B7E: the record's side byte 0x10E - here 0x197 -
            // is 0, the party's, but 1 for MON block 0x18; the monster file's
            // own 1 made Dirten an enemy - a yellow name, DOSBox cyan)
            if (set_.pool_map) party_->sel()->rec[0x197] = id == 0x18 ? 1 : 0;
            party_size();
            h_.party_changed();
        }
        return Stop::Running;
    }
    case 0x38: {                                // PROGRAM
        if (!need(1)) return Stop::Error;
        const int v = value(o[0]) & 0xFF;
        restore_selected();
        if (v == 0) return wait_for(Wait::PartyMenu);      // the party menu, then on
        if (set_.ending_program && v == set_.ending_program) {  // (the Dark Queen's ending: its song, its show)
            if (set_.music_ids && set_.ending_sound >= set_.music_ids) h_.music(set_.ending_sound - set_.music_ids + 1);
            return wait_for(Wait::Finale);
        }
        if (v == 9) {                                       // the camp, then EXIT
            if (!set_.camp_resumes) stop_script();          // (the Dark Queen's goes on)
            return wait_for(Wait::Camp);
        }
        if (set_.tr_ops && (v == 3 || v == 4))             // (Treasures: its ovl 0x74 +0x2A75 / +0x292C)
            return wait_for(v == 3 ? Wait::Luck : Wait::ShipRest);
        if (set_.tr_ops && v == 5) {
            // (Treasures, GAME.OVR 0x28F4 -> ovl 0x4F +0x971: the whole party
            // made well, then "Press button or enter to continue" and a key -
            // after the opening fight and at the ending, "all are healed")
            h_.party_healed();
            prompt_ = word(kWDkPressKey);
            return wait_for(Wait::Key);
        }
        if (v == 3 && set_.program_kills) {                 // the party is killed
            stop_script();
            h_.party_killed();
            return Stop::Running;
        }
        if (v == 1 && set_.program_movie) return wait_for(Wait::Movie);    // (Darkness's ending movie)
        if (v == 2 && set_.program_quit) {                  // quit to DOS (Darkness's ending)
            stop_script();
            return wait_for(Wait::Quit);
        }
        if (v == 8) {                                       // the game won: the ending
            if (set_.program_ends) stop_script();           // (Pool's script goes on after it)
            return wait_for(Wait::Won);
        }
        return Stop::Running;                               // (other values: nothing)
    }
    case 0x39:                                  // WHO: "<prompt> Select" over the party list
        if (!need(1)) return Stop::Error;
        if (!party_ || !party_->count) return Stop::Running;
        prompt_ = string_of(o[0]);
        return wait_for(Wait::Who);
    case 0x3A: {                                // DELAY: the game's delay (speed x 0.1 s)
        ++pc_;
        pause_ms_ = game_delay();
        return wait_for(Wait::Pause);
    }
    case 0x3B: {                                // SPELL: who has it memorized (place, member)
        if (!need(3)) return Stop::Error;
        const int sp = value(o[0]) & 0xFF;
        int place = 0xFF, who = 0;
        if (set_.pool_map && !rules::fix(rules::kFixPSpell)) {
            // (Pool: its search never runs - the "found" byte is left
            // uninitialised (START ovr4 +0x2C03, [bp-8]) and holds the ON
            // GOTO before it's target high byte, never 0, so it answers
            // "place 1 of the first member" every time; the Kovel mansion's
            // Cast Knock, DOSBox: the knock was cast with no one knowing it.
            // Game Fixes: everyone's memorized spells looked through)
            place = 1;
        } else if (party_ && party_->count && set_.pool_map) {
            for (int i = 0; i < party_->count && place == 0xFF; ++i)
                for (int k = 0; k < party::kPoolMemorized; ++k)
                    if (party_->m[i].rec[magic::kListAt + k] == sp) {
                        place = k;                  // (its place: the record's 0x17 + place)
                        who = i;
                        break;
                    }
        } else if (party_ && party_->count) {
            who = party_->count - 1;
            for (int i = 0; i < party_->count && place == 0xFF; ++i)
                for (int k = 0; k < 0x65; ++k)
                    if (party_->m[i].rec[0x1F + k] == sp) {
                        place = k + 1 <= 100 ? k + 1 : 0xFF;
                        who = i;
                        break;
                    }
        } else {
            place = 1;
        }
        set(o[1].word(), static_cast<uint16_t>(place));
        set(o[2].word(), static_cast<uint16_t>(who));
        return Stop::Running;
    }
    case 0x3C:                                  // PROTECTION
        // Pool: a word in elven runes at the operand's address (Sokal Keep's
        // parchment - ovr4 +0x2E7D: each byte + 1 a font glyph at the text
        // cursor, colour 15, to a 0 byte), meant for the code wheel. Shown
        // as the original draws it, then its letters: the word of the
        // script's that fits (rune_word; Tom, 2026-11-06 - SPEC 12). Other
        // games' copy protection: skipped (Tom)
        if (set_.pool_map) {
            if (!need(1)) return Stop::Error;
            if (o[0].code != 1) return Stop::Running;
            n_runes_ = 0;
            for (uint16_t a = o[0].word(); n_runes_ < sizeof runes_; a = static_cast<uint16_t>(a + 1)) {
                const int b = get(a) & 0xFF;
                if (!b) break;
                runes_[n_runes_++] = static_cast<uint8_t>(b + 1);
            }
            rune_text_[0] = 0;
            if (n_runes_) rune_word(code_of(s_), s_.code_len, set_, runes_, n_runes_, rune_map_, rune_text_, sizeof rune_text_);
            text_ = "";
            clear_ = false;
            if (!n_runes_) return Stop::Running;
            return wait_for(Wait::Print);
        }
        return stub(1, "PROTECTION");
    case 0x3D:                                  // CLEAR BOX
        ++pc_;
        h_.clear_box();
        return Stop::Running;
    case 0x3E:                                  // DUMP: the selected member leaves the party
        ++pc_;
        if (party_ && party_->count) {
            party::remove(*party_, party_->selected);
            start_sel_ = party_->selected;
            party_size();
            h_.party_changed();
        }
        return Stop::Running;
    case 0x40: {                                // DESTROY ITEMS: every item of that type, everyone's
        if (set_.item_words) {
            // (Gateway: the first item of the type and name words - overlay 0xAB8 +0x361F)
            if (!need(4)) return Stop::Error;
            find_item_words(o, true);
            return Stop::Running;
        }
        if (!need(1)) return Stop::Error;
        int type = value(o[0]) & 0xFF;
        // (Darkness / Treasures: 0x80 = only the magic ones - the plus byte
        // 0x32 not 0; GAME.OVR 0x22AC)
        const bool magic_only = set_.destroy_magic && (type & 0x80);
        if (set_.destroy_magic) type &= 0x7F;
        for (int i = 0; party_ && i < party_->count; ++i) {
            party::Character& c = party_->m[i];
            for (int k = 0; k < c.n_items;) {
                if (c.items[k][0x2E] != type || (magic_only && !c.items[k][0x32])) {
                    ++k;
                    continue;
                }
                if (c.items[k][0x34]) rules::worn(c, k, false);
                for (int j = k; j + 1 < c.n_items; ++j) memcpy(c.items[j], c.items[j + 1], party::kItemSize);
                --c.n_items;
                memset(c.items[c.n_items], 0, party::kItemSize);
            }
        }
        h_.party_changed();
        return Stop::Running;
    }
    case 0x41:                                  // Secret / Champions: EXPERIENCE (GAME.OVR 0x43FF / 0x4048)
        if (set_.xp_award) {
            if (!need(2)) return Stop::Error;
            const bool all = (value(o[0]) & 0xFF) != 0;
            const uint16_t amount = value(o[1]);
            // Each its share: the amount / the classes it has a level in, to
            // those whose record 0x1A7 (Curse's 0x196) is set
            auto award = [&](party::Character& c) {
                int n = 0;
                for (int k = 0; k < set_.xp_classes; ++k) n += c.level(k) > 0;
                if (!n || !c.rec[0x196]) return;
                const uint32_t e = party::exp_plus(c.exp(), amount / n);
                for (int i = 0; i < 4; ++i) c.rec[0x127 + i] = static_cast<uint8_t>(e >> (8 * i));
            };
            if (party_ && party_->count) {
                if (all) {
                    for (int i = 0; i < party_->count; ++i) award(party_->m[i]);
                    if (set_.xp_number) snprintf(xp_text_, sizeof xp_text_, "%s%u%s", word(kWPartyGainsXp), static_cast<unsigned>(amount), word(kWXpPoints));
                    else snprintf(xp_text_, sizeof xp_text_, "%s", word(kWPartyGainsXp));
                } else {
                    party::Character& c = *party_->sel();
                    char nm[20] = {};
                    c.name(nm, sizeof nm);
                    for (size_t n = strlen(nm); n > 0 && nm[n - 1] == ' '; --n) nm[n - 1] = 0;
                    award(c);
                    if (set_.xp_number)
                        snprintf(xp_text_, sizeof xp_text_, "%s%s%s%u%s", word(kWCongrats), nm, word(kWGainsXp), static_cast<unsigned>(amount),
                                 word(kWXpPoints));
                    else snprintf(xp_text_, sizeof xp_text_, "%s%s%s", word(kWCongrats), nm, word(kWGainsXp));
                }
                h_.party_changed();
            }
            // its words in the text area (cleared), then the game's delay
            text_ = xp_text_;
            clear_ = true;
            xp_pause_ = true;
            return wait_for(Wait::Print);
        }
        [[fallthrough]];
    default: {
        Insn in;
        if (decode(code_of(s_), s_.code_len, pc_, set_, in)) {
            snprintf(line, sizeof line, "opcode %02X passed over", op_);
            h_.log(line);
            pc_ = in.next;
            return Stop::Running;
        }
        snprintf(line, sizeof line, "unknown opcode %02X at %04X", op_, static_cast<unsigned>(pc_ + kBase));
        h_.log(line);
        stop_script();
        return Stop::Error;
    }
    }
}

} // namespace ecl
