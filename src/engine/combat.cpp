#include "combat.h"

#include "magic.h"
#include "rules.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace combat {

// ---- A monster's record: its group's, with its own changes over it
uint8_t Monster::get(int off) const
{
    if (own) return own[off];
    for (int k = 0; k < n_ch; ++k)
        if (ch_off[k] == off) return ch_val[k];
    return base ? base[off] : 0;
}

void Monster::set(int off, uint8_t v)
{
    if (own) {
        own[off] = v;
        return;
    }
    const uint8_t was = base ? base[off] : 0;
    for (int k = 0; k < n_ch; ++k)
        if (ch_off[k] == off) {
            if (v == was) {                 // back as its group's: no longer a change
                --n_ch;
                ch_off[k] = ch_off[n_ch];
                ch_val[k] = ch_val[n_ch];
            } else {
                ch_val[k] = v;
            }
            return;
        }
    if (v == was) return;
    if (n_ch < kMonsterChanges) {
        ch_off[n_ch] = static_cast<uint16_t>(off);
        ch_val[n_ch++] = v;
        return;
    }
    uint8_t* r = whole();
    if (!r && g_need_room && g_need_room(1)) r = whole();      // (a record of its own: room made first)
    if (r) r[off] = v;
    else ++g_lost_writes;                       // (reported by the front end - never a silent loss)
}

#ifdef CYD_TEST_HOOKS
int g_fail_whole = 0;                   // (tests: the next n records of their own fail, as if memory had run out)
#endif

uint8_t* Monster::whole()
{
    if (own) return own;
#ifdef CYD_TEST_HOOKS
    if (g_fail_whole > 0) {
        --g_fail_whole;
        return nullptr;
    }
#endif
    own = static_cast<uint8_t*>(malloc(party::kRecordSize));
    if (!own) return nullptr;
    if (base) memcpy(own, base, party::kRecordSize);
    else memset(own, 0, party::kRecordSize);
    for (int k = 0; k < n_ch; ++k) own[ch_off[k]] = ch_val[k];
    n_ch = 0;
    return own;
}

bool Monster::room_for_aff(int n)
{
    if (n <= aff_cap) return true;
    if (n > kMonsterAffects) return false;
    int cap = aff_cap + 2;
    if (cap < n) cap = n;
    if (cap > kMonsterAffects) cap = kMonsterAffects;
    void* p = realloc(aff, static_cast<size_t>(cap) * party::kAffectSize);
    if (!p) return false;
    aff = static_cast<uint8_t(*)[party::kAffectSize]>(p);
    memset(aff[aff_cap], 0, static_cast<size_t>(cap - aff_cap) * party::kAffectSize);
    aff_cap = static_cast<uint8_t>(cap);
    return true;
}

void Monster::release()
{
    free(own);
    free(aff);
    free(items);
    own = nullptr;
    aff = nullptr;
    items = nullptr;
    n_items = 0;
    n_aff = 0;
    aff_cap = 0;
    n_ch = 0;
}

void Rec::read(uint8_t* out, int off, int n) const
{
    if (p_) memcpy(out, p_ + off, static_cast<size_t>(n));
    else if (m_ && m_->own) memcpy(out, m_->own + off, static_cast<size_t>(n));
    else if (m_) {
        if (m_->base) memcpy(out, m_->base + off, static_cast<size_t>(n));
        else memset(out, 0, static_cast<size_t>(n));
        for (int k = 0; k < m_->n_ch; ++k)
            if (m_->ch_off[k] >= off && m_->ch_off[k] < off + n) out[m_->ch_off[k] - off] = m_->ch_val[k];
    }
}

void Rec::write(const uint8_t* in, int off, int n) const
{
    if (p_) memmove(p_ + off, in, static_cast<size_t>(n));
    else if (m_)
        for (int k = 0; k < n; ++k) m_->set(off + k, in[k]);
}

namespace {

constexpr int kDx[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0};
constexpr int kDy[9] = {-1, -1, 0, 1, 1, 1, 0, -1, 0};

constexpr uint8_t kPlainFloor = 22;    // ground value - 1 ("plain floor" picture)
constexpr uint8_t kTable = 0x1A, kChair = 0x1B, kBody = 0x1F;

// Record fields
constexpr int kHp = 0x1A4, kHpMax = 0x78, kHealth = 0x195, kInCombat = 0x196, kTeam = 0x197;
constexpr int kSize = 0xDE, kDexFull = 0x17, kMove = 0x1A5, kHalf1 = 0x11C, kHalf2 = 0x11D;
constexpr int kHit = 0x199, kAc = 0x19A, kAcBehind = 0x19B;
constexpr int kDice = 0x19E, kSides = 0x1A0, kBonus = 0x1A2;
constexpr int kControl = 0xF7;
constexpr int kHd = 0xE5, kFighterLevel = 0x10B, kThiefLevel = 0x10F;
constexpr int kLevels = 0x109, kExp = 0x127, kHpRolled = 0x12C, kDrained = 0xE7, kDrainedHp = 0xE8, kCha = 0x14;


// ---- Indoors: a map square's side codes
struct Sides {
    const geo::Map* m;
    int px, py;
    bool rooms = true;                  // tables and chairs in rooms (Curse's; Pool's builder has none)
    // 0 open, 1 wall, 3 door (one square's own side)
    int code(int x, int y, int dir) const
    {
        // (the map's own size: the Dark Queen's maps reach 28 x 28 - until v0.217.3 16 x 16, and a fight past
        // its 16th column / row was all walls but the party's row: the monsters shut in pockets, no fight)
        if (x < 0 || y < 0 || x >= m->w || y >= m->h)
            return y == py && (dir == 2 || dir == 6) ? 0 : 1;
        if (geo::wall(*m, x, y, dir) == 0) return 0;
        // (the Dark Queen's maps: a walled side with its low door bit is a door, 0 / 2 a wall - DQK.EXE
        // 0x2BD62 asks the step's own test, overlay 0x4A4; until 2026-11-27 its state 2 was a door here)
        if (m->low_bit_doors) return geo::door(*m, x, y, dir) & 1 ? 3 : 1;
        return geo::door(*m, x, y, dir) == 0 ? 1 : 3;
    }
    // Both sides of the edge
    int flag(int x, int y, int dir) const
    {
        return code(x, y, dir) | code(x + geo::dx(dir), y + geo::dy(dir), (dir + 4) & 7);
    }
};

struct Painter {
    Battle& b;
    int x0, y0;
    void set(int c, int r, int t) const
    {
        const int x = x0 + c, y = y0 + r;
        if (x >= 0 && x < kW && y >= 0 && y < kH) b.ground[y][x] = static_cast<uint8_t>(t + 1);
    }
    int get(int c, int r) const
    {
        const int x = x0 + c, y = y0 + r;
        return x >= 0 && x < kW && y >= 0 && y < kH ? b.ground[y][x] - 1 : -1;
    }
};

void draw_block(Battle& b, const Sides& s, int mx, int my, int ddx, int ddy, create::Dice& d)
{
    const Painter p{b, 21 + 6 * ddx + 5 * ddy, 10 + 5 * ddy};
    const int N = s.flag(mx, my, 0), E = s.flag(mx, my, 2), S = s.flag(mx, my, 4), W = s.flag(mx, my, 6);
    // 1. The floor and the west edge
    for (int r = 2; r <= 4; ++r)
        for (int c = 0; c <= 5; ++c) p.set(c, r, kPlainFloor);
    if (W == 1) {
        for (int r = 2; r <= 4; ++r) {
            p.set(r - 1, r, 4);
            p.set(r, r, 3);
            p.set(r + 1, r, 13);
        }
    } else if (W == 3) {
        p.set(1, 2, 8);
        p.set(5, 4, 0);
    }
    // 2. The north edge's middle
    for (int c = 3; c <= 4; ++c) {
        p.set(c, 0, N == 1 ? 5 : kPlainFloor);
        p.set(c, 1, N == 1 ? 10 : kPlainFloor);
    }
    // 3. The north-west corner
    const bool X = s.flag(mx, my - 1, 6) == 0 && s.flag(mx - 1, my, 0) == 0;
    int t;
    if (N == 0) t = W == 0 ? kPlainFloor : W == 3 ? 13 : (X ? 0 : 13);
    else t = W == 0 ? (X ? 15 : 5) : (X ? 18 : 2);
    p.set(1, 0, t);
    p.set(2, 0, N == 0 ? kPlainFloor : N == 3 ? 17 : 5);
    if (W == 0) t = N == 0 ? kPlainFloor : (X ? 16 : 10);
    else if (W == 3) t = X ? 20 : 7;
    else t = X ? 1 : 3;
    p.set(1, 1, t);
    if (W == 1) t = N == 0 ? 13 : N == 3 ? 21 : 6;
    else t = N == 0 ? kPlainFloor : N == 3 ? 23 : 10;
    p.set(2, 1, t);
    // 4. The north-east corner
    const int P = s.flag(mx, my - 1, 2), Q = s.flag(mx + 1, my, 0);
    p.set(5, 0, N == 0 ? (P == 1 ? 4 : kPlainFloor) : N == 3 ? 15 : 5);
    if (N == 0) {
        if (P == 0) t = kPlainFloor;
        else if (P == 3) t = E == 0 && Q != 0 ? 24 : 1;
        else t = E != 0 ? 3 : (Q != 0 ? 11 : 7);
    } else {
        t = E != 0 ? 9 : Q != 0 ? 5 : P == 0 ? 17 : 19;
    }
    p.set(6, 0, t);
    p.set(5, 1, N == 0 ? kPlainFloor : N == 3 ? 16 : 10);
    if (N == 0) t = P == 0 ? kPlainFloor : E != 0 ? 4 : Q == 0 ? 8 : 12;
    else t = E != 0 ? 14 : Q == 0 ? 23 : 10;
    p.set(6, 1, t);
    // 5. Tables and chairs in rooms
    if (s.rooms && mx >= 0 && my >= 0 && mx < s.m->w && my < s.m->h && (geo::flags(*s.m, mx, my) & 0x40)) {
        const int walls = (N == 1) + (E == 1) + (S == 1) + (W == 1);
        bool room = true;
        if (walls == 0) room = false;
        if (N == 1 && S == 1 && !(E == 1 && W == 1)) room = false;
        if (E == 1 && W == 1 && !(N == 1 && S == 1)) room = false;
        if (N == 3 || E == 3 || S == 3 || W == 3) room = false;
        if (room)
            for (int a = 2; a <= 3; ++a)
                for (int bb = 2; bb <= 4; ++bb) {
                    const int c = a + bb, r = bb;
                    if (p.get(c, r) != kPlainFloor || d.roll(10, 1) > 5) continue;
                    p.set(c, r, kTable - 1);
                    // Chairs round it (the neighbours that are plain floor)
                    for (int dir = 0; dir < 8; dir += 2)
                        if (p.get(c + kDx[dir], r + kDy[dir]) == kPlainFloor && d.roll(10, 1) <= 9)
                            p.set(c + kDx[dir], r + kDy[dir], kChair - 1);
                }
    }
}

bool on_field(int x, int y) { return x >= 0 && x < kW && y >= 0 && y < kH; }

} // namespace

int dx(int dir) { return dir >= 0 && dir <= 8 ? kDx[dir] : 0; }
int dy(int dir) { return dir >= 0 && dir <= 8 ? kDy[dir] : 0; }

bool read_tables(Tables& t, const TableAt& at, ReadDs read, void* ctx)
{
    t.by_name = false;                  // (Curse: the class bits - was left unset, read as whatever was there)
    t.turn_cols = at.turn_cols;
    t.turn_rule = at.turn_rule;
    for (int k = 0; k < 5; ++k) t.reserve_mon[k] = t.reserve_pic[k] = 0;
    t.mood_known = at.mood_rows != 0;
    t.flee_inc = at.flee_inc;
    t.step_pool = at.step_pool;
    t.finder_scan = at.finder_scan;
    t.finder_first = at.finder_first;
    t.finder_queen = at.finder_queen;
    t.step_npc = at.step_npc;
    t.mage_rule = at.mage_rule;
    t.morale_cap = at.morale_cap;
    for (int k = 0; k < 4; ++k) t.clouds[k] = at.clouds[k];
    t.area_known = at.area_shape != 0;
    t.area_cap = at.area_cap;
    for (int k = 0; k < 2; ++k) {
        t.area_lo[k] = at.area_lo[k];
        t.area_quarter[k] = at.area_quarter[k];
        t.area_fire[k] = at.area_fire[k];
    }
    t.area_queen = at.area_queen;
    if (t.area_known && at.area_queen) {
        // (words, dy -3..3 by radius 1-3 - into the byte table's places)
        uint8_t raw[7 * 6];
        if (!read(ctx, at.area_shape, raw, sizeof raw)) return false;
        memset(t.area_shape, 0, sizeof t.area_shape);
        for (int dy = -3; dy <= 3; ++dy)
            for (int r = 1; r <= 3; ++r) {
                const int at6 = (dy + 3) * 6 + (r - 1) * 2;
                t.area_shape[dy * 3 + r + 12] = static_cast<int8_t>(raw[at6] | raw[at6 + 1] << 8);
            }
    } else if (t.area_known &&
               !read(ctx, static_cast<uint16_t>(at.area_shape - 12), reinterpret_cast<uint8_t*>(t.area_shape), sizeof t.area_shape)) {
        return false;
    }
    if (t.mood_known && at.mood_stride != 5) {
        // (rows of mood_stride: row m's columns 1-5 at m x stride + c)
        uint8_t raw[7 * 8] = {};
        const int st = at.mood_stride > 8 ? 8 : at.mood_stride;
        if (!read(ctx, at.mood_rows, raw, static_cast<size_t>(7 * st))) return false;
        for (int m = 0; m < 7; ++m)
            for (int c = 1; c <= 5 && c < st; ++c) t.mood[m * 5 + c] = raw[m * st + c];
    } else if (t.mood_known && !read(ctx, at.mood_rows, t.mood, sizeof t.mood)) {
        return false;
    }
    // (no terrain table - Secret, Darkness: no flags, not whatever the memory held -
    // the outdoor field was made from leftovers, v0.209.1)
    if (!at.terrain) memset(t.terrain, 0, sizeof t.terrain);
    if (at.reserve && !(read(ctx, at.reserve, t.reserve_mon, 5) && read(ctx, static_cast<uint16_t>(at.reserve + 5), t.reserve_pic, 5)))
        return false;
    return read(ctx, at.ground, &t.ground[0][0], sizeof t.ground) &&
           read(ctx, at.fallback, &t.fallback[0][0], sizeof t.fallback) &&
           read(ctx, at.formation, &t.formation[0][0], sizeof t.formation) &&
           read(ctx, at.facing, t.facing, sizeof t.facing) && read(ctx, at.start_x, t.start_x, sizeof t.start_x) &&
           read(ctx, at.start_y, t.start_y, sizeof t.start_y) &&
           read(ctx, at.shapes, &t.shapes[0][0][0], sizeof t.shapes) &&
           (!at.terrain || read(ctx, at.terrain, t.terrain, sizeof t.terrain)) &&     // (Pool: none)
           ((t.turn_known = at.turn != 0)
                ? read(ctx, at.turn, t.turn, at.turn_cols == 11 ? 14 * 11 : at.turn_cols == 13 ? sizeof t.turn : 13 * 10 + 11)
                : true) &&
           (!at.race_names || (t.by_name = read(ctx, at.race_names, &t.foe_names[0][0], sizeof t.foe_names)));
}

bool Fighter::has(uint8_t type) const
{
    for (int i = 0; n_aff && i < *n_aff; ++i)
        if (aff[i][0] == type) return true;
    return false;
}

int squares(int size, int* sx, int* sy)
{
    switch (size) {
    case 2: sx[0] = 0; sy[0] = 0; sx[1] = 0; sy[1] = 1; return 2;
    case 3: sx[0] = 0; sy[0] = 0; sx[1] = 1; sy[1] = 0; return 2;
    case 4:
        sx[0] = 0; sy[0] = 0; sx[1] = 1; sy[1] = 0; sx[2] = 0; sy[2] = 1; sx[3] = 1; sy[3] = 1;
        return 4;
    case 0: return 0;
    default: sx[0] = 0; sy[0] = 0; return 1;
    }
}

void pool_debris(Battle& b, const Tables& t, int block, create::Dice& d)
{
    for (int x = 0; x < kW; ++x)
        for (int y = 0; y < kH; ++y) {
            const int g = b.ground[y][x];
            if (g >= kGroundValues || t.ground[g][3] != 0x16) continue;
            const int r = d.roll(100, 1);
            if (r <= 97) continue;
            if (r == 98) {
                b.ground[y][x] = 0x1A;
            } else if (r == 99) {
                b.ground[y][x] = 0x1B;
            } else if (block != 10 && d.roll(100, 1) == 1) {
                b.ground[y][x] = d.roll(10, 1) <= 6 ? 0x1C : 0x1D;
            }
        }
}

void build_indoors(Battle& b, const Tables& t, const geo::Map& m, int px, int py, create::Dice& d, bool rooms)
{
    memset(b.ground, 0, sizeof b.ground);
    b.indoors = true;
    (void)t;
    // (every game, Gateway's and Treasures' too: walls round the map but in the centre's row - Gateway GAME.OVR
    // 0xF18B / Treasures' 0xC64C, Curse's 0xDA50 the same code; until 2026-11-29 Gateway's field ended at the
    // map - Ascore's arena, whose field is centred on a square of its script's, not the party's: place())
    const Sides s{&m, px, py, rooms};
    for (int ddy = -2; ddy <= 2; ++ddy)
        for (int ddx = -6; ddx <= 6; ++ddx) draw_block(b, s, px + ddx, py + ddy, ddx, ddy, d);
}

void build_outdoors_dk(Battle& b, const Tables& t, bool river, create::Dice& d)
{
    b.indoors = false;
    const int W = 50, H = 25;
    auto at = [&](int x, int y) -> uint8_t& { return b.ground[y][x]; };
    // (a square's picture: the ground entry's fourth byte - 0x25 the plain grass)
    auto plain = [&](int x, int y) { const uint8_t* g = tile(b, t, x, y); return g && g[3] == 0x25; };
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) b.ground[y][x] = 0x45;
    const int f = t.terrain[15];
    // The river (ovr 0xBEE9): from a column 34 - 5d4 (brought down to one 2
    // short of a multiple of 7) running down and right; a ford (0xBE24)
    // when a d20 is at most the rows since the last one
    if (river) {
        int col = 0x22 - d.roll(4, 5);
        while ((col + 2) % 7 > 0) --col;
        int since = 1;
        for (int y = 0; y < H; ++y) {
            if (col > 0x31) continue;
            if (col >= 0) at(col, y) = 0x34;
            if (col < 0x31) {
                if (d.roll(20, 1) <= since) {
                    const int c = col + 1;
                    if (c >= 0) at(c, y) = 0x3A;
                    if (c < 0x31) at(c + 1, y) = static_cast<uint8_t>(0x3A + d.roll(2, 1));
                    if (c + 1 < 0x31) at(c + 2, y) = static_cast<uint8_t>(0x3A + d.roll(2, 1));
                    if (c + 2 < 0x31) at(c + 3, y) = 0x3D;
                    since = 1;
                } else {
                    ++since;
                    if (col + 1 >= 0) at(col + 1, y) = static_cast<uint8_t>(0x34 + d.roll(2, 1));
                    if (col + 1 < 0x31 && col + 2 >= 0) at(col + 2, y) = 0x37;
                    if (col + 2 < 0x31 && col + 3 >= 0) at(col + 3, y) = 0x37;
                    if (col + 3 < 0x31 && col + 4 >= 0) at(col + 4, y) = static_cast<uint8_t>(0x37 + d.roll(2, 1));
                }
            }
            if (col + 4 < 0x31 && col + 5 >= 0) at(col + 5, y) = 0x34;
            ++col;
        }
    }
    // Trees and logs (ovr 0xC087): column by column
    if (!(f & 0x80)) {
        int n = 5;
        if (f & 0x02) n -= 3;
        if (f & 0x04) n -= 3;
        if (f & 0x40) n += 2;
        if (f & 0x08) n += 5;
        if (n < 0) n = 1;
        for (int x = 0; x < W; ++x)
            for (int y = 1; y < H; ++y) {
                if (!plain(x, y) || !plain(x, y - 1) || n < d.roll(100, 1)) continue;
                if (n < d.roll(100, 1)) {
                    at(x, y - 1) = static_cast<uint8_t>(0x1F + d.roll(5, 1));
                    at(x, y) = static_cast<uint8_t>(0x24 + d.roll(5, 1));
                } else {
                    at(x, y) = static_cast<uint8_t>(0x29 + d.roll(2, 1));
                }
            }
    }
    // Scattered ground (ovr 0xC39C, a square 0xC21E): by the density's band
    int D = 50;
    if (f & 0x10) D += 10;
    if (f & 0x20) D += 30;
    if (f & 0x40) D += 20;
    if (f & 0x04) D -= 10;
    if (f & 0x02) D -= 20;
    if (f & 0x80) D -= 50;
    static const uint8_t kBand[5][5] = {{0, 0, 0, 0x1E, 0x0F}, {0, 1, 5, 0x14, 0x0A}, {0, 2, 5, 0x0A, 5},
                                        {0x0A, 2, 0x0A, 0x0A, 1}, {0x0F, 5, 0x0F, 0x0A, 1}};
    int band = -1;
    if (D >= -30 && D <= 9) band = 0;
    else if (D >= 10 && D <= 29) band = 1;
    else if (D >= 30 && D <= 69) band = 2;
    else if (D >= 70 && D <= 89) band = 3;
    else if (D >= 90 && D <= 110) band = 4;
    if (band < 0) return;
    const uint8_t* k = kBand[band];
    for (int x = 0; x < W; ++x)
        for (int y = 0; y < H; ++y) {
            if (!plain(x, y)) continue;
            const int r = d.roll(100, 1);
            if (r <= k[0]) at(x, y) = static_cast<uint8_t>(0x31 + d.roll(2, 1));
            else if (r <= k[0] + k[1]) at(x, y) = 0x2C;
            else if (r <= k[0] + k[1] + 1) at(x, y) = static_cast<uint8_t>(0x2C + d.roll(5, 1));
            else if (r <= k[0] + k[1] + k[2] + k[3]) at(x, y) = 0x44;
            else if (r <= k[0] + k[1] + k[2] + k[3] + k[4]) at(x, y) = static_cast<uint8_t>(0x3D + d.roll(6, 1));
        }
}

void build_outdoors(Battle& b, const Tables& t, int city, create::Dice& d)
{
    b.indoors = false;
    const uint8_t plain = 0x36 + 1;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) b.ground[y][x] = plain;
    const int f = city >= 0 && city < 33 ? t.terrain[city] : 0;
    // A stream running down and to the right
    const int chance = (f & 0x10) ? 75 : (f & 0x20) ? 35 : 0;
    if (chance && d.roll(100, 1) <= chance) {
        int col = 34 - 5 * d.roll(4, 1);
        while ((col + 2) % 7 != 0) --col;
        for (int y = 0; y < kH; ++y, ++col) {
            if (col >= 0 && col < kW) b.ground[y][col] = static_cast<uint8_t>(0x3C + d.roll(2, 1) - 1);
            if (col + 1 >= 0 && col + 1 < kW) {
                b.ground[y][col + 1] = static_cast<uint8_t>(0x3E + d.roll(2, 1) - 1);
                if (d.roll(20, 1) == 1) {
                    b.ground[y][col + 1] = 0x40;
                    if (y + 1 < kH) b.ground[y + 1][col + 1] = 0x41;
                }
            }
        }
    }
    // Trees and logs
    if (!(f & 0x80)) {
        int n = 10;
        if (f & 0x02) n -= 5;
        if (f & 0x04) n -= 2;
        if (f & 0x40) n += 5;
        if (f & 0x08) n += 10;
        if (n < 0) n = 1;
        for (int y = 1; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                if (b.ground[y][x] != plain || b.ground[y - 1][x] != plain || d.roll(100, 1) > n) continue;
                if (d.roll(100, 1) <= n) {
                    b.ground[y][x] = static_cast<uint8_t>(0x2A + d.roll(2, 1) - 1);
                } else {
                    b.ground[y - 1][x] = static_cast<uint8_t>(0x20 + d.roll(5, 1) - 1);
                    b.ground[y][x] = static_cast<uint8_t>(0x25 + d.roll(5, 1) - 1);
                }
            }
    }
    // Scattered ground: ponds, rocks, grass, pebbles
    int D = 50;
    if (f & 0x10) D += 10;
    if (f & 0x20) D += 30;
    if (f & 0x40) D += 20;
    if (f & 0x04) D -= 10;
    if (f & 0x02) D -= 20;
    if (f & 0x80) D -= 50;
    static const uint8_t kBand[5][5] = {{0, 0, 0, 30, 15}, {0, 1, 5, 14, 10}, {0, 2, 5, 10, 5}, {10, 2, 10, 10, 1},
                                        {15, 5, 15, 10, 1}};
    int band = -1;
    if (D >= -30 && D <= 9) band = 0;
    else if (D >= 10 && D <= 29) band = 1;
    else if (D >= 30 && D <= 69) band = 2;
    else if (D >= 70 && D <= 89) band = 3;
    else if (D >= 90 && D <= 110) band = 4;
    if (band < 0) return;
    static const uint8_t kFirst[5] = {0x3A, 0x30, 0x2C, 0x37, 0x32}, kKinds[5] = {2, 2, 4, 3, 4};
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            if (b.ground[y][x] != plain) continue;
            const int r = d.roll(100, 1);
            int sum = 0;
            for (int k = 0; k < 5; ++k) {
                sum += kBand[band][k];
                if (r <= sum) {
                    b.ground[y][x] = static_cast<uint8_t>(kFirst[k] + d.roll(kKinds[k], 1) - 1);
                    break;
                }
            }
        }
}

int fire_ring_damage(int dmg, int dice)
{
    if (rules::fix(rules::kFixFireRing)) {
        dmg -= 2 * dice;
        return dmg < dice ? dice : dmg;
    }
    // (GAME.OVR 0x1266B: a die at a time in the damage byte [0x87D4] - 1 - 2 is 255, which is no less than the
    // dice, so kept)
    int v = dmg & 0xFF;
    for (int k = 0; k < dice; ++k) {
        v = (v - 2) & 0xFF;
        if (v < dice) v = dice;
    }
    return v;
}

int pool_terrain(int t, bool special)
{
    struct Range { uint8_t lo, hi, f; };
    // First match wins, in this order (its code's compare chain)
    static const Range kChain[] = {
        {1, 2, 0x01}, {0x28, 0x29, 0x01}, {0x4F, 0x56, 0x01}, {0x5B, 0x5C, 0x01}, {0x2B, 0x2B, 0x01}, {0xF1, 0xF1, 0x01},
        {0xA8, 0xB1, 0x21},
        {0xB9, 0xB9, 0x11}, {0xBC, 0xC0, 0x11},
        {3, 4, 0x03}, {6, 9, 0x03}, {0x13, 0x15, 0x03}, {0x17, 0x19, 0x03},
        {7, 7, 0x02}, {0x0A, 0x12, 0x02}, {0x16, 0x16, 0x02}, {0x1A, 0x24, 0x02}, {0xC9, 0xD0, 0x02},
        {0xD1, 0xD5, 0x12},
        {0x25, 0x25, 0x04}, {0x39, 0x39, 0x04}, {0x40, 0x40, 0x04}, {0x9A, 0x9E, 0x04}, {0xA4, 0xA5, 0x04},
        {0xB4, 0xB4, 0x04}, {0xF3, 0xF3, 0x04}, {0xEF, 0xF0, 0x04}, {0xFA, 0xFA, 0x04}, {0xFC, 0xFC, 0x04},
        {0x27, 0x2C, 0x05}, {0x99, 0x99, 0x05}, {0x9F, 0x9F, 0x05},
        {0x2D, 0x2E, 0x44}, {0x33, 0x38, 0x44}, {0x43, 0x4D, 0x44}, {0x5D, 0x61, 0x44},
        {0xB5, 0xB8, 0x14}, {0xBA, 0xBA, 0x14}, {0xC1, 0xC8, 0x14},
        {0x2F, 0x32, 0x40}, {0x62, 0x65, 0x40}, {0xF2, 0xF2, 0x40},
        {0x26, 0x26, 0x41},
        {0xB2, 0xB3, 0x60},
        {0x3A, 0x3C, 0x48}, {0x41, 0x42, 0x48},
        {0x3D, 0x3F, 0x08}, {0x79, 0x7C, 0x08}, {0x87, 0x89, 0x08}, {0x8B, 0x8B, 0x08}, {0x8D, 0x8D, 0x08},
        {0x90, 0x93, 0x08}, {0x95, 0x95, 0x08}, {0x97, 0x98, 0x08}, {0xA0, 0xA2, 0x08}, {0xA6, 0xA7, 0x08},
        {0xD6, 0xD8, 0x08}, {0xEE, 0xEE, 0x08},
        {0x57, 0x5A, 0x88}, {0xA3, 0xA3, 0x88}, {0xE0, 0xE0, 0x88},
        {0x7C, 0x7D, 0x09}, {0x8A, 0x8A, 0x09}, {0x8C, 0x8C, 0x09}, {0x8E, 0x8F, 0x09}, {0x94, 0x94, 0x09},
        {0x96, 0x96, 0x09},
        {0x7E, 0x85, 0x28}, {0xE5, 0xE7, 0x28},
        {0xD9, 0xDF, 0x18},
        {0x4E, 0x4E, 0x20}, {0xF5, 0xF5, 0x20}, {0xE8, 0xE9, 0x20},
        {0x6D, 0x6D, 0x80}, {0xF4, 0xF6, 0x80},
        {0x6E, 0x71, 0x81}, {0x73, 0x78, 0x81},
        {0x66, 0x6C, 0x90}, {0x72, 0x72, 0x90},
        {0xE1, 0xE4, 0xA0}, {0xEA, 0xED, 0xA0},
    };
    int f = 0;
    for (const Range& r : kChain)
        if (t >= r.lo && t <= r.hi) {
            f = r.f;
            break;
        }
    if ((f & 0x80) && special) f = (f - 0x80) | 1;
    return f;
}

void build_outdoors_pool(Battle& b, int f, create::Dice& d)
{
    b.indoors = false;
    const uint8_t plain = 0x36;
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) b.ground[y][x] = plain;
    auto set = [&](int x, int y, uint8_t v) {
        if (x >= 0 && x < kW && y >= 0 && y < kH) b.ground[y][x] = v;
    };
    // The stream (and a crossing, always one)
    const int chance = (f & 0x10) ? 75 : (f & 0x20) ? 35 : 0;
    if (chance && d.roll(100, 1) <= chance) {
        int col = 34 - 5 * d.roll(4, 1);
        while ((col + 2) % 7 != 0) --col;
        const int start = col;
        bool crossing = false;
        for (int row = 0; row < kH && col <= 49; ++row, ++col) {
            set(col, row, 0x32);
            set(col + 1, row, 0x33);
            if (d.roll(20, 1) == 1) {
                set(col, row, 0x34);
                set(col + 1, row, 0x35);
                crossing = true;
            }
        }
        if (!crossing) {
            const int r = 16 - d.roll(9, 1), c = start + r;
            set(c, r, 0x34);
            set(c + 1, r, 0x35);
        }
    }
    // Trees (the tops above)
    int n = 1;
    if (f & 0x02) n = 1;
    if (f & 0x04) n = 3;
    if (f & 0x40) n = 4;
    if (f & 0x08) n = 7;
    if (f & 0x80) n = 0;
    for (int y = 1; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            if (b.ground[y][x] != plain || b.ground[y - 1][x] != plain || d.roll(100, 1) > n) continue;
            int r = d.roll(10, 1);
            r = r > 8 ? 4 + d.roll(2, 1) : (r + 1) / 2;
            if (f & 0x40) r = 3 + d.roll(3, 1);
            b.ground[y][x] = static_cast<uint8_t>(0x23 + r);
            if (r < 5) b.ground[y - 1][x] = static_cast<uint8_t>(0x1F + r);
        }
    // The rest scattered
    int A = 0, B = 6, C = 15, D = 40, E = 0;
    if (f & 0x02) {
        C = 45;
        D = 10;
    }
    if (f & 0x04) C = 25;
    if (f & 0x40) {
        D = 5;
        E = 30;
    }
    if (f & 0x80) {
        A = 15;
        D = 25;
        C = 10;
    }
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            if (b.ground[y][x] != plain) continue;
            const int v = d.roll(255, 1);
            if (v <= A) {
                const int r = d.roll(4, 1);
                if (r == 4 && y > 0 && b.ground[y - 1][x] == plain) {
                    b.ground[y - 1][x] = 0x41;
                    b.ground[y][x] = 0x40;
                } else if (r < 4) {
                    b.ground[y][x] = static_cast<uint8_t>(0x3C + r);
                }
            } else if (v <= A + B) {
                b.ground[y][x] = static_cast<uint8_t>(0x36 + d.roll(3, 1));
            } else if (v <= A + B + C) {
                b.ground[y][x] = static_cast<uint8_t>(0x29 + d.roll(4, 1));
            } else if (v <= A + B + C + E) {
                b.ground[y][x] = static_cast<uint8_t>(0x38 + ((d.roll(10, 1) - 1) / 3 + 1));
            } else if (v <= A + B + C + E + D) {
                int r = d.roll(4, 1);
                if (r == 4 && !(f & 0x40)) r = d.roll(3, 1);
                b.ground[y][x] = static_cast<uint8_t>(0x2D + r);
            }
        }
}

const uint8_t* tile(const Battle& b, const Tables& t, int x, int y)
{
    static const uint8_t kOff[4] = {1, 0, 0xFF, 0};
    if (!on_field(x, y)) return kOff;
    const int g = b.ground[y][x];
    return g > 0 && g < kGroundValues ? t.ground[g] : kOff;
}

void occupancy(Battle& b)
{
    memset(b.who, 0, sizeof b.who);
    for (int i = 0; i < b.n; ++i) {
        const Fighter& f = b.f[i];
        int sx[4], sy[4];
        const int n = squares(f.size, sx, sy);
        for (int k = 0; k < n; ++k)
            if (on_field(f.x + sx[k], f.y + sy[k])) b.who[f.y + sy[k]][f.x + sx[k]] = static_cast<uint8_t>(i + 1);
    }
}

namespace {

// Can fighter i stand with its top-left square at (x, y)
bool fits(const Battle& b, const Tables& t, int i, int size, int x, int y)
{
    int sx[4], sy[4];
    const int n = squares(size, sx, sy);
    for (int k = 0; k < n; ++k) {
        const int xx = x + sx[k], yy = y + sy[k];
        if (!on_field(xx, yy) || b.ground[yy][xx] == 0 || tile(b, t, xx, yy)[0] == 0xFF) return false;
        if (b.who[yy][xx] && b.who[yy][xx] != i + 1) return false;
    }
    return true;
}

} // namespace

#ifdef CYD_TEST_HOOKS
void (*g_place_hook)(const Battle& b) = nullptr;
void (*g_act_hook)(const Battle& b, int who, TestAct act, int target, int extra) = nullptr;
#endif

void place(Battle& b, const Tables& t, int facing, int distance, SolidSide solid, void* ctx, int sides, int ox, int oy)
{
#ifdef CYD_TEST_HOOKS
    struct Told {
        const Battle& b;
        ~Told() { if (g_place_hook) g_place_hook(b); }
    } told{b};
#endif
    const int party_f0 = (facing / 2) & 3;
    bool used[2][4][6][11] = {};
    int width[2] = {};
    for (int i = 0; i < b.n; ++i)
        if (b.f[i].up()) ++width[b.f[i].team() ? 1 : 0];
    // Darkness (GAME.OVR 0xCF9C): the enemies come from the sides SETUP
    // MONSTER named (bits 0-3 north, east, south, west), one after another -
    // east first -, each placed as if the party faced that way; a side's
    // rank (count + 2n - 1) / 2n wide for n sides
    sides &= 15;
    int n_sides = 0;
    for (int k = 0; k < 4; ++k) n_sides += (sides >> k) & 1;
    width[0] = (width[0] + 1) / 2;
    width[1] = n_sides ? (width[1] + 2 * n_sides - 1) / (2 * n_sides) : (width[1] + 1) / 2;
    // (the original's 0xCD6D: each change of facing starts the placing
    // grids afresh, and enemies on another side than the party faces come
    // at least 1 square away)
    int side = 0, last_f0 = party_f0;
    memset(b.who, 0, sizeof b.who);
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        const int team = f.team() ? 1 : 0;
        const int grid = team;
        int f0 = party_f0;
        if (team && n_sides) {
            do side = (side + 1) & 3;
            while (!((sides >> side) & 1));
            f0 = side;
        }
        if (n_sides && f0 != last_f0) memset(used, 0, sizeof used);
        last_f0 = f0;
        const int dist = n_sides && distance == 0 && f0 != party_f0 ? 1 : distance;
        const int tf = team ? (f0 + 2) & 3 : f0;           // the team's half facing
        f.facing = team ? (t.facing[f0] + 4) & 7 : t.facing[f0];
        int size = f.rec[kSize] & 7;
        if (size < 1 || size > 4) size = 1;
        if (f.member >= 0) size = 1;
        // (ox / oy: the party's square from the field's centre - Gateway's maze fights, GAME.OVR 0x107EB: the
        // party at its own square, the enemies `dist` on from it; 0 elsewhere)
        const int tx0 = ox + (team ? dist * geo::dx(f0 * 2) : 0), ty0 = oy + (team ? dist * geo::dy(f0 * 2) : 0);
        bool placed = false;
        for (int at = 0; at < 4 && !placed; ++at) {
            int tx = tx0, ty = ty0;
            if (at > 0) {
                const int dir = t.fallback[tf][at];
                if (solid && solid(ctx, dir)) continue;
                tx += geo::dx(dir);
                ty += geo::dy(dir);
            }
            const int ff = (t.formation[tf][at] / 2) & 3;
            const int back = t.facing[(ff + 2) & 3], right = t.facing[(ff + 1) & 3], left = t.facing[(ff + 3) & 3];
            const int shape = at == 1 ? 4 : tf;
            const int si = at == 0 ? ff : 4 + ff;
            int extra_rank = 0;
            for (int rank = 0; rank < 12 && !placed; ++rank) {
                const int cr = rank + extra_rank;
                const int cx = t.start_x[si] + cr * kDx[back], cy = t.start_y[si] + cr * kDy[back];
                if (cx < 0 || cx > 10 || cy < 0 || cy > 5) break;          // past the grid: the next attempt
                for (int count = 1;; ++count) {
                    const int side = count / 2;
                    const int dir = count % 2 == 0 ? right : left;
                    const int gx = count == 1 ? cx : cx + side * kDx[dir];
                    const int gy = count == 1 ? cy : cy + side * kDy[dir];
                    if (gx < 0 || gx > 10 || gy < 0 || gy > 5) break;
                    if (rank == 0 && count > width[team]) break;
                    if (rank > 0 && count > 11) break;
                    const uint8_t* row = t.shapes[shape][gy];
                    if (gx < row[0] || gx > row[1] || used[grid][at][gy][gx]) continue;
                    const int x = gx + 6 * tx + 5 * ty + 22, y = gy + 5 * ty + 10;
                    if (!fits(b, t, i, f.up() ? size : 1, x, y)) continue;
                    used[grid][at][gy][gx] = true;
                    f.x = x;
                    f.y = y;
                    placed = true;
                    break;
                }
                // The party facing east or west: a second rank stands two back
                if (!placed && rank == 0 && at == 0 && team == 0 && (tf == 1 || tf == 3)) {
                    bool open = !solid;
                    for (int k = 1; k < 4 && !open; ++k)
                        if (!solid(ctx, t.fallback[tf][k])) open = true;
                    if (open) extra_rank = 1;
                }
            }
        }
        if (!placed) {
            f.size = 0;
            if (f.member < 0) f.gone = true;          // a monster with no room: out of the fight
            continue;
        }
        if (f.up()) {
            f.size = size;
            int sx[4], sy[4];
            const int n = squares(size, sx, sy);
            for (int k = 0; k < n; ++k) b.who[f.y + sy[k]][f.x + sx[k]] = static_cast<uint8_t>(i + 1);
        } else {
            f.size = 0;
            if (f.member >= 0 && !b.duel) {            // (an arena fight: no bodies - ovr11 +0x1AB3)
                if (const uint8_t body = body_ground(b, f, true)) {
                    f.ground = b.ground[f.y][f.x];
                    b.ground[f.y][f.x] = body;
                }
            }
        }
    }
}

void place_pool(Battle& b, const Tables& t, int facing, int distance, const geo::Map* m, int px, int py)
{
#ifdef CYD_TEST_HOOKS
    struct Told {
        const Battle& b;
        ~Told() { if (g_place_hook) g_place_hook(b); }
    } told{b};
#endif
    const int party_f0 = (facing / 2) & 3;
    bool used[2][4][6][11] = {};
    int width[2] = {};
    for (int i = 0; i < b.n; ++i)
        if (b.f[i].up()) ++width[b.f[i].team() ? 1 : 0];
    width[0] = (width[0] + 1) / 2;
    width[1] = (width[1] + 1) / 2;
    const Sides sd{m, px, py};
    // (a side: a wall with no door, seen from both squares - ovr11 +0x1AD == 1;
    // outdoors never)
    auto solid = [&](int x, int y, int dir) { return m && sd.flag(x, y, dir) == 1; };
    auto off = [](int v, int hi) { return v < 0 || v > hi; };
    memset(b.who, 0, sizeof b.who);
    // (who-map: the squares of those placed with a size)
    auto rebuild = [&](int upto) {
        memset(b.who, 0, sizeof b.who);
        for (int k = 0; k < upto; ++k) {
            const Fighter& o = b.f[k];
            if (!o.size) continue;
            int sx[4], sy[4];
            const int n = squares(o.size, sx, sy);
            for (int q = 0; q < n; ++q)
                if (on_field(o.x + sx[q], o.y + sy[q])) b.who[o.y + sy[q]][o.x + sx[q]] = static_cast<uint8_t>(k + 1);
        }
    };
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        const int team = f.team() ? 1 : 0;
        const int tf = team ? (party_f0 + 2) & 3 : party_f0;
        f.facing = team ? (t.facing[party_f0] + 4) & 7 : t.facing[party_f0];
        int size = f.rec[kSize] & 7;
        if (size < 1 || size > 4) size = 1;
        if (f.member >= 0) size = 1;
        f.size = static_cast<uint8_t>(size);              // (its own squares while it's placed)
        const int tx0 = team ? distance * geo::dx(party_f0 * 2) : 0, ty0 = team ? distance * geo::dy(party_f0 * 2) : 0;
        int tx = tx0, ty = ty0, at = 0, rank = 0, state = 1, side = 1, count = 1, cx = 0, cy = 0, gx = 0, gy = 0;
        bool first = true, placed = false;
        for (int guard = 0; guard < 2000 && !placed; ++guard) {
            const int ff = (t.formation[tf][at] / 2) & 3;
            if (state == 1) {
                const int back = t.facing[(ff + 2) & 3];
                const int si = at == 0 ? ff : 4 + ff;
                cx = t.start_x[si] + rank * kDx[back];
                cy = t.start_y[si] + rank * kDy[back];
                gx = cx;
                gy = cy;
                side = 1;
                state = 2;
                count = 1;
            } else if (state == 2) {
                const int right = t.facing[(ff + 1) & 3];
                gx = cx + side * kDx[right];
                gy = cy + side * kDy[right];
                state = 3;
                ++count;
            } else {
                const int left = t.facing[(ff + 3) & 3];
                gx = cx + side * kDx[left];
                gy = cy + side * kDy[left];
                state = 2;
                ++side;
                ++count;
            }
            const bool out = off(gx, 10) || off(gy, 5), both = off(gx, 10) && off(gy, 5);
            if ((out && !both) || (!out || both ? (first ? count >= width[team] : count > 11) : false)) {
                // The next rank (the square that got here is still tried below)
                ++rank;
                if (team == 0 && (tf & 1) && at == 0 && rank == 1) {
                    bool open = !m;
                    for (int k = 1; k < 4 && !open; ++k)
                        if (!solid(px, py, t.fallback[tf][k])) open = true;
                    if (open) ++rank;
                }
                state = 1;
                first = false;
            }
            if (both) {
                // The next attempt, its side looked at from the team's map square
                bool next = false;
                while (at < 3 && !next) {
                    ++at;
                    const int dir = t.fallback[tf][at];
                    if (solid(px + tx0, py + ty0, dir)) continue;
                    tx = tx0 + geo::dx(dir);
                    ty = ty0 + geo::dy(dir);
                    rank = 0;
                    state = 1;
                    next = true;
                }
                if (!next) break;
                continue;
            }
            if (out) continue;
            const int shape = at == 1 ? 4 : tf;
            const uint8_t* row = t.shapes[shape][gy];
            if (gx < row[0] || gx > row[1] || used[team][at][gy][gx]) continue;
            const int x = gx + 6 * tx + 5 * ty + 22, y = gy + 5 * ty + 10;
            if (!fits(b, t, i, size, x, y)) continue;
            used[team][at][gy][gx] = true;
            f.x = x;
            f.y = y;
            placed = true;
        }
        if (!placed) {
            f.size = 0;
            if (f.member < 0) f.gone = true;          // a monster with no room: out of the fight
            continue;
        }
        if (!f.up()) {
            // A body: its ground
            f.size = 0;
            if (f.member >= 0 && !b.duel) {            // (an arena fight: no bodies - ovr11 +0x1CA9)
                if (const uint8_t body = body_ground(b, f, true)) {
                    f.ground = b.ground[f.y][f.x];
                    b.ground[f.y][f.x] = body;
                }
            }
        }
        rebuild(i + 1);         // (the who-map built again after each one - ovr11 +0x1D74)
    }
    rebuild(b.n);
}

int direction(int fx, int fy, int tx, int ty)
{
    const int ddx = tx - fx, ddy = ty - fy;
    if (!ddx && !ddy) return 8;
    // The 8 directions by angle: compare |dx| and |dy| (2.414 ~ 12/5)
    const int ax = ddx < 0 ? -ddx : ddx, ay = ddy < 0 ? -ddy : ddy;
    int hx = ddx > 0 ? 1 : ddx < 0 ? -1 : 0, hy = ddy > 0 ? 1 : ddy < 0 ? -1 : 0;
    if (ax * 5 > ay * 12) hy = 0;
    else if (ay * 5 > ax * 12) hx = 0;
    for (int d = 0; d < 8; ++d)
        if (kDx[d] == hx && kDy[d] == hy) return d;
    return 8;
}

namespace {

bool path_xy(const Battle& b, const Tables& t, int x0, int y0, int x, int y, bool ignore_walls, int* length)
{
    const int eye = tile(b, t, x0, y0)[1];
    const int ddx = x - x0 > 0 ? x - x0 : x0 - x, ddy = y - y0 > 0 ? y - y0 : y0 - y;
    const int sx = x > x0 ? 1 : -1, sy = y > y0 ? 1 : -1;
    int err = ddx - ddy, len = 0;
    bool seen = true;
    while (x0 != x || y0 != y) {
        const int e2 = 2 * err;
        bool mx = false, my = false;
        if (e2 > -ddy) {
            err -= ddy;
            x0 += sx;
            mx = true;
        }
        if (e2 < ddx) {
            err += ddx;
            y0 += sy;
            my = true;
        }
        len += mx && my ? 3 : 2;
        if (!ignore_walls && (x0 != x || y0 != y) && tile(b, t, x0, y0)[2] > eye) seen = false;
    }
    if (length) *length = len;
    return seen;
}

// A prayer's reach: its holder's effect counts for those within 6 squares
// of it (coab's facts: calc_affect_effect - the prayer's range 6, in sight);
// the holder itself always (no field's tables: everyone, as before)
bool prayer_reaches(const Battle& b, int holder, int c)
{
    if (holder == c || !b.tables) return true;
    const Fighter& h = b.f[holder];
    const Fighter& f = b.f[c];
    if (!h.size || !f.size) return false;
    int len = 0;
    return path_xy(b, *b.tables, h.x, h.y, f.x, f.y, false, &len) && len <= 2 * 6 + 1;
}

} // namespace

bool path(const Battle& b, const Tables& t, int a, int x, int y, bool ignore_walls, int* length)
{
    return path_xy(b, t, b.f[a].x, b.f[a].y, x, y, ignore_walls, length);
}

bool range(const Battle& b, const Tables& t, int a, int c, bool ignore_walls, int* sq)
{
    const Fighter& tg = b.f[c];
    int sx[4], sy[4];
    int n = squares(tg.size ? tg.size : 1, sx, sy);
    int best = 9999;
    bool seen = false;
    for (int k = 0; k < n; ++k) {
        int len;
        const bool s = path(b, t, a, tg.x + sx[k], tg.y + sy[k], ignore_walls, &len);
        // Also from the attacker's other squares
        int ax[4], ay[4];
        const int m = squares(b.f[a].size ? b.f[a].size : 1, ax, ay);
        for (int j = 1; j < m; ++j) {
            const int ddx = tg.x + sx[k] - (b.f[a].x + ax[j]), ddy = tg.y + sy[k] - (b.f[a].y + ay[j]);
            const int adx = ddx < 0 ? -ddx : ddx, ady = ddy < 0 ? -ddy : ddy;
            const int l2 = 2 * (adx > ady ? adx : ady) + (adx < ady ? adx : ady);
            if (l2 < len) len = l2;
        }
        if (len < best || (len == best && s)) {
            best = len;
            seen = s;
        }
    }
    if (sq) *sq = best / 2;
    return seen;
}

bool adjacent(const Battle& b, int a, int c)
{
    int ax[4], ay[4], cx[4], cy[4];
    const int na = squares(b.f[a].size ? b.f[a].size : 1, ax, ay);
    const int nc = squares(b.f[c].size ? b.f[c].size : 1, cx, cy);
    for (int i = 0; i < na; ++i)
        for (int j = 0; j < nc; ++j) {
            const int ddx = b.f[a].x + ax[i] - (b.f[c].x + cx[j]), ddy = b.f[a].y + ay[i] - (b.f[c].y + cy[j]);
            if (ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1) return true;
        }
    return false;
}

int step_cost(const Battle& b, const Tables& t, int i, int dir, bool* edge, int* blocker)
{
    if (edge) *edge = false;
    if (blocker) *blocker = -1;
    if (dir < 0 || dir > 7) return 0xFF;
    const Fighter& f = b.f[i];
    int sx[4], sy[4];
    const int n = squares(f.size ? f.size : 1, sx, sy);
    int cost = 0;
    for (int k = 0; k < n; ++k) {
        const int x = f.x + sx[k] + kDx[dir], y = f.y + sy[k] + kDy[dir];
        if (!on_field(x, y) || b.ground[y][x] == 0) {
            if (edge) *edge = true;
            return 0xFF;
        }
        const int w = b.who[y][x];
        if (w && w != i + 1) {
            if (blocker) *blocker = w - 1;
            return 0xFF;
        }
        const int c = tile(b, t, x, y)[0];
        if (c == 0xFF) return 0xFF;
        if (c > cost) cost = c;
    }
    return cost * (dir % 2 ? 3 : 2);
}

void step(Battle& b, int i, int dir)
{
    CYD_TEST_ACT(b, i, Step, dir, 0);
    Fighter& f = b.f[i];
    f.x += kDx[dir];
    f.y += kDy[dir];
    f.facing = dir;
    f.received = f.turns = 0;
    occupancy(b);
}

namespace {
const Facts* g_fx = nullptr;         // the fight's effects, for saving throws (set as rounds start)
const Battle* g_b = nullptr;         // the fight (saving throws: protection from evil next to them)
create::Dice* g_dice = nullptr;      // (a troll's fall: its rounds before it gets up)
int g_kind = 0;                      // the damage's kind now (saving throws: resist fire / cold)
int g_actor = -1;                    // whose turn it is (saving throws: protection from evil / good)
int g_spell_cls = -1;                // the spell being cast's class code as stored (-1: none)

bool hasx(const Fighter& f, uint8_t type) { return type && f.has(type); }

// The rolls shown (CYD_COMBAT_ROLLS): one written down when g_rolls is set
int g_dmg_dice = -1;                 // the next harm's amount: its dice part (-1: all of it)
void log_roll(int who, RollKind k, int blow, int nat, int mod, int need)
{
    if (!g_rolls || g_rolls->n >= kRollLog || who < 0) return;
    g_rolls->taken &= ~(1u << g_rolls->n);
    Roll& r = g_rolls->r[g_rolls->n++];
    r.who = static_cast<uint8_t>(who);
    r.kind = k;
    r.blow = static_cast<uint8_t>(blow);
    r.need = static_cast<int8_t>(need < -128 ? -128 : need > 127 ? 127 : need);
    r.nat = static_cast<int16_t>(nat);
    r.mod = static_cast<int16_t>(mod);
}
// A fighter's number in the fight (saving throws get the record); -1: not in it
int fighter_no(const Fighter& f)
{
    if (!g_rolls || !g_b || !g_b->f || &f < g_b->f || &f >= g_b->f + g_b->n) return -1;
    return static_cast<int>(&f - g_b->f);
}
} // namespace

bool (*g_need_room)(unsigned kb) = nullptr;
uint32_t g_lost_writes = 0;
RollLog* g_rolls = nullptr;

void set_actor(const Battle& b, int i)
{
    g_b = &b;
    g_fx = b.fx;
    g_actor = i;
}

bool hidden(const Battle& b, int viewer, int target)
{
    if (!b.fx || target < 0 || target >= b.n) return false;
    const Fighter& t = b.f[target];
    if (hasx(t, b.fx->blink) && t.delay == 0) return true;
    const bool sees = viewer >= 0 && viewer < b.n && hasx(b.f[viewer], b.fx->mon.detect);
    // Invisibility to Animals: an animal (monster type 19) doesn't see it
    if (b.fx->animals_blind && viewer >= 0 && viewer < b.n && b.f[viewer].rec[0x11A] == 19 &&
        t.has(b.fx->animals_blind) && !sees)
        return true;
    if (b.fx->mon.shuns && viewer >= 0 && viewer < b.n && hasx(b.f[viewer], b.fx->mon.shuns))
        for (int k = 0; t.items && k < t.n_items; ++k) {
            const uint8_t* it = t.items[k];
            if (!it[0x34]) continue;
            for (int w = 0x2F; w <= 0x31; ++w)
                if (it[w] == 0x76 || (it[w] == 0x98 && it[0x31] == 0xFC)) return true;
        }
    if (!hasx(t, b.fx->invisible)) return false;
    return !sees;
}

Fighter* add_fighter(Battle& b)
{
    if (!b.f || b.n >= b.cap) return nullptr;
    Fighter& f = b.f[b.n++];
    f = Fighter{};
    return &f;
}

bool helpless(const Battle& b, const Fighter& f)
{
    if (!b.fx) return false;
    for (uint8_t h : b.fx->held)
        if (h && f.has(h)) return true;
    return false;
}

bool stunned(const Battle& b, const Fighter& f) { return b.fx && b.fx->sp.stun && f.has(b.fx->sp.stun); }

namespace {

int find_aff(const Fighter& f, uint8_t type)
{
    for (int i = 0; f.n_aff && i < *f.n_aff; ++i)
        if (f.aff[i][0] == type) return i;
    return -1;
}

void drop_aff(Fighter& f, int i)
{
    for (int k = i; k + 1 < *f.n_aff; ++k) memcpy(f.aff[k], f.aff[k + 1], party::kAffectSize);
    --*f.n_aff;
    memset(f.aff[*f.n_aff], 0, party::kAffectSize);
}

// An image of Mirror Image taken (effect k): Curse's whole data byte counts
// down, gone at 0; Secret's images (data >> 4) one fewer, gone at none
// (its handler GAME.OVR 0x117CE)
// The clouds' ground values (the game's, else Curse's)
static uint8_t cloud_g(const Battle& b) { return b.fx && b.fx->cloud_ground ? b.fx->cloud_ground : kCloudGround; }
static uint8_t poison_g(const Battle& b) { return b.fx && b.fx->poison_ground ? b.fx->poison_ground : kPoisonGround; }
// A square a cloud covers - the game's own grounds: Stinking Cloud's,
// Cloudkill's, Darkness's knives, Champions' acid (the cloud keeps what
// is under it, so nothing is put there)
static bool cloud_ground(const Battle& b, uint8_t g)
{
    return g == cloud_g(b) || g == poison_g(b) || (b.fx && b.fx->dk.knives && g == b.fx->dk.knives) ||
           (b.fx && b.fx->acid_ground && g == b.fx->acid_ground);
}

// An item's name words (0x2F-0x31) include w (0: never)
static bool has_word(const uint8_t* it, uint8_t w)
{
    return w && (it[0x2F] == w || it[0x30] == w || it[0x31] == w);
}

static void lose_image(Battle& b, Fighter& f, int k)
{
    // The count in the high bits (Secret's, Darkness's, Treasures', Gateway's, the Dark Queen's - DQK.EXE 0x4E498);
    // Curse's, Champions' and Death Knights' handlers take one off the whole byte (Curse GAME.OVR 0x1067F,
    // Champions 0x11674, Death Knights 0x1C551) - the caster's level beside the count, not an image - unless the
    // Mirror Image's Count fix (found 2026-12-15); PoolRad's byte is the count alone
    const bool counted = b.fx && !b.fx->mirror_plain &&
                         (b.fx->secret || b.fx->gw.mirror || b.fx->mirror_shift != 4 || rules::fix(rules::kFixMirrorCount));
    if (counted) {
        const int sh = b.fx->mirror_shift;
        const int images = (f.aff[k][3] >> sh) - 1;
        if (images <= 0) drop_aff(f, k);
        else f.aff[k][3] = static_cast<uint8_t>(images << sh | (f.aff[k][3] & ((1 << sh) - 1)));
        return;
    }
    if (--f.aff[k][3] == 0) drop_aff(f, k);
}

void give_aff(Fighter& f, int type, int minutes, int data, bool call)
{
    if (!f.n_aff) return;
    const int i = find_aff(f, static_cast<uint8_t>(type));
    if (i >= 0 && (f.aff[i][1] | f.aff[i][2] << 8) > 0) drop_aff(f, i);
    if (*f.n_aff >= f.max_aff) return;
    if (Monster* m = f.rec.monster()) {     // (a monster's effects grow as they come)
        if (!m->room_for_aff(*f.n_aff + 1)) return;
        f.aff = m->aff;
    }
    uint8_t* a = f.aff[(*f.n_aff)++];
    memset(a, 0, party::kAffectSize);
    a[0] = static_cast<uint8_t>(type);
    a[1] = static_cast<uint8_t>(minutes);
    a[2] = static_cast<uint8_t>(minutes >> 8);
    a[3] = static_cast<uint8_t>(data);
    a[4] = call ? 1 : 0;
}

} // namespace

namespace {

// A hold let go: the holder's effect goes, and its victim (the effect's
// data) may move again (and breathe: engulfed)
void let_go(Battle& b, Fighter& holder, uint8_t type)
{
    const int k = type ? find_aff(holder, type) : -1;
    if (k < 0) return;
    const int v = holder.aff[k][3];
    drop_aff(holder, k);
    if (!b.fx || v >= b.n) return;
    Fighter& vf = b.f[v];
    int j = find_aff(vf, b.fx->mon.held_fast);
    if (b.fx->mon.held_fast && j >= 0) drop_aff(vf, j);
    j = find_aff(vf, b.fx->mon.suffocate);
    if (type == b.fx->mon.engulfing && b.fx->mon.suffocate && j >= 0) drop_aff(vf, j);
}

bool stand_up(Battle& b, int i, bool full);

// Out of the fight (down, stoned, gone): off the field (a party member
// leaves a body), the holds it had let go, a troll's regeneration stops -
// and fallen to anything but fire or acid, it gets up again later
void fall(Battle& b, int c)
{
    Fighter& f = b.f[c];
    f.rec[kInCombat] = 0;
    f.delay = 0;
    f.moves = 0;
    f.attacks[0] = f.attacks[1] = 0;
    f.guarding = false;
    if (f.size) {
        f.down_size = f.size;
        f.size = 0;
        const uint8_t body = f.member >= 0 ? body_ground(b, f, false) : 0;
        if (body && on_field(f.x, f.y) && !cloud_ground(b, b.ground[f.y][f.x])) {
            f.ground = b.ground[f.y][f.x];
            b.ground[f.y][f.x] = body;
        }
        occupancy(b);
    }
    if (!b.fx) return;
    const MonFx& m = b.fx->mon;
    let_go(b, f, m.engulfing);
    let_go(b, f, m.hugging);
    let_go(b, f, m.sucking);
    let_go(b, f, m.holding);
    let_go(b, f, b.fx->gw.sucking);
    let_go(b, f, b.fx->gw.constrict);
    // (Treasures' yetis, event 0xD - GAME.OVR 0x251C0: the one held let go,
    // "is released" when it is still active; the play side says it)
    for (int y = 0; y < 4; ++y) {
        const uint8_t id = y < 3 ? m.yeti[y] : m.crush;
        const int k = id && m.yeti_held ? find_aff(f, id) : -1;
        if (k < 0 || f.aff[k][3] == 0xFF) continue;
        const int v = f.aff[k][3];
        f.aff[k][3] = 0xFF;
        if (v < b.n && lose_aff(b.f[v], m.yeti_held) && b.f[v].up()) {
            b.released = static_cast<int8_t>(v);
            b.released_by = static_cast<int8_t>(c);
        }
    }
    const uint8_t regen[2] = {m.regen_wait, m.regen};
    for (uint8_t t : regen) {
        const int k = t ? find_aff(f, t) : -1;
        if (k >= 0) drop_aff(f, k);
    }
    // Gateway's boar (0x63 first in its death list - coab's sub_3BEE8):
    // dying under 6 below, or unconscious, it gets up at once with 6 - that
    // many hit points (6), its square free ("stands up and grins"), and falls
    // dead d4 + 1 rounds on (0x5F); the 0x63 goes
    const Facts::GateFx& gw = b.fx->gw;
    const int fo = gw.fights_on && gw.falls_dead ? find_aff(f, gw.fights_on) : -1;
    if (fo >= 0) {
        int amount = 0;
        if (f.status() == party::Dying && f.bleeding < 6) amount = 6 - f.bleeding;
        if (f.status() == party::Unconscious) amount = 6;
        if (amount > 0 && stand_up(b, c, false)) {
            f.rec[kHp] = static_cast<uint8_t>(amount);
            give_aff(f, gw.falls_dead, (g_dice ? g_dice->roll(4, 1) : 1) + 1, 0xFF, true);
            const int k = find_aff(f, gw.fights_on);
            if (k >= 0) drop_aff(f, k);
            b.risen = c;
            return;
        }
    }
    // The Dark Queen's Aurak at its death (0x5070D / 0x50CF0): up again in
    // its square with 20 hit points (0x48F:0x26C1 - not when it doesn't fit)
    const Facts::QueenFx& q = b.fx->q;
    const int st = f.status();
    if (q.mad && (st == party::Dead || st == party::Dying || st == party::Unconscious) &&
        (f.has(q.mad) || f.has(q.reborn)) && stand_up(b, c, false)) {
        f.rec[kHp] = 20;
        auto drop = [&](uint8_t t) {
            const int k = t ? find_aff(f, t) : -1;
            if (k >= 0) drop_aff(f, k);
        };
        if (f.has(q.mad)) {
            give_aff(f, q.reborn, 0, 0xFF, false);
            give_aff(f, q.immolate, 0, 0xFF, false);
            give_aff(f, q.plus2, 0, 0xFF, false);
            give_aff(f, q.mad_time, 6, 0xFF, true);
            drop(q.mad);
            f.rise_how = 1;
        } else {
            give_aff(f, q.no_harm, 0, 0xFF, false);
            give_aff(f, q.blows_up, 3, 0xFF, false);
            give_aff(f, q.zaps, 0, 0xFF, false);
            for (uint8_t t : {q.reborn, q.tag, q.immolate, q.plus2}) drop(t);
            // (its mad_time taken away with its call flag: the energy form's
            // ending runs - the blast in 3, called this time, the turns over)
            const int mt = find_aff(f, q.mad_time);
            if (mt >= 0) {
                drop_aff(f, mt);
                give_aff(f, q.blows_up, 3, 0xFF, true);
                give_aff(f, q.turn_over, 0, 0xFF, false);
            }
            f.rise_how = 2;
        }
        return;
    }
    if (hasx(f, m.troll_death) && m.troll_up && !(g_kind & 0x11) && f.status() != party::Stoned &&
        f.status() != party::Gone)
        give_aff(f, m.troll_up, g_dice ? g_dice->roll(6, 3) : 10, 0xFF, true);
}

} // namespace

void uncharm(const Rec& rec, const uint8_t* a) { rec[0x197] = static_cast<uint8_t>((a[3] & 0x40) >> 6); }

namespace {

// An effect taken away (run out, dispelled): what its going undoes - a
// charm's side, fear's flight, going berserk
void end_effect(Battle& b, Fighter& f, int k)
{
    const uint8_t type = f.aff[k][0], data = f.aff[k][3];
    if (b.fx) {
        const Facts& fx = *b.fx;
        if (fx.charm && type == fx.charm) {
            uncharm(f.rec, f.aff[k]);           // back to their own side
            f.target = -1;
        }
        if (fx.fear && type == fx.fear) {
            f.fleeing = false;                  // the fear is over
            // (Quick kept while the other effect that made it Quick lasts - a
            // berserk turn; the fight fuzzer: a feared one, Quick by its
            // berserk, was left fleeing on the player's menu when that ended)
            if ((data & 1) && !hasx(f, fx.sp.berserk)) f.quick = false;
        }
        if (fx.sp.berserk && type == fx.sp.berserk) {
            f.rec[0x197] = static_cast<uint8_t>(data & 1);     // its own side again
            if ((data & 0x10) && !hasx(f, fx.fear)) f.quick = false;     // (still feared: Quick stays)
            f.target = -1;
        }
        // A hold taken away (dispelled): its victim (the data) goes free
        if ((fx.mon.engulfing && type == fx.mon.engulfing) || (fx.mon.hugging && type == fx.mon.hugging) ||
            (fx.mon.sucking && type == fx.mon.sucking) || (fx.mon.holding && type == fx.mon.holding) ||
            (fx.gw.sucking && type == fx.gw.sucking) || (fx.gw.constrict && type == fx.gw.constrict)) {
            if (data < b.n) {
                Fighter& vf = b.f[data];
                int j = fx.mon.held_fast ? find_aff(vf, fx.mon.held_fast) : -1;
                if (j >= 0) drop_aff(vf, j);
                j = fx.mon.suffocate && type == fx.mon.engulfing ? find_aff(vf, fx.mon.suffocate) : -1;
                if (j >= 0) drop_aff(vf, j);
            }
        }
        // Animate Dead taken away: they collapse, dead, on their own side
        if (fx.sp.animated && type == fx.sp.animated && f.status() == party::Animated) {
            drop_aff(f, k);
            f.rec[kHealth] = party::Dead;
            f.rec[kHp] = 0;
            f.rec[kTeam] = static_cast<uint8_t>(data >> 4);
            f.rec[0xE9] = 0;
            f.rec[0x11A] = 0;
            f.rec[kMove] = 12;
            f.rec[kControl] = f.was_control;
            f.target = -1;
            fall(b, static_cast<int>(&f - b.f));
            return;
        }
    }
    drop_aff(f, k);
}

// Back on its feet on its own square (a troll, the slow-poisoned, the
// animated): all its hit points when `full`; false when the square isn't free
bool stand_up(Battle& b, int i, bool full)
{
    Fighter& f = b.f[i];
    if (f.status() == party::Stoned || f.status() == party::Gone || f.gone) return false;
    int sx[4], sy[4];
    const int sq = squares(f.down_size ? f.down_size : 1, sx, sy);
    for (int q = 0; q < sq; ++q) {
        const int x = f.x + sx[q], y = f.y + sy[q];
        if (!on_field(x, y) || b.ground[y][x] == 0 || (b.who[y][x] && b.who[y][x] != i + 1)) return false;
    }
    f.size = f.down_size ? f.down_size : 1;
    if (full) f.rec[kHp] = f.rec[kHpMax];
    f.rec[kHealth] = party::Okay;
    f.rec[kInCombat] = 1;
    f.bleeding = 0;
    // A party member's body goes from the ground
    if (f.member >= 0 && on_field(f.x, f.y) && is_body(b, b.ground[f.y][f.x]) && f.ground) b.ground[f.y][f.x] = static_cast<uint8_t>(f.ground);
    occupancy(b);
    return true;
}

} // namespace

TurnFx turn_effects(Battle& b, int i)
{
    Fighter& f = b.f[i];
    if (!b.fx || !f.up()) return TurnFx::None;
    set_actor(b, i);
    g_kind = 0;
    const Facts& fx = *b.fx;
    // Engulfed: a turn's breath less; none left - suffocated
    const int sf = fx.mon.suffocate ? find_aff(f, fx.mon.suffocate) : -1;
    if (sf >= 0) {
        if (f.aff[sf][3] == 0) {
            f.rec[kHp] = 0;
            f.rec[kHealth] = party::Dead;
            fall(b, i);
            return TurnFx::Suffocates;
        }
        --f.aff[sf][3];
    }
    if (fx.fumbling && f.has(fx.fumbling)) {
        f.moves = f.attacks[0] = f.attacks[1] = 0;
        return TurnFx::Fumbling;
    }
    // Gateway: held fast - no moving, no spells this turn (its turn-start
    // list 15 1E 0B 0D 4D 3A; handler GAME.OVR 0x130DA)
    if (fx.gw.ways && fx.mon.held_fast && hasx(f, fx.mon.held_fast)) {
        f.moves = 0;
        f.can_cast = false;
    }
    // Berserk (the Berserker sword; the turn-start list, after silence,
    // clouds, charm, suffocation): the listing's spl_berzerk (ovr013:17B3)
    // makes it computer-run, control 0xB3 (an NPC's 0xB2), takes as its
    // target the SECOND entry of sub_738D8's list of every combatant on the
    // field sorted by range (byte_1D1C4 = DS 6EB4, entries from 6EB1 three
    // bytes each - the first, at range 0, is the wearer itself: the nearest
    // other creature, friend or foe), no spells, and puts it on the side
    // against that target ("goes berzerk")
    if (fx.berserk && f.has(fx.berserk) && f.size) {
        f.quick = true;
        f.rec[0x198] = 1;
        f.rec[kControl] = f.rec[kControl] <= 0x7F || f.rec[kControl] == 0xB3 ? 0xB3 : 0xB2;
        int near = -1, best = 9999;
        for (int c = 0; c < b.n; ++c) {
            const Fighter& o = b.f[c];
            if (c == i || !o.size || o.gone) continue;
            int sq = 9999;
            if (b.tables) {
                if (!range(b, *b.tables, i, c, false, &sq)) continue;
            } else {
                const int ddx = o.x > f.x ? o.x - f.x : f.x - o.x, ddy = o.y > f.y ? o.y - f.y : f.y - o.y;
                sq = ddx > ddy ? ddx : ddy;
            }
            if (sq < best) {
                best = sq;
                near = c;
            }
        }
        if (near >= 0) {
            f.target = near;
            f.can_cast = false;
            f.rec[kTeam] = static_cast<uint8_t>(b.f[near].team() ^ 1);
            return TurnFx::Berzerk;
        }
    }
    // (the original's order: the restrained - snakes -, silence, then confusion)
    const int s = fx.sticks ? find_aff(f, fx.sticks) : -1;
    if (s >= 0) {
        // More snakes than its attacks this round: they go down by its
        // attacks; else they're gone - either way it fights them this turn
        // (coab's facts, listing ovr013:00DC: "is fighting with snakes", the
        // actions cleared)
        const int att = f.attacks[0] + f.attacks[1];
        if (f.aff[s][3] > att) f.aff[s][3] = static_cast<uint8_t>(f.aff[s][3] - att);
        else drop_aff(f, s);
        f.moves = f.attacks[0] = f.attacks[1] = 0;
        return TurnFx::Snakes;
    }
    bool silenced = false;
    if (fx.silence && f.can_use) {
        bool hushed = f.has(fx.silence);
        for (int c = 0; !hushed && c < b.n; ++c) {
            const Fighter& o = b.f[c];
            if (c == i || !o.size || !o.has(fx.silence)) continue;
            const int ddx = o.x - f.x, ddy = o.y - f.y;
            hushed = ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1;
        }
        if (hushed) {
            f.can_use = false;
            f.can_cast = false;
            silenced = true;
        }
    }
    // Confused (no spell on the way): d100 - it runs, its turn is lost, it
    // goes berserk, or it's only enraged; then a save at -2 ends it
    const int cf = fx.sp.confuse && g_dice && !f.spell ? find_aff(f, fx.sp.confuse) : -1;
    if (cf >= 0) {
        create::Dice& d = *g_dice;
        const int r = d.roll(100, 1);
        const bool made_quick = f.member >= 0 && f.rec[kControl] < 0x80 && !f.quick;
        TurnFx out;
        if (r <= 10) {
            drop_aff(f, cf);
            if (fx.fear) give_aff(f, fx.fear, 10, made_quick ? 1 : 0, true);
            f.fleeing = true;
            f.panic = false;
            f.driven = true;                // (combat +0x10: Curse GAME.OVR 0x10901)
            f.quick = true;
            f.target = -1;
            return TurnFx::RunsAway;
        }
        if (r <= 60) {
            f.moves = f.attacks[0] = f.attacks[1] = 0;
            out = TurnFx::Confused;
        } else if (r <= 80) {
            // At the nearest creature, friend or foe: on the other side from it for a round
            int near = -1, best = 9999;
            for (int c = 0; c < b.n; ++c) {
                const Fighter& o = b.f[c];
                if (c == i || !o.up() || !o.size) continue;
                const int ddx = o.x > f.x ? o.x - f.x : f.x - o.x, ddy = o.y > f.y ? o.y - f.y : f.y - o.y;
                const int dist = ddx > ddy ? ddx : ddy;
                if (dist < best) {
                    best = dist;
                    near = c;
                }
            }
            if (fx.sp.berserk)
                give_aff(f, fx.sp.berserk, 1, (f.team() ? 1 : 0) | (made_quick ? 0x10 : 0), true);
            f.quick = true;
            if (near >= 0) {
                f.rec[0x197] = static_cast<uint8_t>(b.f[near].team() ? 0 : 1);
                f.target = near;
            }
            out = TurnFx::Berserk;
        } else {
            out = TurnFx::Enraged;
        }
        if (saving_throw(f, 4, -2, d)) {
            const int k = find_aff(f, fx.sp.confuse);
            if (k >= 0) drop_aff(f, k);
        }
        return out;
    }
    if (silenced) return TurnFx::Silenced;
    return TurnFx::None;
}

int tick(Battle& b, Event* out, int cap)
{
    int n = 0;
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        bool regen = false, rise = false, sting = false, slow_over = false, con_up = false, dies = false;
        bool calm = false, blast = false;
        int weak_due = 0, sick_due = 0, ill_over = -1;
        for (int k = 0; f.n_aff && k < *f.n_aff;) {
            const int m = f.aff[k][1] | f.aff[k][2] << 8;
            const uint8_t ty = f.aff[k][0];
            if (m == 0) {
                ++k;
            } else if (m <= 1 && b.fx && ((b.fx->sp.weak && ty == b.fx->sp.weak) || (b.fx->sp.sick && ty == b.fx->sp.sick))) {
                // The disease's course renews itself (60 / 10 minutes)
                const bool weak = ty == b.fx->sp.weak;
                f.aff[k][1] = static_cast<uint8_t>(weak ? 60 : 10);
                f.aff[k][2] = 0;
                ++(weak ? weak_due : sick_due);
                ++k;
            } else if (m <= 1) {
                if (b.fx && b.fx->sp.ill && ty == b.fx->sp.ill) ill_over = f.aff[k][3];
                if (b.fx && b.fx->mon.regen_wait && f.aff[k][0] == b.fx->mon.regen_wait) regen = true;
                if (b.fx && b.fx->mon.troll_up && f.aff[k][0] == b.fx->mon.troll_up) rise = true;
                if (b.fx && b.fx->sp.poison_damage && f.aff[k][0] == b.fx->sp.poison_damage) sting = true;
                if (b.fx && b.fx->sp.slow_poison && f.aff[k][0] == b.fx->sp.slow_poison) slow_over = true;
                if (b.fx && b.fx->sp.con_regen && f.aff[k][0] == b.fx->sp.con_regen) con_up = true;
                if (b.fx && b.fx->gw.falls_dead && f.aff[k][0] == b.fx->gw.falls_dead) dies = true;
                // (the Aurak's: run out with the call flag - its handler runs)
                if (b.fx && b.fx->q.mad_time && ty == b.fx->q.mad_time && f.aff[k][4]) calm = true;
                if (b.fx && b.fx->q.blows_up && ty == b.fx->q.blows_up && f.aff[k][4]) blast = true;
                end_effect(b, f, k);
            } else {
                f.aff[k][1] = static_cast<uint8_t>(m - 1);
                f.aff[k][2] = static_cast<uint8_t>((m - 1) >> 8);
                ++k;
            }
        }
        if (!b.fx) continue;
        const MonFx& mf = b.fx->mon;
        // Cause Disease run out: weakness and sickness begin (coab's facts,
        // listing ovr013:1038 / 10C2) - each a step now, then every 60 / 10
        if (ill_over >= 0 && b.fx->sp.weak && b.fx->sp.sick) {
            give_aff(f, b.fx->sp.weak, 60, ill_over, true);
            give_aff(f, b.fx->sp.sick, 10, ill_over, true);
            ++weak_due;
            ++sick_due;
        }
        auto ev_of = [&](Ev e, int amount) {
            if (!out || n >= cap) return;
            out[n] = Event{};
            out[n].who = static_cast<uint8_t>(i);
            out[n].ev = e;
            out[n++].amount = static_cast<int16_t>(amount);
        };
        auto helpless_now = [&]() {
            const uint8_t h = b.fx->held[3];
            if (h && !f.has(h)) give_aff(f, h, 0, 0xFF, false);
        };
        for (; weak_due > 0; --weak_due) {
            // Weakness: the Strength in use - 1, "is weakened"; at 3 helpless
            if (f.rec[0x11] > 3) {
                --f.rec[0x11];
                ev_of(Ev::Weakened, 0);
            } else {
                helpless_now();
            }
        }
        for (; sick_due > 0; --sick_due) {
            // Sickness: a point of damage while over 1 HP ("takes 1 point of damage"), else helpless
            if (f.hp() > 1) {
                damage(b, i, 1);
                ev_of(Ev::Damage, 1);
                // (no damage kind: the original's message still says "from Magic" - its test is
                // flags & 8 == flags, true for 0)
                if (out && n > 0 && out[n - 1].ev == Ev::Damage) out[n - 1].kind = 8;
            } else {
                helpless_now();
            }
        }
        // The elves' stealth (95 in 100) and the Ring of Invisibility:
        // invisible again for the next round (the original's round-end
        // list: 0x48 before 0x38)
        if (b.fx->invisible && b.fx->items.elvenkind && hasx(f, b.fx->items.elvenkind) && !f.has(b.fx->invisible) &&
            g_dice && g_dice->roll(100, 1) <= 95)
            give_aff(f, b.fx->invisible, 1, 12, false);
        if (b.fx->items.ring_invisible && b.fx->invisible && hasx(f, b.fx->items.ring_invisible) &&
            !f.has(b.fx->invisible))
            give_aff(f, b.fx->invisible, 1, 12, false);
        // Slowed poison: a hit point every 10 minutes (down to 1); run out
        // while still poisoned - "dies from poison"
        if (sting && !slow_over && hasx(f, b.fx->sp.slow_poison)) {
            // (Secret / Darkness / Treasures renew another effect - SPEC 12)
            const uint8_t re = b.fx->poison_renew && !rules::fix(rules::kFixPoison) ? b.fx->poison_renew : b.fx->sp.poison_damage;
            give_aff(f, re, 10, 0xFF, true);
            if (f.hp() > 1) f.rec[kHp] = static_cast<uint8_t>(f.hp() - 1);
        }
        if (slow_over && hasx(f, mf.poisoned)) {
            const int pd = find_aff(f, b.fx->sp.poison_damage);
            if (pd >= 0) drop_aff(f, pd);
            if (f.up()) {
                f.rec[kHp] = 0;
                f.rec[kHealth] = party::Dead;
                fall(b, i);
                if (n < cap) {
                    out[n] = Event{};
                    out[n].who = static_cast<uint8_t>(i);
                    out[n++].ev = Ev::DiesPoison;
                }
            }
        }
        // Constitution 20+: its 60 run out - a hit point back, and 60 more
        // (for the living, unconscious or dying who aren't at their most)
        if (con_up) {
            give_aff(f, b.fx->sp.con_regen, 60, 0xFF, true);
            const int st = f.status();
            if (f.hp() < f.hp_max() && (st == party::Okay || st == party::Animated || st == party::Unconscious ||
                                         st == party::Dying)) {
                f.rec[kHp] = static_cast<uint8_t>(f.hp() + 1);
                if (n < cap) {
                    out[n] = Event{};
                    out[n].who = static_cast<uint8_t>(i);
                    out[n++].ev = Ev::Regen;
                }
            }
        }
        // The Dark Queen's Aurak: its madness over (0x50F52) - the energy
        // form (no harm, the blast in 3 rounds, its turns over)
        if (calm) {
            const Facts::QueenFx& q = b.fx->q;
            give_aff(f, q.no_harm, 0, 0xFF, false);
            give_aff(f, q.blows_up, 3, 0xFF, true);
            give_aff(f, q.turn_over, 0, 0xFF, false);
            for (uint8_t t : {q.tag, q.reborn, q.immolate, q.plus2}) {
                const int k = t ? find_aff(f, t) : -1;
                if (k >= 0) drop_aff(f, k);
            }
        }
        // ... and that form's time over (0x5100F): gone - "explodes!" (the
        // blast paged with it)
        if (blast && f.up()) {
            f.rec[kHp] = 0;
            f.rec[kHealth] = party::Gone;
            fall(b, i);
            if (n < cap) {
                out[n] = Event{};
                out[n].who = static_cast<uint8_t>(i);
                out[n++].ev = Ev::AurakExplodes;
            }
        }
        // Gateway's boar (0x5F, GAME.OVR - coab's sub_3BE06): its rounds over,
        // still in the fight - "Falls dead"
        if (dies && f.up()) {
            f.rec[kHp] = 0;
            f.rec[kHealth] = party::Dead;
            fall(b, i);
            if (n < cap) {
                out[n] = Event{};
                out[n].who = static_cast<uint8_t>(i);
                out[n++].ev = Ev::FallsDead;
            }
        }
        // A troll: its wait over, it regenerates; fallen, it gets up again
        // with all its hit points when its square is free (else a round later)
        if (regen && mf.regen) give_aff(f, mf.regen, 0, 0xFF, false);
        if (rise) {
            // (a troll: all its hit points; the slow-poisoned: those they have)
            const bool full = !hasx(f, b.fx->sp.slow_poison);
            if (!f.up() && stand_up(b, i, full)) {
                if (n < cap) {
                    out[n].who = static_cast<uint8_t>(i);
                    out[n++].ev = f.team() ? Ev::StandsUp : Ev::GetsUp;
                }
            } else if (!f.up() && f.status() != party::Stoned && f.status() != party::Gone) {
                give_aff(f, mf.troll_up, 1, 0xFF, true);
            }
        }
    }
    // The round's end: regeneration, 3 hit points a round
    for (int i = 0; b.fx && b.fx->mon.regen && i < b.n; ++i) {
        Fighter& f = b.f[i];
        if (!f.up() || !f.has(b.fx->mon.regen)) continue;
        const int hp = f.hp() + 3;
        f.rec[kHp] = static_cast<uint8_t>(hp > f.hp_max() ? f.hp_max() : hp);
    }
    // Gateway's Vaalgamon (0xA1, GAME.OVR 0x15365 - the round's end list's
    // last): hurt, a hit point back - "regenerates"
    for (int i = 0; b.fx && b.fx->gw.regen1 && i < b.n; ++i) {
        Fighter& f = b.f[i];
        if (!f.up() || !f.has(b.fx->gw.regen1) || f.hp() >= f.hp_max()) continue;
        f.rec[kHp] = static_cast<uint8_t>(f.hp() + 1);
        if (out && n < cap) {
            out[n] = Event{};
            out[n].who = static_cast<uint8_t>(i);
            out[n++].ev = Ev::Regenerates;
        }
    }
    return n;
}

bool queen_regen(Battle& b, int i)
{
    if (!b.fx || !b.fx->q.regen1 || i < 0 || i >= b.n) return false;
    Fighter& f = b.f[i];
    if (!f.has(b.fx->q.regen1)) return false;
    int side = 0;
    for (int j = 0; j < b.n; ++j) side += b.f[j].team() && b.f[j].up() && b.f[j].size;
    const int st = f.status();
    if (side == 0 || f.hp() >= f.hp_max() ||
        !(st == party::Okay || st == party::Animated || st == party::Unconscious || st == party::Dying))
        return false;
    f.rec[kHp] = static_cast<uint8_t>(f.hp() + 1);
    return true;
}

int queen_fear(Battle& b, create::Dice& d, Event* out, int cap)
{
    if (!b.fx || !b.fx->q.fear_aura || !b.fx->mon.paralyzed) return 0;
    const Facts& fx = *b.fx;
    int n = 0;
    for (int h = 0; h < b.n; ++h) {
        Fighter& hd = b.f[h];
        const int k = find_aff(hd, fx.q.fear_aura);
        if (k < 0) continue;
        drop_aff(hd, k);
        const bool hs = hd.team();
        for (int i = 0; i < b.n; ++i) {
            Fighter& f = b.f[i];
            if (!f.up() || !f.size || f.team() == hs) continue;
            int side = 0;
            for (int j = 0; j < b.n; ++j) side += b.f[j].up() && b.f[j].size && b.f[j].team() == f.team();
            int bonus = (side >= 6 ? 1 : 0) + (f.rec[0x74] == 7 ? 2 : 0);   // (Krynn's race 6: human)
            if (hasx(f, fx.mon.no_paralyze)) continue;                     // (event 9: the zombie's / mummy's 0x9E)
            Ev e = Ev::Unaffected;
            if (!saving_throw(f, 0, bonus, d)) {
                give_aff(f, fx.mon.paralyzed, d.roll(4, 1), 12, false);
                e = Ev::FearParalyzed;
            }
            if (out && n < cap) {
                out[n] = Event{};
                out[n].who = static_cast<uint8_t>(i);
                out[n++].ev = e;
            }
        }
    }
    return n;
}

void battle_start(Battle& b, create::Dice* d)
{
    g_b = &b;
    g_fx = b.fx;
    if (d) g_dice = d;
    if (!b.fx) return;
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        // Displacement: the first attack on them misses again this fight
        const int k = b.fx->items.displace ? find_aff(f, b.fx->items.displace) : -1;
        if (k >= 0) f.aff[k][3] &= 0x0F;
        if (!b.fx->invisible) continue;
        if (f.size && f.up() && hasx(f, b.fx->mon.start_invisible)) give_aff(f, b.fx->invisible, 255, 0xFF, false);
        // The elves' stealth (95 in 100) and the Ring of Invisibility:
        // invisible (for the round; again at each round's end - tick)
        if (b.fx->items.elvenkind && hasx(f, b.fx->items.elvenkind) && !f.has(b.fx->invisible) && g_dice &&
            g_dice->roll(100, 1) <= 95)
            give_aff(f, b.fx->invisible, 1, 12, false);
        if (b.fx->items.ring_invisible && hasx(f, b.fx->items.ring_invisible) && !f.has(b.fx->invisible))
            give_aff(f, b.fx->invisible, 1, 12, false);
    }
}

int dex_reaction(int dex)
{
    if (dex <= 2) return -4;
    if (dex <= 5) return dex - 6;
    if (dex <= 15) return 0;
    if (dex <= 18) return dex - 15;
    if (dex <= 20) return 3;
    if (dex <= 23) return 4;
    return 5;
}

int attacks_this_round(int half, int round) { return (half + (round % 2 ? 1 : 0)) / 2; }

int shot_item(const Battle& b, const Fighter& f, bool* can)
{
    *can = false;
    if (!b.names) return -1;
    const int w = weapon(f, *b.names);
    if (w < 0) return -1;
    const items::TypeInfo& ti = b.names->type(f.items[w][0x2E]);
    if (ti.range <= 1) return -1;
    // (the original's: a thrown weapon itself; a launcher (8) its arrows (1)
    // or quarrels (0x80), even when none are readied; a sling (just 2 | 8) nothing)
    int item = (ti.flags & 0x10) ? w : -1;
    if (ti.flags & 0x08) {
        int arrows = -1, quarrels = -1;
        for (int k = 0; k < f.n_items; ++k) {
            if (!f.items[k][0x34]) continue;
            if (f.items[k][0x2E] == b.arrow) arrows = k;
            if (f.items[k][0x2E] == b.quarrel) quarrels = k;
        }
        if (ti.flags & 0x01) item = arrows;
        if (ti.flags & 0x80) item = quarrels;
    }
    *can = item >= 0 || ti.flags == 0x0A;
    return item;
}

// Slot 1's attacks this round (coab's facts: reclac_attacks): half attacks
// from the record (a monster with none in slot 1 has none - the spiders
// bite with slot 2 only); a missile weapon readied that can shoot (a thrown
// one, a launcher with its arrows / quarrels, a sling) the ITEMS file's
// number for it instead, at least 2; haste x 2, slow / 2; no more attacks
// than the missiles it has
int slot1_attacks(const Battle& b, const Fighter& f, bool* ranged)
{
    int half1 = f.rec[kHalf1];
    int missiles = 0;
    *ranged = false;
    if (b.names && f.items) {
        const int w = weapon(f, *b.names);
        const items::TypeInfo* ti = w >= 0 ? &b.names->type(f.items[w][0x2E]) : nullptr;
        if (ti && ti->range > 1) {
            const uint8_t* shot = (ti->flags & 0x10) ? f.items[w] : nullptr;
            if (ti->flags & 0x08)
                for (int k = 0; k < f.n_items; ++k) {
                    const int ty = f.items[k][0x2E];
                    if (f.items[k][0x34] && (((ti->flags & 0x01) && ty == b.arrow) || ((ti->flags & 0x80) && ty == b.quarrel)))
                        shot = f.items[k];
                }
            if (shot || ti->flags == 0x0A) {
                half1 = ti->attacks < 2 ? 2 : ti->attacks;
                missiles = shot ? shot[0x39] : 0;
                *ranged = true;
            }
        }
    }
    if (b.fx && f.has(b.fx->haste)) half1 *= 2;
    if (b.fx && f.has(b.fx->slow)) half1 /= 2;
    int n = attacks_this_round(half1, b.round);
    if (missiles > 0 && missiles < n) n = missiles;
    return n;
}

void recount_attacks(Battle& b, int i)
{
    Fighter& f = b.f[i];
    bool ranged = false;
    const int now = f.attacks[0];
    const int n = slot1_attacks(b, f, &ranged);
    // Never back the attacks already used: once it has attacked, only fewer
    // (or, in melee, up to twice what was left)
    if (!f.attacked || n < now || (n < now * 2 && !ranged)) f.attacks[0] = n;
}

int start_round(Battle& b, create::Dice& d, Event* out, int cap)
{
    int n_ev = 0;
    g_fx = b.fx;
    g_b = &b;
    g_dice = &d;
    g_actor = -1;
    g_kind = 0;
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        f.spell = f.spell_n = 0;                // a spell begun last round is gone (the original's)
        f.attacked = false;
        f.swept = false;
        // (Secret: a feebleminded one casts nothing - its cast GAME.OVR
        // 0x2DB00 and the computer's chooser 0xD4F0 both test effect 0x44)
        f.can_cast = !(b.fx && b.fx->secret && !b.fx->feeble_direct && hasx(f, b.fx->feeble));
        f.can_use = true;
        f.coughed = false;
        if (!f.up() || !f.size) {
            f.delay = f.moves = f.attacks[0] = f.attacks[1] = 0;
            continue;
        }
        // (Gateway: standing in a cloud as the round starts - no spells, no items)
        if (b.fx && b.fx->gw.cloud_still && f.x >= 0 && f.x < kW && f.y >= 0 && f.y < kH &&
            (b.ground[f.y][f.x] == cloud_g(b) || b.ground[f.y][f.x] == poison_g(b)))
            f.can_cast = f.can_use = false;
        // Hasted: a year older the first time ("ages"; the effect's data +
        // 0x10 marks it - listing ovr013:0BA5; 0x20 in Darkness's family -
        // Facts::haste_mark)
        const int hk = b.fx && b.fx->haste ? find_aff(f, b.fx->haste) : -1;
        const uint8_t mark = b.fx && b.fx->haste_mark ? b.fx->haste_mark : 0x10;
        if (hk >= 0 && !(f.aff[hk][3] & mark)) {
            f.aff[hk][3] = static_cast<uint8_t>(f.aff[hk][3] + mark);
            const int age = (f.rec[0x76] | f.rec[0x77] << 8) + 1;
            f.rec[0x76] = static_cast<uint8_t>(age);
            f.rec[0x77] = static_cast<uint8_t>(age >> 8);
            if (out && n_ev < cap) {
                out[n_ev] = Event{};
                out[n_ev].who = static_cast<uint8_t>(i);
                out[n_ev++].ev = Ev::Ages;
            }
        }
        int delay = d.roll(6, 1) + dex_reaction(f.rec[kDexFull]);
        if (delay < 1) delay = 1;
        if (b.surprise & (f.team() + 1)) delay -= 6;       // (the word: 1 our side, 2 the enemies - the listing's sub_3E000)
        if (delay < 0 || delay > 20) delay = 0;
        f.delay = delay;
        if (helpless(b, f) || stunned(b, f)) {
            f.delay = 0;
            f.guarding = false;     // (a sleeper's guard is over - Tom, 2026-11-01)
        }
        int mv = f.rec[kMove];
        if (mv < 1 || mv > 96) mv = 1;
        f.moves = mv * 2;
        if (b.fx && f.has(b.fx->haste)) f.moves *= 2;
        if (b.fx && f.has(b.fx->slow)) f.moves /= 2;
        if (b.fx && b.round == 0 && hasx(f, b.fx->mon.first_dash)) f.moves *= 2;   // (Treasures' 0x92: 0x24E1D)
        // (the Dark Queen under water: a third, unless effect 0x96 - DQK.EXE 0xA767)
        if (b.underwater && !f.has(0x96)) f.moves /= 3;
        bool ranged = false;
        f.attacks[0] = slot1_attacks(b, f, &ranged);
        int half2 = f.rec[kHalf2];
        // Darkness's bulette (0x63, facts L5): its handler sets 8 half-attacks
        // one round in four, else 4 - written over at once in the original (it
        // never leaps); with the rules fixes as meant (Tom, 2026-10-23; SPEC 12)
        if (b.fx && b.fx->dk.rake && rules::fix(rules::kFixBulette) && hasx(f, b.fx->dk.rake)) half2 = d.roll(4, 1) == 1 ? 8 : 4;
        if (b.fx && f.has(b.fx->haste)) half2 *= 2;
        if (b.fx && f.has(b.fx->slow)) half2 /= 2;
        f.attacks[1] = attacks_this_round(half2, b.round);
        if (b.weather < 2 && !(b.weather_free && f.has(b.weather_free)))
            f.moves = static_cast<int16_t>((f.moves & 0xFF) * (b.weather == 0 ? 3 : 2) / 5);
        if (b.fx && b.fx->entangle && f.has(b.fx->entangle)) f.moves = 0;      // entangled: no moving
        if (b.fx && hasx(f, b.fx->mon.held_fast)) f.moves = 0;                 // engulfed, hugged
        if (b.fx && hasx(f, b.fx->mon.yeti_held)) f.moves = 0;                // (Treasures' 0x9C: GAME.OVR 0x257B2)
    }
    b.surprise = 0;
    // Pool's fear auras (its effect group 8, the round's start;
    // poolrad_combat_facts.md 4): each one in the fight on the other side
    // saves or is struck with fear
    if (b.fx && (b.fx->mon.dragon_fear || b.fx->mon.mummy_fear)) {
        const MonFx& m = b.fx->mon;
        auto said = [&](int who, Ev e) {
            if (!out || n_ev >= cap) return;
            out[n_ev] = Event{};
            out[n_ev].who = static_cast<uint8_t>(who);
            out[n_ev++].ev = e;
        };
        // (its side's count: DS 0x6814 + side, which the fight's end also
        // tests for 0 - those standing, as far as read)
        int side_count[2] = {};
        for (int i = 0; i < b.n; ++i)
            if (b.f[i].up() && b.f[i].size) ++side_count[b.f[i].team() ? 1 : 0];
        for (int i = 0; i < b.n; ++i) {
            Fighter& f = b.f[i];
            const bool dragon = hasx(f, m.dragon_fear), mummy = hasx(f, m.mummy_fear);
            if (!dragon && !mummy) continue;
            // The mummy's works once a fight: every mummy's aura goes with the first
            if (mummy)
                for (int k = 0; k < b.n; ++k) {
                    const int j = find_aff(b.f[k], m.mummy_fear);
                    if (j >= 0) drop_aff(b.f[k], j);
                }
            for (int c = 0; c < b.n; ++c) {
                Fighter& v = b.f[c];
                if (!v.up() || v.team() == f.team()) continue;
                if (dragon) {
                    // Every round: Hit Dice 0-3 paralysed (for the fight), 4-5 cursed, 6 and up unaffected
                    const int hd = static_cast<int8_t>(v.rec[kHd]);
                    if (hd > 5 || saving_throw(v, 4, 0, d)) continue;
                    if (hd <= 3) {
                        if (m.paralyzed && !v.has(m.paralyzed)) {
                            give_aff(v, m.paralyzed, 0, 12, false);
                            said(c, Ev::FearParalyzed);
                        }
                    } else if (b.fx->curse && !v.has(b.fx->curse)) {
                        give_aff(v, b.fx->curse, 0, 12, false);
                        said(c, Ev::FearWeakened);
                    }
                } else {
                    // Once: d4 rounds; the save +1 for a side of 6 or more, +2 for humans
                    const int bonus = (side_count[v.team() ? 1 : 0] >= 6 ? 1 : 0) + (v.rec[0x74] == 7 ? 2 : 0);
                    if (!m.paralyzed || saving_throw(v, 0, bonus, d)) continue;
                    give_aff(v, m.paralyzed, d.roll(4, 1), 12, false);
                    said(c, Ev::FearParalyzed);
                }
            }
        }
    }
    // Darkness's dragon fear (R14: effect 0x64, GAME.OVR 0x1CC4B - phase 8 at
    // the fight's set-up, ovr 0xD4AD, and phase 0x18 at each round's start,
    // ovr 0x83C9): each one of the other side up and in the fight saves
    // against petrification at -4, else (when not yet) terrified for the
    // fight - its blows -2 to hit and -2 damage
    if (b.fx && b.fx->dk.dragon_fear && b.fx->dk.feared) {
        const auto& k = b.fx->dk;
        for (int pass = b.round == 0 ? 2 : 1; pass > 0; --pass)
            for (int i = 0; i < b.n; ++i) {
                const Fighter& f = b.f[i];
                if (!f.size || !f.up() || !hasx(f, k.dragon_fear)) continue;
                for (int c = 0; c < b.n; ++c) {
                    Fighter& v = b.f[c];
                    if (!v.size || v.status() != party::Okay || v.team() == f.team()) continue;
                    if (b.fx->q.hooks) {
                        // (the Dark Queen's 0x4F361 - at the set-up, each round and
                        // turn: no save; one under 7 Hit Dice, not immune to fear)
                        if (v.rec[0xE5] >= 7 || hasx(v, k.feared) || hasx(v, b.fx->mon.no_fear)) continue;
                    } else if (saving_throw(v, 1, -4, d) || hasx(v, k.feared)) continue;
                    give_aff(v, k.feared, 0, 0, false);
                    if (out && n_ev < cap) {
                        out[n_ev] = Event{};
                        out[n_ev].who = static_cast<uint8_t>(c);
                        out[n_ev++].ev = Ev::Terrified;
                    }
                }
            }
    }
    // (Death Knights' death knights' 0x48: at each of their turns - special())
    // (Treasures' yetis the same with the game's flag: a petrification save,
    // 2 rounds, "is frightened." - GAME.OVR 0x254D1; once whoever holds it)
    for (int kind = 1; kind < 2 && b.round == 0 && b.fx && b.fx->fear; ++kind) {   // (kind 0: special(), the death knight's turns)
        const uint8_t ty = kind ? b.fx->mon.fright : b.fx->mon.terror;
        if (!ty || (kind && !b.fright_ok)) continue;
        for (int i = 0; i < b.n; ++i) {
            const Fighter& f = b.f[i];
            if (!f.size || !f.up() || !hasx(f, ty)) continue;
            for (int c = 0; c < b.n; ++c) {
                Fighter& v = b.f[c];
                if (c == i || !v.size || !v.up() || v.team() == f.team()) continue;
                if (kind ? v.has(b.fx->fear) : hasx(v, b.fx->mon.no_fear)) continue;
                if (saving_throw(v, kind ? 1 : 4, 0, d)) continue;
                const bool made_quick = v.member >= 0 && v.rec[0xF7] < 0x80 && !v.quick;
                give_aff(v, b.fx->fear, kind ? 2 : 0, made_quick ? 1 : 0, false);
                v.fleeing = true;
                v.panic = false;
                if (made_quick) v.quick = true;
                v.target = -1;
                if (out && n_ev < cap) {
                    out[n_ev] = Event{};
                    out[n_ev].who = static_cast<uint8_t>(c);
                    out[n_ev++].ev = kind ? Ev::Frightened : Ev::Terrified;
                }
            }
        }
    }
    // (the Dark Queen's green fire 0xC4, its clock at the round's start -
    // DQK.EXE 0x522EC: whole again - gone; else 1d8, "is turning to green
    // fire!" / "is engulfed by green fire!" as it falls)
    for (int i = 0; b.fx && b.fx->mon.q_green && i < b.n; ++i) {
        Fighter& f = b.f[i];
        if (!f.size || !f.has(b.fx->mon.q_green)) continue;
        if (!f.up() || f.hp() >= f.hp_max()) {
            lose_aff(f, b.fx->mon.q_green);
            continue;
        }
        Harm h;
        bool dn = false;
        const int done = harm(b, i, d.roll(8, 1), h, d, &dn);
        g_kind = 0;
        if (out && n_ev < cap && done > 0) {
            out[n_ev] = Event{};
            out[n_ev].who = static_cast<uint8_t>(i);
            out[n_ev].amount = static_cast<int16_t>(done);
            out[n_ev++].ev = Ev::Damage;
        }
        if (out && n_ev < cap) {
            out[n_ev] = Event{};
            out[n_ev].who = static_cast<uint8_t>(i);
            out[n_ev++].ev = dn ? Ev::GreenFireDies : Ev::GreenFire;
        }
        if (dn) lose_aff(f, b.fx->mon.q_green);
    }
    // (Treasures' green hag 0x8C at each round's start - event 0x13, GAME.OVR
    // 0x24687: active ones only; data 0xFF -> "changes form", else back)
    for (int i = 0; b.fx && b.fx->mon.shape && i < b.n; ++i) {
        Fighter& f = b.f[i];
        const int k = f.size && f.up() ? find_aff(f, b.fx->mon.shape) : -1;
        if (k < 0) continue;
        const bool to = f.aff[k][3] == 0xFF;
        f.aff[k][3] = to ? 0 : 0xFF;
        if (out && n_ev < cap) {
            out[n_ev] = Event{};
            out[n_ev].who = static_cast<uint8_t>(i);
            out[n_ev++].ev = to ? Ev::ChangesForm : Ev::ChangesBack;
        }
    }
    // (the Dark Queen's troll / anemone at the round's start - event 0x13)
    for (int i = 0; b.fx && b.fx->q.regen1 && i < b.n; ++i)
        if (queen_regen(b, i) && out && n_ev < cap) {
            out[n_ev] = Event{};
            out[n_ev].who = static_cast<uint8_t>(i);
            out[n_ev++].ev = Ev::Regen;
        }
    return n_ev;
}

int next(Battle& b, create::Dice& d)
{
    // (every fighter on the list rolls its d100 as the scan passes it, the
    // ones that can't act too - PoolRad GAME.OVR 0x9938, the original's
    // FindNextCombatant: the dice go as the original's, roll for roll)
    int best = -1, best_delay = 0, best_roll = -1;
    for (int i = 0; i < b.n; ++i) {
        const Fighter& f = b.f[i];
        const int r = d.roll(100, 1);
        if (f.delay <= 0 || !f.up() || !f.size || helpless(b, f) || stunned(b, f)) continue;  // the held lose their turns
        if (f.delay > best_delay) {
            best = i;
            best_delay = f.delay;
            best_roll = r;
        } else if (f.delay == best_delay && r >= best_roll) {
            best = i;
            best_roll = r;
        }
    }
    return best;
}


bool damage(Battle& b, int c, int amount)
{
    Fighter& f = b.f[c];
    f.can_cast = false;
    if (amount <= 0 || !f.up()) return false;
    const int hp = f.rec[kHp];
    if (hp > amount) {
        f.rec[kHp] = static_cast<uint8_t>(hp - amount);
        return false;
    }
    const int over = amount - hp;
    f.rec[kHp] = 0;
    // Treasures' villains at their fall (GAME.OVR 0x23BAC / 0x23CDE): every
    // one holding a crystal smashes it and is gone (as fled)
    if (b.fx && b.crystal_ok && b.crystal_who < 0) {
        int which = -1;
        for (int k = 0; k < 3 && which < 0; ++k)
            if (b.fx->mon.crystal[k] && hasx(f, b.fx->mon.crystal[k])) which = k;
        if (which >= 0) {
            b.crystal_who = static_cast<int8_t>(which);
            lose_aff(f, b.fx->mon.crystal[which]);
            for (int i = 0; i < b.n; ++i) {
                Fighter& v = b.f[i];
                bool holds = false;
                for (int k = 0; k < 3; ++k) holds |= b.fx->mon.crystal[k] && hasx(v, b.fx->mon.crystal[k]);
                if (i != c && (!v.size || !v.up() || !holds)) continue;
                v.rec[kHealth] = party::Running;
                v.escaped = true;
                v.crystal = true;
                fall(b, i);
            }
            return true;
        }
    }
    // Pool's vampire at 0 hit points: "Turns gaseous and escapes" - away
    // (as fled), not down
    if (b.fx && hasx(f, b.fx->mon.gas_escape)) {
        f.rec[kHealth] = party::Running;
        f.escaped = true;
        fall(b, c);
        return true;
    }
    if (f.status() == party::Animated || over > 9) {
        f.rec[kHealth] = party::Dead;
    } else if (over == 0) {
        f.rec[kHealth] = party::Unconscious;
    } else {
        f.rec[kHealth] = party::Dying;
        f.bleeding = over;
    }
    fall(b, c);
    return true;
}

Down down_state(const Fighter& f)
{
    switch (f.status()) {
    case party::Unconscious: return Down::Unconscious;
    case party::Dying: return Down::Dying;
    case party::Dead: case party::Stoned: case party::Gone: return Down::Dead;
    default: return Down::No;
    }
}

namespace {

// The item a fighter's blows count with (monster_fx_facts 2.3): the readied
// weapon - a bow's / crossbow's readied arrows / quarrels; none: natural
const uint8_t* blow_item(const Battle& b, const Fighter& f, const items::Names* names)
{
    if (!names) return nullptr;
    const int w = weapon(f, *names);
    if (w < 0) return nullptr;
    const items::TypeInfo& ti = names->type(f.items[w][0x2E]);
    if (ti.flags & 0x81)
        for (int k = 0; k < f.n_items; ++k) {
            const int ty = f.items[k][0x2E];
            if (f.items[k][0x34] && (((ti.flags & 0x01) && ty == b.arrow) || ((ti.flags & 0x80) && ty == b.quarrel)))
                return f.items[k];
        }
    return f.items[w];
}

// A troll hurt: it starts to regenerate (3 rounds on)
void troll_hurt(Fighter& f, const MonFx& m)
{
    if (hasx(f, m.regen_hit) && m.regen_wait && !hasx(f, m.regen) && !f.has(m.regen_wait))
        give_aff(f, m.regen_wait, 3, 0xFF, true);
}

Event* add_event(Attack& out, int who, Ev ev, int to = -1)
{
    if (out.n_ev >= 8) return nullptr;
    Event& e = out.ev[out.n_ev++];
    e = Event{};
    e.who = static_cast<uint8_t>(who);
    e.ev = ev;
    e.to = static_cast<int8_t>(to);
    e.hit = static_cast<int8_t>(out.n - 1);
    return &e;
}

// After a hit (monster_fx_facts 3): the attacker's on-hit specials - attack
// 1's (slot 0) or attack 2's (slot 1) - while the target is in the fight
void after_hit_own(Battle& b, int a, int c, int slot, int roll, int hits1, create::Dice& d, Attack& out)
{
    Fighter& at = b.f[a];
    Fighter& tg = b.f[c];
    const MonFx& m = b.fx->mon;
    // A touch's damage (the general damage routine: resistances, no save)
    auto touch = [&](int amount, int kind) {
        if (!tg.up()) return;
        Harm h;
        h.kind = kind;
        bool dn = false;
        const int done = harm(b, c, amount, h, d, &dn);
        g_kind = 0;
        Event* e = done > 0 ? add_event(out, c, Ev::Damage) : nullptr;
        if (e) {
            e->amount = static_cast<int16_t>(done);
            e->kind = static_cast<uint8_t>(kind);
        }
        if (dn) out.down = true;
    };
    // Poison: a save or poisoned and killed
    auto poison = [&](int bonus) {
        if (!tg.up() || saving_throw(tg, 0, bonus, d)) return;
        add_event(out, c, Ev::Poisoned);
        if (m.poisoned) give_aff(tg, m.poisoned, 0, 0xFF, false);
        tg.rec[kHp] = 0;
        tg.rec[kHealth] = party::Dead;
        fall(b, c);
        out.down = true;
    };
    const Facts::GateFx& gw = b.fx->gw;
    // Held fast (engulfed, hugged): no more moving this turn (Gateway's
    // handler, called at once: no spells either)
    auto hold = [&](uint8_t holding) {
        give_aff(tg, m.held_fast, 0, c, false);
        tg.moves = 0;
        if (gw.ways) tg.can_cast = false;
        give_aff(at, holding, 0, c, true);
    };
    // Pool's: a level or two drained; the mummy's disease (no save: the
    // rot's clock 10 days, the rot itself d6 months - its data's high
    // nibble - checked every 30 days); paralysis (the ghoul's not on elves)
    auto pool_hit = [&]() {
        if (hasx(at, m.drain1) && tg.up()) drain(b, c, 1, out.ev, 8, &out.n_ev, out.n - 1);
        if (hasx(at, m.drain2) && tg.up()) drain(b, c, 2, out.ev, 8, &out.n_ev, out.n - 1);
        if (hasx(at, m.rot_touch) && m.rot_clock && m.rot && tg.up() && !tg.has(m.rot_clock) &&
            !hasx(tg, b.fx->q.rot_guard)) {
            const int sh = b.fx->q.rot_shift ? b.fx->q.rot_shift : 4;
            give_aff(tg, m.rot_clock, 14400, 0xFF, true);
            give_aff(tg, m.rot, 43200, (d.roll(6, 1) << sh) + ((1 << sh) - 1), true);
            add_event(out, c, Ev::Diseased);
        }
        auto paralyze = [&](int rounds, int bonus) {
            if (!m.paralyzed || !tg.up() || saving_throw(tg, 0, bonus, d)) return;
            give_aff(tg, m.paralyzed, rounds, 12, false);
            add_event(out, c, Ev::Paralyzed);
        };
        if (hasx(at, m.ghoul) && tg.rec[0x74] != 2) paralyze(63, 0);
        if (slot == 1 && hasx(at, m.drider)) paralyze(d.roll(9, 1) + 10, -2);
    };
    if (slot == 0) {
        pool_hit();
        if (hasx(at, m.fire_touch)) touch(d.roll(10, 2), 9);
        if (hasx(at, m.acid_bite)) touch(d.roll(4, 1), 0x10);
        // (Gateway's, GAME.OVR 0x1A47A: a d10 of 4 or less at each hit, not
        // while it engulfs one already - Curse's both hits)
        const bool engulf_ok = hasx(at, m.engulf) && (gw.ways ? d.roll(10, 1) <= 4 && !at.has(m.engulfing) : hits1 == 2);
        if (engulf_ok && tg.up() && m.held_fast && m.suffocate && m.engulfing &&
            !tg.has(m.held_fast) && !tg.has(m.suffocate) && !hasx(tg, b.fx->q.engulf_not)) {
            add_event(out, a, Ev::Engulfs, c);
            hold(m.engulfing);
            give_aff(tg, m.suffocate, 0, d.roll(4, 2), false);
        }
        if (hasx(at, m.hug) && roll >= 18 && tg.up() && m.held_fast && m.hugging && !at.has(m.hugging) &&
            !(gw.ways && tg.has(m.held_fast))) {
            add_event(out, a, Ev::Hugs, c);
            hold(m.hugging);
        }
        if (hasx(at, m.draco_touch) && m.paralyzed && tg.up() && !saving_throw(tg, 0, 0, d)) {
            give_aff(tg, m.paralyzed, 0, 0xFF, false);
            add_event(out, c, Ev::ParalyzedLow);
        }
        if (hasx(at, m.chill)) touch(d.roll(8, 2), 0x0A);
        // Treasures' giant rat (0x91, GAME.OVR 0x24D4B)
        if (m.rat_ill && hasx(at, m.rat_ill) && tg.up() && b.fx->sp.ill && !tg.has(b.fx->sp.ill) &&
            d.roll(100, 1) <= 5 && !saving_throw(tg, 0, 0, d)) {
            give_aff(tg, b.fx->sp.ill, 0, 0xFF, false);
            if (b.fx->sp.weak) give_aff(tg, b.fx->sp.weak, 60, 0, true);
            if (b.fx->sp.sick) give_aff(tg, b.fx->sp.sick, 10, 0, true);
            add_event(out, c, Ev::Diseased);
        }
        // Treasures' harpy (0x84, GAME.OVR 0x240ED): Gateway's charm
        if (!gw.ways && hasx(at, gw.harpy) && tg.up() && b.fx->charm && !tg.has(b.fx->charm) && !saving_throw(tg, 4, 0, d)) {
            give_aff(tg, b.fx->charm, 0, (at.team() ? 0x80 : 0) | 3, true);
            tg.rec[kTeam] = static_cast<uint8_t>(at.team());
            tg.target = -1;
            add_event(out, c, Ev::Charmed);
        }
        // Gateway's after attack 1's hit (its list 4F 50 91 39 60 7A 7B 95 9A
        // 9B 40 43 9F): the stirge's and the squid's holds (a d10 of 4 or
        // less), the harpy's charm, the deadly poison, the paralysing bite,
        // the mummy's disease
        if (gw.ways) {
            auto latch_gw = [&](uint8_t own, uint8_t holding, Ev said, int minutes) {
                if (!hasx(at, own) || !holding || !m.held_fast) return;
                if (d.roll(10, 1) > 4 || !at.up() || !tg.up() || at.has(holding) || tg.has(m.held_fast)) return;
                add_event(out, a, said, c);
                give_aff(tg, m.held_fast, 0, c, false);
                tg.moves = 0;
                tg.can_cast = false;
                give_aff(at, holding, minutes, c, true);
            };
            // (with the fixes the stirge holds 12 hit points' blood: Pool's time / 16)
            latch_gw(gw.stirge, gw.sucking, Ev::DrainsBlood, rules::fix(rules::kFixGHolds) ? 0xCF : 0);
            if (hasx(at, gw.harpy) && tg.up() && b.fx->charm && !tg.has(b.fx->charm) && !saving_throw(tg, 4, 0, d)) {
                give_aff(tg, b.fx->charm, 0, (at.team() ? 0x80 : 0) | 3, true);
                tg.rec[kTeam] = static_cast<uint8_t>(at.team());
                tg.target = -1;
                add_event(out, c, Ev::Charmed);
            }
            latch_gw(gw.squid, gw.constrict, Ev::Constricts, 0);
            if (hasx(at, m.poison)) poison(0);
            if (hasx(at, m.kreen_bite) && m.paralyzed && tg.up() && !saving_throw(tg, 0, 0, d)) {
                give_aff(tg, m.paralyzed, m.para_rounds ? m.para_rounds : d.roll(8, 2), 12, false);
                add_event(out, c, Ev::Paralyzed);
            }
            // The mummy (GAME.OVR 0x152A3): a save against poison or "is
            // diseased" - Cause Disease's handler at once: weakness (60, the
            // Strength in use - 1 "is weakened", at 3 helpless) and sickness
            // (10, a point of damage while over 1 HP, else helpless)
            const SpellFx& ill = b.fx->sp;
            if (hasx(at, gw.mummy) && tg.up() && ill.weak && ill.sick && !saving_throw(tg, 0, 0, d)) {
                add_event(out, c, Ev::Diseased);
                give_aff(tg, ill.weak, 60, 0, true);
                give_aff(tg, ill.sick, 10, 0, true);
                auto helpless_now = [&]() {
                    const uint8_t hl = b.fx->held[3];
                    if (hl && !tg.has(hl)) give_aff(tg, hl, 0, 0xFF, false);
                };
                if (tg.rec[0x11] > 3) {
                    --tg.rec[0x11];
                    add_event(out, c, Ev::Weakened);
                } else {
                    helpless_now();
                }
                if (tg.hp() > 1) {
                    damage(b, c, 1);
                    Event* e = add_event(out, c, Ev::Damage);
                    if (e) {
                        e->amount = 1;
                        e->kind = 8;
                    }
                } else {
                    helpless_now();
                }
            }
        }
        // Secret's: the -2 poison and the paralysis after attack 1's hits
        // too (its list after attack 1: 0x41 0x56 0x58 - GAME.OVR 0x36289)
        if (m.secret_ways) {
            if (hasx(at, m.poison_m2)) poison(-2);
            if (hasx(at, m.kreen_bite) && m.paralyzed && tg.up() && !saving_throw(tg, 0, 0, d)) {
                give_aff(tg, m.paralyzed, m.para_rounds ? m.para_rounds : d.roll(8, 2), 12, false);
                add_event(out, c, Ev::Paralyzed);
            }
        }
        // Dispel Evil's blow: the evil dispelled (the caster's Dispel Evil goes with it)
        const SpellFx& sx = b.fx->sp;
        if (hasx(at, sx.evil_bane) && tg.up()) {
            if ((tg.rec[0x14B] & 1) && !saving_throw(tg, 4, 0, d)) {
                add_event(out, c, Ev::Dispelled);
                tg.rec[kHp] = 0;
                tg.rec[kHealth] = party::Gone;
                fall(b, c);
                out.down = true;
                const uint8_t both[2] = {sx.evil_ward, sx.evil_bane};
                for (uint8_t t : both) {
                    const int k = t ? find_aff(at, t) : -1;
                    if (k >= 0) drop_aff(at, k);
                }
            } else {
                add_event(out, c, Ev::ResistsDispel);
            }
        }
        // Pool's, attack 1: the stirge drinks (its victim held), the
        // mantis holds on (both: its effect's data the victim; the
        // stirge's time / 16 the blood it can take), the tiger rakes
        auto latch = [&](uint8_t holding, int minutes) {
            if (!holding || !m.held_fast || !tg.up()) return;
            give_aff(at, holding, minutes, c, true);
            give_aff(tg, m.held_fast, 0, 0xFF, false);
            tg.moves = 0;
        };
        if (hasx(at, m.blood)) latch(m.sucking, 0xCF);
        if (hasx(at, m.rake) && hits1 == 2 && tg.up()) {
            add_event(out, a, Ev::Rakes);
            out.rake = true;
        }
        if (hasx(at, m.bite_hold) && tg.up() && tg.rec[0x11] < 19) {     // (the Strength in use under 19)
            latch(m.holding, 0);
            add_event(out, c, Ev::HeldFast);
        }
    } else {
        if (hasx(at, m.poison) && !b.fx->gw.ways) poison(0);
        if (hasx(at, m.poison_p4)) poison(4);
        if (hasx(at, m.poison_p2)) poison(2);
        if (!m.dk_ways && hasx(at, m.kreen_bite) && m.paralyzed && tg.up() && !saving_throw(tg, 0, 0, d)) {
            // (Secret's: 10 rounds - GAME.OVR 0x10CDF)
            give_aff(tg, m.paralyzed, m.para_rounds ? m.para_rounds : d.roll(8, 2), 12, false);
            add_event(out, c, Ev::Paralyzed);
        }
        if (!m.dk_ways && hasx(at, m.poison_m2)) poison(-2);
        if (hasx(at, m.fire_touch)) touch(d.roll(10, 2), 9);
        pool_hit();
    }
    // Darkness's fire after a hit: a save against spells for half
    auto fire_hit = [&](int dice) {
        if (!tg.up()) return;
        Harm h;
        h.kind = 9;
        h.save = 4;
        h.on_save = 2;
        bool dn = false;
        const int done = harm(b, c, d.roll(6, dice) & 0xFF, h, d, &dn);
        g_kind = 0;
        Event* e = done > 0 ? add_event(out, c, Ev::Damage) : nullptr;
        if (e) {
            e->amount = static_cast<int16_t>(done);
            e->kind = 9;
        }
        if (dn) out.down = true;
    };
    if (hasx(at, m.fire2d6_hit)) fire_hit(2);
    if (slot == 1 && hasx(at, m.fire4d6_2)) fire_hit(4);
    if (slot == 1 && hasx(at, m.fire2d6_2)) fire_hit(2);
    // Death Knights' fire minion's hit (0x4A, GAME.OVR 0x1D7C1 - in the hook
    // switch's lists of events 2 and 3: either attack's hit): 2d6, a save
    // against spells for half
    if (m.hit_2d6 && hasx(at, m.hit_2d6) && tg.up()) {
        Harm h;
        h.save = 4;
        h.on_save = 2;
        bool dn = false;
        const int done = harm(b, c, d.roll(6, 2), h, d, &dn);
        g_kind = 0;
        Event* e = done > 0 ? add_event(out, c, Ev::Damage) : nullptr;
        if (e) e->amount = static_cast<int16_t>(done);
        if (dn) out.down = true;
    }
    // Treasures' yetis (GAME.OVR 0x251A0 - events 2 / 3, either attack's
    // hit, a roll of 20) and its giant kampfult (0x24AEA - event 2, attack
    // 1's every hit): the hold (0x9C) and the one held kept in its data
    for (int y = 0; y < 4; ++y) {
        const uint8_t id = y < 3 ? m.yeti[y] : m.crush;
        const int k = id && m.yeti_held ? find_aff(at, id) : -1;
        if (k < 0 || at.aff[k][3] != 0xFF || !tg.up() || tg.has(m.yeti_held)) continue;
        // (the roll byte [0x9E26]: a 20 counts 100, then the hooks' changes -
        // a Blessed 19 grabs, a cursed 20 still does; 0x252CB)
        if (y < 3 ? (roll == 20 ? 100 : roll) + out.roll_mods < 20 : slot != 0) continue;
        give_aff(tg, m.yeti_held, 0, 0xFF, false);
        tg.moves = 0;
        const int k2 = find_aff(at, id);
        if (k2 >= 0) at.aff[k2][3] = static_cast<uint8_t>(c);
        add_event(out, c, y < 3 ? Ev::Grabbed : Ev::Crushed);
    }
    // The Dark Queen's attack 2 specials (event 3) and green fire (event 4)
    if (m.paralyzed && slot == 1 && hasx(at, m.q_para2) && tg.up() && !saving_throw(tg, 4, -4, d) &&
        !saving_throw(tg, 0, 0, d)) {
        give_aff(tg, m.paralyzed, 10, 12, false);
        add_event(out, c, Ev::ParaPoisonQ);
    }
    if (slot == 1 && hasx(at, m.q_cripple) && tg.up() && b.fx->q.tgt_minus1 && !saving_throw(tg, 0, 0, d)) {
        add_event(out, c, Ev::CrippledQ);
        lose_aff(tg, b.fx->q.tgt_minus1);
        give_aff(tg, b.fx->q.tgt_minus1, d.roll(4, 1), 0xFF, false);
    }
    if (slot == 1 && hasx(at, m.q_constrict) && d.roll(10, 1) <= 4 && hits1 == 2 && tg.up() && m.held_fast &&
        m.suffocate && m.engulfing && !tg.has(m.held_fast) && !tg.has(m.suffocate) && !hasx(tg, b.fx->q.engulf_not)) {
        add_event(out, a, Ev::Constricts, c);
        hold(m.engulfing);
        give_aff(tg, m.suffocate, 0, d.roll(4, 2), false);
    }
    if (slot == 1 && hasx(at, m.q_para_bite) && tg.up() && !saving_throw(tg, 0, 0, d)) {
        touch(d.roll(6, 1), 0);
        if (m.paralyzed && tg.up()) {
            give_aff(tg, m.paralyzed, d.roll(6, 3), 12, false);
            add_event(out, c, Ev::ParaPoisonQ);
        }
    }
    if (slot == 1 && hasx(at, m.q_squirt) && out.n > 0 && out.hits[out.n - 1].damage <= 15 && std::abs(tg.x - at.x) <= 1 && std::abs(tg.y - at.y) <= 1) {
        const int who = rules::fix(rules::kFixQAnemone) ? c : a;
        add_event(out, who, Ev::SquirtedQ);
        bool dn = false;
        Harm h;
        harm(b, who, d.roll(4, 3), h, d, &dn);
        g_kind = 0;
        if (dn && who == c) out.down = true;
    }
    if (hasx(at, m.q_green_hit) && m.q_green && tg.up() && !saving_throw(tg, 4, 0, d)) {
        if (!tg.has(m.q_green)) give_aff(tg, m.q_green, 1, 0, true);
        add_event(out, c, Ev::GreenFire);
    }
    // Secret's (secret_facts_2.md 15): the cockatrice's touch - a save
    // against petrification or stoned; the remorhaz swallows its victim
    // whole on a natural 20
    auto gone = [&](int status, Ev said) {
        add_event(out, c, said, a);             // (to: the one that did it)
        tg.rec[kHp] = 0;
        tg.rec[kHealth] = static_cast<uint8_t>(status);
        fall(b, c);
        out.down = true;
    };
    if (hasx(at, m.petrify_hit) && tg.up() && !saving_throw(tg, 1, 0, d)) gone(party::Stoned, Ev::Stoned);
    if (hasx(at, m.swallow) && tg.up() && roll == 20) gone(party::Dead, Ev::Swallowed);
}

// (the Dark Queen's Gas Spore: its touch - 0x51C06, after any hit of either
// attack, the hit's other specials first: the one hit diseased unless
// warded, the spore spent and dead)
void after_hit(Battle& b, int a, int c, int slot, int roll, int hits1, create::Dice& d, Attack& out)
{
    after_hit_own(b, a, c, slot, roll, hits1, d, out);
    Fighter& at = b.f[a];
    Fighter& tg = b.f[c];
    const Facts::QueenFx& q = b.fx->q;
    if (!q.spore_touch || !hasx(at, q.spore_touch) || !at.up()) return;
    if (tg.up() && !hasx(tg, q.spore_ward)) {
        give_aff(tg, q.spore_ill, 1440, 0xFF, true);
        add_event(out, c, Ev::Diseased);
    }
    give_aff(at, q.spent, 0, 0xFF, true);
    at.rec[kHp] = 0;
    at.rec[kHealth] = party::Dead;
    fall(b, a);
    add_event(out, a, Ev::Down);
}

} // namespace

namespace {
// Darkness's Kalistes (0x74, ovr 0x1D924 - the blow's damage): by its blow's
// number in this attack a weapon's die + 4 + its Strength's bonus - 1 Two-Handed
// Sword 1d10, 2 Bastard Sword 2d4, 3 Long Sword 1d8, 4 Scimitar 1d8, 5
// Dagger 1d4, 6 Spear 1d6 (each "+4"); past the sixth its own blow
int kalistes_blow(const Fighter& at, create::Dice& d, int dmg)
{
    static constexpr uint8_t kN[6] = {1, 2, 1, 1, 1, 1}, kSides[6] = {10, 4, 8, 8, 4, 6};
    const int k = at.blows - 1;
    if (k < 0 || k >= 6) return dmg;
    return d.roll(kSides[k], kN[k]) + 4 + rules::strength_damage(at.rec[0x125], at.rec[0x11], at.rec[0x1C]);
}
} // namespace

// The Dark Queen's target AC (event 0xB of DQK.EXE's hook switch 0x7202,
// after the blow's recalculation 0x77E:0xBE2 - round 16): Shield (0x4E149)
// makes the front AC 3 at worst; coughing (0x539AB) recalculates it - the
// Shield's lost (an original's mistake, kept with the Game Fixes) - and
// takes 2 off front and rear; blind (0x4E502) 4, `dance` (0x4FEB5) 4,
// `highlight` (0x4EF36) 2 off both, `iron_skin` (0x4FF59) 4 on; the stored
// bytes wrap as the original's
int queen_ac(const Battle& b, const Fighter& tg, bool rear)
{
    const Facts& fx = *b.fx;
    int front = tg.rec[kAc], back = tg.rec[kAcBehind];
    const bool shield = hasx(tg, fx.sp.shield);
    if (shield && front < 0x39) front = 0x39;
    if (hasx(tg, fx.cough)) {
        front = tg.rec[kAc];
        back = tg.rec[kAcBehind];
        if (shield && rules::fix(rules::kFixQHooks) && front < 0x39) front = 0x39;
        front -= 2;
        back -= 2;
    }
    int d = 0;
    if (hasx(tg, fx.blinded)) d -= 4;
    if (hasx(tg, fx.q.dance)) d -= 4;
    if (hasx(tg, fx.q.highlight)) d -= 2;
    if (hasx(tg, fx.q.iron_skin)) d += 4;
    return static_cast<uint8_t>((rear ? back : front) + d);
}

// The Dark Queen's roll hooks (events 0xA - the attacker's effects - and
// 0x10 - the target's - of 0x7202, each handler at DS 0xBEE8 + 4 x effect;
// round 16): what they add to the d20 (`*miss` when blinking or the cloak
// make it 0xFF); `fixes_side` what the Game Fixes add beside the roll
// (the Dark Queen's DQK.EXE 0x77E:0x1168 / 0x104D: Strength's to-hit by its
// group - 0xACA4, Strength in use 0x11 and its 18/xx 0x1C, no uses-Strength
// test - and Dexterity's missile bonus by Dexterity in use 0x17)
static int queen_str_hit(const Fighter& f)
{
    const int s = f.rec[0x11], e = f.rec[0x1C];
    const int g = s <= 17 ? s : s == 18 ? (e == 0 ? 18 : e <= 50 ? 19 : e <= 75 ? 20 : e <= 90 ? 21 : e <= 99 ? 22 : 23)
                : s <= 25 ? s + 5 : 0;
    if (g == 0) return 0;
    if (g <= 3) return -3;
    if (g <= 5) return -2;
    if (g <= 7) return -1;
    if (g <= 16) return 0;
    if (g <= 19) return 1;
    if (g <= 22) return 2;
    if (g <= 25) return 3;
    if (g <= 27) return 4;
    return g - 23;
}
static int queen_dex_missile(const Fighter& f)
{
    const int x = f.rec[kDexFull];
    if (x > 25) return 0;
    if (x <= 2) return -4;
    if (x <= 5) return x - 6;
    if (x <= 15) return 0;
    if (x <= 18) return x - 15;
    if (x <= 20) return 3;
    if (x <= 23) return 4;
    return 5;
}

// The Dark Queen's attacker hooks' changes to its own record, at each blow
// (event 0xA's handlers run in every to-hit roll 0x8461; round 17): blind
// (0x4E502) and 0xA2 (0x50F39) change its stored AC bytes 0x18E / 0x18F
// (-4 / +2) until a blow on it recalculates them; 0x83 (0x543D8) makes its
// to-hit in use the THAC0 base + Strength's to-hit next to the target, else
// Dexterity's missile bonus
// (0x77E:0x11F9: Strength's damage by the same group)
static int queen_str_dmg(const Fighter& f)
{
    const int s = f.rec[0x11], e = f.rec[0x1C];
    const int g = s <= 17 ? s : s == 18 ? (e == 0 ? 18 : e <= 50 ? 19 : e <= 75 ? 20 : e <= 90 ? 21 : e <= 99 ? 22 : 23)
                : s <= 25 ? s + 5 : 0;
    if (g == 0) return 0;
    if (g <= 2) return -2;
    if (g <= 5) return -1;
    if (g <= 15) return 0;
    if (g == 16) return 1;
    if (g <= 19) return g - 16;
    if (g <= 29) return g - 17;
    return g == 30 ? 14 : 0;
}

// 0x83's handler also rolls the blow's damage words at each roll past a 1 -
// next to the target 1d6 + Strength's damage + the readied weapon's byte
// 0x30 (its plus) + 2, further off 1d4 + that byte + 1 - which the blow's
// damage step writes over (round 17): the die is rolled (the original's
// dice), its damage returned for the Game Fixes (round 18; -1: none)
static int queen_blow_self(Battle& b, int a, int c, const items::Names* names, create::Dice& d)
{
    int hdmg = -1;
    const Facts& fx = *b.fx;
    Fighter& at = b.f[a];
    const int shift = (hasx(at, fx.blinded) ? -4 : 0) + (hasx(at, fx.q.plus2) ? 2 : 0);
    if (shift) {
        at.rec[kAc] += shift;
        at.rec[kAcBehind] += shift;
        at.q_ac_shift = static_cast<int8_t>(at.q_ac_shift + shift);
    }
    if (hasx(at, fx.q.hoopak) && b.tables) {
        int sq = 0;
        range(b, *b.tables, a, c, true, &sq);
        const int w = names ? weapon(at, *names) : -1;
        const int p = w >= 0 ? static_cast<int8_t>(at.items[w][0x32]) : 0;
        hdmg = sq < 2 ? d.roll(6, 1) + queen_str_dmg(at) + p + 2 : d.roll(4, 1) + p + 1;
        if (hdmg < 0) hdmg = 0;
        at.rec[kHit] = static_cast<uint8_t>(at.rec[0x73] + (sq < 2 ? queen_str_hit(at) : queen_dex_missile(at)));
    }
    return hdmg;
}

int queen_roll_hooks(Battle& b, int a, int c, bool* miss, int* fixes_side)
{
    const Facts& fx = *b.fx;
    Fighter& at = b.f[a];
    Fighter& tg = b.f[c];
    int h = 0;
    *miss = false;
    *fixes_side = 0;
    // the attacker's: Blessed +1 (0x4DFC2), Cursed -1 (0x4DFD6), `race_plus`
    // +1 against its target's flags & 0x80 (0x53977), Blind -4 (0x4E502),
    // Accursed -4 (0x4E563), Prayer +1 for its caster's side, else -1
    // (0x4E863), terrified -2 (0x4FF3B)
    if (hasx(at, fx.bless)) ++h;
    if (hasx(at, fx.curse)) --h;
    if (hasx(at, fx.q.race_plus) && (tg.rec[0x14B] & 0x80)) ++h;
    if (hasx(at, fx.blinded)) h -= 4;
    if (hasx(at, fx.bestow)) h -= 4;
    for (int i = 0; fx.prayer && i < b.n; ++i) {
        const int k = find_aff(b.f[i], fx.prayer);
        if (k < 0 || !prayer_reaches(b, i, a)) continue;
        h += (b.f[i].aff[k][3] >> 4) == at.team() ? 1 : -1;
        break;
    }
    if (hasx(at, fx.dk.feared)) h -= 2;
    if (hasx(at, fx.q.plus2)) h += 2;
    if (hasx(at, fx.q.minus2)) h -= 2;
    // the target's: invisible -4 to one not seeing it (0x4E3DA); Invisible to
    // Animals (0x4EDC3) -4 when the holder's OWN flags & 0x45 and it doesn't
    // see invisible (the attacker's with the Game Fixes); blinking (0x53D3C)
    // a miss once it has acted; `giants` -4 against an attacker of flags & 4
    // (0x4E842); 0x30's handler (0x4E85E) does nothing - the gnomes' -4
    // with the Game Fixes; the cloak (0x4F183): the first blow a miss
    const bool sees = hasx(at, fx.mon.detect);
    if (hasx(tg, fx.invisible) && !sees) h -= 4;
    if (hasx(tg, fx.q.animals)) {
        const Fighter& w = rules::fix(rules::kFixQHooks) ? at : tg;
        if ((w.rec[0x14B] & 0x45) && !hasx(w, fx.mon.detect)) h -= 4;
    }
    if (hasx(tg, fx.blink) && tg.delay == 0) *miss = true;
    if (hasx(tg, fx.q.giants) && (at.rec[0x14B] & 4)) h -= 4;
    if (hasx(tg, fx.q.tgt_minus1)) --h;
    if (rules::fix(rules::kFixQHooks)) {
        if (hasx(tg, fx.race.gnome_extra) && (at.rec[0x14B] & 0x20)) *fixes_side -= 4;
        // (Dispel Evil's -7 against the evil, 0x4DFF8: event 0xB, before the d20 - lost)
        if (hasx(tg, fx.sp.evil_ward) && (at.rec[0x14B] & 1)) *fixes_side -= 7;
    }
    return h;
}

Attack attack(Battle& b, int a, int c, const items::Names* names, create::Dice& d, bool from_behind)
{
#ifdef CYD_TEST_HOOKS
    if (g_act_hook) {
        g_act_hook(b, a, from_behind ? TestAct::FreeAttack : TestAct::Attack, c, b.f[a].attacks[0] + b.f[a].attacks[1]);
    }
    struct Told {
        const Battle& b;
        int a, c, hp;
        ~Told() { CYD_TEST_ACT(b, a, AttackEnd, c, hp); }
    } told{b, a, c, b.f[c].hp()};
#endif
    Attack out;
    Fighter& at = b.f[a];
    Fighter& tg = b.f[c];
    set_actor(b, a);
    g_dice = &d;
    g_kind = 0;
    b.risen = -1;
    b.no_action = b.round + 15;
    at.attacked = true;
    at.blows = 0;                               // (Darkness: counted from each attack - DS 0xAED7, zeroed at ovr 0x1FA62)
    at.swept = true;                            // (no sweep after any attack this round: the original zeroes its sweep count)
    // The original's order (the listing's sub_3F94D, called before the attack
    // itself, sub_3F9DB): the attack is counted first - attacks received + 1,
    // and the angle between the target's facing (before it turns) and where
    // the attacker stands added to its facing changes (free attacks on one
    // stepping away aren't counted). Then the target turns to face the
    // attacker on the first attacks of the round (Facts::face_n: PoolRad's
    // first two, the others' first); later ones leave its facing - the
    // originals write a turn about (+4) there, but the target's redraw that
    // follows puts the old facing back (round 24; the engine brings every
    // target into view before an attack, as the originals redraw one in view).
    const int dir = direction(at.x, at.y, tg.x, tg.y);
    if (!from_behind) {
        ++tg.received;
        int turn = dir < 8 ? ((((dir + 4) & 7) - tg.facing) & 7) : 0;
        if (turn > 4) turn = 8 - turn;
        tg.turns = (tg.turns + turn) & 7;
        const int face_n = b.fx ? b.fx->face_n : 1;
        if (tg.received <= face_n && dir < 8) tg.facing = (dir + 4) & 7;
        if (b.fx && b.fx->q.face_east && hasx(tg, b.fx->q.face_east)) tg.facing = 2;
    }
    if (dir < 8) at.facing = dir;
    const bool stab = !from_behind && can_backstab(b, a, c, names);
    const bool behind = from_behind || stab || (tg.received > 1 && dir == tg.facing && tg.turns > 4);
    out.behind = behind && !stab;
    out.backstab = stab;
    int ac = tg.rec[behind ? kAcBehind : kAc];
    // Secret's Boots of Speed: AC 2 better against each attack (its phase
    // 0xB handler adds to the record's AC - SPEC 12)
    if (b.fx && b.fx->items.boots && hasx(tg, b.fx->items.boots)) ac += 2;
    // Coughing (a stinking cloud): its rear AC 2 worse (AC 10 at most worse;
    // worse than 10 becomes 10 - the original's), from any side
    const bool coughing = b.fx && hasx(tg, b.fx->cough);
    const bool qh = b.fx && b.fx->q.hooks;
    if (qh && tg.q_ac_shift) {
        // (the blow's recalculation 0x77E:0xBE2 of the target's AC: its own
        // blows' hooks' changes gone)
        tg.rec[kAc] -= tg.q_ac_shift;
        tg.rec[kAcBehind] -= tg.q_ac_shift;
        tg.q_ac_shift = 0;
    }
    if (qh) ac = queen_ac(b, tg, behind);
    else if (coughing) ac = tg.rec[kAcBehind] > 0x34 ? tg.rec[kAcBehind] - 2 : 0x32;
    if (stab) ac -= 4;
    // A missile weapon readied (its range over 1): beyond a third of its
    // range the target's AC is 2 better, beyond two thirds 5 better (the
    // distance through walls; coab's facts, combat_rules_facts 3.4)
    if (names && b.tables) {
        const int w = weapon(at, *names);
        const int reach = w >= 0 ? names->type(at.items[w][0x2E]).range : 0;
        if (reach > 1) {
            int dist = 0;
            range(b, *b.tables, a, c, true, &dist);
            const int third = (reach - 1) / 3;
            if (dist > third) {
                dist -= third;
                ac += 2;
            }
            if (dist > third) ac += 3;
        }
    }
    const int times = !stab ? 1 : b.fx && b.fx->backstab_plain ? at.rec[kThiefLevel] / 4 + 2 : (at.rec[kThiefLevel] - 1) / 4 + 2;
    // Large targets: the weapon's large dice
    const bool large = tg.rec[kSize] > 0x80 || (tg.rec[kSize] & 7) > 1;    // (0x80 itself isn't: the original's)
    int dice1 = at.rec[kDice], sides1 = at.rec[kSides], bonus1 = static_cast<int8_t>(at.rec[kBonus]);
    if (large && names) {
        const int w = weapon(at, *names);
        if (w >= 0) {
            const items::TypeInfo& ti = names->type(at.items[w][0x2E]);
            dice1 = ti.dice_large;
            sides1 = ti.sides_large;
            bonus1 += ti.bonus_large - ti.bonus;
        }
    }
    int side = at.team() ? b.to_hit_monsters : b.to_hit_party;
    // Thrown Weapons (AD&D 1E Rules, Tom 2026-11-17; DMG p.64): a weapon both
    // melee and thrown (dagger, hand axe, spear: flags 4 and 0x10) thrown at
    // one not next to the thrower - Dexterity's missile bonus to hit in place
    // of Strength's and no Strength damage unless Thrown Strength (an
    // Enhancement) keeps it (the record's figures are the melee ones:
    // rules::recalc). A party member's record only (recalc's)
    if (names && a < b.party_size && rules::adnd(rules::kAdndThrown)) {
        const int w = weapon(at, *names);
        if (w >= 0) {
            const items::TypeInfo& ti = names->type(at.items[w][0x2E]);
            if ((ti.flags & 0x14) == 0x14 && ti.range > 1 && !adjacent(b, a, c)) {
                side += rules::thrown_hit_shift(at.rec[kDexFull], at.rec[0x125], at.rec[0x11], at.rec[0x1C]);
                if (!rules::enh(rules::kEnhThrownStr))     // (Thrown Strength, an Enhancement: kept)
                    bonus1 -= rules::strength_damage(at.rec[0x125], at.rec[0x11], at.rec[0x1C]);
            }
        }
    }
    int q_hook = 0;                             // (the Dark Queen's: the hooks' change to the roll)
    bool q_miss = false;
    if (qh) {
        int fixes_side = 0;
        q_hook = queen_roll_hooks(b, a, c, &q_miss, &fixes_side);
        side += fixes_side;
    }
    if (b.fx) {
        const Facts& fx = *b.fx;
        if (!qh) {
        if (at.has(fx.bless)) ++side;
        if (at.has(fx.curse)) --side;
        if (fx.mon.stenched && at.has(fx.mon.stenched)) side -= 2;     // (the stench's: Champions' 0x76)
        // A prayer helps its caster's side and hinders the other
        for (int i = 0; i < b.n; ++i) {
            const int k = find_aff(b.f[i], fx.prayer);
            if (k < 0 || !prayer_reaches(b, i, a)) continue;
            side += (b.f[i].aff[k][3] >> 4) == at.team() ? 1 : -1;
            break;
        }
        const bool sees = hasx(at, fx.mon.detect);
        if (fx.bestow && at.has(fx.bestow)) side -= 4;
        if (fx.blinded && at.has(fx.blinded)) side -= 4;
        if (fx.animals_blind && at.rec[0x11A] == 19 && tg.has(fx.animals_blind) && !sees) side -= 4;
        // Secret's program never applies these at the roll (its handlers 0x116CE
        // invisibility and 0x1105F Dispel Evil run in phases before the d20 is
        // rolled or at the holder's own turn - the d20 they lower is rolled
        // after): AD&D's only with the switch
        const bool at_roll = !fx.secret || rules::fix(rules::kFixSOwn);
        // (AD&D 1E Rules' Faerie Fire: the outline shows an invisible target - no -4; the originals keep it)
        const bool outlined = rules::adnd(rules::kAdndFaerie) && fx.faerie && tg.has(fx.faerie);
        if (at_roll && hasx(tg, fx.invisible) && !sees && !outlined) side -= 4;   // an invisible target
        if (at_roll && hasx(tg, fx.sp.evil_ward) && (at.rec[0x14B] & 1)) side -= 7;   // Dispel Evil against the evil
        // The races: dwarves +1 against orcs, gnomes +1 against their foes;
        // dwarves and gnomes -4 to be hit by giants and trolls of size 2,
        // gnomes by kobold-kind (type 1) of size 2
        if (b.tables && b.tables->by_name) {
            // Pool's by name (its ovr13 handlers): the target a man-sized
            // humanoid (type 1, size 1) named as a foe; giants: a humanoid
            // of size 2 attacking - the name compared that of the one the
            // defender fights (its target: the original's); bugbears and
            // gnolls (type 1) any size
            const Tables& tt = *b.tables;
            auto named = [&](const Rec& r, int from, int n) {
                uint8_t rec[16];
                r.read(rec, 0, 16);
                for (int k = from; k < from + n; ++k)
                    if (tt.foe_names[k][0] && tt.foe_names[k][0] < 16 && !memcmp(rec, tt.foe_names[k], tt.foe_names[k][0] + 1))
                        return true;
                return false;
            };
            if (hasx(at, fx.race.dwarf_orc) && tg.rec[0x11A] == 1 && tg.rec[kSize] == 1 && named(tg.rec, 4, 8)) ++side;
            if (hasx(at, fx.race.gnome_foe) && tg.rec[0x11A] == 1 && tg.rec[kSize] == 1 && named(tg.rec, 0, 4)) ++side;
            // (with the Dwarves' and Gnomes' Giants fix the attacker's own name against the five - OGRE, OGRE
            // LEADER, TROLL, FIRE GIANT, HILL GIANT; the original's three more rows are the turn-undead table's:
            // ovl12:11F9, poolrad-decomp - Tom, 2026-12-14)
            if (hasx(tg, fx.race.giants) && at.rec[0x11A] == 1 && (at.rec[kSize] & 0x7F) == 2) {
                if (rules::fix(rules::kFixPGiants) ? named(at.rec, 12, 5)
                                                   : tg.target >= 0 && tg.target < b.n && named(b.f[tg.target].rec, 12, 8))
                    side -= 4;
            }
            if (hasx(tg, fx.race.gnome_extra) && at.rec[0x11A] == 1) {
                uint8_t at_name[16];
                at.rec.read(at_name, 0, 16);
                for (const uint8_t* nm : tt.dodge_names)
                    if (nm[0] && nm[0] < 16 && !memcmp(at_name, nm, nm[0] + 1)) side -= 4;
            }
        } else if (fx.race.secret_flags) {
            // Secret's (GAME.OVR 0x11703 / 0x110A1, the attacker's phase):
            // dwarves +1 against flags 1 & 0x80, gnomes against flags 2 & 4
            if (hasx(at, fx.race.dwarf_orc) && (tg.rec[0x14B] & 0x80)) ++side;
            if (hasx(at, fx.race.gnome_foe) && (tg.flags2 & 4)) ++side;
            // Its dwarves' / gnomes' -4 against flags 1 & 4 / & 0x20 (handlers
            // 0x12269 / 0x1228E) come before the roll (phase 0xB, 0x16259) and
            // are lost: only with the rules fixes
            if (rules::fix(rules::kFixSOwn)) {
                if (hasx(tg, fx.race.giants) && (at.rec[0x14B] & 4)) side -= 4;
                if (hasx(tg, fx.race.gnome_extra) && (at.rec[0x14B] & 0x20)) side -= 4;
            }
        } else {
            if (hasx(at, fx.race.dwarf_orc) && (tg.rec[0x14B] & 4)) ++side;
            if (hasx(at, fx.race.gnome_foe) && (tg.rec[0x14B] & 2)) ++side;
            if ((at.rec[0xDE] & 0x7F) == 2) {
                if (hasx(tg, fx.race.giants) && (at.rec[0x11A] == 2 || at.rec[0x11A] == 10)) side -= 4;
                if (hasx(tg, fx.race.gnome_extra) && at.rec[0x11A] == 1) side -= 4;
            }
        }
        }   // (!qh)
        out.roll_mods = side - (at.team() ? b.to_hit_monsters : b.to_hit_party);
        if (!qh) {
        if (fx.blinded && tg.has(fx.blinded) && !coughing) ac -= 4;     // a blind target: easier (coughing: lost)
        // Darkness (R6, R14): a dancing target's AC 4 worse (0x76, ovr 0x1DB21);
        // a terrified attacker -2 to hit (0x78, ovr 0x1DBDF)
        if (fx.dk.dancing && tg.has(fx.dk.dancing)) ac -= 4;
        if (fx.dk.feared && at.has(fx.dk.feared)) side -= 2;
        if (fx.sp.shield && tg.has(fx.sp.shield) && ac < 0x39) ac = 0x39;   // Shield: AC 3 at worst
        if (hasx(tg, fx.items.barkskin_k)) ++ac;                     // (Death Knights' Barkskin: AC 1 better)
        // Faerie Fire: the stored AC + 2 (to AC 0 at most) - the original's
        // own rule, which makes the target harder to hit
        if (fx.faerie && tg.has(fx.faerie)) {
            // (Secret's handler, GAME.OVR 0x130DA: the target's AC 2 worse - easier to hit)
            if (fx.secret) ac -= 2;
            else ac = ac < 58 ? ac + 2 : 60;
        }
        }   // (!qh)
        // (protection from evil / good: the original's -2 to hit comes before
        // the roll and is lost; only the saves count. With the Game Fixes
        // the AD&D spell: an evil / good attacker -2 to hit one warded -
        // SPEC 12)
        if (rules::adnd(rules::kAdndProtEvil)) {
            const int al = at.rec[0x11B];
            bool warded = false;
            if ((al == 0 || al == 3 || al == 6) && (hasx(tg, fx.prot_good) || hasx(tg, fx.mon.prot_good_too))) warded = true;
            if (!warded && (al == 2 || al == 5 || al == 8)) {
                warded = hasx(tg, fx.prot_evil) || hasx(tg, fx.mon.prot_evil_near);
                for (int k = 0; !warded && fx.mon.prot_evil_near && k < b.n; ++k) {
                    const Fighter& o = b.f[k];
                    if (&o == &tg || !o.size || !tg.size || !o.has(fx.mon.prot_evil_near)) continue;
                    const int ddx = o.x - tg.x, ddy = o.y - tg.y;
                    warded = ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1;
                }
            }
            if (warded) side -= 2;
        }
        // Attacking makes them seen
        const int inv = find_aff(at, fx.invisible);
        if (inv >= 0) drop_aff(at, inv);
        // A helpless target: one cruel blow
        if (helpless(b, tg)) {
            out.slain = true;
            if (at.attacks[1] <= 0 && at.attacks[0] > 0) out.shots = 1;     // (the blow counts slot 1's)
            at.attacks[0] = at.attacks[1] = 0;
            Hit h;
            h.hit = true;
            h.damage = tg.hp() + 5;
            out.hits[out.n++] = h;
            out.any = true;
            out.down = damage(b, c, h.damage);
            return out;
        }
    }
    const uint8_t* item = blow_item(b, at, names);
    const int plus = item ? static_cast<int8_t>(item[0x32]) : 0;
    const bool armed = names && weapon(at, *names) >= 0;
    int hits1 = 0;                              // attack 1's hits (engulfing takes both)
    // The attacker's magic weapon against this kind of creature (its effect
    // while readied; the target's monster type 0x11A): Flame Tongue - trolls
    // +1, types 9 / 12 +2, the animated dead +3; Frost Brand - fire creatures
    // +3; Dragon Slayer - dragons +2 to hit, its own damage (coab's facts,
    // behaviour_facts.md items). To the roll (not a 1) and the damage.
    int wbonus = 0;
    bool slayer = false, flame = false, giant = false;
    if (b.fx) {
        const ItemFx& ix = b.fx->items;
        const int kind = tg.rec[0x11A];
        // (the Flame Tongue's blows are fire and magic, 9 - both games' handler
        // sets the damage kind: a troll it fells stays down)
        flame = ix.flame_tongue && at.has(ix.flame_tongue);
        if (flame) wbonus += kind == 10 ? 1 : (kind == 9 || kind == 12) ? 2 : kind == 4 ? 3 : 0;
        if (ix.frost_brand && at.has(ix.frost_brand) && kind == 8) wbonus += 3;
        if (ix.dragon_slayer && at.has(ix.dragon_slayer) && kind == 3) slayer = true;
        if (ix.giant_slayer && at.has(ix.giant_slayer) && (tg.flags2 & 1)) giant = true;
        if (ix.vs_undead && at.has(ix.vs_undead) && kind == 4) wbonus += 2;
    }
    for (int slot = 1; slot >= 0; --slot) {
        while (at.attacks[slot] > 0 && tg.up() && out.n < 8) {
            --at.attacks[slot];
            if (slot == 0) ++out.shots;
            if (at.blows < 255) ++at.blows;
            const int roll = d.roll(20, 1);
            // (a 1 misses before the hooks - 0x8461)
            const int q_hdmg = qh && roll > 1 ? queen_blow_self(b, a, c, names, d) : -1;
            const int extra = roll > 1 ? wbonus + (slayer ? 2 : 0) + (giant ? 1 : 0) : 0;
            bool hit = roll == 20 || (roll != 1 && roll + static_cast<int8_t>(at.rec[kHit]) + side + extra >= ac);
            if (qh) {
                // (the Dark Queen's 0x8461: a 1 misses; 20 counts 100; the hooks
                // change the roll - under 0 (or made 0xFF) a miss; then roll +
                // to-hit + side >= AC)
                const int r = static_cast<int8_t>((roll == 20 ? 100 : roll) + q_hook);
                hit = roll > 1 && !q_miss && r >= 0 && r + static_cast<int8_t>(at.rec[kHit]) + side + extra >= ac;
            }
            // (shown counted from THAC0 20: 60 - the to-hit value is the THAC0, 60 - the stored AC the AC)
            log_roll(c, RollKind::Hit, out.n, roll, static_cast<int8_t>(at.rec[kHit]) - 40 + side + q_hook + extra, ac - 40);
            // Blinking, once it has acted this round: not there to be hit
            // (Secret's 0x11C9D runs only at the blinker's own turn and for being
            // seen - never at the roll: AD&D's with the switch)
            if (!qh && b.fx && b.fx->blink && tg.has(b.fx->blink) && tg.delay == 0 && (!b.fx->secret || rules::fix(rules::kFixSOwn))) hit = false;
            // Displacement: the first attack (past a 1) on it this fight misses, even a 20
            if (b.fx && b.fx->items.displace && roll > 1 && !(b.fx->items.displace_unused && !rules::fix(rules::kFixSOwn))) {
                const int k = find_aff(tg, b.fx->items.displace);
                if (k >= 0 && !(tg.aff[k][3] & 0x10)) {
                    tg.aff[k][3] |= 0x10;
                    hit = false;
                }
            }
            Hit h;
            h.hit = hit;
            if (!hit) {
                out.hits[out.n++] = h;
                continue;
            }
            const int n = slot ? at.rec[kDice + 1] : dice1;
            const int s = slot ? at.rec[kSides + 1] : sides1;
            const int bo = slot ? static_cast<int8_t>(at.rec[kBonus + 1]) : bonus1;
            int nat = n && s ? d.roll(s, n) : 0;   // (the dice as they came up: the rolls shown)
            int dmg = nat + bo;
            // The Dark Queen's 0x83 with the Game Fixes (round 18; SPEC 12):
            // its handler's damage, which the original throws away
            if (q_hdmg >= 0 && rules::fix(rules::kFixQItemDmg)) dmg = q_hdmg;
            if (b.fx && b.fx->dk.kalistes && hasx(at, b.fx->dk.kalistes)) {
                dmg = kalistes_blow(at, d, dmg);
                if (at.blows >= 1 && at.blows <= 6) h.weapon = at.blows;
            }
            // (a terrified attacker: -2 damage, not under 0 - R14)
            if (b.fx && b.fx->dk.feared && at.has(b.fx->dk.feared)) dmg -= 2;
            // The Dark Queen under water: the party's effect 0x95 (put on at
            // the fight's set-up, DQK.EXE 0x2CDC3; its event-4 handler
            // 0x503A5), unless 0x96 - a weapon with a range does nothing, one
            // of a blow type other than 0 its damage / (the first blow's bonus
            // + 1: record 0x196 in the original's)
            if (b.underwater && at.member >= 0 && !at.has(0x96) && b.names && at.items) {
                const int w = weapon(at, *b.names);
                if (w >= 0) {
                    const items::TypeInfo& wt = b.names->type(at.items[w][0x2E]);
                    const int div = static_cast<int8_t>(at.rec[kBonus]) + 1;
                    if (wt.range > 1) dmg = 0;
                    else if (wt.blow != 0 && div != 0) dmg /= div;
                }
            }
            if (dmg < 0) dmg = 0;
            dmg *= times;
            // The magic weapon's own damage (a dragon slayer's: 3 x d12 + 4 + Strength's)
            dmg += wbonus;
            if (slayer) {
                nat = d.roll(12, 1);
                dmg = nat * 3 + 4 + rules::strength_damage(at.rec[0x125], at.rec[0x11], at.rec[0x1C]);
            }
            // Secret's giant slaying: 6d6 + Strength's (GAME.OVR 0x13162)
            if (giant) {
                nat = d.roll(6, 6);
                dmg = nat + rules::strength_damage(at.rec[0x125], at.rec[0x11], at.rec[0x1C]);
            }
            // A ranger against giants: their ranger level more
            // (Secret's only next to it: GAME.OVR 0x1427D, the distance at most 1)
            if (b.fx && hasx(at, b.fx->race.ranger_giant) && (tg.rec[0x14B] & 8) &&
                (!b.fx->race.secret_flags || adjacent(b, a, c)))
                dmg += at.rec[0x10D];
            // (Pool of Radiance with Paladins and Rangers on: by its ranger level, in melee, the giant class by name)
            if (b.fx && b.fx->race.pool_ranger && at.rec[0x10D] > 0 && classes::pool_classes() && adjacent(b, a, c) &&
                pool_giant_class(b, tg.rec))
                dmg += at.rec[0x10D];
            bool bane = false, bolt_bane = false;
            if (b.fx) {
                const MonFx& m = b.fx->mon;
                // Ray of Enfeeblement on the attacker: a quarter off (coab's
                // facts: three_quarters_damage, the attacker's checks first)
                if (b.fx->sp.enfeeble && at.has(b.fx->sp.enfeeble)) dmg -= dmg / 4;
                // The salamander's heat
                if (hasx(at, m.heat) && !hasx(tg, m.heat_proof[0]) && !hasx(tg, m.heat_proof[1]) &&
                    !hasx(tg, m.heat_proof[2]))
                    dmg += d.roll(6, 1);
                const Facts::GateFx& gw = b.fx->gw;
                // Gateway's (0x98, GAME.OVR 0x14FD8 - the attacker's list): half on
                // one whose armour has the Glacier's name word
                if (hasx(at, gw.glacier) && names) {
                    const int ar = items::readied_in(tg.items, tg.n_items, *names, items::kSlotArmour);
                    if (ar >= 0 && has_word(tg.items[ar], gw.glacier_word)) dmg /= 2;
                }
                // Secret: Mirror Image takes weapon blows too (its handler 0x11751 is
                // in the blow's damage phase 5, GAME.OVR 0x15098) - d(images + 1) over 1
                // (Gateway's too: 0x123FD)
                // (PoolRad's and Curse's handlers take a hit only while a spell is cast - ovl12:09C0, poolrad-decomp;
                // Curse GAME.OVR 0x10643 -, so their images never stop a blow; with the Mirror Image Blows fix a blow
                // too, d(images + 1) over 1, as Champions' and Death Knights' always - Tom, 2026-12-14 / 15)
                // (the Dark Queen's: blows too - DQK.EXE 0x4E410, in its blow event 5; mirror_blows)
                const bool spells_only = !b.fx->secret && !gw.mirror && !b.fx->mirror_blows;
                const bool pool_mirror = spells_only && rules::fix(rules::kFixPMirror);
                if ((b.fx->secret || gw.mirror || b.fx->mirror_blows || pool_mirror) && b.fx->mirror) {
                    const int mi = find_aff(tg, b.fx->mirror);
                    const int images = mi < 0 ? 0 : b.fx->mirror_plain ? tg.aff[mi][3] : tg.aff[mi][3] >> b.fx->mirror_shift;
                    if (mi >= 0 && d.roll(images + 1, 1) > 1) {
                        lose_image(b, tg, mi);
                        out.image[out.n] = true;
                        h.hit = false;
                        out.hits[out.n++] = h;
                        continue;
                    }
                }
                // The target's defences against a blow: missiles dodged
                const bool far = !adjacent(b, a, c);
                bool dodged = false;
                if (armed && far && hasx(tg, m.missile_proof) && item && plus == 0) dodged = true;
                if (!dodged && armed && far && hasx(tg, m.missile_dodge) && d.roll(100, 1) <= 60) dodged = true;
                // Gateway's giants (0x78): boulders dodged half the time
                if (!dodged && armed && far && hasx(tg, gw.boulder_dodge) && item &&
                    (item[0x2E] == gw.boulder[0] || item[0x2E] == gw.boulder[1]) && d.roll(100, 1) <= 50)
                    dodged = true;
                if (dodged) {
                    out.avoided[out.n] = true;
                    h.hit = false;
                    out.hits[out.n++] = h;
                    continue;
                }
                troll_hurt(tg, m);
                // Gateway's skeletons (0x73, GAME.OVR 0x144ED): half from a weapon
                // whose type's byte 7 is 0 or 1
                if (hasx(tg, gw.half_edged) && item && names && names->type(item[0x2E]).blow <= 1) dmg /= 2;
                if (hasx(tg, m.need_magic) && (!item || plus == 0) && (at.rec[0x74] > 0 || at.rec[kHd] < 4)) dmg = 0;
                // Gateway's undead (0x75, GAME.OVR 0x1459C): holy water 1d6 + 1
                const bool holy = gw.holy_water && item && item[0x2E] == gw.holy_water;
                if (hasx(tg, gw.holy) && holy) {
                    nat = d.roll(6, 1);
                    dmg = nat + 1;
                }
                // (Gateway's 0x3C, GAME.OVR 0x13127: holy water gets through)
                if (hasx(tg, m.stop_normal) && !holy) {
                    if (!item || plus <= 0) dmg = 0;
                    else if (plus <= 2) dmg /= 2;
                }
                if (hasx(tg, m.half)) dmg /= 2;
                // Secret's iron golem: a +3 weapon or better, else nothing (even a monster's blow);
                // Darkness's: +1 / +2 / +3, a monster's bare blow from (N - 1) x 2 + 5 Hit Dice
                auto plus_ok = [&](int need) {
                    if (item) return plus >= need;
                    return m.plus_hd && at.rec[0x74] == 0 && at.rec[kHd] >= (need - 1) * 2 + 5;
                };
                if (hasx(tg, m.need_plus3) && !plus_ok(3)) dmg = 0;
                if (hasx(tg, m.need_plus3m) && (!item || plus < 3) && (at.rec[0x74] > 0 || at.rec[kHd] < 4)) dmg = 0;
                // (the Dark Queen's 0xC5, DQK.EXE 0x52426: from next to it, no magic weapon - nothing)
                if (hasx(tg, m.q_blow_ward) && std::abs(at.x - tg.x) <= 1 && std::abs(at.y - tg.y) <= 1 && (!item || plus == 0))
                    dmg = 0;
                if (hasx(tg, m.need_plus2) && !plus_ok(2)) dmg = 0;
                {   // (Treasures' stone golem in stone: GAME.OVR 0x24E93 -> 0x21B83 with 2)
                    const int sk = m.stone_golem ? find_aff(tg, m.stone_golem) : -1;
                    if (sk >= 0 && tg.aff[sk][3] == 0xFF && !plus_ok(2)) dmg = 0;
                }
                if (hasx(tg, m.need_plus1) && !plus_ok(1)) dmg = 0;
                if (hasx(tg, m.half_under3) && item && plus < 3) dmg /= 2;
                if (hasx(tg, m.half_under4) && item && plus < 4) dmg /= 2;
                if (hasx(tg, m.half_pierce) && item && names && names->type(item[0x2E]).blow <= 1) dmg /= 2;
                if (hasx(tg, m.quarter_pierce) && item && names) {
                    if (names->type(item[0x2E]).blow <= 1) dmg /= 4;
                    if (names->type(item[0x2E]).flags & 0x10) dmg = 0;
                }
                if (hasx(tg, m.half_crush) && item && names && names->type(item[0x2E]).blow > 0x7F) dmg /= 2;
                // Secret's giant slug: a blunt weapon's blow (its type's byte 7 & 0x80) nothing
                if (hasx(tg, m.blunt_proof) && item && names && (names->type(item[0x2E]).blow & 0x80)) dmg = 0;
                if (hasx(tg, m.pierce_one) && item && names && names->type(item[0x2E]).blow == 1) dmg = 1;
                // Gateway's (0x97 / 0x99, GAME.OVR 0x14F82 / 0x15052 - the target's
                // list's last): twice from a weapon with that name word (a byte)
                // (Treasures' 0x88 / 0x8B, GAME.OVR 0x242BE / 0x2457B: a word)
                const int dbl_mask = gw.ways ? 0xFF : 0xFFFF;
                if (hasx(tg, gw.ice) && item && has_word(item, gw.ice_word)) dmg = (dmg * 2) & dbl_mask;
                if (hasx(tg, gw.stone) && item && has_word(item, gw.stone_word)) dmg = (dmg * 2) & dbl_mask;
                // Pool's undead: only magic (any plus) or silver hurts the
                // wight; the wraith takes half from +0 silver, nothing from
                // other +0 weapons or none; a flask of oil burns the mummy
                // (the blow's item, as blow_item: the arrows from a bow)
                const bool silver = item && m.silver_word && item[0x31] == m.silver_word;
                if (hasx(tg, m.silver_only) && !(item && (plus != 0 || silver))) dmg = 0;
                if (hasx(tg, m.silver_half) && (!item || plus == 0)) dmg = silver ? dmg / 2 : 0;
                if (hasx(tg, m.oil_bane) && item && m.oil_flask && item[0x2E] == m.oil_flask) {
                    dmg = d.roll(8, 3);
                    nat = dmg;
                }
                // (its handler: fire / magic blows a point more a die - the Flame Tongue's)
                else if (hasx(tg, m.oil_bane) && flame) dmg += n;
                // A blessed quarrel slays it outright
                if (hasx(tg, m.blessed_bane) && item && item[0x2E] == b.quarrel && m.blessed_word &&
                    item[0x31] == m.blessed_word)
                    bane = true;
                // Darkness's (0x52, ovr 0x1C994): a blessed bolt (its item type) slays it
                if (b.fx->dk.blessed && hasx(tg, b.fx->dk.blessed) && item && item[0x2E] == b.fx->dk.blessed_type)
                    bolt_bane = true;
            }
            // (the Dark Queen's mummy: magic fire a point more a die (0xA8 -
            // its flame weapons), a magic weapon half (0xA9); the Aurak in its
            // energy form: event 5's 0xA5 - none)
            // (the Dark Queen's Black Pudding: the armour it eats - the
            // items from the last, so each index stays good as they go)
            int8_t eaten[4];
            bool eaten_gone[4];
            int n_eaten = 0;
            if (b.fx && hasx(at, b.fx->q.dissolve) && tg.member >= 0 && tg.items && names) {
                for (int k = tg.n_items - 1; k >= 0 && n_eaten < 4; --k) {
                    uint8_t* it = tg.items[k];
                    if (!it[0x34] || names->type(it[0x2E]).slot != items::kSlotArmour) continue;
                    const int ty = it[0x2E];
                    const int floor = (ty == 0x23 || ty == 0x24 || ty == 0x26) ? -1 : 0;
                    const int pl = static_cast<int8_t>(it[0x32]);
                    eaten[n_eaten] = static_cast<int8_t>(k);
                    eaten_gone[n_eaten] = pl <= floor;
                    if (pl > floor) it[0x32] = static_cast<uint8_t>(pl - 1);
                    else it[0x34] = 0;          // (gone after the pages: taken off meanwhile)
                    ++n_eaten;
                }
                if (n_eaten) dmg = 0;
            }
            if (b.fx && flame && hasx(tg, b.fx->q.fire_dice)) dmg += n;
            if (b.fx && item && plus > 0 && hasx(tg, b.fx->q.magic_half)) dmg /= 2;
            // (the shambling mound's: a blow half - 0xAF; fire or cold half - 0xAE)
            if (b.fx && hasx(tg, b.fx->q.blow_half)) dmg /= 2;
            if (b.fx && hasx(tg, b.fx->q.no_blows)) dmg = 0;
            if (b.fx && flame && hasx(tg, b.fx->q.fire_cold)) dmg /= 2;
            if (b.fx && hasx(tg, b.fx->q.no_harm)) dmg = 0;
            h.damage = dmg;
            log_roll(c, RollKind::Damage, out.n, nat, dmg - nat, 0);
            out.any = true;
            if (slot == 0) ++hits1;
            // A flask of oil burns (Tom, 2026-10-12: "the flasks of oil should
            // do fire damage" - the originals made it a plain 2d6 blow): its
            // blow is fire, so a troll it brings down stays down
            // (Flasks of Oil, an Enhancement - Gateway's own rule whatever it says)
            const bool oil = item && names && names->oil() && item[0x2E] == names->oil() &&
                             (rules::enh(rules::kEnhOil) || (b.fx && b.fx->gw.oil_fire));
            const int blow_kind = oil ? 1 : flame ? 9 : 0;
            if (blow_kind) g_kind = blow_kind;
            if (bane) {
                tg.rec[kHp] = 0;
                tg.rec[kHealth] = party::Gone;
                fall(b, c);
                out.down = true;
            } else if (bolt_bane) {
                tg.rec[kHp] = 0;
                tg.rec[kHealth] = party::Dead;
                fall(b, c);
            } else if (damage(b, c, dmg)) {
                out.down = true;
                // (Gateway's boar back up at once)
                if (b.risen == c) {
                    add_event(out, c, tg.team() ? Ev::StandsUp : Ev::GetsUp);
                    b.risen = -1;
                }
            }
            if (blow_kind) g_kind = 0;
            out.hits[out.n++] = h;
            for (int k = 0; k < n_eaten; ++k)
                if (Event* e = add_event(out, a, eaten_gone[k] ? Ev::Dissolves : Ev::Dissolving, c)) e->amount = eaten[k];
            if (bolt_bane) add_event(out, c, Ev::SlainBolt);
            // Darkness's vorpal blow (0x73, ovr 0x1D8C0 - after attack 1's hit):
            // a d20 of 17 or more beheads it, but not one with flags 2 & 0x20
            // (on-hit: only after damage where the original asks it - round 17)
            const bool on_hit = b.fx && (!b.fx->hit_needs_damage || dmg > 0 || hasx(at, b.fx->hit_free));
            if (on_hit && slot == 0 && b.fx->dk.vorpal && hasx(at, b.fx->dk.vorpal) && tg.up() && d.roll(20, 1) >= 17 &&
                !(tg.flags2 & 0x20)) {
                tg.rec[kHp] = 0;
                tg.rec[kHealth] = party::Dead;
                fall(b, c);
                add_event(out, c, Ev::Beheaded);
            }
            // A fire shield: one hitting it from next to it takes twice the blow (magic)
            if (b.fx && dmg > 0 && hasx(tg, b.fx->sp.zap) && at.up() && adjacent(b, a, c)) {
                add_event(out, a, Ev::Zapped);
                // (magic: the attacker's magic resistance against it at the shield's caster's level - the zap's
                // byte, else its magic-user level, else 11 - Tom, 2026-12-16)
                Harm zh;
                zh.kind = 8;
                zh.spell = 0x55;
                zh.caster = c;
                {
                    const int zi = find_aff(tg, b.fx->sp.zap);
                    zh.level = zi >= 0 && tg.aff[zi][3] ? tg.aff[zi][3] : tg.rec[0x10E] ? tg.rec[0x10E] : 11;   // (a creature's own: 11, the rule's base)
                }
                bool dn = false;
                const int done = harm(b, a, (2 * dmg) & 0xFF, zh, d, &dn);
                g_kind = 0;
                Event* e = done > 0 ? add_event(out, a, Ev::Damage) : nullptr;
                if (e) {
                    e->amount = static_cast<int16_t>(done);
                    e->kind = 8;
                }
                if (dn) add_event(out, a, Ev::Down);
                if (!at.up()) break;
            }
            if (on_hit && tg.up()) after_hit(b, a, c, slot, roll, hits1, d, out);
            if (!at.up()) break;                // (the Dark Queen's Gas Spore spent by its touch)
            if (out.rake) {
                // Pool's tiger (its ovr14 routine): both claws hit - two
                // rakes of 2d4 at once (the attack made again with them)
                out.rake = false;
                const int keep[2] = {at.attacks[0], at.attacks[1]};
                const uint8_t keep_dice = at.rec[kDice + 1], keep_sides = at.rec[kSides + 1];
                at.attacks[0] = 0;
                at.attacks[1] = 2;
                at.rec[kDice + 1] = 2;
                at.rec[kSides + 1] = 4;
                const int logged = g_rolls ? g_rolls->n : 0;
                const Attack more = attack(b, a, c, names, d, from_behind);
                // (their rolls: numbered as their hits are below)
                for (int k = logged; g_rolls && k < g_rolls->n; ++k)
                    if (g_rolls->r[k].blow != 0xFF) g_rolls->r[k].blow = static_cast<uint8_t>(g_rolls->r[k].blow + out.n);
                at.attacks[0] = keep[0];
                at.attacks[1] = keep[1];
                at.rec[kDice + 1] = keep_dice;
                at.rec[kSides + 1] = keep_sides;
                const int base = out.n;
                for (int k = 0; k < more.n && out.n < 8; ++k) {
                    out.avoided[out.n] = more.avoided[k];
                    out.hits[out.n++] = more.hits[k];
                }
                for (int k = 0; k < more.n_ev && out.n_ev < 8; ++k) {
                    out.ev[out.n_ev] = more.ev[k];
                    if (out.ev[out.n_ev].hit >= 0) out.ev[out.n_ev].hit = static_cast<int8_t>(out.ev[out.n_ev].hit + base);
                    ++out.n_ev;
                }
                out.any = out.any || more.any;
                out.down = out.down || more.down;
            }
        }
    }
    return out;
}

namespace {
// The class a drained level comes off (the original's pick, its ovr13
// routine): the highest level, of those the one whose level needed the
// most experience (a later class on a tie); that experience in *exp
int drain_class(const Battle& b, const Rec& r, int32_t* exp)
{
    int best = 0, best_l = 0;
    int32_t best_e = 0;
    for (int k = 0; k < 8; ++k) {
        const int l = r[kLevels + k];
        if (l < best_l) continue;
        const int32_t e = l > 1 && l < 13 ? b.level_exp[k][l] : 0;
        if (e >= best_e || e == -1) {
            best = k;
            best_l = l;
            best_e = e;
        }
    }
    *exp = best_e;
    return best;
}
} // namespace

int (*g_dk_drain)(Battle& b, int c, int n) = nullptr;
int (*g_adnd_drain)(Battle& b, int c, int n) = nullptr;

void drain(Battle& b, int c, int n, Event* out, int cap, int* n_out, int hit)
{
    Fighter& f = b.f[c];
    const Rec r = f.rec;
    auto said = [&](Ev e, int amount) {
        if (!out || *n_out >= cap) return;
        Event& x = out[(*n_out)++];
        x = Event{};
        x.who = static_cast<uint8_t>(c);
        x.ev = e;
        x.hit = static_cast<int8_t>(hit);
        x.amount = static_cast<int16_t>(amount);
    };
    // Out (said whatever: the original's - the dead, stoned and gone stay so)
    auto put_down = [&](int status, Ev e) {
        said(e, 0);
        const int st = f.status();
        if (st == party::Stoned || st == party::Dead || st == party::Gone) return;
        r[kHealth] = static_cast<uint8_t>(status);
        r[kHp] = 0;
        fall(b, c);
    };
    if (g_dk_drain) {
        said(Ev::DkDrained, n);
        const int res = g_dk_drain(b, c, n);
        if (res == 2) put_down(party::Gone, Ev::DkDrainDies);
        else if (res == 1) put_down(party::Unconscious, Ev::DkDrainCollapses);
        return;
    }
    said(Ev::Drained, n);
    if (f.status() == party::Animated) {
        put_down(party::Gone, Ev::DeadForever);
        r[kHpMax] = 0;
        return;
    }
    // (the AD&D 1E rule's drain of a party member - g_adnd_drain: 2 gone, 1
    // no hit points left; PoolRad's consequences kept: dead forever, killed)
    if (g_adnd_drain && f.member >= 0) {
        if (f.status() == party::Gone) return;
        const int res = g_adnd_drain(b, c, n);
        if (res == 2) {
            put_down(party::Gone, Ev::DeadForever);
            r[kHpMax] = 0;
        } else if (r[kHp] == 0 && f.status() != party::Dead) {
            put_down(party::Dead, Ev::Killed);
        }
        return;
    }
    for (int k = 0; k < n; ++k) {
        if (f.status() == party::Gone) continue;
        if (rules::lost_levels(r[kDrained]) != r[kDrained]) r[kDrained] = r[kDrainedHp] = 0;
        ++r[kDrained];
        // A level's share of the hit points
        int sum = 0;
        for (int j = 0; j < 8; ++j) sum += r[kLevels + j];
        const int per = sum ? r[kHpMax] / sum : 0;
        for (int j = 0; j < per; ++j) {
            if (r[kHpMax]) --r[kHpMax];
            if (r[kHpRolled]) --r[kHpRolled];
            if (r[kHp]) --r[kHp];
            ++r[kDrainedHp];
        }
        int32_t e = 0;
        if (r[kHd] < 2) {
            put_down(party::Gone, Ev::DeadForever);
            r[kHpMax] = 0;
            const int cls = drain_class(b, r, &e);
            if (r[kLevels + cls] > 0 && n == 2) r[kLevels + cls] = 0;
        } else {
            const int cls = drain_class(b, r, &e);
            --r[kLevels + cls];
            if (r[kHp] == 0 && f.status() != party::Dead) put_down(party::Dead, Ev::Killed);
        }
        const int cls = drain_class(b, r, &e);
        r[kHd] = r[kLevels + cls];
        for (int j = 0; j < 4; ++j) r[kExp + j] = static_cast<uint8_t>(static_cast<uint32_t>(e) >> (8 * j));
    }
}

int turn_holds(Battle& b, int i, create::Dice& d, Event* out, int cap, int* bite, bool* go_on)
{
    *bite = -1;
    if (go_on) *go_on = false;
    if (!b.fx || i < 0 || i >= b.n) return 0;
    Fighter& f = b.f[i];
    const MonFx& m = b.fx->mon;
    int n = 0;
    auto ev = [&](int who, Ev e, int to = -1) -> Event* {
        if (n >= cap) return nullptr;
        Event& x = out[n++];
        x = Event{};
        x.who = static_cast<uint8_t>(who);
        x.ev = e;
        x.to = static_cast<int8_t>(to);
        return &x;
    };
    // The stirge: blood while both are in the fight and it isn't full
    // (Gateway's with the switch: its 0x96 never drinks in the original)
    const Facts::GateFx& gw = b.fx->gw;
    const bool gw_fix = rules::fix(rules::kFixGHolds) && gw.ways;
    const uint8_t suck = m.sucking ? m.sucking : gw_fix ? gw.sucking : 0;
    const int s = suck ? find_aff(f, suck) : -1;
    if (s >= 0) {
        const int v = f.aff[s][3];
        if (!f.up() || v >= b.n || !b.f[v].up()) {
            let_go(b, f, suck);
        } else {
            ev(i, m.sucking ? Ev::SucksBlood : Ev::DrainsBlood, v);
            set_actor(b, i);
            const int amount = d.roll(4, 1);
            const bool dn = damage(b, v, amount);
            Event* e = ev(v, Ev::Damage);
            if (e) e->amount = static_cast<int16_t>(amount);
            if (dn) ev(v, Ev::Down);
            const int k = find_aff(f, suck);
            if (k >= 0 && b.f[v].up()) {
                const int t = f.aff[k][1] | f.aff[k][2] << 8;
                if ((t >> 4) > amount) {
                    const int left = t - (amount << 4);
                    f.aff[k][1] = static_cast<uint8_t>(left);
                    f.aff[k][2] = static_cast<uint8_t>(left >> 8);
                } else {
                    let_go(b, f, suck);
                }
            } else if (k >= 0) {
                let_go(b, f, suck);
            }
        }
    }
    // Treasures' yetis (GAME.OVR 0x2538A, event 0xE): the one it holds
    // squeezed - its dice - and its turn is over
    for (int y = 0; y < 4; ++y) {
        const uint8_t id = y < 3 ? m.yeti[y] : m.crush;
        const int k = id && m.yeti_held ? find_aff(f, id) : -1;
        if (k < 0 || f.aff[k][3] == 0xFF || !f.up()) continue;
        const int v = f.aff[k][3];
        if (v >= b.n || !b.f[v].has(m.yeti_held) || !b.f[v].up()) continue;
        ev(i, y < 3 ? Ev::Squeezes : Ev::Crushing, v);
        set_actor(b, i);
        const int amount = y < 3 ? d.roll(m.yeti_dice[y][1], m.yeti_dice[y][0]) : m.crush_dmg;
        Harm h;
        bool dn = false;
        const int done = harm(b, v, amount, h, d, &dn);
        g_kind = 0;
        Event* e = ev(v, Ev::Damage);
        if (e) e->amount = static_cast<int16_t>(done);
        if (dn) ev(v, Ev::Down);
        return n;
    }
    // Gateway's squid with the switch: it squeezes the one it holds - two
    // of its handler's 1d2 (GAME.OVR 0x1ABA3, never reached in the original);
    // its turn goes on
    const int q = gw_fix && gw.constrict ? find_aff(f, gw.constrict) : -1;
    if (q >= 0) {
        const int v = f.aff[q][3];
        if (!f.up() || v >= b.n || !b.f[v].up()) {
            let_go(b, f, gw.constrict);
        } else {
            ev(i, Ev::Constricts, v);
            set_actor(b, i);
            const int amount = d.roll(2, 2);
            const bool dn = damage(b, v, amount);
            Event* e = ev(v, Ev::Damage);
            if (e) e->amount = static_cast<int16_t>(amount);
            if (dn) ev(v, Ev::Down);
            if (!b.f[v].up()) let_go(b, f, gw.constrict);
            if (go_on) *go_on = true;
        }
    }
    // The mantis: its bite on the one it holds
    const int h = m.holding ? find_aff(f, m.holding) : -1;
    if (h >= 0) {
        const int v = f.aff[h][3];
        if (!f.up() || v >= b.n || !b.f[v].up()) let_go(b, f, m.holding);
        else *bite = v;
    }
    return n;
}

Attack bite_attack(Battle& b, int a, int c, const items::Names* names, create::Dice& d)
{
    CYD_TEST_ACT(b, a, Bite, c, 0);
    Fighter& at = b.f[a];
    const int keep[2] = {at.attacks[0], at.attacks[1]};
    const uint8_t keep_dice = at.rec[kDice], keep_sides = at.rec[kSides];
    at.attacks[0] = 1;
    at.attacks[1] = 0;
    at.rec[kDice] = 3;
    at.rec[kSides] = 4;
    Attack out = attack(b, a, c, names, d, false);
    at.attacks[0] = keep[0];
    at.attacks[1] = keep[1];
    at.rec[kDice] = keep_dice;
    at.rec[kSides] = keep_sides;
    if (b.fx && !b.f[c].up()) let_go(b, at, b.fx->mon.holding);
    return out;
}

bool resists(Battle& b, int c, int effect, const Harm& h, create::Dice& d)
{
    if (!b.fx || c < 0 || c >= b.n) return false;
    const Fighter& f = b.f[c];
    const Facts& fx = *b.fx;
    const MonFx& m = fx.mon;
    const bool magic = effect != 0 || (h.kind & 8);
    if (effect && hasx(f, m.no_effects)) return true;      // (Treasures' 0x8E)
    if (effect && h.spell && h.spell != m.stone_spell && hasx(f, m.stone_golem)) return true;   // (its 0x93: events 6 / 9)
    // Gateway: Mirror Image first in its magic resistance list (0x1C, GAME.OVR
    // 0x123FD) - a hostile spell at picked creatures may take an image
    // ("lost an image"; the spell's effect cancelled)
    if (fx.gw.mirror && fx.mirror && h.spell > 0 && h.single && h.hostile) {
        const int mi = find_aff(f, fx.mirror);
        if (mi >= 0 && d.roll((f.aff[mi][3] >> 4) + 1, 1) > 1) {
            lose_image(b, b.f[c], mi);
            b.lost_image = c;
            return true;
        }
    }
    // An area spell's effect meets every image at once: all gone (the Area Spells Hit Images fix)
    if (fx.mirror && h.spell > 0 && !h.single && h.hostile && effect > 0 && rules::fix(rules::kFixAreaImages)) {
        const int ai = find_aff(f, fx.mirror);
        if (ai >= 0) {
            drop_aff(b.f[c], ai);
            b.images_gone = c;
        }
    }
    // Magic resistance by the caster's level (byte sums: a sum under 0 wraps
    // round to always resisted, as in the original - PoolRad's ovl12:2915,
    // poolrad-decomp; with the Magic Resistance fix the sum kept to 0 - 100,
    // as Curse's own program does - Tom, 2026-12-14)
    // (Darkness, Treasures and the Dark Queen: signed in their programs - no switch. PoolRad's own also takes the
    // level's part away - weak casters through more easily - against the AD&D rule; the fix adds it, as Curse's
    // and the rest's programs do)
    const bool mr_fix = rules::fix(rules::kFixMagicRes);
    auto mr_sum = [&](int v) { return mr_fix || fx.mr_signed ? (v < 0 ? 0 : v > 100 ? 100 : v) : v & 0xFF; };
    auto chance = [&](uint8_t type, int base) {
        if (!magic || !hasx(f, type)) return false;
        const int v = mr_sum(m.mr_low && !mr_fix ? base - (11 - h.level) * 5 : base + (11 - h.level) * 5);
        return d.roll(100, 1) <= v;
    };
    if (chance(m.mr50, 50) || chance(m.mr15, 15)) return true;
    // The record's own magic resistance (Secret GAME.OVR 0x35FCA and the later games' - Facts::rec_mr; Treasures'
    // never stops its caster's own spell, 0x3B5C8)
    // Confusion (0x52) and Cloudkill (0x5B): each original's routine leaves them going when the roll stops them
    // (Secret 0x36036, Darkness 0x31C7E, Treasures 0x3B628, Champions 0x3450E, Knights 0x30206, the Queen DQK.EXE
    // 0x7040: the spell kept, only its damage gone) - unless the Resist Confusion/Cloudkill fix
    if (magic && f.magic_res && !(fx.rec_mr == 4 && c == h.caster) &&
        d.roll(100, 1) <= mr_sum(f.magic_res + (11 - h.level) * 5) &&
        !(fx.rec_mr && (h.spell == 0x52 || h.spell == 0x5B) && !rules::fix(rules::kFixMrSpread)))
        return true;
    const bool sleep_charm = effect > 0 && ((m.sleep && effect == m.sleep) || (fx.charm && effect == fx.charm));
    const bool paralysis = effect > 0 && m.paralyzed && effect == m.paralyzed;
    if (hasx(f, m.elf_sleep) && sleep_charm && d.roll(100, 1) <= 90) return true;
    if (hasx(f, m.charm_sleep) && sleep_charm) return true;
    // Secret's Periapt of Health: immune to disease (AD&D's; its program's
    // handler does nothing - with the switch only)
    if (rules::fix(rules::kFixSOwn) && fx.items.no_disease && hasx(f, fx.items.no_disease) && effect > 0 &&
        (effect == fx.sp.ill || effect == fx.sp.weak || effect == fx.sp.sick))
        return true;
    // Darkness's 0x4C (GAME.OVR 0x1C661, phase 9): the disease does nothing (R14)
    if (fx.dk.no_disease && hasx(f, fx.dk.no_disease) && effect > 0 && effect == fx.dk.disease) return true;
    if (hasx(f, m.no_paralyze) && paralysis) return true;
    // (the Dark Queen's Aurak in its energy form: event 9's 0xA5 - nothing given)
    if (hasx(f, fx.q.no_harm) && effect > 0) return true;
    // (the Dark Queen's lists of effects not taken - event 9)
    for (const auto& r : fx.q.immune)
        if (r.type && effect > 0 && hasx(f, r.type))
            for (uint8_t e : r.eff)
                if (e && e == effect) return true;
    if (hasx(f, m.no_cold) && (h.kind & 2)) return true;
    if (hasx(f, m.no_fire) && (h.kind & 1)) return true;
    if (hasx(f, m.mind) && (sleep_charm || paralysis || (effect > 0 && m.poisoned && effect == m.poisoned))) return true;
    // Secret's: immune to fear; to poison and paralysis
    if (hasx(f, m.no_fear) && effect > 0 && fx.fear && effect == fx.fear) return true;
    if (hasx(f, m.no_poison) && (paralysis || (effect > 0 && m.poisoned && effect == m.poisoned))) return true;
    if (hasx(f, fx.race.halfelf) && sleep_charm && d.roll(100, 1) <= 30) return true;      // half-elves: 30%
    if (hasx(f, m.globe) && h.spell > 0 && h.spell_level < 4) return true;
    if (hasx(f, m.ward8) && h.spell > 0 && h.spell_level < 8) return true;
    // Secret's Globe of Invulnerability (0x39, GAME.OVR 0x123D3): up to the 4th level
    if (hasx(f, fx.globe_major) && h.spell > 0 && h.spell_level <= 4) return true;
    if (hasx(f, m.no_magic) && magic) return true;
    return false;
}


int harm(Battle& b, int c, int amount, const Harm& h, create::Dice& d, bool* down, bool* resisted)
{
    if (down) *down = false;
    if (resisted) *resisted = false;
    if (c < 0 || c >= b.n) return 0;
#ifdef CYD_TEST_HOOKS
    CYD_TEST_ACT(b, c, Harm, h.kind, amount);
    struct Told {
        const Battle& b;
        int c, kind, hp;
        ~Told() { if (g_act_hook) g_act_hook(b, c, TestAct::HarmEnd, kind, hp); }
    } told{b, c, h.kind, b.f[c].hp()};
#endif
    Fighter& f = b.f[c];
    g_b = &b;
    g_fx = b.fx;
    g_dice = &d;
    g_kind = h.kind;
    int dmg = amount;
    {
        // (the rolls shown: the amount as rolled, before the target's defences and save)
        const int nat = g_dmg_dice >= 0 ? g_dmg_dice : amount;
        g_dmg_dice = -1;
        log_roll(c, RollKind::Damage, 0xFF, nat, amount - nat, 0);
    }
    b.lost_image = -1;
    b.risen = -1;
    if (b.fx && f.up() && dmg > 0) {
        const MonFx& m = b.fx->mon;
        bool safe = false;
        // Mirror Image: a spell at picked creatures may take an image instead
        // (d(images + 1) over 1) - the effect's whole data byte counts down,
        // gone at 0 (the original's; weapons never meet the images)
        const int mi = b.fx->mirror && h.spell > 0 && h.single && (!b.fx->gw.mirror || h.hostile) ? find_aff(f, b.fx->mirror) : -1;
        const int images = mi < 0 ? 0 : b.fx->mirror_plain ? f.aff[mi][3] : f.aff[mi][3] >> b.fx->mirror_shift;
        if (mi >= 0 && d.roll(images + 1, 1) > 1) {
            b.lost_image = c;
            lose_image(b, f, mi);
            return 0;
        }
        // An area spell meets every image at once: all gone, the creature still harmed (Tom, 2026-12-16 - the
        // Area Spells Hit Images fix; the originals' images take spells at picked creatures only)
        if (b.fx->mirror && h.spell > 0 && !h.single && h.hostile && rules::fix(rules::kFixAreaImages)) {
            const int ai = find_aff(f, b.fx->mirror);
            if (ai >= 0) {
                drop_aff(f, ai);
                b.images_gone = c;
            }
        }
        // Shield: Magic Missile stopped
        if (b.fx->sp.shield && h.spell == 0x0F && f.has(b.fx->sp.shield)) safe = true;
        // (the Dark Queen's Aurak in its energy form: a spell's damage 0 -
        // event 6's 0xA5; the mummy: magic fire a point more a die - 0xA8)
        if (h.spell > 0 && hasx(f, b.fx->q.no_harm)) safe = true;
        if ((h.kind & 1) && (h.kind & 8) && hasx(f, b.fx->q.fire_dice)) dmg += h.dice;
        // (the shambling mound: fire or cold half; a save against spells made -
        // none, for a spell that can be saved against - 0x516FC)
        // (the round 22 sweep's: cold double / a fifth more, fire four fifths,
        // magic fire healing - events 6)
        if ((h.kind & 1) && hasx(f, m.half_fire)) dmg /= 2;
        if ((h.kind & 1) && hasx(f, m.fire_more)) dmg += dmg / 2;
        if (h.spell && h.spell != m.stone_spell && hasx(f, m.stone_golem)) dmg = 0;   // (Treasures' stone golem)
        if ((h.kind & 0x0F) && hasx(f, m.half_magic)) dmg /= 2;
        if ((h.kind & 4) && hasx(f, m.half_elec)) dmg /= 2;
        if ((h.kind & 2) && hasx(f, m.half_cold) && !((h.kind & 4) && m.half_cold == m.half_elec)) dmg /= 2;
        if ((h.kind & 2) && hasx(f, b.fx->q.cold_x2)) dmg *= 2;
        if ((h.kind & 2) && hasx(f, b.fx->q.cold_more)) dmg += dmg / 5;
        if ((h.kind & 1) && hasx(f, b.fx->q.fire_less)) dmg = dmg / 5 * 4;
        // (fire only: none, magic fire heals - the Queen's 0x87 DQK.EXE
        // 0x500B8, Death Knights' 0x4C GAME.OVR 0x1D840)
        if ((h.kind & 1) && hasx(f, b.fx->q.fire_heal)) {
            if (h.kind & 8) {
                const int hp = f.hp() + dmg;
                f.rec[kHp] = static_cast<uint8_t>(hp > f.hp_max() ? f.hp_max() : hp);
            }
            safe = true;
        }
        if ((h.kind & 3) && hasx(f, b.fx->q.fire_cold)) {
            if (saving_throw(f, 4, 0, d) && h.save >= 0) safe = true;
            else dmg /= 2;
        }
        // The target's resistances, in the original's order
        if (hasx(f, m.efreet) && (h.kind & 1)) {
            dmg -= h.dice;
            if (dmg < h.dice) dmg = h.dice;
        }
        if (hasx(f, m.resist_cold) && (h.kind & 2)) dmg /= 2;
        if (hasx(f, m.resist_fire) && (h.kind & 1)) dmg /= 2;
        // Secret's ring of fire resistance: fire without magic does nothing,
        // magic fire 2 a die less, at least 1 a die
        const uint8_t ring = b.fx->items.fire_ring;
        if (ring && hasx(f, ring) && (h.kind & 1)) {
            if (!(h.kind & 8)) safe = true;
            else dmg = fire_ring_damage(dmg, h.dice > 0 ? h.dice : 1);
        }
        if (hasx(f, m.oil_bane) && (h.kind & 9)) dmg += h.dice;    // (Pool's mummy: a point more a die)
        auto chance = [&](uint8_t type, int base) {
            // (every spell's damage, and any magic damage - per target, Tom 2026-12-16)
            if ((!(h.kind & 8) && h.spell <= 0) || !hasx(f, type)) return false;
            // (Pool's code takes the level's part away: weak casters get through more easily)
            const bool mr_fix = rules::fix(rules::kFixMagicRes);
            const int odds = m.mr_low && !mr_fix ? base - (11 - h.level) * 5 : base + (11 - h.level) * 5;
            // (a byte: a sum under 0 wraps round to always resisted - with the Magic Resistance fix, or a signed
            // program, kept to 0 - 100)
            const int v = mr_fix || b.fx->mr_signed ? (odds < 0 ? 0 : odds > 100 ? 100 : odds) : odds & 0xFF;
            return d.roll(100, 1) <= v;
        };
        if (chance(m.mr50, 50) || chance(m.mr15, 15)) safe = true;
        // The record's own magic resistance against damage (the originals' damage event runs it too): Tom's rule
        // (2026-12-16) - each target of a spell on its own, every spell's damage and any other magic damage with
        // a caster's level; never by the originals' carried affect byte (docs/TODO.md v0.280.0). Treasures' never
        // stops its caster's own spell.
        if (!safe && f.magic_res && b.fx->rec_mr && (h.spell || h.level > 0)) {
            const bool tested = (h.spell > 0 || (h.kind & 8)) && !(b.fx->rec_mr == 4 && c == h.caster);
            if (tested) {
                const int odds = f.magic_res + (11 - h.level) * 5;
                const int v = rules::fix(rules::kFixMagicRes) || b.fx->mr_signed ? (odds < 0 ? 0 : odds > 100 ? 100 : odds)
                                                                                 : odds & 0xFF;
                if (d.roll(100, 1) <= v) safe = true;
            }
        }
        if (hasx(f, m.no_fire) && (h.kind & 1)) safe = true;
        troll_hurt(f, m);
        if (hasx(f, m.no_cold) && (h.kind & 2)) safe = true;
        if (!safe && hasx(f, m.fire_cold) && (h.kind & 3)) {
            const bool saved = saving_throw(f, 4, 0, d);
            if (saved && h.on_save != 0) safe = true;
            else dmg /= 2;
        }
        if (hasx(f, m.absorb_elec) && (h.kind & 4)) {
            safe = true;
            d.roll(8, 1);                       // (rolled, not used)
            f.rec[kHp] = static_cast<uint8_t>(f.rec[kHp] + 8);
        }
        // Secret's iron golem (GAME.OVR 0x13354): fire and magic heals it by
        // the damage (to its maximum), electricity slows it 3 rounds; no
        // damage of any kind
        if (hasx(f, m.golem)) {
            if ((h.kind & 1) && (h.kind & 8)) {
                const int hp = f.hp() + dmg;
                f.rec[kHp] = static_cast<uint8_t>(hp > f.hp_max() ? f.hp_max() : hp);
            } else if ((h.kind & 4) && b.fx->slow) {
                give_aff(f, b.fx->slow, 3, 0xFF, false);
            }
            safe = true;
        }
        // Secret's dragons: no damage from breath (GAME.OVR 0x1310F)
        if (hasx(f, m.no_breath) && (h.kind & 0x20)) safe = true;
        if (hasx(f, m.no_magic) && (h.kind & 8)) safe = true;
        if (hasx(f, m.death_ward) && (h.kind & 0x40)) safe = true;
        if (hasx(f, m.no_elec) && (h.kind & 4)) safe = true;
        if (hasx(f, m.globe) && h.spell > 0 && h.spell_level < 4) safe = true;
        if (hasx(f, m.ward8) && h.spell > 0 && h.spell_level < 8) safe = true;
        if (b.fx && hasx(f, b.fx->globe_major) && h.spell > 0 && h.spell_level <= 4) safe = true;
        if (safe) {
            dmg = 0;
            if (resisted) *resisted = true;
        }
    }
    bool saved = false;
    const int save_more = b.fx && (h.kind & 1) && hasx(f, b.fx->q.fire_less) ? 4 : 0;   // (0xCD's event 0xC)
    if (dmg > 0 && h.save >= 0 && h.on_save && saving_throw(f, h.save, h.bonus + save_more, d)) {
        saved = true;
        if (h.on_save == 1) dmg = 0;
        else if (h.on_save == 2) dmg /= 2;
    }
    // Not saved: the fire shields double fire (hot) / cold (cold)
    if (!saved && dmg > 0 && b.fx) {
        if ((h.kind & 1) && hasx(f, b.fx->sp.hot)) dmg *= 2;
        else if ((h.kind & 2) && hasx(f, b.fx->sp.cold)) dmg *= 2;
    }
    if (dmg > 0) {
        const bool dn = damage(b, c, dmg);
        if (down) *down = dn;
    }
    g_kind = 0;                         // (the kind is this harm's only: later saves don't see it)
    return dmg;
}

bool can_backstab(const Battle& b, int a, int c, const items::Names* names)
{
    const Fighter& at = b.f[a];
    const Fighter& tg = b.f[c];
    // (man-sized or smaller: the size byte without its top bit 1 or less - the original's test)
    if (!at.rec[kThiefLevel] || tg.received < 2 || (tg.rec[kSize] & 0x7F) > 1) return false;
    if (direction(at.x, at.y, tg.x, tg.y) != tg.facing) return false;
    if (names && b.fx) {
        const int w = weapon(at, *names);
        if (w >= 0) {
            bool ok = false;
            for (uint8_t t : b.fx->backstab_weapons)
                if (t && at.items[w][0x2E] == t) ok = true;
            if (!ok) return false;
        }
        // (Pool: no body armour but leather)
        if (b.fx->backstab_armour) {
            const int ar = items::readied_in(at.items, at.n_items, *names, items::kSlotArmour);
            if (ar >= 0 && at.items[ar][0x2E] != b.fx->backstab_armour) return false;
        }
    }
    return true;
}

bool free_attack_ok(const Battle& b, const Tables& t, int e, int mover)
{
    const Fighter& en = b.f[e];
    const Fighter& m = b.f[mover];
    if (helpless(b, en) || stunned(b, en) || !range(b, t, e, mover, false, nullptr)) return false;
    // (one with the Dragon Slayer's or the Robe of Vermin's effect never - the
    // original's; Pool's code asks the same of its stirge drinking and its
    // mantis holding on: those never)
    if (b.fx && (hasx(en, b.fx->items.dragon_slayer) || hasx(en, b.fx->items.vermin) ||
                 hasx(en, b.fx->mon.sucking) || hasx(en, b.fx->mon.holding)))
        return false;
    if (en.delay > 0 || en.received == 0) return true;
    const int dir = direction(en.x, en.y, m.x, m.y);
    if (dir > 7) return true;
    int off = (dir - en.facing) & 7;
    if (off > 4) off = 8 - off;
    return off <= 2;
}

int sweep(const Battle& b, int a, int target, int* out, int cap)
{
    const Fighter& at = b.f[a];
    // The sweep count: the attack level (record 0xDD - the fighter level of
    // a character or a monster of a race, else 1; coab reclac_player_values)
    const int level = at.rec[0xDD];
    if (level <= 0 || at.swept || at.attacks[0] >= level) return 0;
    const Fighter& tg = b.f[target];
    if (tg.rec[kHd] != 0 || !adjacent(b, a, target)) return 0;
    int n = 0;
    out[n++] = target;
    int all = 1;
    for (int i = 0; i < b.n; ++i) {
        const Fighter& o = b.f[i];
        if (i == target || !o.up() || !o.size || o.team() == at.team() || o.rec[kHd] != 0 || !adjacent(b, a, i)) continue;
        ++all;
        if (n < level && n < cap) out[n++] = i;
    }
    return all > at.attacks[0] ? n : 0;
}

int weapon(const Fighter& f, const items::Names& names)
{
    // (the last readied one: the original's recalculation puts each readied
    // item in its slot in turn - coab reclac_player_values, rules::recalc -
    // so a monster's record with two readied, Gateway's gnolls' long sword
    // and short bow, fights with the bow)
    int w = -1;
    for (int i = 0; f.items && i < f.n_items; ++i)
        if (f.items[i][0x34] && names.type(f.items[i][0x2E]).slot == items::kSlotWeapon) w = i;
    return w;
}

int missile(const Battle& b, const Fighter& f, int* ammo)
{
    *ammo = -1;
    if (!b.names) return 0;
    if (b.underwater) return 0;         // (the Dark Queen: nothing shoots under water - DQK.EXE 0x24CA1)
    if (b.gw_water) return 0;           // (Gateway's: GAME.OVR 0x42318)
    const int w = weapon(f, *b.names);
    if (w < 0) return 0;
    const items::TypeInfo& ti = b.names->type(f.items[w][0x2E]);
    if (ti.range <= 1) return 0;
    if (ti.flags & 0x81) {
        // A launcher: its readied arrows / quarrels
        for (int k = 0; k < f.n_items; ++k) {
            const int ty = f.items[k][0x2E];
            if (!f.items[k][0x34]) continue;
            if (((ti.flags & 0x01) && ty == b.arrow) || ((ti.flags & 0x80) && ty == b.quarrel)) *ammo = k;
        }
        if (*ammo < 0) return 0;
    } else if (ti.flags & 0x10) {
        *ammo = w;                                   // thrown: the weapon goes
    }                                                // (else it shoots without ammunition: a sling)
    return ti.range - 1 > 1 ? ti.range - 1 : 1;
}

int money_exp(const int m[7], int plat_xp)
{
    // Each kind on its own, the divisions rounded down one by one (the
    // listing's calc_battle_exp, ovr006:0248-02D9: the pool's copper / 200,
    // silver / 20, electrum / 2, gold, platinum x 5, gems x 250, jewellery x 2200)
    return static_cast<int>(m[0] / 200L + m[1] / 20L + m[2] / 2L + m[3] + static_cast<long>(plat_xp) * m[4] + 250L * m[5] + 2200L * m[6]);
}

int award(Battle& b, int total, bool give)
{
    // The share: among those still in the fight and not animated dead (the
    // original's calc_battle_exp divides by the party less its count kept in
    // sub_2D556, which counts the members out of the fight (in_combat 0) OR
    // animated - the listing at ovr006:06D5-06E8, before the fallen are put
    // back on their feet); those out of the fight get none
    int members = 0;
    for (int i = 0; i < b.party_size; ++i)
        if (b.f[i].up() && b.f[i].status() != party::Animated) ++members;
    if (!members) return 0;
    const int share = total / members;
    for (int i = 0; give && i < b.party_size; ++i) {
        Fighter& f = b.f[i];
        if (!f.up() || f.status() == party::Animated) continue;
        const Rec r = f.rec;
        int add = share;
        const int str = r[0x11], in = r[0x13], wis = r[0x15], dex = r[0x17];
        int classes = 0;
        for (int k = 0; k < 8; ++k)
            if (r[0x109 + k]) ++classes;
        switch (r[0x75]) {
        case 0: if (wis >= (b.fx && b.fx->cleric_xp_wis && !rules::fix(rules::kFixClericXp) ? b.fx->cleric_xp_wis : 16)) add += share / 10; break;
        case 2: if (str > 15) add += share / 10; break;
        case 3: if (str > 15 && wis > 15) add += share / 10; break;
        case 4: if (str > 15 && in > 15 && wis > 15) add += share / 10; break;
        case 5: if (in > 15) add += share / 10; break;
        case 6: if (dex > 15) add += share / 10; break;
        default:
            if (r[0x75] >= 8 && classes > 1) add = share / classes;
            break;
        }
        uint32_t e = r[0x127] | r[0x128] << 8 | r[0x129] << 16 | static_cast<uint32_t>(r[0x12A]) << 24;
        e = party::exp_plus(e, static_cast<uint32_t>(add > 0 ? add : 0));
        for (int k = 0; k < 4; ++k) f.rec[0x127 + k] = static_cast<uint8_t>(e >> (8 * k));
    }
    return share;
}

int standing(const Battle& b, int team)
{
    int n = 0;
    for (int i = 0; i < b.n; ++i)
        if (!b.f[i].gone && b.f[i].up() && b.f[i].size && (b.f[i].team() ? 1 : 0) == team) ++n;
    return n;
}

bool anyone_dying(const Battle& b)
{
    for (int i = 0; i < b.party_size; ++i)
        if (b.f[i].status() == party::Dying) return true;
    return false;
}

int bandage(Battle& b)
{
    for (int i = 0; i < b.party_size; ++i)
        if (b.f[i].status() == party::Dying) {
            b.f[i].rec[kHealth] = party::Unconscious;
            b.f[i].bleeding = 0;
            return i;
        }
    return -1;
}

bool end_round(Battle& b)
{
    ++b.round;
    // The enemies' health
    long now = 0, most = 0;
    for (int i = 0; i < b.n; ++i) {
        const Fighter& f = b.f[i];
        if (!f.team() || f.gone) continue;
        most += f.rec[kHpMax];
        if (f.up()) now += f.rec[kHp];
    }
    b.enemy_health = most ? static_cast<int>(20 * now / most) * 5 : 0;
    // Bleeding
    for (int i = 0; i < b.n; ++i) {
        Fighter& f = b.f[i];
        if (f.status() != party::Dying) continue;
        if (++f.bleeding > 9) f.rec[kHealth] = party::Dead;
    }
    return standing(b, 0) == 0 || standing(b, 1) == 0 || b.round >= b.no_action;
}

namespace {

bool seen_enemy(const Battle& b, int i, int c)
{
    const int my = b.f[i].team() ? 1 : 0;
    return c >= 0 && c < b.n && b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) != my && !hidden(b, i, c);
}

// The computer's target: kept while it's an enemy in sight, else one in
// sight at random, else the nearest (walls or not); -1 none
int pick_target(Battle& b, const Tables& t, int i, create::Dice& d)
{
    Fighter& f = b.f[i];
    // Champions' taunted (a kender's Yell; its GAME.OVR 0x18E07): the kender
    // who yelled is the target while it can fight
    if (b.fx && b.fx->taunted && b.taunter >= 0 && b.taunter < b.n && hasx(f, b.fx->taunted) &&
        seen_enemy(b, i, b.taunter)) {
        f.target = static_cast<int16_t>(b.taunter);
        return f.target;
    }
    if (seen_enemy(b, i, f.target) && range(b, t, i, f.target, false, nullptr)) return f.target;
    f.target = -1;
    int cand[kMaxFighters], n = 0;
    for (int c = 0; c < b.n; ++c)
        if (seen_enemy(b, i, c) && range(b, t, i, c, false, nullptr)) cand[n++] = c;
    if (n) f.target = cand[d.roll(n, 1) - 1];
    if (f.target < 0) {
        int best = 9999;
        for (int c = 0; c < b.n; ++c) {
            int sq;
            if (!seen_enemy(b, i, c)) continue;
            range(b, t, i, c, true, &sq);
            if (sq < best) {
                best = sq;
                f.target = c;
            }
        }
    }
    return f.target;
}

} // namespace

int taunt(Battle& b, int kender, create::Dice& d, int* out, int cap)
{
    if (kender >= 0 && kender < b.n) CYD_TEST_ACT(b, kender, Taunt, -1, 0);
    int n = 0;
    if (!b.fx || !b.fx->taunted || kender < 0 || kender >= b.n) return 0;
    b.taunter = kender;
    const int side = b.f[kender].team() ? 1 : 0;
    for (int c = 0; c < b.n; ++c) {
        Fighter& f = b.f[c];
        // (okay, Intelligence over 3, the other side, not held, no save
        // against spells - round 19: the held list (Facts::held) is asked
        // before the save in all three Yells: Champions GAME.OVR 0x34027
        // (0xE6:0x3E), Death Knights 0x2FD1D (0xCF:0x48), the Dark Queen
        // DQK.EXE 0x6D43 (0x77E:0xA19))
        if (!f.size || !f.up() || f.status() != 0 || f.rec[0x13] <= 3 || (f.team() ? 1 : 0) == side) continue;
        bool held = false;
        for (uint8_t h : b.fx->held) held = held || (h && h != b.fx->yell_unheld && f.has(h));
        if (held) continue;
        if (saving_throw(f, 4, 0, d)) continue;
        give_aff(f, b.fx->taunted, 0, 0xFF, false);
        if (n < cap) out[n++] = c;
    }
    return n;
}

namespace {
// The computer's step in the DAX games (Champions round 11, the others round
// 15 - tools/devkit/oracles/aistep.py; e.g. Curse GAME.OVR 0xC40C / its try
// 0xC176, the rows DS 0x2B8): the five directions of its mood's row (combat
// byte 0x15 - Darkness-type 0x14; rows 1-6, columns 1-5) added to its way -
// to the target, or fleeing (a d2 for the mood, each step) from the party's
// facing (b.flee_dir) - the first it can take (step_fits, cloud_ok); no
// "not further away" test. Fleeing, a column off the field's edge takes it
// off. None, or the one back the way it came last: the count of such goes
// up and the mood turns to the next row (m % 6 + 1); the second time its
// target is dropped and another looked for (Curse 0xC6E3: the finder with
// range 0xFF; none - it guards, 0xCC32), the third ends its moving; with
// none found the moving ends there. Returns false when a fleeing one's run
// is over (moves 0): its turn goes on as the engine's (attack or guard)
bool step_fits(const Battle& b, const Tables& t, int i, int dir, int cost)
{
    const Fighter& f = b.f[i];
    if (cost == 0xFF) return false;
    if (!t.step_pool) return cost < f.moves;                // (the try: cost < moves, strictly)
    // PoolRad's (0xB2C7): the ground's own value < the moves, then the cost within them
    return cost / (dir % 2 ? 3 : 2) < f.moves && cost <= f.moves;
}

} // namespace

bool cloud_ok(const Battle& b, const Tables& t, Fighter& f, int x, int y, create::Dice& d)
{
    const uint8_t g = b.ground[y][x];
    for (const StepCloud& c : t.clouds) {
        if (!c.kind) continue;
        const uint8_t cg = c.kind == 1 ? cloud_g(b) : c.kind == 2 ? poison_g(b) : !b.fx ? 0
                           : c.kind == 4 ? b.fx->acid_ground : b.fx->dk.knives;
        if (!cg || g != cg) continue;
        if (c.hd7 && f.rec[0xE5] >= 7) return true;
        bool ok = (c.driven && f.driven) || (c.flags2 && (f.flags2 & c.flags2));
        for (int k = 0; k < 6 && c.eff[k] && !ok; ++k) ok = f.has(c.eff[k]);
        if (!ok && c.save) ok = saving_throw(f, 0, 0, d);
        return ok;
    }
    return true;
}


// The DAX games' target finder (range 0xFF, second argument 1, third 0;
// rounds 16 / 17 - tools/devkit/oracles/finder.py, turnfind.py): the AI
// loop's at each step of its turn (Curse GAME.OVR 0xBC36 ...), the turn's
// first (Darkness-type, Death Knights) and the second step back's (0xC6DA
// ...). Curse 0x171AC: its target kept when it is of the other side, on the
// field and seen (0x144AB) - no range, no sight line; else pass 1: the list
// of the other side in a sight line (the map scan, walls counted), up to 20
// random picks - one seen taken, one not struck off, a pick already struck
// spends its try, none left ends the pass (Darkness / Treasures, 0x22191 /
// 0x2A422: one random place, then the list in order from there, round, as
// many as it holds); pass 2 - the list made again with the walls passed over
// (map +6) and its random pick taken, seen or not. Champions (0x18D09): on a
// pass's first try one taunted (0x5B) takes the list's first entry without a
// roll when that is the kender who yelled
int finder_any(Battle& b, const Tables& t, int i, create::Dice& d)
{
    Fighter& f = b.f[i];
    if (seen_enemy(b, i, f.target)) return f.target;
    f.target = -1;
    const int my = f.team() ? 1 : 0;
    int list[kMaxFighters], n = 0;
    auto build = [&](bool ignore_walls) {
        n = 0;
        for (int c = 0; c < b.n && n < kMaxFighters; ++c)
            if (b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) != my && range(b, t, i, c, ignore_walls, nullptr))
                list[n++] = c;
    };
    auto take = [&](int c) {
        f.target = static_cast<int16_t>(c);
        return c;
    };
    const bool taunted = b.fx && b.fx->taunted && f.has(b.fx->taunted) && b.taunter >= 0;
    if (t.finder_queen) {
        // The Dark Queen (round 18; DQK.EXE 0x28AFE, its list 0x24550): a
        // taunted (0x8C) one's list has the kender who yelled moved to its
        // first place; in each pass a roll before the tries (its first pick,
        // rolled again at each try), as many tries as the list holds; the
        // kender first in it taken without a roll only at a try with 0x13
        // left (a list of 20); a pick already struck spends its try, one
        // seen is taken, one not struck (none left: the pass over); pass 2
        // over walls takes its first pick, seen or not
        for (int pass = 0; pass < 2; ++pass) {
            build(pass == 1);
            if (taunted)
                for (int k = 1; k < n; ++k)
                    if (list[k] == b.taunter) {
                        list[k] = list[0];
                        list[0] = b.taunter;
                        break;
                    }
            if (!n) continue;
            (void)d.roll(n, 1);
            int left = n;
            for (int tries = n; tries > 0 && left > 0;) {
                --tries;
                const int k = taunted && tries == 0x13 && list[0] == b.taunter ? 0 : d.roll(n, 1) - 1;
                if (list[k] < 0) continue;
                if (pass == 1 || seen_enemy(b, i, list[k])) return take(list[k]);
                list[k] = -1;
                --left;
            }
        }
        return -1;
    }
    build(false);
    if (t.finder_scan) {
        if (n) {
            int k = d.roll(n, 1) - 1;
            for (int left = n; left > 0; --left, k = (k + 1) % n)
                if (seen_enemy(b, i, list[k])) return take(list[k]);
        }
    } else {
        int left = n;
        for (int tries = 20; tries > 0 && left > 0; --tries) {
            const int k = taunted && tries == 20 && list[0] == b.taunter ? 0 : d.roll(n, 1) - 1;
            if (list[k] < 0) continue;
            if (seen_enemy(b, i, list[k])) return take(list[k]);
            list[k] = -1;
            --left;
        }
    }
    build(true);
    if (!n) return -1;
    if (!t.finder_scan && taunted && list[0] == b.taunter) return take(list[0]);
    return take(list[d.roll(n, 1) - 1]);
}

bool guard_takes(const Battle& b, const Tables& t, int i)
{
    const Fighter& f = b.f[i];
    if (!t.mood_known && !t.finder_queen) return true;
    // (Curse 0xCC32: 0xED:0x3E - any of DS 0x27CC's four, the held list
    // (Death Knights' three: not the snake's charm, whose holder has no
    // turn); 0xED:0xE3 - the readied weapon's type, range byte over 1; the
    // moves byte 0 - all three: 0xED:0xC0, the turn over; else 0xED:0xC5,
    // the same and the guard byte set; the Dark Queen's 0x2EDFC: DS 0x6313's
    // four, 0x2488F the weapon's range over 1, the moves word 0)
    if (f.moves == 0 || helpless(b, f)) return false;
    if (b.names && f.items) {
        const int w = weapon(f, *b.names);
        if (w >= 0 && b.names->type(f.items[w][0x2E]).range > 1) return false;
    }
    return true;
}

namespace {
// The step routine's NPC test (Tables::step_npc; round 19): a d100 for one
// whose control byte has 0x80 - on the party's side, under the party's
// health figure with the morale routine's last figure added: no step
bool npc_holds(Battle& b, const Tables& t, int i, create::Dice& d)
{
    const Fighter& f = b.f[i];
    if (!t.step_npc || f.rec[kControl] < 0x80) return false;
    const int r = d.roll(100, 1);
    return !f.team() && r + b.morale_fig < b.enemy_health;
}

// The step routine's magic-user (Tables::mage_rule; round 19): class 5 not
// running - with no armour readied (rules 1, 3, 4) or always (rule 2).
// Returns 0 (steps as any), 1 (no step: the guard routine) or 2 (Gateway:
// the way turned round)
int mage_holds(const Battle& b, const Tables& t, int i)
{
    const Fighter& f = b.f[i];
    if (t.mage_rule == 0 || f.rec[0x75] != 5) return 0;
    if (t.mage_rule == 2) return 1;
    if (b.names && f.items)
        for (int k = 0; k < f.n_items; ++k)
            if (f.items[k][0x34] && b.names->type(f.items[k][0x2E]).slot == items::kSlotArmour) return 0;
    if (t.mage_rule == 4) {
        // (Secret 0x164:0x57: a human whose first class's level is past
        // its former one - record 0xEF, here 0xE6 - steps)
        int k = 0;
        while (k < 6 && f.rec[0x109 + k] == 0) ++k;
        const int lv = f.rec[0x74] == 7 && k < 6 ? f.rec[0x109 + k] : 0;
        return static_cast<int8_t>(lv) > static_cast<int8_t>(f.rec[0xE6]) ? 0 : 1;
    }
    if (t.mage_rule == 3) {
        // (Gateway 0xFE:0xBB: its target's distance, the scan's length / 2
        // over walls)
        int sq = 0;
        if (f.target >= 0) range(b, t, i, f.target, true, &sq);
        return sq <= 1 ? 1 : sq <= 3 ? 2 : 0;
    }
    return 1;
}

bool mood_step(Battle& b, const Tables& t, int i, int base, create::Dice& d, Plan& p, bool fleeing)
{
    Fighter& f = b.f[i];
    const int m = f.ai_mood <= 6 ? f.ai_mood : 0;
    int dir = -1;
    for (int col = 1; col <= 5 && dir < 0; ++col) {
        const int dd = (t.mood[m * 5 + col] + base) & 7;
        bool edge;
        const int cost = step_cost(b, t, i, dd, &edge, nullptr);
        if (edge && fleeing) {
            p.act = Act::Flee;
            return true;
        }
        if (!step_fits(b, t, i, dd, cost)) continue;
        if (!cloud_ok(b, t, f, f.x + kDx[dd], f.y + kDy[dd], d)) continue;
        dir = dd;
    }
    if (dir < 0 || (f.flee_last < 8 && ((dir + 4) & 7) == f.flee_last)) {
        f.ai_mood = static_cast<uint8_t>(f.ai_mood % 6 + 1);
        ++f.flee_back;
        if (f.flee_back > 1) f.target = -1;
        bool done = dir < 0 || f.flee_back > 2;
        if (!done && f.flee_back == 2 && finder_any(b, t, i, d) < 0) done = true;     // (none: 0xCC32, it guards)
        if (done) {
            f.moves = 0;
            if (fleeing) return false;
            p.act = Act::Guard;
            return true;
        }
    }
    f.flee_last = static_cast<uint8_t>(dir);
    p.act = Act::Step;
    p.dir = dir;
    return true;
}
} // namespace

Plan think(Battle& b, const Tables& t, int i, create::Dice& d)
{
    Plan p;
    Fighter& f = b.f[i];
    if (!f.up() || !f.size || f.delay <= 0) return p;
    const int my = f.team() ? 1 : 0;
    auto enemy = [&](int c) { return seen_enemy(b, i, c); };
    // Quick Actions (Tom, 2026-11-09): the player's switches for one of its
    // own Quick characters (kComputer for everyone else: as the games)
    const bool melee_ok = (f.qa & quickacts::kMelee) != 0;
    // (a flask of oil held is an item to Quick Actions - Tom, 2026-11-25: thrown
    // with Items ticked, Missile or not; not with Items unticked)
    const int held_w = b.names && f.items ? weapon(f, *b.names) : -1;
    const bool oil_held = held_w >= 0 && b.names->oil() && f.items[held_w][0x2E] == b.names->oil() && f.qa_own;
    const bool missile_ok = oil_held ? (f.qa & quickacts::kItems) != 0 : (f.qa & quickacts::kMissile) != 0;
    if (f.fleeing && f.moves == 1) {
        // (half a square left: it guards - coab's moralFailureEscape, its
        // move / 2 = 0 -> TryGuarding)
        p.act = Act::Guard;
        return p;
    }
    if (f.fleeing && f.moves >= 2 && t.mood_known && b.flee_dir >= 0) {
        // The DAX games (round 15; Curse GAME.OVR 0xC538): a d2 for its mood,
        // the way from the party's facing (+ 4 for the party's own), its row
        // - after the NPC test (round 19)
        if (npc_holds(b, t, i, d)) {
            p.act = Act::Guard;
            return p;
        }
        f.ai_mood = static_cast<uint8_t>(d.roll(2, 1));
        const int base = (b.flee_dir + (f.team() ? 0 : 4)) & 7;
        if (mood_step(b, t, i, base, d, p, true)) return p;
    } else if (f.fleeing && f.moves >= 2) {
        // Away from the nearest enemy, off the field's edge
        int near = -1, best = 9999;
        for (int c = 0; c < b.n; ++c) {
            int sq;
            if (!b.f[c].up() || !b.f[c].size || (b.f[c].team() ? 1 : 0) == my) continue;
            range(b, t, i, c, true, &sq);
            if (sq < best) {
                best = sq;
                near = c;
            }
        }
        int base = near >= 0 ? (direction(f.x, f.y, b.f[near].x, b.f[near].y) + 4) & 7 : 0;
        if (base > 7) base = 0;
        // (the DAX games run by their mood rows - above; this way the Dark
        // Queen's)
        static const int kAway[5] = {0, 1, -1, 2, -2};
        const int* tries = kAway;
        for (int j = 0; j < 5; ++j) {
            const int k = tries[j];
            const int dir = (base + k + 8) & 7;
            bool edge;
            const int cost = step_cost(b, t, i, dir, &edge, nullptr);
            if (edge) {
                p.act = Act::Flee;
                return p;
            }
            if (cost == 0xFF || cost > f.moves) continue;
            // Back the way it came: the second time its target is dropped,
            // the third ends the run (coab's moralFailureEscape, its
            // byte_1AB18 / byte_1AB19 - one turn's count; a ground costing
            // nothing had a cornered gargoyle step to and fro for ever)
            if (f.flee_last < 8 && ((dir + 4) & 7) == f.flee_last) {
                if (++f.flee_back > 2) break;
                if (f.flee_back > 1) f.target = -1;
            }
            f.flee_last = static_cast<uint8_t>(dir);
            p.act = Act::Step;
            p.dir = dir;
            return p;
        }
        // Cornered - no step away and no edge: the run is given up (its
        // moves 0, its target dropped) and it fights where it stands - the
        // original's (coab's moralFailureEscape: a third try with no way
        // sets its moves to 0, and its turn goes on to the attack -
        // sub_35DB1). (Pool's turned mummies, plain weapons no use, kept a
        // fight going for ever when they never struck back - part 16)
        f.moves = 0;
        f.target = -1;
    }
    if (f.fleeing && (t.mood_known || t.finder_queen) && f.moves <= 0) {
        // The DAX games (round 18; tools/devkit/oracles/guard.py): its run
        // over, the move step ends and the AI loop asks its finder (Curse-
        // type) and the moves - none: the guard routine (Curse GAME.OVR
        // 0xBC55 -> 0xCC32; the Dark Queen DQK.EXE 0x2E043 -> 0x2EDFC), never
        // a blow (coab's attack here is not theirs)
        if (!t.finder_scan) finder_any(b, t, i, d);
        p.act = Act::Guard;
        return p;
    }
    if (f.fleeing) {
        // Its run over (moves 0): an enemy next to it or in a missile's
        // reach is attacked, else it guards (coab: no near target ->
        // TryGuarding)
        pick_target(b, t, i, d);
        if (f.target < 0 || (f.attacks[0] <= 0 && f.attacks[1] <= 0)) {
            p.act = Act::Guard;
            return p;
        }
        for (int c = -1; c < b.n && melee_ok; ++c) {
            const int e = c < 0 ? f.target : c;            // (its target first)
            if ((c < 0 || enemy(c)) && adjacent(b, i, e)) {
                f.target = e;
                p.act = Act::Attack;
                p.target = e;
                return p;
            }
        }
        int ammo = -1, sq = 0;
        const int reach = missile_ok ? missile(b, f, &ammo) : 0;
        if (reach > 0 && range(b, t, i, f.target, false, &sq) && sq <= reach) {
            p.act = Act::Attack;
            p.target = f.target;
            p.missile = true;
            p.ammo = ammo;
            return p;
        }
        p.act = Act::Guard;
        return p;
    }
    // The target. The DAX games (round 17; tools/devkit/oracles/turnfind.py):
    // their AI loop's finder at each step (finder_any - Curse GAME.OVR
    // 0xBC36, PoolRad 0xAD7E, Secret 0xD122, Gateway 0xD1A8, Champions
    // 0xC722, Death Knights 0xA419: the finder, then the moves; Darkness
    // 0x9CDB / Treasures 0xAAED: moves left first - none, the finder not
    // asked: the target kept only while seen). The Dark Queen (round 18):
    // its own finder, Curse-type (DQK.EXE 0x2E02B, then the moves)
    if (!t.mood_known && !t.finder_queen) pick_target(b, t, i, d);
    else if (!t.finder_scan || f.moves > 0) finder_any(b, t, i, d);
    else if (!seen_enemy(b, i, f.target)) f.target = -1;
    // At moves 0 every DAX original guards (round 18; oracles/guard.py): its
    // AI loop goes to the move-and-attack step only with moves (combat +3)
    // over 0 - Curse GAME.OVR 0xBC50, PoolRad 0xAD98, Secret 0xD13C, Gateway
    // 0xD1C2, Champions 0xC73C, Death Knights 0xA436, Darkness 0x9CC3,
    // Treasures 0xAAD5, the Dark Queen DQK.EXE 0x2E043 - else the guard
    // routine, even with one next to it
    if ((t.mood_known || t.finder_queen) && f.moves <= 0) {
        p.act = Act::Guard;
        return p;
    }
    if (f.target < 0) {
        p.act = Act::Guard;
        return p;
    }
    // Next to an enemy: attack it (the target first)
    if ((f.attacks[0] > 0 || f.attacks[1] > 0)) {
        if (melee_ok && adjacent(b, i, f.target)) {
            p.act = Act::Attack;
            p.target = f.target;
            return p;
        }
        for (int c = 0; c < b.n && melee_ok; ++c)
            if (enemy(c) && adjacent(b, i, c)) {
                f.target = c;
                p.act = Act::Attack;
                p.target = c;
                return p;
            }
        // A missile weapon: the target in reach and sight, else one there
        int ammo = -1;
        const int reach = missile_ok ? missile(b, f, &ammo) : 0;
        if (reach > 0) {
            int sq;
            int shot = -1;
            if (range(b, t, i, f.target, false, &sq) && sq <= reach) {
                shot = f.target;
            } else {
                int cand[kMaxFighters], n = 0;
                // (Quick Actions' Missile: only foes the weapon can hurt)
                const int w = f.qa_shoot && b.names && f.items ? weapon(f, *b.names) : -1;
                for (int c = 0; c < b.n; ++c)
                    if (enemy(c) && range(b, t, i, c, false, &sq) && sq <= reach &&
                        (w < 0 || ai_rating(b, i, f.items[w], 0, c) > 0))
                        cand[n++] = c;
                if (n) shot = cand[d.roll(n, 1) - 1];
            }
            if (shot >= 0) {
                f.target = shot;
                p.act = Act::Attack;
                p.target = shot;
                p.missile = true;
                p.ammo = ammo;
                return p;
            }
        }
    } else {
        return p;
    }
    // Quick Actions: Move unticked - it holds its square (it guards); no step
    // either with nothing to go forward for: Melee unticked and no missile
    // it may use now
    if ((f.qa | quickacts::kBandage | quickacts::kSpells) != quickacts::kAll) {
        int ammo = -1;
        if (!(f.qa & quickacts::kMove) || (!melee_ok && !(missile_ok && missile(b, f, &ammo) > 0))) {
            p.act = Act::Guard;
            return p;
        }
    }
    // The originals' step routine (round 19): the NPC test, then a
    // magic-user (class 5) doesn't step - the guard routine
    int away = 0;
    if (t.mage_rule) {
        // (under a square's moves: the step routine's first test - the guard
        // routine, Curse 0xC482 / the Dark Queen 0x2E58A)
        if (f.moves < 2) {
            p.act = Act::Guard;
            return p;
        }
        const int mh = npc_holds(b, t, i, d) ? 1 : mage_holds(b, t, i);
        if (mh == 1) {
            p.act = Act::Guard;
            return p;
        }
        if (mh == 2) away = 4;
    }
    // An unarmoured magic-user doesn't go forward: it guards (the engine's
    // own, for a game with no step facts)
    if (t.mage_rule) {
    } else if (f.rec[0x10E] > 0 && b.names && f.items) {
        bool armour = false;
        for (int k = 0; k < f.n_items && !armour; ++k)
            armour = f.items[k][0x34] && b.names->type(f.items[k][0x2E]).slot == items::kSlotArmour;
        if (!armour) {
            p.act = Act::Guard;
            return p;
        }
    } else if (f.rec[0x10E] > 0 && !f.items) {
        p.act = Act::Guard;
        return p;
    }
    // A step toward it: straight, else a little to either side
    if (f.moves < 2) return p;
    const Fighter& tg = b.f[f.target];
    const int dir0 = direction(f.x, f.y, tg.x, tg.y);
    if (dir0 > 7) return p;
    const int base = (dir0 + away) & 7;
    static const int kTry[5] = {0, 1, -1, 2, -2};
    if (t.mood_known) {
        mood_step(b, t, i, base, d, p, false);
        return p;
    }
    int ox[4], oy[4];
    const int n0 = squares(tg.size ? tg.size : 1, ox, oy);
    int now_best = 9999;
    for (int k = 0; k < n0; ++k) {
        const int ddx = tg.x + ox[k] - f.x, ddy = tg.y + oy[k] - f.y;
        const int dd = (ddx < 0 ? -ddx : ddx) + (ddy < 0 ? -ddy : ddy);
        if (dd < now_best) now_best = dd;
    }
    for (int k : kTry) {
        const int dir = (base + k + 8) & 7;
        const int cost = step_cost(b, t, i, dir, nullptr, nullptr);
        if (cost == 0xFF || cost > f.moves) continue;
        // Not further away than now
        const int nx = f.x + kDx[dir], ny = f.y + kDy[dir];
        if (b.ground[ny][nx] == cloud_g(b) && !saving_throw(f, 0, 0, d)) continue;   // a cloud: only after a test save
        if (b.ground[ny][nx] == poison_g(b) && f.rec[0xE5] < 7) continue;            // poison: never (below 7 Hit Dice)
        int best = 9999;
        for (int j = 0; j < n0; ++j) {
            const int ddx = tg.x + ox[j] - nx, ddy = tg.y + oy[j] - ny;
            const int dd = (ddx < 0 ? -ddx : ddx) + (ddy < 0 ? -ddy : ddy);
            if (dd < best) best = dd;
        }
        if (best > now_best) continue;
        p.act = Act::Step;
        p.dir = dir;
        return p;
    }
    p.act = Act::Guard;
    return p;
}

bool flee(Battle& b, const Tables& t, int i, create::Dice& d)
{
    CYD_TEST_ACT(b, i, Flee, -1, 0);
    Fighter& f = b.f[i];
    const int my = f.team() ? 1 : 0;
    // No enemy that can reach it: away; else its movement against the
    // fastest enemy in the fight (facts 4.6)
    int fastest = -1;
    bool reached = false;
    for (int c = 0; c < b.n; ++c) {
        const Fighter& e = b.f[c];
        if (!e.up() || !e.size || (e.team() ? 1 : 0) == my) continue;
        if (range(b, t, c, i, true, nullptr)) reached = true;
        if (e.rec[kMove] > fastest) fastest = e.rec[kMove];
    }
    const int mine = f.rec[kMove];
    const bool away = !reached || fastest < 0 || mine > fastest || (mine == fastest && d.roll(2, 1) == 1);
    f.delay = 0;
    f.moves = 0;
    if (!away) return false;
    f.rec[kHealth] = party::Running;
    f.rec[kInCombat] = 0;
    f.size = 0;
    occupancy(b);
    return true;
}

int spiral_key(int dx, int dy)
{
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    const int r = ax > ay ? ax : ay;
    if (!r) return 0;
    int p;                              // (round the ring from its north square, clockwise)
    if (dy == -r && dx >= 0) p = dx;
    else if (dx == r) p = r + (dy + r);
    else if (dy == r) p = 3 * r + (r - dx);
    else if (dx == -r) p = 5 * r + (r - dy);
    else p = 7 * r + (dx + r);
    return r * 1024 + p;
}

int in_area(const Battle& b, const Tables& t, int x, int y, int r, int* out, int cap)
{
    int n = 0, key[kMaxFighters];
    for (int i = 0; i < b.n && n < cap && n < kMaxFighters; ++i) {
        const Fighter& f = b.f[i];
        if (!f.size || f.gone) continue;
        int sx[4], sy[4];
        const int m = squares(f.size, sx, sy);
        int best = -1;
        for (int k = 0; k < m; ++k) {
            int len;
            if (path_xy(b, t, x, y, f.x + sx[k], f.y + sy[k], false, &len) && len <= 2 * r + 1) {
                const int kk = spiral_key(f.x + sx[k] - x, f.y + sy[k] - y);
                if (best < 0 || kk < best) best = kk;
            }
        }
        if (best < 0) continue;
        // (in the spiral's order; the same square's fighters by their number)
        int at = n++;
        while (at > 0 && key[at - 1] > best) {
            out[at] = out[at - 1];
            key[at] = key[at - 1];
            --at;
        }
        out[at] = i;
        key[at] = best;
    }
    return n;
}

int bozak_burst(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, bool* st, int cap)
{
    const Fighter& bz = b.f[c];
    int near[kMaxFighters];
    const int n = in_area(b, t, bz.x, bz.y, 1, near, kMaxFighters);
    int k = 0;
    for (int i = 0; i < n && k < cap; ++i) {
        const int j = near[i];
        if (j == c || !b.f[j].up()) continue;
        out[k] = j;
        const bool q = b.fx && b.fx->bozak_1d6;
        dmg[k] = d.roll(6, q ? 1 : 3);
        dn[k] = damage(b, j, dmg[k]);
        st[k] = false;
        if (!q && !dn[k] && !saving_throw(b.f[j], 4, 0, d) && b.fx && b.fx->sp.stun) {
            give_aff(b.f[j], b.fx->sp.stun, 0, 0xFF, false);
            st[k] = true;
        }
        ++k;
    }
    return k;
}

int aurak_blast(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, bool* st, int cap)
{
    if (!b.fx) return 0;
    const Facts::QueenFx& q = b.fx->q;
    const Fighter& au = b.f[c];
    const bool big = hasx(au, q.greater);
    int near[kMaxFighters];
    const int n = in_area(b, t, au.x, au.y, 1, near, kMaxFighters);
    int k = 0;
    for (int i = 0; i < n && k < cap; ++i) {
        const int j = near[i];
        if (j == c || !b.f[j].up()) continue;
        out[k] = j;
        dmg[k] = big ? d.roll(8, 16) : d.roll(6, 3);
        dn[k] = damage(b, j, dmg[k]);
        st[k] = false;
        Fighter& v = b.f[j];
        if (!dn[k] && !saving_throw(v, 4, 0, d) && !hasx(v, q.mad) && !hasx(v, q.reborn) && !hasx(v, q.blows_up) &&
            b.fx->mon.sleep && !v.has(b.fx->mon.sleep)) {
            give_aff(v, b.fx->mon.sleep, 0, 0xFF, false);
            st[k] = true;
        }
        ++k;
    }
    return k;
}

int spore_blast(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, int cap)
{
    if (!b.fx) return 0;
    const Facts::QueenFx& q = b.fx->q;
    const Fighter& sp = b.f[c];
    int near[kMaxFighters];
    const int n = in_area(b, t, sp.x, sp.y, 2, near, kMaxFighters);
    int k = 0;
    for (int i = 0; i < n && k < cap; ++i) {
        const int j = near[i];
        if (j == c || !b.f[j].up()) continue;
        const bool saved = saving_throw(b.f[j], 2, 0, d);
        if (hasx(b.f[j], q.spore_proof)) continue;
        int v = d.roll(6, 6);
        if (saved) v /= 2;
        out[k] = j;
        dmg[k] = v;
        dn[k] = damage(b, j, v);
        ++k;
    }
    return k;
}

int aurak_turn(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, int cap, int* word, bool* ends)
{
    *word = 0;
    *ends = false;
    if (!b.fx || !b.fx->q.mad) return 0;
    const Facts::QueenFx& q = b.fx->q;
    const Fighter& au = b.f[c];
    if (!au.up()) return 0;
    int near[kMaxFighters];
    const int n = in_area(b, t, au.x, au.y, 1, near, kMaxFighters);
    int k = 0;
    // 0xA1 (0x50DF1): each foe within a square, 1d6 fire (no save)
    if (hasx(au, q.immolate)) {
        *word = 1;
        const int kind = g_kind;
        g_kind = 1;
        for (int i = 0; i < n && k < cap; ++i) {
            const int j = near[i];
            if (j == c || !b.f[j].up() || b.f[j].team() == au.team()) continue;
            out[k] = j;
            dmg[k] = d.roll(6, 1);
            dn[k] = damage(b, j, dmg[k]);
            ++k;
        }
        g_kind = kind;
        return k;
    }
    // 0xA7 (0x512D1): the first foe in the scan, 2d6 (8d8 for the greater);
    // one zapped - the turn over (0x1D99:0xEE1)
    if (hasx(au, q.zaps)) {
        for (int i = 0; i < n && k < cap; ++i) {
            const int j = near[i];
            if (j == c || !b.f[j].up() || b.f[j].team() == au.team()) continue;
            *word = 2;
            out[k] = j;
            dmg[k] = hasx(au, q.greater) ? d.roll(8, 8) : d.roll(6, 2);
            dn[k] = damage(b, j, dmg[k]);
            ++k;
            *ends = true;
            break;
        }
    }
    return k;
}

bool baaz_keeps_weapon(const Fighter& slayer, create::Dice& d)
{
    const int r = d.roll(20, 1);
    return slayer.rec[0x17] - 3 <= r;          // (its Dexterity in use)
}

bool teleport(Battle& b, const Tables& t, int i, int x, int y)
{
    Fighter& f = b.f[i];
    if (!f.up() || !f.size || !fits(b, t, i, f.size, x, y)) return false;
    // Held fast: the one holding it lets go
    if (b.fx && hasx(f, b.fx->mon.held_fast))
        for (int c = 0; c < b.n; ++c) {
            Fighter& o = b.f[c];
            // (Gateway's stirge too - its Dimension Door, GAME.OVR 0x399CD: 0x96)
            const uint8_t holds[3] = {b.fx->mon.engulfing, b.fx->mon.hugging, b.fx->gw.sucking};
            for (uint8_t h : holds) {
                const int k = h ? find_aff(o, h) : -1;
                if (k >= 0 && o.aff[k][3] == i) let_go(b, o, h);
            }
        }
    f.x = x;
    f.y = y;
    occupancy(b);
    return true;
}

bool jump_to(Battle& b, int i, int x, int y)
{
    // (0x150:0x48 reads who stands on the square - off the field: nobody;
    // the field's edge can't be aimed past here, so off it stays put)
    Fighter& f = b.f[i];
    if (!on_field(x, y) || !f.size || (b.who[y][x] && b.who[y][x] != i + 1)) return false;
    f.x = x;
    f.y = y;
    occupancy(b);
    return true;
}

bool lose_aff(Fighter& f, uint8_t type)
{
    const int k = type ? find_aff(f, type) : -1;
    if (k < 0) return false;
    drop_aff(f, k);
    return true;
}

bool saving_throw(const Fighter& f, int type, int bonus, create::Dice& d)
{
    if (type < 0 || type > 4) type = 4;
    const int r = d.roll(20, 1);
    const int saver = fighter_no(f);    // (the rolls shown: -1 none written down)
    if (r == 1 || r == 20) log_roll(saver, RollKind::Save, 0xFF, r, 0, f.rec[0xDF + type]);
    if (r == 1) return false;
    if (r == 20) return true;
    // Immune to poison, paralysis and death magic: every such save made
    // (the effect works on the roll after the natural 1 / 20: a 1 still fails)
    if (g_fx && type == 0 && (hasx(f, g_fx->mon.mind) || hasx(f, g_fx->mon.no_poison))) {     // (Secret's dreadlord)
        log_roll(saver, RollKind::Save, 0xFF, r, 0, -1);
        return true;
    }
    // Champions' mages (GAME.OVR 0x3511B): their moon new -1, full +1
    if (f.robe >= 1 && f.robe <= 3) {
        const int ph = magic::moon(f.robe - 1);
        bonus += ph == 0 ? -1 : ph == 2 ? 1 : 0;
    }
    if (g_fx) {
        const Facts& fx = *g_fx;
        if (fx.bestow && f.has(fx.bestow)) bonus -= 4;
        if (fx.blinded && f.has(fx.blinded)) bonus -= 4;
        if (fx.sp.shield && f.has(fx.sp.shield)) ++bonus;
        // A prayer: +1 on its caster's side, -1 on the other
        for (int c = 0; fx.prayer && g_b && c < g_b->n; ++c) {
            const int k = find_aff(g_b->f[c], fx.prayer);
            int me = -1;
            for (int j = 0; k >= 0 && j < g_b->n && me < 0; ++j)
                if (&g_b->f[j] == &f) me = j;
            if (k < 0 || (me >= 0 && !prayer_reaches(*g_b, c, me))) continue;
            bonus += (g_b->f[c].aff[k][3] >> 4) == f.team() ? 1 : -1;
            break;
        }
        // Dwarves', gnomes', halflings' Constitution: against spells and wands
        // (Secret's program never applies it - 0x61 is in no effect phase;
        // only with the rules fixes there)
        if ((type == 4 || type == 2) && hasx(f, fx.race.con_save) && (!fx.race.secret_flags || rules::fix(rules::kFixSOwn))) {
            const int con = f.rec[0x19];
            bonus += con >= 4 && con <= 6 ? 1 : con >= 7 && con <= 10 ? 2 : con >= 11 && con <= 13 ? 3 : con >= 14 && con <= 17 ? 4
                     : con >= 18 && con <= 20 ? 5 : 0;
        }
        if ((type == 4 || type == 2 || type == 0) && hasx(f, fx.race.con_save_p)) {
            const int con = f.rec[0x19];
            bonus += con >= 4 && con <= 6 ? 1 : con >= 7 && con <= 10 ? 2 : con >= 11 && con <= 13 ? 3 : con >= 14 && con <= 17 ? 4
                     : con >= 18 && con <= 20 ? 5 : 0;
        }
        if ((g_kind & 2) && hasx(f, fx.mon.resist_cold)) bonus += 3;
        if ((g_kind & 1) && hasx(f, fx.mon.resist_fire)) bonus += 3;
        if ((g_kind & 1) && hasx(f, fx.items.fire_ring)) bonus += 4;      // (Secret's ring of fire resistance)
        if (hasx(f, fx.items.luck)) ++bonus;                              // (Secret's luck stone)
        if (!(g_kind & 8) && hasx(f, fx.items.barkskin)) ++bonus;         // (Barkskin: not against magic)
        if (g_spell_cls != 4 && hasx(f, fx.items.barkskin_k)) ++bonus;    // (Death Knights': not an item's spell)
        if ((g_kind & 2) && hasx(f, fx.sp.hot)) bonus += 2;           // the fire shields
        if ((g_kind & 1) && hasx(f, fx.sp.cold)) bonus += 2;
        // Protection from evil / good: +2 when the one acting is evil / good
        if (g_b && g_actor >= 0 && g_actor < g_b->n) {
            const int al = g_b->f[g_actor].rec[0x11B];
            if ((al == 0 || al == 3 || al == 6) && (hasx(f, fx.prot_good) || hasx(f, fx.mon.prot_good_too))) bonus += 2;
            if (al == 2 || al == 5 || al == 8) {
                bool warded = hasx(f, fx.prot_evil) || hasx(f, fx.mon.prot_evil_near);
                // (next to a 10' radius one: Game Fixes - the originals' 0x2D is the
                // holder's own, the handler of 0x08: Curse GAME.OVR 0x1010B, Darkness 0x1ACC0)
                for (int c = 0; !warded && fx.mon.prot_evil_near && rules::adnd(rules::kAdndProtEvil) && c < g_b->n; ++c) {
                    const Fighter& o = g_b->f[c];
                    if (&o == &f || !o.size || !f.size || !o.has(fx.mon.prot_evil_near)) continue;
                    const int ddx = o.x - f.x, ddy = o.y - f.y;
                    warded = ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1;
                }
                if (warded) bonus += 2;
            }
        }
    }
    // (a byte, compared unsigned: a total below 0 wraps round to a save made -
    // the listing's do_saving_throw)
    log_roll(saver, RollKind::Save, 0xFF, r, bonus + static_cast<int8_t>(f.rec[0x186]), f.rec[0xDF + type]);
    const int total = r + bonus + static_cast<int8_t>(f.rec[0x186]);
    // (with the Game Fixes a total below 0 is no save - AD&D's; the
    // original's wrap made a 2 with -4 - blinded, a bestowed curse - a save
    // made: the status matrix, 2026-11-01; SPEC 12)
    if (total < 0 && rules::fix(rules::kFixSaves)) return false;
    return (total & 0xFF) >= f.rec[0xDF + type];
}

// The caster's level for the spell's kind (as spells::power, from the record)
int moon_level(const classes::Tables& st, int robe, int mage_level)
{
    // (Champions GAME.OVR 0x3911F, Death Knights 0x34E8C: a mage - its
    // current level - with a robe; the robe's moon new -1, full +1 past 5th.
    // The Dark Queen's the same - DQK.EXE res 0xB5E6: its game block's
    // 0x1F9 + robe, the area words 0x4CF9-0x4CFB here)
    if (!st.lay.krynn || robe < 1 || robe > 3 || mage_level <= 0) return 0;
    const int ph = magic::moon(robe - 1);
    return ph == 0 ? -1 : ph == 2 && mage_level > 5 ? 1 : 0;
}

int fire15(const Fighter& f, int spell)
{
    // (GAME.OVR 0x34EFB: after the level's sum, Fireball 15 with the effect)
    const int e = magic::fire15();
    return e && spell == 0x2F && f.has(static_cast<uint8_t>(e)) ? 15 : 0;
}

int empowered(const Fighter& f)
{
    // (Treasures' caster routine, GAME.OVR 0x40DEF: the caster with its
    // effect 0x9F - the Potion of Spell Enhancing - 3 levels more, an
    // item's 6 too)
    const int e = magic::empower();
    return e && f.has(static_cast<uint8_t>(e)) ? 3 : 0;
}

int queen_power(int cl, int ra, int mu, int kn, int code, int moon)
{
    // The Dark Queen (DQK.EXE res 0xB4E0; levels, no former ones; its
    // spell row's class word): no cleric, magic-user, ranger past 7th or
    // knight past 8th - 6; cleric spells and the gods' specials max(cleric,
    // knight); druid ranger - 7 (0 at least); magic-user max(magic-user +
    // the robe's moon, ranger - 8) - signed; the items' 12 (the engine's row
    // codes 0, 5, 1, 3, 4)
    if (cl == 0 && mu == 0 && ra < 8 && kn < 9) return 6;
    switch (code) {
    case 0: case 5: return cl > kn ? cl : kn;
    case 1: return ra > 7 ? ra - 7 : 0;
    case 3: {
        const int a = mu + moon, b = ra - 8;
        return a > b ? a : b;
    }
    default: return 12;
    }
}

int skill_level(const Rec& r, int cls)
{
    int k = 0;
    while (k < 7 && r[0x109 + k] == 0) ++k;
    const bool past = r[0x74] == 7 && r[0x109 + k] > r[0xE6];
    return r[0x109 + cls] + (past ? r[0x111 + cls] : 0);
}

int power_of(const Rec& r, const classes::Tables& st, int s, bool item, int robe)
{
    if (item && st.spell_class(s) != 3) return 6;
    const int cl = r[0x109], pa = r[0x10C], ra = r[0x10D], mu = r[0x10E], kn = r[0x110];
    auto most = [](int a, int b) { return a > b ? a : b; };
    // (Champions / Death Knights: their knights, not paladins, and the
    // games' own spell codes - spells::power)
    const bool kr = st.lay.krynn && !st.lay.queen;
    if (st.lay.krynn && cl == 0 && mu == 0 && kn < 9 && ra < 8) return 6;
    if (st.lay.queen) return queen_power(cl, ra, mu, kn, st.spell_code(s), moon_level(st, robe, mu));
    if (kr && st.lay.dkk) {
        switch (st.spell_code(s)) {
        case 0: case 2: return most(cl, kn);
        case 1: return ra > 7 ? ra - 7 : 0;
        case 3: {
            const int m = (mu + moon_level(st, robe, mu)) & 0xFF;
            return m > ra ? m : ra;
        }
        case 4: return 12;
        default: return 0;
        }
    }
    // (Secret, GAME.OVR 0x3AFD7, and Darkness / Treasures, 0x36C2E /
    // 0x40CC7: no paladin in either test - spells::power)
    const bool pal_rule = !(st.lay.secret || st.lay.dk) || rules::fix(rules::kFixPalCast);
    // The levels that count (classes::skill_level): a human who changed
    // class adds the old class's levels once the new class has passed them
    // (coab's facts: spellMaxTargetCount uses the skill levels) - Darkness /
    // Treasures take the larger of the two (their skill level 0x392EE)
    int k = 0;
    while (k < 7 && r[0x109 + k] == 0) ++k;
    const bool past = r[0x74] == 7 && r[0x109 + k] > r[0xE6];
    auto skill = [&](int cls) -> int {
        const int lv = r[0x109 + cls], old = past ? static_cast<int>(r[0x111 + cls]) : 0;
        if (st.lay.dk) return old > lv ? old : lv;
        return lv + old;
    };
    // (Darkness / Treasures test the skill levels: cleric, magic-user 0 and
    // ranger under 8)
    if (st.lay.dk && skill(0) == 0 && skill(5) == 0 && (!pal_rule || skill(3) < 9) && skill(4) < 8) return 6;
    if (!kr && !st.lay.dk && cl == 0 && mu == 0 && (!pal_rule || pa < 9) && ra < 8) return 6;
    if (kr) {
        switch (st.spell_code(s)) {
        case 0: case 2: return most(skill(0), skill(7) - 8);
        case 1: return most(skill(4) - 7, 0);
        case 3: return most(skill(5) + moon_level(st, robe, mu), skill(4) - 8);
        case 4: return 12;
        default: return 0;
        }
    }
    switch (st.spell_class(s)) {
    case 0:
    case 4:     // (the Dark Queen's god-given spells: a cleric's - as spells::power)
        return most(skill(0), skill(3) - (pal_rule ? 8 : 0));
    case 1: return most(skill(4) - 7, 0);
    case 2: return most(skill(5) + moon_level(st, robe, mu), skill(4) - 8);
    case 3: return 12;
    default: return 0;
    }
}

namespace {

int dispel_chance(int L, int lvl);

int sleep_cost(const Fighter& f, bool secret)
{
    switch (f.rec[0xE5]) {
    case 0: case 1: return 1;
    case 2: return 2;
    case 3: return 4;
    case 4: return 6;
    // (Secret, GAME.OVR 0x2EB9C: 10 for its race 0 - which no record has; its
    // monsters are race 7 - so 20)
    case 5: return f.rec[0x74] == 0 && !secret ? 10 : 20;
    default: return 20;
    }
}

} // namespace

// Darkness's Meteor Swarm (R8; GAME.OVR 0x2FBEC): four meteors, the k-th
// landing on a diagonal of the square aimed at (x / y offsets -1 1 -1 1 /
// -1 -1 1 1), else straight above / below it, beside it, on it - the first
// the caster's line reaches; each strikes those it lands on and one square
// beyond (10d4, no save) and bursts on those within 1 of it (10d4, a save
// for half). The landing squares stay in the Battle for the pictures.
static int meteors(Battle& b, int caster, const FightSpell& fs, const Harm& hs, create::Dice& d, SpellLine* out, int cap)
{
    int lines = 0;
    auto say = [&](int who, Did did, int amount) {
        if (lines < cap) out[lines++] = SpellLine{static_cast<uint8_t>(who), did, amount};
    };
    b.n_meteors = 0;
    if (!b.tables || b.aim_x < 0) return 0;
    const Tables& t = *b.tables;
    static const int8_t kMdx[4] = {-1, 1, -1, 1}, kMdy[4] = {-1, -1, 1, 1};
    for (int k = 0; k < 4; ++k) {
        const int tries[4][2] = {{b.aim_x + kMdx[k], b.aim_y + kMdy[k]}, {b.aim_x, b.aim_y + kMdy[k]},
                                 {b.aim_x + kMdx[k], b.aim_y}, {b.aim_x, b.aim_y}};
        int x = -1, y = -1;
        for (const auto& tr : tries) {
            if (!on_field(tr[0], tr[1]) || !b.ground[tr[1]][tr[0]] || tile(b, t, tr[0], tr[1])[0] == 0xFF) continue;
            if (!path(b, t, caster, tr[0], tr[1], false, nullptr)) continue;
            x = tr[0];
            y = tr[1];
            break;
        }
        if (x < 0) continue;
        b.meteor_x[b.n_meteors] = static_cast<uint8_t>(x);
        b.meteor_y[b.n_meteors++] = static_cast<uint8_t>(y);
        int struck[kMaxFighters], ns = 0;
        if (b.who[y][x]) struck[ns++] = b.who[y][x] - 1;
        int hits[32];
        BoltSeg segs[16];
        int nseg = 0;
        const int nh = bolt_path(b, t, caster, x, y, 1, false, hits, 32, segs, &nseg, 16);
        for (int j = 0; j < nh && ns < kMaxFighters; ++j) {
            bool seen = false;
            for (int q = 0; q < ns; ++q) seen = seen || struck[q] == hits[j];
            if (!seen) struck[ns++] = hits[j];
        }
        int area[kMaxFighters];
        const int na = in_area(b, t, x, y, 1, area, kMaxFighters);
        for (int j = 0; j < ns + na; ++j) {
            const bool direct = j < ns;
            const int c = direct ? struck[j] : area[j - ns];
            if (!direct) {
                bool seen = false;
                for (int q = 0; q < ns; ++q) seen = seen || struck[q] == c;
                if (seen) continue;
            }
            if (c < 0 || c >= b.n || !b.f[c].up()) continue;
            Harm h = hs;
            h.dice = fs.n;
            h.save = direct ? -1 : 4;
            h.on_save = direct ? 0 : 2;
            bool dn = false;
            const int done = harm(b, c, d.roll(fs.sides, fs.n) & 0xFF, h, d, &dn);
            say(c, done > 0 ? Did::Damage : Did::Unaffected, done);
            if (dn) say(c, Did::Down, 0);
        }
    }
    return lines;
}

int cast(Battle& b, const classes::Tables& st, int caster, int spell, const FightSpell& fs, const int* targets,
         int n, create::Dice& d, SpellLine* out, int cap, int pw)
{
    CYD_TEST_ACT(b, caster, Cast, n > 0 && targets ? targets[0] : -1, spell);
    // (the spell's class code while it is cast - Death Knights' Barkskin)
    struct ClsGuard {
        int was;
        ~ClsGuard() { g_spell_cls = was; }
    } cls_guard{g_spell_cls};
    g_spell_cls = spell > 0 && spell < st.lay.spell_count ? st.u8(st.spell_row(spell)) : -1;
    int lines = 0;
    b.n_bolt = 0;
    auto say = [&](int who, Did did, int amount) {
        if (lines < cap) out[lines++] = SpellLine{static_cast<uint8_t>(who), did, amount};
    };
    if (b.gw_water && (spell == 0x2F || spell == 0x40) && fs.does == SpellDoes::Damage) {
        say(caster, Did::Water, 0);
        return lines;
    }
    if (b.underwater) {
        static const uint8_t kNone[] = {9, 64, 47, 74, 115, 118, 124, 133};
        for (uint8_t k : kNone)
            if (spell == k) {
                say(caster, Did::Water, 0);
                return lines;
            }
        if ((spell == 51 && fs.does == SpellDoes::Bolt && b.tables && b.aim_x >= 0) || (spell == 87 && fs.n == 3)) {
            FightSpell w = fs;
            int tg[kMaxFighters], nt = n;
            if (spell == 51) {
                w.does = SpellDoes::Damage;
                nt = in_area(b, *b.tables, b.aim_x, b.aim_y, 2, tg, kMaxFighters);
            } else {
                // (Ice Storm: 1d10 over an area of 3 round the square aimed
                // at - DQK.EXE 0x29658's aim, 0x57FBB's dice)
                w.n = 1;
                if (b.tables && b.aim_x >= 0) nt = in_area(b, *b.tables, b.aim_x, b.aim_y, 3, tg, kMaxFighters);
                else
                    for (int k = 0; k < n && k < kMaxFighters; ++k) tg[k] = targets[k];
            }
            b.underwater = false;
            const int r = cast(b, st, caster, spell, w, tg, nt, d, out, cap, pw);
            b.underwater = true;
            return r;
        }
    }
    Fighter& me = b.f[caster];
    const spells::Entry e = spells::entry(st, spell);
    if (pw <= 0) pw = power_of(me, st, spell);
    int minutes = e.lasts + e.lasts_level * pw;
    const bool rolled = fs.does != SpellDoes::Heal && fs.does != SpellDoes::Damage && fs.does != SpellDoes::Bolt &&
                        fs.n && fs.sides;
    if (rolled) minutes = (d.roll(fs.sides, fs.n) + fs.plus) * (fs.per == 4 ? 10 : 1);
    const int my = me.team() ? 1 : 0;
    // (Death Knights' death knights: not an area's spell comes back - 0x1D502)
    int bounced[kMaxFighters];
    if (b.fx && b.fx->mon.spell_reflect && !(e.aim >= 8 && e.aim <= 14) && n > 0 && n <= kMaxFighters) {
        bool any = false;
        for (int k = 0; k < n; ++k) {
            bounced[k] = targets[k];
            const int i = targets[k];
            if (i < 0 || i >= b.n || i == caster || !hasx(b.f[i], b.fx->mon.spell_reflect)) continue;
            say(i, Did::Reflected, 0);
            bounced[k] = caster;
            any = true;
        }
        if (any) targets = bounced;
    }
    // The targets this kind of spell takes
    int who[kMaxFighters], m = 0;
    for (int k = 0; k < n && m < kMaxFighters; ++k) {
        const int i = targets[k];
        if (i < 0 || i >= b.n) continue;
        const int side = b.f[i].team() ? 1 : 0;
        if (fs.does == SpellDoes::Ours && side != my) continue;
        if (fs.does == SpellDoes::Theirs && side == my) continue;
        // Bless in a fight: not on those with an enemy next to them (coab's
        // facts: CastTeamSpell, spell 1 in combat). Champions' and Death Knights'
        // gods' Bless (105) too: Champions' filter (GAME.OVR 0x2FA8B) asks for
        // spell 1 or 0x69, Death Knights' (0x2B91E) for no spell at all - its one
        // caller, 0x2B983, is the handler 1 and 105 share (2026-12-11)
        if (fs.does == SpellDoes::Ours && (spell == 0x01 || (spell == 0x69 && st.lay.krynn && !st.lay.queen))) {
            bool near = false;
            for (int c = 0; c < b.n && !near; ++c)
                near = c != i && b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) != side && adjacent(b, i, c);
            if (near) continue;
        }
        who[m++] = i;
    }
    // A fireball outdoors: those within 2 squares of the square aimed at
    // (indoors the spell's area, 3; coab's facts: the fireball's routine
    // rebuilds its targets when the area isn't a dungeon)
    // (Secret's Delayed Blast Fireball, 0x73, the same routine)
    if ((spell == 0x2F || spell == 0x40 || spell == 0x73) && fs.does == SpellDoes::Damage && !b.indoors && b.tables &&
        b.aim_x >= 0)
        m = in_area(b, *b.tables, b.aim_x, b.aim_y, 2, who, kMaxFighters);
    if (m == 0) return 0;
    // (no reset of the 15 rounds without an attack: only an attack moves it -
    // coab's AttackTarget, sub_3F9DB, is its only writer in a fight; a caster
    // putting up spells for ever kept a fight going - the fight fuzzer)
    set_actor(b, caster);
    g_dice = &d;
    g_kind = 0;
    // Casting makes them seen
    const int inv = b.fx && b.fx->invisible ? find_aff(me, b.fx->invisible) : -1;
    if (inv >= 0) drop_aff(me, inv);
    // Magic resistance and the damage routine: the spell's kind, the caster's level
    Harm hs;
    hs.kind = fs.kind;
    hs.level = pw;
    hs.spell = spell;
    hs.spell_level = e.level;
    hs.caster = caster;
    {
        // At picked creatures (aim 1-5, 15), not an area (the original's flag)
        const int aim = e.aim & 0x0F;
        hs.single = (aim >= 1 && aim <= 5) || aim == 0x0F;
        hs.hostile = e.foe != 0;
    }
    // A spell's effect on fighter k: magic resistance first ("is Unaffected")
    auto resisted = [&](int k, int effect) {
        b.lost_image = -1;
        b.images_gone = -1;
        const bool r = resists(b, who[k], effect ? effect : -1, hs, d);
        if (b.images_gone == who[k]) say(who[k], Did::LostImage, 0);
        b.images_gone = -1;
        if (!r) return false;
        say(who[k], b.lost_image == who[k] ? Did::LostImage : Did::Unaffected, 0);
        b.lost_image = -1;
        return true;
    };
    switch (fs.does) {
    case SpellDoes::NotYet: return 0;
    case SpellDoes::ProtFire:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (resisted(k, e.affect)) continue;
            if (f.rec[0x109 + classes::Ranger] > 0 || f.rec[0x111 + classes::Ranger] > 0) {
                if (e.affect) give_aff(f, e.affect, pw, 0, false);
            } else if (b.fx && b.fx->mon.resist_fire) {
                give_aff(f, b.fx->mon.resist_fire, minutes, 0, false);
            }
            if (fs.word) say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Affect:
    case SpellDoes::Ours:
    case SpellDoes::Theirs:
    case SpellDoes::Prayer:
    case SpellDoes::Mirror:
    case SpellDoes::Hold: {
        int bonus = 0;
        if (fs.does == SpellDoes::Hold) bonus = m == 1 ? (spell == 0x17 ? -2 : -3) : m == 2 ? -1 : 0;
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            // The hold spells take persons only (but Hold Monsters). Secret
            // (GAME.OVR 0x2E42C): Hold Person never holds its races 0 and 7 (the
            // engine's race 0), saying nothing; no size rule
            if (fs.does == SpellDoes::Hold && b.fx && b.fx->secret) {
                if ((spell == 0x17 || spell == 0x31) && f.rec[0x74] == 0) continue;
            } else if (fs.does == SpellDoes::Hold && spell != 0x5E && (f.rec[0x11A] > 1 || f.rec[0xDE] > 1)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (resisted(k, e.affect)) continue;
            // A touch (Bestow Curse): the blow has to land
            if (e.range == -1 && e.on_save == 1) {
                const int roll = d.roll(20, 1);
                log_roll(who[k], RollKind::Hit, 0xFF, roll, static_cast<int8_t>(me.rec[kHit]) - 40, f.rec[kAc] - 40);
                if (roll == 1 || (roll != 20 && roll + static_cast<int8_t>(me.rec[kHit]) < f.rec[kAc])) {
                    say(who[k], Did::Unaffected, 0);
                    continue;
                }
            }
            if (e.on_save != 0 && saving_throw(f, e.save, bonus, d) && e.on_save == 1) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            int data = pw;
            if (fs.does == SpellDoes::Prayer) data = my * 16 + pw;
            if (fs.does == SpellDoes::Mirror)
                data = b.fx && b.fx->mirror_plain ? d.roll(4, 1)
                       : (d.roll(4, 1) << (b.fx ? b.fx->mirror_shift : 4)) + pw;
            if (e.affect) give_aff(f, e.affect, minutes, data, false);
            if (fs.word) say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::Haste:
    case SpellDoes::Slow: {
        // The first `level` of the caster's side (Slow: of the other side);
        // one with the opposite effect is cured of it instead ("is Cured",
        // word2) - coab's facts: RemoveComplimentSpellFirst
        const bool slow = fs.does == SpellDoes::Slow;
        int left = pw;
        for (int k = 0; k < m && left > 0; ++k) {
            Fighter& f = b.f[who[k]];
            if (((f.team() ? 1 : 0) == my) == slow) continue;
            --left;
            const int sl = b.fx ? find_aff(f, slow ? b.fx->haste : b.fx->slow) : -1;
            if (sl >= 0) {
                drop_aff(f, sl);
                if (fs.word2) say(who[k], Did::Word2, 0);
                continue;
            }
            if (resisted(k, e.affect)) continue;
            if (e.affect) give_aff(f, e.affect, minutes, pw, false);
            if (fs.word) say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::Heal:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (fs.kind == 1 && b.fx && b.fx->mon.poisoned) {
                // Pool's 0x3A (ovr23+2E4D): the poisoned lose the poison and Slow
                // Poison instead, nothing said
                const int at = find_aff(f, b.fx->mon.poisoned);
                if (at >= 0) {
                    drop_aff(f, at);
                    const int sp = b.fx->sp.slow_poison ? find_aff(f, b.fx->sp.slow_poison) : -1;
                    if (sp >= 0) drop_aff(f, sp);
                    continue;
                }
            }
            const int st2 = f.status();
            if (st2 != party::Okay && st2 != party::Animated && st2 != party::Unconscious && st2 != party::Dying) continue;
            const int amount = (fs.n && fs.sides ? d.roll(fs.sides, fs.n) : 0) + fs.plus;
            // (the Dark Queen's mummy rot clock 0xD7: no healing - its heal
            // routine 0x48F:0x25F7 with the cure spells' flag 0; dice rolled)
            if (b.fx && b.fx->q.no_heal && hasx(f, b.fx->q.no_heal)) continue;
            int hp = f.hp() + amount;
            if (hp > f.hp_max()) hp = f.hp_max();
            f.rec[kHp] = static_cast<uint8_t>(hp);
            if (st2 == party::Dying) {
                f.rec[kHealth] = party::Unconscious;
                f.bleeding = 0;
            }
            say(who[k], fs.word ? Did::Word : Did::Healed, amount);
        }
        break;
    case SpellDoes::Charm:
        // A person only (humanoid, not large); a save as the table says; the
        // caster's side from now on, run by the computer
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            // Charm Monsters (kind 1): the last one picked is unaffected, and
            // (the original's rule) so are non-persons and large ones
            // Secret (GAME.OVR 0x2E313): only the last one picked for Charm
            // Monsters; Charm Person (0x2E73D) takes its races under 7 (the
            // engine's races but 0) or flags 2 & 2 - no size rule
            const bool sec = b.fx && b.fx->secret;
            if (fs.kind == 1 && (k == m - 1 || (!sec && (f.rec[0x11A] > 1 || f.rec[0xDE] > 1)))) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            // (Charm Person or Mammal, 0x60 - GAME.OVR 0x31D6B: or flags 1, record 0x15D (here 0x14B), & 2)
            const bool person = f.rec[0x74] != 0 || (spell == 0x60 ? (f.rec[0x14B] & 2) : (f.flags2 & 2));
            if (fs.kind != 1 && (sec ? !person : f.rec[0x11A] > 1 || f.rec[0xDE] > 1)) {
                say(who[k], Did::Word2, 0);
                continue;
            }
            if (resisted(k, b.fx ? b.fx->charm : 0)) continue;
            if (e.on_save != 0 && saving_throw(f, e.save, 0, d) && e.on_save == 1) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (!b.fx || !b.fx->charm) continue;
            const int caster_side = b.f[caster].team() ? 1 : 0;
            int own = f.team() ? 1 : 0;
            const int was = find_aff(f, b.fx->charm);
            if (was >= 0) own = (f.aff[was][3] & 0x40) >> 6;      // charmed again: still their own side underneath
            give_aff(f, b.fx->charm, minutes, (caster_side << 7) | (own << 6) | 0x20 | (pw & 0x1F), false);
            f.rec[0x197] = static_cast<uint8_t>(caster_side);
            f.target = -1;
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Poison:
        // (the cloud is laid by the caller: lay_cloud(poison); these are those inside - a creature's own magic
        // resistance stops it with the Resist Confusion/Cloudkill fix: the originals let it through)
        for (int k = 0; k < m; ++k)
            if (b.fx && b.fx->rec_mr && rules::fix(rules::kFixMrSpread) && b.f[who[k]].magic_res && resisted(k, 0)) continue;
            else if (breathe_poison(b, who[k], d)) {
                say(who[k], Did::Word, 0);
                say(who[k], Did::Down, 0);
            }
        break;
    case SpellDoes::Cloud:
        // (the cloud itself is laid by the caller: lay_cloud; these are those inside)
        for (int k = 0; k < m; ++k) {
            const Did r = breathe_cloud(b, who[k], d);
            if (r != Did::Unaffected) say(who[k], r, 0);
        }
        break;
    case SpellDoes::Fear:
        // Those that fail a save run (the computer runs them) until it wears off
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || who[k] == caster) continue;
            if (resisted(k, b.fx ? b.fx->fear : 0)) continue;
            const bool saved = saving_throw(f, e.save, 0, d);
            if (saved || (b.fx && b.fx->gw.fear_ward && hasx(f, b.fx->gw.fear_ward))) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            const int was = b.fx && b.fx->fear ? find_aff(f, b.fx->fear) : -1;
            const bool made_quick =
                (f.member >= 0 && f.rec[0xF7] < 0x80 && !f.quick) || (was >= 0 && (f.aff[was][3] & 1));
            if (b.fx && b.fx->fear) give_aff(f, b.fx->fear, minutes, made_quick ? 1 : 0, false);
            f.fleeing = true;
            f.panic = false;
            if (made_quick) f.quick = true;
            f.target = -1;
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Bolt:
        if (b.tables && b.aim_x >= 0 && fs.reach) {
            // The original's bolt (curse_finish_facts.md 2): one roll, for the
            // one on the square aimed at and all on the path (an item's fixed
            // stroke: the path takes its plus alone); each saves for half
            const int count = fs.per == 3 ? pw : fs.n;
            const int dice = count && fs.sides ? d.roll(fs.sides, count) : 0;
            const int roll = (dice + fs.plus) & 0xFF;
            const int on_path = fs.per == 0 ? fs.plus : roll;
            Harm h = hs;
            h.dice = count;
            h.save = e.on_save ? e.save : -1;
            h.on_save = e.on_save;
            auto hit = [&](int c, int amount) {
                if (c < 0 || c >= b.n || !b.f[c].up()) return;
                bool dn = false;
                g_dmg_dice = amount == roll && amount == dice + fs.plus ? dice : -1;
                const int done = harm(b, c, amount, h, d, &dn);
                say(c, done > 0 ? Did::Damage : Did::Unaffected, done);
                if (dn) say(c, Did::Down, 0);
            };
            const int on = on_field(b.aim_x, b.aim_y) ? b.who[b.aim_y][b.aim_x] : 0;
            if (on) hit(on - 1, roll);
            int hits[32];
            const int nh = bolt_path(b, *b.tables, caster, b.aim_x, b.aim_y, fs.reach, fs.per != 0, hits, 32, b.bolt,
                                     &b.n_bolt, 16);
            for (int k = 0; k < nh; ++k) hit(hits[k], on_path);
            break;
        }
        [[fallthrough]];
    case SpellDoes::Cone:
    case SpellDoes::Damage:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            int count = fs.n, plus = fs.plus;
            if (fs.per == 6) {
                count = pw;
                plus += pw;
            }
            if (fs.per == 1) plus += pw;
            if (fs.per == 2 || fs.per == 7) {
                // (7: PoolRad's - level / 2, its 1st level none; AD&D's with the Magic Missile rule)
                count = fs.per == 7 && !rules::adnd(rules::kAdndMissile) ? pw / 2 : (pw + 1) / 2;
                plus += count;
            }
            if (fs.per == 3) count = pw;
            if (fs.per == 5) count = d.roll(3, 1) * 2 + 1;
            const int dice = count && fs.sides ? d.roll(fs.sides, count) : 0;
            int dmg = dice + plus;
            if (e.range == -1) {
                // A touch: a blow that has to land
                const int roll = d.roll(20, 1);
                log_roll(who[k], RollKind::Hit, 0xFF, roll, static_cast<int8_t>(me.rec[kHit]) - 40, f.rec[kAc] - 40);
                if (roll == 1 || (roll != 20 && roll + static_cast<int8_t>(me.rec[kHit]) < f.rec[kAc])) {
                    say(who[k], Did::Misses, 0);
                    continue;
                }
            }
            // The damage routine: its resistances, then the save
            Harm h = hs;
            h.dice = count;
            h.save = e.on_save ? e.save : -1;
            h.on_save = e.on_save;
            bool dn = false;
            g_dmg_dice = dice;
            b.images_gone = -1;
            const int done = harm(b, who[k], dmg, h, d, &dn);
            if (b.lost_image == who[k]) {
                say(who[k], Did::LostImage, 0);
                continue;
            }
            if (b.images_gone == who[k]) say(who[k], Did::LostImage, 0);
            b.images_gone = -1;
            if (done <= 0) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            say(who[k], Did::Damage, done);
            if (dn) say(who[k], Did::Down, 0);
            if (b.risen == who[k]) say(who[k], Did::Risen, 0);
            b.risen = -1;
        }
        break;
    case SpellDoes::Slay:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            if (resisted(k, 0)) continue;
            if (f.flags2 & 8) {                             // (Secret's: the unliving - GAME.OVR 0x30D9B)
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (!saving_throw(f, e.save, 0, d)) {
                say(who[k], Did::Word, 0);
                damage(b, who[k], f.hp() + 10);
                f.rec[kHealth] = party::Dead;
                say(who[k], Did::Fallen, 0);
                continue;
            }
            Harm h = hs;
            h.dice = fs.n;
            bool dn = false;
            const int done = harm(b, who[k], d.roll(fs.sides, fs.n) + fs.plus, h, d, &dn);
            if (done <= 0) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            say(who[k], Did::Damage, done);
            if (dn) say(who[k], Did::Down, 0);
        }
        break;
    case SpellDoes::Kill:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || (b.fx && resisted(k, b.fx->mon.poisoned)) || saving_throw(f, 0, 0, d)) continue;
            say(who[k], Did::Word, 0);
            // poisoned (data 0xFF), then killed: Slow / Neutralize Poison can
            // bring them back (listing ovr013:1407, the poison attack)
            if (b.fx && b.fx->mon.poisoned) give_aff(f, b.fx->mon.poisoned, 0, 0xFF, false);
            damage(b, who[k], f.hp() + 10);
            f.rec[kHealth] = party::Dead;
            say(who[k], Did::Down, 0);
        }
        break;
    case SpellDoes::Fumble:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || !b.fx || resisted(k, b.fx->fumbling)) continue;
            if (!saving_throw(f, e.save, 0, d)) {
                give_aff(f, b.fx->fumbling, pw, 0, false);
                f.moves = f.attacks[0] = f.attacks[1] = 0;
                // (Secret, GAME.OVR 0x3141C: the first one "is Befuddled" - its word3)
                say(who[k], fs.word3 ? Did::Word3 : Did::Word, 0);
            } else {
                give_aff(f, b.fx->slow, pw, 0, false);
                say(who[k], Did::Word2, 0);
            }
            // (the original then saves again: clumsy again, or unaffected)
            if (!saving_throw(f, e.save, 0, d)) {
                give_aff(f, b.fx->fumbling, pw, pw, false);
                say(who[k], Did::Word, 0);
            } else {
                say(who[k], Did::Unaffected, 0);
            }
        }
        break;
    case SpellDoes::Feeble:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || resisted(k, b.fx ? b.fx->feeble : 0)) continue;
            // This save only: a cleric -1, a magic-user +4, others +2 on the number needed
            int adj = f.rec[0x75] == 0 ? -1 : f.rec[0x75] == 5 ? 4 : 2;
            if (b.fx && b.fx->secret && !b.fx->feeble_direct) {
                // (Darkness / Treasures - feeble_direct - by the generic rule
                // above: GAME.OVR 0x2E902 / 0x37E08, round 15)
                // Secret's (GAME.OVR 0x31B94) by the class byte: clerics (C/F, C/T) -1;
                // rangers +1 at 8 Hit Dice, +2 from 9; paladins +4 from 9; magic-users
                // (F/MU, F/MU/T, MU/T) +4 a human, else +2; C/F/MU, C/R, C/MU +2; any
                // other class (fighters, thieves - most monsters) "is unaffected"
                const int hd = f.rec[0xE5];
                bool can = true;
                switch (f.rec[0x75]) {
                case 0: case 8: case 12: adj = -1; break;
                case 4: adj = hd == 8 ? 1 : hd >= 9 ? 2 : 0; break;
                case 3: adj = hd >= 9 ? 4 : 0; break;
                case 5: case 13: case 15: case 16: adj = f.rec[0x74] == 7 ? 4 : 2; break;
                case 9: case 10: case 11: adj = 2; break;
                default: can = false; break;
                }
                if (!can) {
                    say(who[k], Did::Unaffected, 0);
                    continue;
                }
            }
            const uint8_t was = f.rec[0xE3];
            f.rec[0xE3] = static_cast<uint8_t>(was + adj);
            const bool saved = saving_throw(f, 4, 0, d);
            f.rec[0xE3] = was;
            if (saved) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (b.fx && b.fx->feeble_drain && !rules::fix(rules::kFixKFeeble)) {
                // Death Knights' own (feeble_drain): the drain-2 effect for
                // ever, then its handler - the target's target drained 2
                // levels ("gets drained")
                if (b.fx->mon.drain2) give_aff(f, b.fx->mon.drain2, 0, pw, false);
                const int tt = f.target;
                if (tt >= 0 && tt < b.n && tt != who[k] && b.f[tt].up() && b.f[tt].size) {
                    int nn = 0;
                    drain(b, tt, 2, nullptr, 0, &nn, -1);
                    say(tt, Did::Word2, 0);
                }
                continue;
            }
            if (b.fx && b.fx->feeble) give_aff(f, b.fx->feeble, 0, pw, false);
            if (b.fx && (b.fx->feeble_direct || b.fx->feeble_drain)) {
                // The Dark Queen's (its spell DQK.EXE 0x58108, effect 0x44's
                // handler 0x53EA6): Intelligence and Wisdom in use 3 at once,
                // and every spell still being memorized (+ 0x80) forgotten
                f.rec[0x13] = f.rec[0x15] = 3;
                for (int s = 0; s < magic::kListSize; ++s)
                    if (f.rec[magic::kListAt + s] & 0x80) f.rec[magic::kListAt + s] = 0;
            } else {
                f.rec[0x13] = f.rec[0x15] = 7;      // Intelligence, Wisdom in use (a recalculation makes them 3)
            }
            f.can_cast = false;
            if (!(b.fx && b.fx->feeble_lost)) f.spell = 0;
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Entangle:
        // outdoors only; a game with no entangling effect (Secret: its routine
        // GAME.OVR 0x30E46 is empty) - nothing at all
        if (b.indoors || !b.fx || !b.fx->entangle) break;
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || !b.fx || resisted(k, b.fx->entangle)) continue;
            if (saving_throw(f, e.save, 0, d)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            // (the original reads a row past the table's end for how long:
            // 6 + 3 a level at level 6)
            give_aff(f, b.fx->entangle, 24, 0, false);
            f.moves = 0;
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Faerie:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            // (Secret, GAME.OVR 0x2E313: the last one picked, else a save - no size or type rule)
            const bool sec = b.fx && b.fx->secret;
            if (k == m - 1 || (!sec && (f.rec[0x11A] > 1 || f.rec[0xDE] > 1)) || saving_throw(f, e.save, 0, d)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (resisted(k, e.affect)) continue;
            if (e.affect) give_aff(f, e.affect, minutes, pw, false);
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Snakes:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || !b.fx) continue;
            if (f.rec[0xE5] >= 6) {
                say(who[k], Did::Word2, 0);
                continue;
            }
            if (resisted(k, b.fx->sticks)) continue;
            // The handler at once (as at its turns): more snakes than its
            // attacks left this round - they go down by those, else gone;
            // either way its actions this round are gone
            const int att = f.attacks[0] + f.attacks[1];
            // (Secret, GAME.OVR 0x30AE6: the caster "turns sticks into snakes")
            say(b.fx->secret ? caster : who[k], Did::Word, 0);
            if (pw > att) give_aff(f, b.fx->sticks, minutes, pw - att, false);
            f.moves = f.attacks[0] = f.attacks[1] = 0;
        }
        break;
    case SpellDoes::SnakeCharm: {
        // Snakes on either side, as many as the caster's hit points cover
        int budget = me.hp();
        for (int c = 0; c < b.n; ++c) {
            Fighter& f = b.f[c];
            // (Secret, GAME.OVR 0x2EDED: a snake is flags 1 - record 0x15D, here 0x14B - & 0x10,
            // not already charmed)
            const bool snake = b.fx && b.fx->secret ? (f.rec[0x14B] & 0x10) && !(e.affect && f.has(static_cast<uint8_t>(e.affect)))
                                                    : f.rec[0x11A] == 14;
            if (!f.up() || !f.size || !snake || f.hp() > budget) continue;
            budget -= f.hp();
            if (e.affect) give_aff(f, e.affect, 0, pw, false);
            say(c, Did::Word, 0);
        }
        break;
    }
    case SpellDoes::CureBlind:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            const int at = b.fx && b.fx->blinded ? find_aff(f, b.fx->blinded) : -1;
            if (at < 0) continue;
            drop_aff(f, at);
            say(who[k], Did::Word2, 0);
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::GiantStrength: {
        // Strength 21 when more than their own ("is stronger"); the effect
        // either way (then their own Strength: the original leaves it unset).
        // Pool: against the Strength in use, the gift 21 either way
        const bool pool = st.lay.pool;
        const int own = me.rec[pool ? 0x11 : 0x10], own00 = me.rec[pool ? 0x1C : 0x1D];
        const bool more = 21 > own;
        const int data = more || pool ? 121 : own == 18 ? own00 + 1 : own + 100;
        if (b.fx && b.fx->sp.giant) give_aff(me, b.fx->sp.giant, minutes, data, true);
        if (more) say(caster, Did::Word, 0);
        break;
    }
    case SpellDoes::Strength:
        // (Gateway: the camp's Strength - spells.cpp Does::Strength, Curse's rules)
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            auto had = [&](int cl) { return f.rec[0x109 + cl] > 0 || f.rec[0x111 + cl] > 0; };
            int die = 0;
            if (had(classes::MagicUser)) die = 4;
            if (had(classes::Cleric) || had(classes::Thief)) die = 6;
            if (had(classes::Fighter)) die = 8;
            // (Gateway, GAME.OVR 0x3798B: a paladin or ranger d8 too, anyone else d4)
            if (st.lay.gateway())
                die = had(classes::Fighter) || had(classes::Paladin) || had(classes::Ranger) ? 8
                    : had(classes::Cleric) || had(classes::Thief)                            ? 6
                                                                                             : 4;
            if (!die) continue;
            const int bonus = d.roll(die, 1);
            int str = f.rec[0x11] + bonus, str00 = 0;
            if (str > 18) {
                if (had(classes::Fighter) || had(classes::Paladin) || had(classes::Ranger)) {
                    str00 = f.rec[0x1C] + (str - 18) * 10;
                    if (str00 > 100) str00 = 100;
                }
                str = 18;
            }
            if (!(str > f.rec[0x11] || (str == 18 && str00 > f.rec[0x1C]))) continue;
            give_aff(f, e.affect, minutes, 100 + bonus, false);
        }
        break;
    case SpellDoes::Defoliate:
        // Plants (monster type 18) take it all, not saving; the rest as
        // when saved (the table's: nothing / half / all) - nothing said for none
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            int dmg = d.roll(fs.sides, fs.n) + fs.plus;
            if (f.rec[0x11A] != 18) {
                if (e.on_save == 1) dmg = 0;
                else if (e.on_save == 2) dmg /= 2;
            }
            if (dmg <= 0) continue;
            Harm h = hs;
            h.dice = fs.n;
            h.save = -1;
            bool dn = false;
            const int done = harm(b, who[k], dmg, h, d, &dn);
            if (done <= 0) continue;
            say(who[k], Did::Damage, done);
            if (dn) say(who[k], Did::Down, 0);
        }
        break;
    case SpellDoes::Enlarge: {
        // Strength by the caster's level (18 ... 22), only when more than theirs
        const int data = spells::enlarge_data(pw, st.lay.secret);
        int str = 18, str00 = 0;
        if (data > 101) str = data - 100;
        else str00 = data - 1;
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            const int now = f.rec[0x11], now00 = f.rec[0x1C];
            bool more = data && (str > now || (str == 18 && now == 18 && str00 > now00));
            // Secret (GAME.OVR 0x372FC): against the OWN Strength (0x10, its 18/xx 0x1D)
            if (st.lay.secret) more = str > f.rec[0x10] || (str == 18 && str00 > f.rec[0x1D]);
            if (st.lay.pool) {
                // Pool (ovr23+12A5): the effect either way, "is stronger" when it's more
                if (b.fx && b.fx->sp.enlarge) give_aff(f, b.fx->sp.enlarge, minutes, data, true);
                if (more) say(who[k], Did::Word, 0);
                continue;
            }
            if (!more) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (b.fx && b.fx->sp.enlarge) give_aff(f, b.fx->sp.enlarge, minutes, data, false);
            say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::Reduce:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            const int at = b.fx && b.fx->sp.enlarge ? find_aff(f, b.fx->sp.enlarge) : -1;
            if (at < 0 || saving_throw(f, 4, 0, d)) continue;       // (nothing said)
            drop_aff(f, at);
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::RemoveCurse:
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            // (Game Fixes: the bestowed curse as well - what the original lifts stays)
            const uint8_t cz = b.fx && b.fx->curse_slip ? b.fx->curse_slip : b.fx ? b.fx->bestow : 0;
            int at = cz ? find_aff(f, cz) : -1;
            if (at < 0 && b.fx && cz != b.fx->bestow && b.fx->bestow && rules::fix(rules::kFixRemCurse)) at = find_aff(f, b.fx->bestow);
            if (at >= 0) {
                drop_aff(f, at);
                say(who[k], Did::Word2, 0);         // "is Cured"
                say(who[k], Did::Word, 0);          // "is un-cursed"
                continue;
            }
            // Else the first cursed item comes off (still cursed); a monster's are its group's: not
            for (int j = 0; f.member >= 0 && f.items && j < f.n_items; ++j)
                if (f.items[j][0x36]) {
                    if (f.items[j][0x34] && items::passive(f.items[j]) == items::Passive::Effect && f.items[j][0x3D]) {
                        const int fx = find_aff(f, f.items[j][0x3D]);     // its effect comes off too
                        if (fx >= 0) drop_aff(f, fx);
                    }
                    f.items[j][0x34] = 0;
                    say(who[k], Did::Word3, 0);
                    break;
                }
        }
        break;
    case SpellDoes::Confuse: {
        // The first 2d8 of those in the area
        const int most = d.roll(8, 2);
        for (int k = 0; k < m && k < most; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || !b.fx || !b.fx->sp.confuse) continue;
            if (resisted(k, b.fx->sp.confuse)) continue;
            if (saving_throw(f, e.save, 0, d)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            give_aff(f, b.fx->sp.confuse, minutes, 0, false);
            say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::DispelEvil:
        if (!b.fx) break;
        if (b.fx->sp.evil_ward) give_aff(me, b.fx->sp.evil_ward, pw, pw, false);
        if (b.fx->sp.evil_bane) give_aff(me, b.fx->sp.evil_bane, pw, pw, false);
        say(caster, Did::Word, 0);
        break;
    case SpellDoes::FireShield: {
        if (!b.fx) break;
        const int flame = b.flame ? b.flame : d.roll(10, 1) > 5 ? 1 : 2;
        b.flame = 0;
        // (the Dark Queen under water: the hot one does nothing - DQK.EXE 0x57DE0)
        if (b.underwater && flame == 1) {
            say(caster, Did::Water, 0);
            break;
        }
        const uint8_t shield = flame == 1 ? b.fx->sp.hot : b.fx->sp.cold;
        if (shield) give_aff(me, shield, minutes, 0, false);
        // (the zap's byte: the caster's level - its magic resistance roll against it; the originals' 0)
        if (b.fx->sp.zap) give_aff(me, b.fx->sp.zap, minutes, pw & 0xFF, false);
        if (flame == 1) say(caster, Did::Word, 0);   // (the cold one: nothing said)
        break;
    }
    case SpellDoes::Teleport: break;                // (the caller moves the caster: teleport())
    case SpellDoes::Dispel: {
        // Every effect of the first one (but those with data 0xFF) a chance,
        // as many passes as there are in the area (the original's); then
        // the clouds round the square aimed at
        // (Pool, poolrad_combat_facts.md 3.2: every target in the area, once each)
        const bool pool = st.lay.pool;
        for (int pass = 0; pass < m; ++pass) {
            Fighter& f = b.f[who[pool ? pass : 0]];
            bool any = false;
            for (int k = 0; f.n_aff && k < *f.n_aff;) {
                const int data = f.aff[k][3];
                // (Gateway: never the engulfed / held fast effects - GAME.OVR 0x37FF3)
                const bool kept = b.fx && f.aff[k][0] &&
                                  (f.aff[k][0] == b.fx->gw.dispel_keep[0] || f.aff[k][0] == b.fx->gw.dispel_keep[1]);
                if (data == 0xFF || kept || d.roll(100, 1) > dispel_chance(pw, data & 0x0F)) {
                    ++k;
                    continue;
                }
                end_effect(b, f, k);
                any = true;
            }
            if (any) say(who[pool ? pass : 0], Did::Word, 0);
        }
        if (b.aim_x >= 0) dispel_clouds(b, b.aim_x, b.aim_y, pw, d);
        break;
    }
    case SpellDoes::SlowPoison:
        // The poisoned (dead by it) get back up with 1 hit point while it lasts
        for (int k = 0; k < m && b.fx; ++k) {
            Fighter& f = b.f[who[k]];
            if (f.status() == party::Animated || !hasx(f, b.fx->mon.poisoned)) continue;
            if (f.hp() == 0) f.rec[kHp] = 1;
            if (b.fx->sp.slow_poison) give_aff(f, b.fx->sp.slow_poison, minutes, 0xFF, true);
            say(who[k], Did::Word, 0);
            if (!f.up()) {
                if (stand_up(b, who[k], false)) say(who[k], Did::Risen, 0);
                else if (b.fx->mon.troll_up) give_aff(f, b.fx->mon.troll_up, 1, 0xFF, true);    // (a round later)
            }
            if (b.fx->sp.poison_damage) give_aff(f, b.fx->sp.poison_damage, 10, 0xFF, true);
        }
        break;
    case SpellDoes::Hammer:
        // (the hammer itself: the caller, rules::keep_hammer)
        if (b.fx && b.fx->sp.hammer) give_aff(me, b.fx->sp.hammer, pw, pw, true);
        break;
    case SpellDoes::Animate: {
        // Up to the caster's level: the dead (characters, not monsters) back
        // up on the caster's side, run by the computer, until the fight ends
        int left = pw;
        for (int c = 0; c < b.n && left > 0 && b.fx; ++c) {
            Fighter& f = b.f[c];
            if (f.status() != party::Dead || f.rec[0x11A] != 0 || f.gone) continue;
            const int old_team = f.team() ? 1 : 0;
            if (!stand_up(b, c, true)) continue;
            --left;
            f.rec[kTeam] = me.rec[kTeam];
            f.quick = true;
            f.target = -1;
            f.rec[0xE9] = 2;                                // undead
            f.rec[kMove] = 6;
            f.rec[0xDD] = 0;                                // attack level 0
            for (int k = 0; k < 84; ++k) f.rec[0x1E + k] = 0;   // no spells
            f.was_control = f.rec[kControl];
            f.rec[kControl] = f.rec[kControl] > 0x7F ? 0xB2 : 0xB3;
            f.rec[0x11A] = 4;                               // animated dead
            f.rec[kHealth] = party::Animated;
            if (b.fx->sp.animated) give_aff(f, b.fx->sp.animated, 0, old_team << 4 | (pw & 0x0F), true);
            say(c, Did::Risen, 0);
            say(c, Did::Word, 0);
        }
        break;
    }
    case SpellDoes::FullHeal:
        // (Secret's Barkskin with the Game Fixes: AD&D's - no healing, its
        // effect 0x0D for 4 + the level rounds; SPEC 12)
        if (spell == 0x5A && b.fx && b.fx->secret && rules::fix(rules::kFixSBark)) {
            for (int k = 0; k < m; ++k)
                if (b.f[who[k]].up()) give_aff(b.f[who[k]], 0x0D, 4 + pw, 0, false);
            break;
        }
        // Secret's Heal (GAME.OVR 0x2F699; its Barkskin runs it too - the
        // handler table's entry for both - and gives no effect): disease (its
        // list DS 0x1B3E: helpless and the three of the disease's course),
        // blindness, feeblemind cured, then the most hit points less the dice
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            const int st2 = f.status();
            if (st2 != party::Okay && st2 != party::Animated && st2 != party::Unconscious && st2 != party::Dying) continue;
            if (b.fx) {
                bool ill = false;
                const uint8_t ills[4] = {b.fx->held[3], b.fx->sp.ill, b.fx->sp.weak, b.fx->sp.sick};
                for (uint8_t dz : ills) {
                    if (b.fx->heal_no_ills) break;
                    const int at = dz ? find_aff(f, dz) : -1;
                    if (at >= 0) {
                        drop_aff(f, at);
                        ill = true;
                    }
                }
                if (ill && fs.word3) say(who[k], Did::Word3, 0);
                int at = b.fx->blinded ? find_aff(f, b.fx->blinded) : -1;
                if (at >= 0) {
                    drop_aff(f, at);
                    if (fs.word2) say(who[k], Did::Word2, 0);
                }
                // (Death Knights: 0x3D - and its Feeblemind's 0x44 with the Game Fixes)
                const uint8_t fb = b.fx->heal_feeble ? b.fx->heal_feeble : b.fx->feeble;
                at = fb ? find_aff(f, fb) : -1;
                if (at < 0 && b.fx->heal_feeble2 && rules::fix(rules::kFixKHeal)) at = find_aff(f, b.fx->heal_feeble2);
                if (at >= 0) {
                    drop_aff(f, at);
                    if (fs.word4) say(who[k], Did::Word4, 0);
                }
            }
            const int target = f.hp_max() - d.roll(fs.sides, fs.n);
            if (target <= f.hp()) continue;
            f.rec[kHp] = static_cast<uint8_t>(target);
            if (st2 == party::Dying) {
                f.rec[kHealth] = party::Unconscious;
                f.bleeding = 0;
            }
            say(who[k], fs.word ? Did::Word : Did::Healed, target);
        }
        break;
    case SpellDoes::HarmTouch:
        // Harm (GAME.OVR 0x3054D): diseased, then the hit points down to the dice
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            if (resisted(k, e.affect)) continue;
            if (b.fx && b.fx->sp.ill) give_aff(f, b.fx->sp.ill, 0, 0, false);
            if (fs.word) say(who[k], Did::Word, 0);
            const int left = d.roll(fs.sides, fs.n);
            // (the original, GAME.OVR 0x305DB: the damage HP - 1d4 as a byte - under
            // the roll it wraps round to over 250: dead. AD&D's - nothing then -
            // with the switch)
            if (f.hp() == left || (f.hp() < left && rules::fix(rules::kFixHarm))) continue;
            Harm h = hs;
            h.dice = fs.n;
            bool dn = false;
            const int done = harm(b, who[k], (f.hp() - left) & 0xFF, h, d, &dn);
            if (done > 0) say(who[k], Did::Damage, done);
            if (dn) say(who[k], Did::Down, 0);
        }
        break;
    case SpellDoes::Youth:
        // The Elixir of Youth (GAME.OVR 0x30813): its user only (0x7D38)
        for (int k = 0; k < 1; ++k) {
            Fighter& f = me;
            who[k] = caster;
            int age = (f.rec[0x76] | f.rec[0x77] << 8) - (d.roll(fs.sides, fs.n) + fs.plus);
            const bool floor = age < 18;
            if (floor) age = 18;
            f.rec[0x76] = static_cast<uint8_t>(age);
            f.rec[0x77] = static_cast<uint8_t>(age >> 8);
            say(who[k], floor ? Did::Word2 : Did::Word, 0);
        }
        break;
    case SpellDoes::DeathSpell: {
        // Secret's (GAME.OVR 0x31F30): 2 x 4d20 points spent in the targets'
        // order, by Hit Dice - 0 1, 1 2, 2-3 8, 4-5 16, 6 16 (max HP over 51:
        // 20), 7-8 20, more never; no save; flags 2's 8 unharmed
        int points = d.roll(20, 4) * 2;
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            const int hd = f.rec[0xE5];
            const int cost = hd == 0 ? 1 : hd == 1 ? 2 : hd <= 3 ? 8 : hd <= 5 ? 16 : hd == 6 ? (f.hp_max() > 0x33 ? 20 : 16)
                           : hd <= 8 ? 20 : 0xA2;
            if ((f.flags2 & 8) || points < cost) continue;
            points -= cost;
            say(who[k], Did::Word, 0);
            damage(b, who[k], f.hp() + 10);
            f.rec[kHealth] = party::Dead;
            say(who[k], Did::Fallen, 0);
        }
        break;
    }
    case SpellDoes::Disintegrate:
    case SpellDoes::Petrify:
        // Secret's (GAME.OVR 0x3205C, 0x32323): magic resistance, a save
        // against spells, else dead / stoned
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || resisted(k, 0) || saving_throw(f, e.save, 0, d)) continue;
            say(who[k], Did::Word, 0);
            damage(b, who[k], f.hp() + 10);
            f.rec[kHealth] = fs.does == SpellDoes::Petrify ? party::Stoned : party::Dead;
            say(who[k], Did::Fallen, 0);
        }
        break;
    case SpellDoes::Unstone:
        // Secret's Stone to Flesh in a fight (GAME.OVR 0x32120): back up, 1 HP
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (f.status() != party::Stoned) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            f.rec[kHealth] = party::Dead;                   // (stand_up won't lift the stoned)
            if (!stand_up(b, who[k], false)) {
                f.rec[kHealth] = party::Stoned;
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            f.rec[kHp] = 1;
            say(who[k], Did::Risen, 0);
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Stun:
        // Secret's Power Word Stun (GAME.OVR 0x32739): no save; rounds by the
        // hit points left
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            const int hp = f.hp();
            const int rounds = hp >= 1 && hp <= 30 ? d.roll(4, 4) : hp >= 31 && hp <= 60 ? d.roll(4, 2)
                             : hp >= 61 && hp <= 90 ? d.roll(4, 1) : 0;
            if (rounds > 0 && e.affect) give_aff(f, e.affect, rounds, 0, false);
            say(who[k], Did::Word, 0);
        }
        break;
    case SpellDoes::Blade:
        // Darkness's Blade Barrier at the cast (R2; the knives laid by the
        // caller): those in it - magic resistance, a save against spells,
        // else "is cut by knives" and 8d8 (no save for half)
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up() || resisted(k, 0)) continue;
            if (saving_throw(f, e.save, 0, d)) continue;
            say(who[k], Did::Word, 0);
            Harm h = hs;
            h.dice = fs.n;
            bool dn = false;
            const int done = harm(b, who[k], d.roll(fs.sides, fs.n) & 0xFF, h, d, &dn);
            if (done > 0) say(who[k], Did::Damage, done);
            if (dn) say(who[k], Did::Down, 0);
        }
        break;
    case SpellDoes::EnergyDrain:
        // (the level itself and its words: the caller, drain() - no save, no
        // blow, no magic resistance: R3)
        break;
    case SpellDoes::Destroy:
        // Darkness's Destruction (R4): no save
        for (int k = 0; k < m && k < 1; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            if ((f.flags2 & 8) || resists(b, who[k], 0, hs, d)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            say(who[k], Did::Word, 0);
            f.rec[kHp] = 0;
            f.rec[kHealth] = party::Gone;
            fall(b, who[k]);
            say(who[k], Did::Fallen, 0);
        }
        break;
    case SpellDoes::MassCharm: {
        // Darkness's (R5; GAME.OVR 0x2F761): Hit Dice against 2 x level, in
        // the targets' order, until the count is exactly reached; persons only,
        // not large, of the other side ("is unaffected" - word2, not counted);
        // one that would pass the count is left out; a save against spells at
        // -2, else charmed (its side the caster's)
        const int budget = 2 * pw;
        int used = 0;
        const int caster_side = me.team() ? 1 : 0;
        for (int k = 0; k < m && used != budget; ++k) {
            Fighter& f = b.f[who[k]];
            if (!f.up()) continue;
            if (!(f.flags2 & 2) || (f.rec[kSize] & 0x7F) > 1 || (f.team() ? 1 : 0) == caster_side) {
                say(who[k], Did::Word2, 0);
                continue;
            }
            const int hd = f.rec[kHd];
            if (used + hd > budget) continue;
            used += hd;
            if (resisted(k, b.fx ? b.fx->charm : 0)) continue;
            if (saving_throw(f, e.save, -2, d)) {
                say(who[k], Did::Unaffected, 0);
                continue;
            }
            if (!b.fx || !b.fx->charm) continue;
            // (the data as the engine's Charm Person: its own side kept under it for when it ends)
            give_aff(f, b.fx->charm, minutes, (caster_side << 7) | ((f.team() ? 1 : 0) << 6) | 0x20 | (pw & 0x1F), false);
            f.rec[0x197] = static_cast<uint8_t>(caster_side);
            f.target = -1;
            say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::Dance: {
        // Otto's Irresistible Dance (R6; GAME.OVR 0x2F8FB): the touch's blow,
        // then 1d4 + 1 rounds of lost turns and another 1d4 + 1 of dancing;
        // no save
        Fighter& f = b.f[who[0]];
        if (!f.up() || !b.fx) break;
        const int roll = d.roll(20, 1);
        log_roll(who[0], RollKind::Hit, 0xFF, roll, static_cast<int8_t>(me.rec[kHit]) - 40, f.rec[kAc] - 40);
        if (roll == 1 || (roll != 20 && roll + static_cast<int8_t>(me.rec[kHit]) < f.rec[kAc])) {
            say(who[0], Did::Misses, 0);
            break;
        }
        if (resisted(0, b.fx->fumbling)) break;
        if (b.fx->fumbling) give_aff(f, b.fx->fumbling, d.roll(fs.sides, fs.n) + fs.plus, pw, false);
        if (b.fx->dk.dancing) give_aff(f, b.fx->dk.dancing, d.roll(fs.sides, fs.n) + fs.plus, pw, false);
        say(who[0], Did::Word, 0);
        break;
    }
    case SpellDoes::WordBlind: {
        // Power Word Blind (R7; GAME.OVR 0x2F9BF): those of HP max 100 or less
        // while the total stays at 100 or less; no save. The original works
        // out (1d4 + 1) rounds (x 10 for a total under 51) and never uses it -
        // its effect lasts the row's time, 0: for good. AD&D's with the rules
        // fixes (SPEC 12)
        int total = 0;
        for (int k = 0; k < m; ++k) {
            const Fighter& f = b.f[who[k]];
            if (f.hp_max() <= 100 && total + f.hp_max() <= 100) total += f.hp_max();
        }
        int rounds = minutes;
        if (rules::fix(rules::kFixPwBlind)) {
            rounds = d.roll(4, 1) + 1;
            if (total < 51) rounds *= 10;
        }
        int sum = 0;
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            if (f.hp_max() > 100 || sum + f.hp_max() > 100) continue;
            sum += f.hp_max();
            if (!b.fx || resisted(k, b.fx->blinded)) continue;
            give_aff(f, b.fx->blinded, rounds, 0, false);
            say(who[k], Did::Word, 0);
        }
        break;
    }
    case SpellDoes::WordKill: {
        // Power Word Kill (R9; GAME.OVR 0x2FEB2): the first of 11-60 HP max
        // alone; else every one of 10 or less; no save
        auto slay = [&](int k) {
            if (resists(b, who[k], 0, hs, d)) return;
            Fighter& f = b.f[who[k]];
            say(who[k], Did::Word, 0);
            damage(b, who[k], f.hp() + 10);
            f.rec[kHealth] = party::Dead;
            say(who[k], Did::Fallen, 0);
        };
        // With the rules fixes AD&D's (1st edition; Tom, 2026-10-23 - SPEC
        // 12): by hit points now - the first of 11-60 alone, else those of
        // 10 or less while their total stays at 120 or less
        if (rules::adnd(rules::kAdndPwk)) {
            const int h0 = b.f[who[0]].hp();
            if (h0 > 10 && h0 <= 60) {
                if (b.f[who[0]].up()) slay(0);
                break;
            }
            int total = 0;
            for (int k = 0; k < m; ++k) {
                const int h = b.f[who[k]].hp();
                if (!b.f[who[k]].up() || h > 10 || total + h > 120) continue;
                total += h;
                slay(k);
            }
            break;
        }
        if (b.f[who[0]].hp_max() > 10 && b.f[who[0]].hp_max() <= 60) {
            if (b.f[who[0]].up()) slay(0);
            break;
        }
        for (int k = 0; k < m; ++k)
            if (b.f[who[k]].up() && b.f[who[k]].hp_max() <= 10) slay(k);
        break;
    }
    case SpellDoes::Meteors:
        lines += meteors(b, caster, fs, hs, d, out + lines, cap - lines);
        break;
    case SpellDoes::Summon:
        break;                          // (the caller: the fight's reserve)
    case SpellDoes::Restore:
        // (the level itself: the caller, create::restore)
        for (int k = 0; k < m; ++k)
            if (rules::lost_levels(b.f[who[k]].rec[0xE7]) > 0) say(who[k], Did::Word, 0);
        break;
    case SpellDoes::Sleep: {
        int budget = d.roll(4, 4);
        for (int k = 0; k < m; ++k) {
            Fighter& f = b.f[who[k]];
            const int cost = sleep_cost(f, b.fx && b.fx->secret);
            if (!f.up() || f.status() == party::Animated || (e.affect && f.has(static_cast<uint8_t>(e.affect))) ||
                cost > budget)
                continue;
            budget -= cost;
            if (resisted(k, e.affect)) continue;
            if (e.affect) give_aff(f, e.affect, minutes, pw, false);
            if (fs.word) say(who[k], Did::Word, 0);
        }
        break;
    }
    }
    return lines;
}

int bolt_line(const Battle& b, const Tables& t, int caster, int tx, int ty, int len, int* out, int cap)
{
    const Fighter& me = b.f[caster];
    int ddx = tx - me.x, ddy = ty - me.y;
    if (!ddx && !ddy) return 0;
    const int dir = direction(me.x, me.y, tx, ty);
    int n = 0;
    int x = tx, y = ty;
    for (int k = 0; k < len && n < cap; ++k) {
        if (x < 0 || y < 0 || x >= kW || y >= kH || b.ground[y][x] == 0 || tile(b, t, x, y)[0] == 0xFF) break;
        const int w = b.who[y][x];
        if (w) {
            bool seen = false;
            for (int j = 0; j < n; ++j)
                if (out[j] == w - 1) seen = true;
            if (!seen) out[n++] = w - 1;
        }
        x += kDx[dir];
        y += kDy[dir];
    }
    return n;
}

namespace {

// The original's path stepper: half squares (straight 2, slanted 3), the
// count kept in a byte
struct Stepper {
    int x, y, tx, ty, dx, dy, sx, sy, err = 0, steps = 0;
    Stepper(int x0, int y0, int x1, int y1)
        : x(x0), y(y0), tx(x1), ty(y1), dx(x1 > x0 ? x1 - x0 : x0 - x1), dy(y1 > y0 ? y1 - y0 : y0 - y1),
          sx((x1 > x0) - (x1 < x0)), sy((y1 > y0) - (y1 < y0))
    {
    }
    bool step()
    {
        if (dx >= dy) {
            if (x == tx) return false;
            x += sx;
            err += 2 * dy;
            steps += 2;
            if (err >= dx) {
                y += sy;
                err -= 2 * dx;
                steps += 1;
            }
        } else {
            if (y == ty) return false;
            y += sy;
            err += 2 * dx;
            steps += 2;
            if (err >= dy) {
                x += sx;
                err -= 2 * dy;
                steps += 1;
            }
        }
        steps &= 0xFF;
        return true;
    }
};

// The original's bolt (curse_finish_facts.md 2.3). `cap`: the bolt also
// ends where the half squares it has really gone would pass its range -
// used only for a bolt the original would bounce for ever. `looped`: set
// when the same state came round again (a segment that used nothing, four
// times running - the original's carried count)
int bolt_original(const Battle& b, const Tables& t, int caster, int tx, int ty, int length, bool near_rule, int* hits,
                  int hit_cap, BoltSeg* segs, int* n_segs, int seg_cap, bool cap, bool* looped)
{
    int nh = 0;
    *n_segs = 0;
    *looped = false;
    const int cx = b.f[caster].x, cy = b.f[caster].y;
    // The square's move cost (-1: off the field) and who's on it (0 none, fighter + 1)
    auto cost = [&](int x, int y) { return on_field(x, y) && b.ground[y][x] ? tile(b, t, x, y)[0] : -1; };
    auto who = [&](int x, int y) { return on_field(x, y) ? static_cast<int>(b.who[y][x]) : 0; };
    int Tx = tx, Ty = ty, sign = 1, prev = 0;
    int last = who(tx, ty);
    bool wall = false, near = near_rule, capped = false;
    int budget = (length * 2) & 0xFF;
    const int limit = length * 2 + 1;               // the range in half squares (range = half squares / 2)
    int gone = 0;                                   // half squares really gone
    int idle = 0;                                   // segments in a row that used no steps
    while (budget > 0) {
        Stepper p(Tx, Ty, Tx + (Tx - cx) * sign * budget, Ty + (Ty - cy) * sign * budget);
        int px = Tx, py = Ty;                       // where the segment's picture starts
        while (true) {
            if (p.x != p.tx || p.y != p.ty) {
                while (true) {
                    if (cap) {
                        Stepper n = p;
                        if (n.step() && gone + ((n.steps - p.steps) & 0xFF) > limit) {
                            capped = true;
                            break;
                        }
                    }
                    const int before = p.steps;
                    const bool moved = p.step();
                    gone += (p.steps - before) & 0xFF;
                    const int g = cost(p.x, p.y), c = who(p.x, p.y);
                    if (g == 1) wall = false;
                    if (!(moved && (c == 0 || c == last) && g >= 0 && g <= 1 && p.steps < budget)) break;
                }
            }
            const int g = cost(p.x, p.y), c = who(p.x, p.y);
            if (g < 0 || capped) budget = 0;
            if (*n_segs < seg_cap && !(capped && p.x == px && p.y == py)) {
                BoltSeg& s = segs[(*n_segs)++];
                s.x0 = static_cast<uint8_t>(px);
                s.y0 = static_cast<uint8_t>(py);
                s.x1 = static_cast<uint8_t>(p.x < 0 ? 0 : p.x >= kW ? kW - 1 : p.x);
                s.y1 = static_cast<uint8_t>(p.y < 0 ? 0 : p.y >= kH ? kH - 1 : p.y);
            }
            if (capped) break;                      // (the squares before it were passed: nobody new on them)
            px = p.x;
            py = p.y;
            wall = g == 0xFF && b.indoors && !wall;
            if (c > 0 && c != last && nh < hit_cap) hits[nh++] = c - 1;
            last = c;
            if (wall) {
                // A bounce: back toward the caster from here
                Tx = p.x;
                Ty = p.y;
                Stepper q(Tx, Ty, cx, cy);
                while (q.step()) {
                }
                if (near && q.steps <= 8) p.steps = (p.steps + 8) & 0xFF;
                sign = -sign;
                near = false;
                last = 0;
            }
            const int used = (p.steps - prev) & 0xFF;
            budget = used < budget ? budget - used : 0;
            prev = p.steps;
            // (the count of half steps carries over from one segment to the
            // next - coab's sub_5FA44 var_3D - so a bolt bouncing between
            // two walls with a segment as long as the last uses nothing and
            // bounces for ever: the fight fuzzer's Darkness lightning bolt,
            // seed 5 fight 444. The same state again and again)
            if (used) idle = 0;
            else if (++idle > 3) {
                *looped = true;
                budget = 0;
            }
            if (wall || budget == 0) break;
        }
    }
    return nh;
}

// The bolt with Game Fixes: exactly its range (AD&D: a bolt that meets a
// wall rebounds for what is left of its length). Every square it passes
// through counts - a straight step 2 half squares, a slanted one 3, the
// games' own measure (range = half squares / 2) - also after a bounce and
// a square passed again; the step into the wall it bounces off costs
// nothing (it turns at the wall's face); no 8 more near the caster. It
// enters a square only while that stays within the range. Its stops,
// hits, bounces and segments otherwise as the original's.
int bolt_exact(const Battle& b, const Tables& t, int caster, int tx, int ty, int length, int* hits, int hit_cap,
               BoltSeg* segs, int* n_segs, int seg_cap)
{
    int nh = 0;
    *n_segs = 0;
    const int cx = b.f[caster].x, cy = b.f[caster].y;
    auto cost = [&](int x, int y) { return on_field(x, y) && b.ground[y][x] ? tile(b, t, x, y)[0] : -1; };
    auto who = [&](int x, int y) { return on_field(x, y) ? static_cast<int>(b.who[y][x]) : 0; };
    const int limit = length * 2 + 1;
    const int far = length * 2 + 2;                 // a leg's aim: past anywhere it can reach
    int Tx = tx, Ty = ty, sign = 1, gone = 0, last = who(tx, ty);
    bool wall = false;
    auto seg = [&](int x0, int y0, int x1, int y1) {
        if ((x0 == x1 && y0 == y1) || *n_segs >= seg_cap) return;
        BoltSeg& s = segs[(*n_segs)++];
        s.x0 = static_cast<uint8_t>(x0);
        s.y0 = static_cast<uint8_t>(y0);
        s.x1 = static_cast<uint8_t>(x1 < 0 ? 0 : x1 >= kW ? kW - 1 : x1);
        s.y1 = static_cast<uint8_t>(y1 < 0 ? 0 : y1 >= kH ? kH - 1 : y1);
    };
    for (int legs = 0; legs < 64; ++legs) {         // (each bounce needs a floor square gone: ends far sooner)
        Stepper p(Tx, Ty, Tx + (Tx - cx) * sign * far, Ty + (Ty - cy) * sign * far);
        int px = Tx, py = Ty;
        while (true) {
            Stepper n = p;
            const bool moved = n.step();
            const int step = (n.steps - p.steps) & 0xFF;
            if (!moved || gone + step > limit) {    // the range used up
                seg(px, py, p.x, p.y);
                return nh;
            }
            p = n;
            gone += step;
            const int g = cost(p.x, p.y), c = who(p.x, p.y);
            if (g == 1) wall = false;
            if (g < 0) {                            // off the field: it ends
                seg(px, py, p.x, p.y);
                return nh;
            }
            if ((c == 0 || c == last) && g <= 1) continue;
            // A stop: a creature, an obstacle or a wall
            seg(px, py, p.x, p.y);
            px = p.x;
            py = p.y;
            wall = g == 0xFF && b.indoors && !wall;
            if (c > 0 && c != last && nh < hit_cap) hits[nh++] = c - 1;
            last = c;
            if (wall) {
                gone -= step;                       // (it turns at the wall's face)
                Tx = p.x;
                Ty = p.y;
                sign = -sign;
                last = 0;
                break;
            }
        }
    }
    return nh;
}

} // namespace

int bolt_path(const Battle& b, const Tables& t, int caster, int tx, int ty, int length, bool near_rule, int* hits,
              int hit_cap, BoltSeg* segs, int* n_segs, int seg_cap)
{
    *n_segs = 0;
    if (b.f[caster].x == tx && b.f[caster].y == ty) return 0;
    if (rules::fix(rules::kFixBolt)) return bolt_exact(b, t, caster, tx, ty, length, hits, hit_cap, segs, n_segs, seg_cap);
    bool looped = false;
    const int nh = bolt_original(b, t, caster, tx, ty, length, near_rule, hits, hit_cap, segs, n_segs, seg_cap,
                                 false, &looped);
    if (!looped) return nh;
    // The original would bounce for ever: its path, ended at its range
    return bolt_original(b, t, caster, tx, ty, length, near_rule, hits, hit_cap, segs, n_segs, seg_cap, true,
                         &looped);
}

const FightSpell* fight_spell(const FightSpell* table, int n, int spell)
{
    for (int i = 0; table && i < n; ++i)
        if (table[i].spell == spell) return &table[i];
    return nullptr;
}

int heal_target(const Battle& b, int i)
{
    static const int8_t kDx[9] = {0, 1, 1, 1, 0, -1, -1, -1, 0}, kDy[9] = {-1, -1, 0, 1, 1, 1, 0, -1, 0};
    const Fighter& f = b.f[i];
    int lowest = -1, low_hp = 0xFF, body = -1;
    for (int dir = 0; dir < 9; ++dir) {
        const int x = f.x + kDx[dir], y = f.y + kDy[dir];
        if (!on_field(x, y)) continue;
        if (const int w = b.who[y][x]) {
            const int c = w - 1;
            const Fighter& o = b.f[c];
            if (o.team() != f.team() || o.hp() >= o.hp_max()) continue;
            if (o.hp() < low_hp || (c == i && o.hp() < o.hp_max() / 2)) {
                lowest = c;
                low_hp = o.hp();
            }
        } else if (is_body(b, b.ground[y][x])) {
            for (int c = 0; c < b.n; ++c) {
                const Fighter& o = b.f[c];
                const int s = o.status();
                if (o.member < 0 || o.size || o.x != x || o.y != y) continue;
                if (s == party::Dead || s == party::Stoned || s == party::Gone) continue;
                if (rules::fix(rules::kFixHealDead) && o.team() != f.team()) continue;
                body = c;
            }
        }
    }
    return low_hp < 8 || body < 0 ? lowest : body;
}

bool spell_targets(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell& fs, int sp, int pw,
                   create::Dice& d, int* targets, int* n_targets, int judge)
{
    *n_targets = 0;
    Fighter& f = b.f[i];
    if (fs.does == SpellDoes::NotYet) return false;
    const spells::Entry e = spells::entry(st, sp);
    const int my = f.team() ? 1 : 0;
    int reach = e.range == -1 ? 1 : e.range + e.range_level * pw;
    if (reach < 1) reach = 1;
    const int aim = e.aim & 0x0F;
    if (fs.does == SpellDoes::Youth || fs.does == SpellDoes::Unstone) return false;      // (never the computer's)
    const bool by_foe = b.fx && b.fx->foe_byte;
    const int jd = judge > 0 ? judge : sp;
    if (by_foe && spells::entry(st, jd).foe == 0) {
        // At itself / its side, no further check (Facts::foe_byte)
        if (fs.does == SpellDoes::Teleport) return false;
        if (jd == 3) {
            const int c = heal_target(b, i);
            if (c < 0) return false;
            targets[(*n_targets)++] = c;
            return true;
        }
        if (e.targets == spells::kParty && fs.does != SpellDoes::Theirs) {
            for (int c = 0; c < b.n && *n_targets < kMaxFighters; ++c)
                if (b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) == my) targets[(*n_targets)++] = c;
            return *n_targets > 0;
        }
        if (aim >= 8 && aim <= 14) *n_targets = in_area(b, t, f.x, f.y, e.aim & 7, targets, kMaxFighters);
        else targets[(*n_targets)++] = i;
        return *n_targets > 0;
    }
    if (by_foe) goto enemy;
    // For their own good
    if (fs.does == SpellDoes::Heal || fs.does == SpellDoes::FullHeal) {
        if (f.hp() * 2 >= f.hp_max()) return false;
        targets[(*n_targets)++] = i;
        return true;
    }
    if (e.targets == spells::kParty && fs.does != SpellDoes::Theirs) {
        // Their whole side
        if (e.affect && f.has(static_cast<uint8_t>(e.affect))) return false;
        for (int c = 0; c < b.n && *n_targets < kMaxFighters; ++c)
            if (b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) == my) targets[(*n_targets)++] = c;
        return *n_targets > 0;
    }
    if (aim == 0 || fs.does == SpellDoes::Ours || fs.does == SpellDoes::Prayer || fs.does == SpellDoes::Mirror ||
        fs.does == SpellDoes::Haste) {
        if (e.affect && f.has(static_cast<uint8_t>(e.affect))) return false;
        if (fs.does == SpellDoes::FireShield && b.fx && hasx(f, b.fx->sp.zap)) return false;     // shielded already
        if (fs.does == SpellDoes::Teleport) return false;
        if (aim >= 8 && aim <= 14) {
            *n_targets = in_area(b, t, f.x, f.y, e.aim & 7, targets, kMaxFighters);
        } else {
            targets[(*n_targets)++] = i;
        }
        return true;
    }
enemy:
    // Against the enemy: one in reach and sight
    int cand[kMaxFighters], nc = 0;
    for (int c = 0; c < b.n; ++c) {
        const Fighter& o = b.f[c];
        int sq;
        if (!o.up() || !o.size || (o.team() ? 1 : 0) == my || hidden(b, i, c)) continue;
        if (!range(b, t, i, c, false, &sq) || sq > reach) continue;
        cand[nc++] = c;
    }
    if (!nc) return false;
    const int tg = cand[d.roll(nc, 1) - 1];
    if (fs.does == SpellDoes::Bolt) {
        *n_targets = bolt_line(b, t, i, b.f[tg].x, b.f[tg].y, 7, targets, kMaxFighters);
    } else if ((aim >= 8 && aim <= 14) || fs.does == SpellDoes::Cloud) {
        int in[kMaxFighters];
        int cx = b.f[tg].x, cy = b.f[tg].y;
        if (fs.does == SpellDoes::Cloud) cloud_corner(b, i, &cx, &cy);
        const int ni = fs.does == SpellDoes::Cloud ? cloud_fighters(b, cx, cy, in, kMaxFighters)
                                                   : in_area(b, t, b.f[tg].x, b.f[tg].y, e.aim & 7, in, kMaxFighters);
        for (int k = 0; k < ni; ++k)
            if ((b.f[in[k]].team() ? 1 : 0) == my && !saving_throw(b.f[in[k]], e.save, my ? 8 : -2, d)) return false;
        for (int k = 0; k < ni; ++k) targets[(*n_targets)++] = in[k];
    } else if (aim == 5) {
        // One by one at random (repeats lower the budget) until 2+ pass it
        const bool by_size = fs.does == SpellDoes::Faerie;
        int budget = by_size ? pw : d.roll(4, 2);
        targets[(*n_targets)++] = tg;
        for (int tries = 0; tries < 64 && budget > 0 && *n_targets < kMaxFighters &&
                            !picks_done(b, targets, *n_targets, budget, by_size);
             ++tries) {
            const int c = cand[d.roll(nc, 1) - 1];
            bool again = false;
            for (int k = 0; k < *n_targets; ++k) again = again || targets[k] == c;
            if (again) --budget;
            else targets[(*n_targets)++] = c;
        }
    } else {
        // (every other aim - 1-4, Hold Person's 6, 7: the low nibble's
        // two bits + 1 picks, each one at random among those in reach; a
        // repeat uses a pick up; one held already stops a hold / sleep -
        // coab's ovr014 target() for the computer. Pool's Grishnak: Hold
        // Person on up to three, DOSBox "BAKSHI is held", "BROTHER SEAN is
        // unaffected" from one cast)
        int picks = (e.aim & 3) + 1;
        int c = tg;
        while (picks > 0) {
            if ((fs.does == SpellDoes::Hold || fs.does == SpellDoes::Sleep) && helpless(b, b.f[c])) break;
            bool again = false;
            for (int k = 0; k < *n_targets; ++k) again = again || targets[k] == c;
            if (!again) targets[(*n_targets)++] = c;
            if (--picks > 0) c = cand[d.roll(nc, 1) - 1];
        }
    }
    return *n_targets > 0;
}

int pick_cost(const Fighter& f, bool by_size)
{
    if (by_size) {
        switch (f.rec[kSize]) {
        case 1: return 1;
        case 2: case 3: return 2;
        case 4: return 4;
        default: return 0;
        }
    }
    switch (f.rec[kHd]) {
    case 0: case 1: return 1;
    case 2: return 2;
    case 3: return 4;
    default: return 8;
    }
}

bool picks_done(const Battle& b, const int* picked, int n, int budget, bool by_size)
{
    int total = 0;
    for (int k = 0; k < n; ++k) total += pick_cost(b.f[picked[k]], by_size);
    return n >= 2 && total > budget;
}

bool ai_heal_spell(const AiCast* ai, int sp)
{
    const uint8_t* h = ai ? ai->heal : nullptr;
    if (!h) return sp == 3;
    for (int k = 0; k < 3; ++k)
        if (h[k] && h[k] == sp) return true;
    return false;
}

namespace {
// Effect `type` is in the held list (Facts::held)
bool held_effect(const Battle& b, int type)
{
    if (!b.fx || !type) return false;
    for (uint8_t h : b.fx->held)
        if (h && h == type) return true;
    return false;
}

bool held_now(const Battle& b, const Fighter& o)
{
    if (!b.fx) return false;
    for (uint8_t h : b.fx->held)
        if (h && o.has(h)) return true;
    return false;
}

int ai_level(const Fighter& f, const AiCast& ai, int cls)
{
    return ai.raw_levels ? static_cast<int8_t>(f.rec[0x109 + cls]) : skill_level(f.rec, cls);
}
} // namespace

int finder_reach(Battle& b, const Tables& t, int i, int reach, bool own, create::Dice& d)
{
    const Fighter& f = b.f[i];
    const int my = f.team() ? 1 : 0;
    int list[kMaxFighters], n = 0;
    for (int c = 0; c < b.n && n < kMaxFighters; ++c) {
        const Fighter& o = b.f[c];
        if (!o.up() || !o.size || ((o.team() ? 1 : 0) == my) != own) continue;
        int sq = 0;
        if (c != i && (!range(b, t, i, c, false, &sq) || sq > reach)) continue;
        list[n++] = c;
    }
    auto seen = [&](int c) { return own ? !hidden(b, i, c) : seen_enemy(b, i, c); };
    // (the originals' two passes - the second as the first, its target never kept)
    for (int pass = 0; pass < 2 && n; ++pass) {
        int l[kMaxFighters];
        for (int k = 0; k < n; ++k) l[k] = list[k];
        if (t.finder_scan) {
            int k = d.roll(n, 1) - 1;
            for (int left = n; left > 0; --left, k = (k + 1) % n)
                if (seen(l[k])) return l[k];
        } else {
            int left = n;
            const int tries0 = t.finder_queen ? n : 20;
            if (t.finder_queen) (void)d.roll(n, 1);
            for (int tries = tries0; tries > 0 && left > 0; --tries) {
                const int k = d.roll(n, 1) - 1;
                if (l[k] < 0) continue;
                if (seen(l[k])) return l[k];
                l[k] = -1;
                --left;
            }
        }
    }
    return -1;
}

bool ai_judge(Battle& b, const Tables& t, const classes::Tables& st, int i, int jd, int level, create::Dice& d)
{
    const spells::Entry e = spells::entry(st, jd);
    if (e.priority < level) return false;
    Fighter& f = b.f[i];
    const AiCast* ai = t.ai;
    const bool heal = ai_heal_spell(ai, jd);
    if (heal && heal_target(b, i) >= 0) return true;
    if (!heal && e.foe == 0) return true;
    // At the enemy: one within its reach, seen or not
    const int my = f.team() ? 1 : 0;
    int reach = e.range == -1 ? 1 : e.range + e.range_level * power_of(f, st, jd);
    if (reach < 1) reach = 1;
    int cand[kMaxFighters], nc = 0;
    for (int c = 0; c < b.n; ++c) {
        const Fighter& o = b.f[c];
        int sq = 0;
        if (!o.up() || !o.size || (o.team() ? 1 : 0) == my) continue;
        if (!range(b, t, i, c, false, &sq) || sq > reach) continue;
        cand[nc++] = c;
    }
    if (!nc) return false;
    if (!e.area) return true;
    // Each candidate's area: a friend there failing its save (byte 8 = 1:
    // friends not asked; PoolRad: a friend there at all) - no use
    for (int k = 0; k < nc; ++k) {
        int in[kMaxFighters];
        const int ni = in_area(b, t, b.f[cand[k]].x, b.f[cand[k]].y, e.area, in, kMaxFighters);
        bool bad = false;
        for (int j = 0; j < ni; ++j) {
            const Fighter& o = b.f[in[j]];
            if ((o.team() ? 1 : 0) != my) continue;
            if (ai && ai->pool_area) bad = true;
            else if (e.on_save != 1 && !saving_throw(o, e.save, my ? 8 : -2, d)) bad = true;
        }
        if (bad) return false;
    }
    return true;
}

int ai_use(const Battle& b, const Tables& t, const classes::Tables& st, int i, int sp, int c, bool own)
{
    const Fighter& f = b.f[i];
    const Fighter& o = b.f[c];
    const AiCast* ai = t.ai;
    const int want = own ? (f.team() ? 1 : 0) : (f.team() ? 0 : 1);
    if ((o.team() ? 1 : 0) != want) return ai && ai->queen_mr ? -40 : -10;
    const spells::Entry e = spells::entry(st, sp);
    auto test = [&](uint8_t op, uint8_t a) {
        switch (op) {
        case kAiLacks: return !o.has(a);
        case kAiHas: return o.has(a);
        case kAiCasterLacks: return !f.has(a);
        case kAiNoFoeNear: {
            for (int k = 0; k < b.n; ++k) {
                const Fighter& x = b.f[k];
                if (k == c || !x.up() || !x.size || (x.team() ? 1 : 0) == (o.team() ? 1 : 0)) continue;
                const int dx = x.x - o.x, dy = x.y - o.y;
                if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) return false;
            }
            return true;
        }
        case kAiHurt: return o.hp_max() > o.hp();
        case kAiPerson: return o.rec[0x11A] != 0;
        case kAiFlag: return (o.rec[0x14B] & a) != 0;
        case kAiFlag2: return (o.flags2 & a) != 0;
        case kAiNoFlag2: return (o.flags2 & a) == 0;
        case kAiSize: return o.rec[kSize] == a;
        case kAiHdBelow: return o.rec[kHd] < a;
        default: return true;
        }
    };
    int r = -1;
    for (int k = 0; ai && k < ai->n_use && r < 0; ++k) {
        const AiUse& u = ai->use[k];
        bool mine = false;
        for (uint8_t s : u.spells) mine = mine || (s && s == sp);
        if (!mine) continue;
        bool all = true, any = false;
        for (int j = 0; j < 4 && u.op[j]; ++j) {
            const bool v = test(u.op[j], u.arg[j]);
            all = all && v;
            any = any || v;
        }
        r = u.mode == 1 ? any : u.mode == 2 ? (all ? 0 : 1) : all;
        if (u.mode == 2 && all) return ai->queen_mr ? -40 : -10;
    }
    if (r < 0) r = e.affect == 0 || !o.has(static_cast<uint8_t>(e.affect)) ? 1 : 0;
    if (r <= 0 || !ai) return r;
    if (ai->globe5 && e.level < 5 && o.has(ai->globe5)) r = 0;
    if (ai->globe4 && e.level < 4 && o.has(ai->globe4)) r = 0;
    if (ai->queen_mr) {
        // (DQK.EXE 0x294A3: over 40 the tiers - over 130 none, else 1-3 - the
        // globes' 0 forgotten)
        if (o.magic_res > 0x28) r = o.magic_res > 0x82 ? 0 : 1;
    } else if (o.magic_res > ai->mr_cap) {
        r = 0;
    }
    return r;
}

// The by-priority games' area finder (Darkness GAME.OVR 0x22976, Treasures
// 0x2AC37 - the same code; Death Knights 0x23207 with a half of 9 and no
// sets): every square within reach of the caster (or, when reach + radius
// passes the half, of its target) sums the use test of each
// active fighter its area would take - the shape's rows' half-widths, the
// sum a signed byte; the best sum over 0 wins (a tie a 25% chance to take
// it - 0xEC:0x25), on the field (x 0-49, y 0-23) and in reach and sight of
// the caster (0x130:0x39). False: no square - the spell has no target
bool ai_area_centre(const Battle& b, const Tables& t, const classes::Tables& st, int i, int sp, int reach, int r,
                    bool own, create::Dice& d, int* ox, int* oy)
{
    const Fighter& f = b.f[i];
    const bool lo_only = sp == t.area_lo[0] || sp == t.area_lo[1];
    const bool quarter = sp == t.area_quarter[0] || sp == t.area_quarter[1];
    int far = reach + r, near = reach;
    int cx = f.x, cy = f.y;
    if (far > t.area_cap) {
        far = t.area_cap;
        near = t.area_cap - r;
        if (f.target >= 0 && f.target < b.n && b.f[f.target].size) {
            cx = b.f[f.target].x;
            cy = b.f[f.target].y;
        }
    }
    const int x0 = cx - (lo_only ? near : far), y0 = cy - (lo_only ? near : far);
    const int x1 = cx + far, y1 = cy + far;
    // (on the heap only while it runs - 2.7 KB; none: false and *ox -2, the
    // caller then takes the one-pick way)
    auto* grid = static_cast<int16_t(*)[37]>(calloc(37 * 37, sizeof(int16_t)));
    if (!grid) {
        *ox = -2;
        return false;
    }
    // (the DAX games' sums are bytes, signed - they wrap; the Dark Queen's words)
    auto add = [&](int16_t& g, int v) {
        g = t.area_queen ? static_cast<int16_t>(g + v) : static_cast<int16_t>(static_cast<int8_t>(g + v));
    };
    auto half = [&](int dy) -> int {
        const int k = dy * 3 + r + 12;
        return k >= 0 && k < 37 ? t.area_shape[k] : 0;
    };
    for (int c = 0; c < b.n; ++c) {
        const Fighter& o = b.f[c];
        if (!o.size || !o.up()) continue;
        if (o.x < x0 || o.x > x1 || o.y < y0 || o.y > y1) continue;
        const int score = static_cast<int8_t>(ai_use(b, t, st, i, sp, c, own));
        int dlo = quarter ? 0 : -r, dhi = r;
        if (o.y + dlo < cy - near) dlo = cy - near - o.y;
        if (o.y + dhi > cy + near) dhi = cy + near - o.y;
        for (int dy = dlo; dy <= dhi; ++dy) {
            int xl = quarter ? o.x : o.x - half(dy), xh = o.x + half(dy);
            if (xl < cx - near) xl = cx - near;
            if (xh > cx + near) xh = cx + near;
            for (int x = xl; x <= xh; ++x) {
                const int gx = x - cx + 18, gy = o.y + dy - cy + 18;
                if (gx >= 0 && gx < 37 && gy >= 0 && gy < 37) add(grid[gx][gy], score);
            }
        }
    }
    int best = 0;
    bool found = false;
    for (int dx = -near; dx <= near; ++dx)
        for (int dy = -near; dy <= near; ++dy) {
            const int v = grid[dx + 18][dy + 18];
            if (!(v > best || (v == best && v > 0 && d.roll(100, 1) <= 25))) continue;
            const int x = cx + dx, y = cy + dy;
            if (x < 0 || x > 0x31 || y < 0 || y >= 0x18) continue;
            int len = 0;
            if (!path_xy(b, t, f.x, f.y, x, y, false, &len) || len > 2 * reach + 1) continue;
            best = v;
            *ox = x;
            *oy = y;
            found = true;
        }
    free(grid);
    return found && best > 0;
}

int ai_targets(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell& fs, int sp, int pw,
               create::Dice& d, int* targets, int judge)
{
    int n = 0;
    Fighter& f = b.f[i];
    const AiCast* ai = t.ai;
    const bool pri = ai && ai->kind == 1;
    if (fs.does == SpellDoes::NotYet || fs.does == SpellDoes::Youth || fs.does == SpellDoes::Unstone) return 0;
    const spells::Entry e = spells::entry(st, sp);
    const int jd = judge > 0 ? judge : sp;
    const spells::Entry je = spells::entry(st, jd);
    const int my = f.team() ? 1 : 0;
    int reach = e.range == -1 ? 1 : e.range + e.range_level * pw;
    if (reach < 1) reach = 1;
    const int aim = e.aim & 0x0F;
    const bool own = je.foe == 0;
    // One pick (Curse 0x15384: the finder at its reach, a held one not for a
    // hold; Darkness 0x2033A: the finder on the side the row names, then the
    // use test on it)
    auto pick = [&]() -> int {
        if (pri) {
            const int c = finder_reach(b, t, i, reach, own, d);
            return c >= 0 && ai_use(b, t, st, i, sp, c, own) > 0 ? c : -1;
        }
        const int c = finder_reach(b, t, i, reach, false, d);
        if (c < 0 || (held_effect(b, je.affect) && held_now(b, b.f[c]))) return -1;
        return c;
    };
    // (Darkness / Treasures / Death Knights: an area's centre by their area finder - aim 9-14,
    // either side's spells: GAME.OVR 0x20480 with the computer's flag)
    b.ai_cx = b.ai_cy = -1;
    if (pri && t.area_known && aim >= 9 && aim <= 14 && fs.does != SpellDoes::Bolt && e.targets != spells::kParty &&
        fs.does != SpellDoes::Teleport) {
        int r = aim - 8;
        if (t.area_queen && b.underwater && sp == 0x57) r = 3;          // (DQK.EXE 0x2964E)
        else if (t.area_queen && b.underwater && sp == 0x33) r = 2;
        if ((sp == t.area_fire[0] || sp == t.area_fire[1]) && !b.indoors) --r;
        int cx = -1, cy = -1;
        if (ai_area_centre(b, t, st, i, sp, reach, r, own, d, &cx, &cy)) {
            b.ai_cx = static_cast<int8_t>(cx);
            b.ai_cy = static_cast<int8_t>(cy);
            if (fs.does == SpellDoes::Cloud) {
                int kx = cx, ky = cy;
                cloud_corner(b, i, &kx, &ky);
                return cloud_fighters(b, kx, ky, targets, kMaxFighters);
            }
            return in_area(b, t, cx, cy, e.aim & 7, targets, kMaxFighters);
        }
        if (cx != -2) return 0;
    }
    if (own && !(pri && aim != 0 && aim < 8 && e.targets != spells::kParty)) {
        // At itself / its side
        if (fs.does == SpellDoes::Teleport) return 0;
        if (!pri && ai_heal_spell(ai, jd)) {
            const int c = heal_target(b, i);
            if (c < 0) return 0;
            targets[n++] = c;
            return n;
        }
        if (e.targets == spells::kParty && fs.does != SpellDoes::Theirs) {
            for (int c = 0; c < b.n && n < kMaxFighters; ++c)
                if (b.f[c].up() && b.f[c].size && (b.f[c].team() ? 1 : 0) == my) targets[n++] = c;
            return n;
        }
        if (aim >= 8 && aim <= 14) return in_area(b, t, f.x, f.y, e.aim & 7, targets, kMaxFighters);
        targets[n++] = i;
        return n;
    }
    if (aim == 0) {
        targets[n++] = i;
        return n;
    }
    const int tg = pick();
    if (tg < 0) return 0;
    if (fs.does == SpellDoes::Bolt) return bolt_line(b, t, i, b.f[tg].x, b.f[tg].y, 7, targets, kMaxFighters);
    if (fs.does == SpellDoes::Cloud) {
        int kx = b.f[tg].x, ky = b.f[tg].y;
        cloud_corner(b, i, &kx, &ky);
        return cloud_fighters(b, kx, ky, targets, kMaxFighters);
    }
    if (aim >= 8 && aim <= 14) return in_area(b, t, b.f[tg].x, b.f[tg].y, e.aim & 7, targets, kMaxFighters);
    if (aim == 15) {                        // (Curse 0x15599 +0x214: the one picked)
        targets[n++] = tg;
        return n;
    }
    if (aim == 5) {
        // One by one (repeats lower the budget) until 2+ pass it
        const bool by_size = fs.does == SpellDoes::Faerie;
        int budget = by_size ? pw : d.roll(4, 2);
        targets[n++] = tg;
        for (int tries = 0; tries < 64 && budget > 0 && n < kMaxFighters && !picks_done(b, targets, n, budget, by_size);
             ++tries) {
            const int c = pick();
            if (c < 0) break;
            bool again = false;
            for (int k = 0; k < n; ++k) again = again || targets[k] == c;
            if (again) --budget;
            else targets[n++] = c;
        }
        return n;
    }
    // (aims 1-4, 6, 7: the low nibble's two bits + 1 picks, each the finder's;
    // a repeat uses a pick up; none found ends them)
    int picks = (e.aim & 3) + 1;
    int c = tg;
    while (picks > 0 && c >= 0) {
        bool again = false;
        for (int k = 0; k < n; ++k) again = again || targets[k] == c;
        if (!again && n < kMaxFighters) targets[n++] = c;
        if (--picks > 0) c = pick();
    }
    return n;
}

int choose_spell(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell* table, int n_table,
                 create::Dice& d, int* targets, int* n_targets)
{
    *n_targets = 0;
    Fighter& f = b.f[i];
    const AiCast* ai = t.ai;
    const int from = ai ? ai->list_from : 0, to = ai ? ai->list_to : 83;
    if (ai && ai->kind == 1) {
        // By priority (Darkness GAME.OVR 0x9DAD): the memorized places in use
        // (not being memorized, castable in fights) sorted - each before the
        // first of no higher priority -, then each in turn (one the same as
        // the one before passed over) until one has a use (0x22831: at itself
        // for aim 0, else anyone within its reach on the side its row names)
        uint8_t list[84];
        int n = 0;
        for (int k = from; k <= to && k < 84; ++k) {
            const uint8_t v = f.rec[0x1E + k];
            if (!v || v >= 0x80 || !spells::entry(st, v).when) continue;
            const int pv = spells::entry(st, v).priority;
            int at = 0;
            while (at < n && spells::entry(st, list[at]).priority > pv) ++at;
            for (int j = n; j > at; --j) list[j] = list[j - 1];
            list[at] = v;
            ++n;
        }
        int chosen = 0, last = 0;
        for (int k = 0; k < n && !chosen; ++k) {
            const int sp = list[k];
            if (sp == last) continue;
            last = sp;
            const FightSpell* fs = fight_spell(table, n_table, sp);
            if (!fs || fs->does == SpellDoes::NotYet) continue;
            const spells::Entry e = spells::entry(st, sp);
            const bool own = e.foe == 0;
            if ((e.aim & 0x0F) == 0) {
                if (ai_use(b, t, st, i, sp, i, own) > 0) chosen = sp;
                continue;
            }
            int reach = e.range == -1 ? 1 : e.range + e.range_level * power_of(f, st, sp);
            if (reach < 1) reach = 1;
            int in[kMaxFighters];
            const int ni = in_area(b, t, f.x, f.y, reach, in, kMaxFighters);
            for (int j = 0; j < ni && !chosen; ++j)
                if (b.f[in[j]].up() && ai_use(b, t, st, i, sp, in[j], own) > 0) chosen = sp;
        }
        if (!chosen) return 0;
        // The fighters' chance (Darkness 0xA00A): a d100 over 4 x their
        // fighting classes' levels (a byte), then a d5 up to its priority
        int sum = 0;
        for (uint8_t cls : ai->fight_cls)
            if (cls != 0xFF) sum += ai_level(f, *ai, cls);
        if (d.roll(100, 1) <= ((sum & 0xFF) * 4 & 0xFF)) return 0;
        if (d.roll(5, 1) > spells::entry(st, chosen).priority) return 0;
        const FightSpell* fs = fight_spell(table, n_table, chosen);
        *n_targets = ai_targets(b, t, st, i, *fs, chosen, power_of(f, st, chosen), d, targets);
        return chosen;
    }
    // The d7 rounds (Curse GAME.OVR 0xBC46)
    uint8_t list[84];
    int n = 0;
    for (int k = from; k <= to && k < 84; ++k) {
        const uint8_t v = f.rec[0x1E + k];
        if (v && (!ai || ai->high_too || v < 0x80)) list[n++] = v;
    }
    // (the d7 is rolled with or without spells - PoolRad GAME.OVR 0xB165:
    // the dice go as the original's)
    const int rounds = d.roll(7, 1);
    if (!n) return 0;
    int chosen = 0;
    for (int r = 0, level = 7; r < rounds && !chosen; ++r, --level)
        for (int pick = 0; pick < 3 && !chosen; ++pick) {
            const int sp = list[d.roll(n, 1) - 1];
            // (being memorized: the original reads a row past its table -
            // never cast here)
            if (sp & 0x80) continue;
            const FightSpell* fs = fight_spell(table, n_table, sp);
            if (!fs || fs->does == SpellDoes::NotYet) continue;
            if (ai_judge(b, t, st, i, sp, level, d)) chosen = sp;
        }
    if (!chosen) return 0;
    *n_targets = ai_targets(b, t, st, i, *fight_spell(table, n_table, chosen), chosen, power_of(f, st, chosen), d, targets);
    return chosen;
}

int choose_item(Battle& b, const Tables& t, const classes::Tables& st, int i, const items::Names& names,
                const FightSpell* table, int n_table, create::Dice& d, int* targets, int* n_targets)
{
    *n_targets = 0;
    Fighter& f = b.f[i];
    // (the d7 first, items or not - PoolRad GAME.OVR 0xAFBA)
    const int rounds = d.roll(7, 1);
    if (!f.items || !f.n_items) return -1;
    for (int r = 0, level = 7; r < rounds; ++r, --level)
        for (int k = 0; k < f.n_items; ++k) {
            const uint8_t* it = f.items[k];
            const int slot = names.type(it[0x2E]).slot;
            const bool scroll = (slot >= 11 && slot <= 13) ||
                                (b.fx && b.fx->items.scrolls[0] &&
                                 (it[0x2E] == b.fx->items.scrolls[0] || it[0x2E] == b.fx->items.scrolls[1]));
            if (!it[0x34] || scroll || it[0x3E] >= 0x80 || !it[0x3D]) continue;
            // (Pool: the spell is the id less 0x17 over 0x38, and judged so - ovr10+04CB;
            // Curse: the id itself, judged by the row 0x17 back - GAME.OVR 0xBEE5)
            const int sp = magic::item_spell(it, st.lay.pool);
            const FightSpell* fs = fight_spell(table, n_table, sp);
            if (!fs || fs->does == SpellDoes::NotYet) continue;
            const int judge = sp > 0x38 ? sp - 0x17 : sp;
            if (!ai_judge(b, t, st, i, judge, level, d)) continue;
            *n_targets = ai_targets(b, t, st, i, *fs, sp, power_of(f, st, sp, true), d, targets, judge);
            return k;
        }
    return -1;
}

Morale morale(Battle& b, const Tables& t, int i)
{
    Fighter& f = b.f[i];
    if (f.rec[kControl] < 0x80) return Morale::Fight;
    // Gateway's black dragon (0x9E, its morale list 01 02 0B 9E - GAME.OVR
    // 0x15220): in the fight, under 20 hit points and its side's count (DS
    // 0x824C + side: those in the fight) 1 or less - it "Surrenders"; the
    // enemy's adds 1 to the area word (b.yielded: the caller's)
    if (b.fx && hasx(f, b.fx->gw.surrender) && f.up() && f.hp() < 20) {
        int count = 0;
        for (int c = 0; c < b.n; ++c)
            if (b.f[c].up() && b.f[c].size && b.f[c].team() == f.team()) ++count;
        if (count <= 1) {
            b.yielded = f.team() == 1;
            return Morale::Surrender;
        }
    }
    // Its effects on the morale figure, in the order it has them (the
    // originals' CheckAffectsEffect: Bless +5, Curse -5 but never below 0 -
    // coab's Curse handler; a figure brought to 0 is a failed test)
    auto effects = [&](int m) {
        for (int k = 0; b.fx && f.n_aff && k < *f.n_aff; ++k) {
            if (b.fx->bless && f.aff[k][0] == b.fx->bless) m = (m + 5) & 0xFF;   // (a byte: "add byte [0x6fbc],5")
            else if (b.fx->curse && f.aff[k][0] == b.fx->curse) m = m < 5 ? 0 : m - 5;
        }
        return m;
    };
    int m = (f.rec[kControl] & 0x7F) * 2;
    if (t.morale_cap && m > 102) m = 0;        // (not Darkness's, Treasures', the Dark Queen's - round 19)
    m = effects(m);
    b.morale_fig = m;                           // (the routine's figure, DS 0x6FBC: Tables::step_npc reads it)
    const int lost = f.hp_max() ? 100 - f.hp() * 100 / f.hp_max() : 0;
    if (!(m < lost || m == 0)) return Morale::Fight;
    const int m2 = effects(b.enemy_health);
    b.morale_fig = m2;
    if (!(m2 < 100 - b.morale_base || m2 == 0 || !f.team())) return Morale::Fight;
    // Its moves against the fastest enemy's, each as the round gives them
    // (coab's CalcMoves / MaxOppositionMoves: movement 1-96, else 1, x 2,
    // haste x 2, slow / 2 - then halved): it flees when none is faster
    auto moves = [&](const Fighter& o) {
        int mv = o.rec[kMove];
        if (mv < 1 || mv > 96) mv = 1;
        mv *= 2;
        if (b.fx && hasx(o, b.fx->haste)) mv *= 2;
        if (b.fx && hasx(o, b.fx->slow)) mv /= 2;
        return mv / 2;
    };
    int fastest = 0;
    for (int c = 0; c < b.n; ++c) {
        const Fighter& o = b.f[c];
        if (o.up() && o.size && o.team() != f.team() && moves(o) > fastest) fastest = moves(o);
    }
    (void)t;
    if (fastest <= moves(f)) return Morale::Flee;
    if (f.rec[0x13] > 5) return Morale::Surrender;
    return Morale::Fight;
}

// Pools of Darkness's (the fights' rules facts R13; overlay 0xA1, GAME.OVR
// 0x1F71A): the cleric's level or the paladin's - 2, 9-13 -> 9, 14+ -> 10,
// less the script's penalty (index 0: never); one d20; the undead in sight
// not yet turned, the highest type up to a limit (13 first): its value sets
// the count (D*: 1d6 + 6, else 1d12) the first time; the roll at least the
// value: turned (> 0) or destroyed (0, D* -1), the count down (D*'s extra 6);
// too low: the limit - 1 and a weaker type next
// Pools of Darkness's / Treasures' skill level (Darkness GAME.OVR 0x392EE,
// Treasures 0x4392C): a human whose first class has passed its former
// level - the larger of the class's level and its former one; else the
// level (Death Knights' turning reads the levels: rule 3; the Dark Queen's
// too, DQK.EXE 0xBE14 - a class's level, at least 0: rule 4)
static int dk_skill(const Rec& r, const Tables& t, int cls)
{
    const int lv = r[kLevels + cls];
    if (t.turn_rule >= 3 || r[0x74] != 7) return lv;
    int k = 0;
    while (k < 6 && r[kLevels + k] == 0) ++k;
    const int old = r[kLevels + k] > r[0xE6] ? r[0x111 + cls] : 0;
    return lv > old ? lv : old;
}

static int turn_undead_dk(Battle& b, const Tables& t, int cleric, create::Dice& d, int* out, int cap)
{
    Fighter& me = b.f[cleric];
    ++me.undead_turns;
    const int cl = dk_skill(me.rec, t, 0), pa = dk_skill(me.rec, t, 3) - 2;
    int lv = cl > pa ? cl : pa;
    if (t.turn_rule >= 3 && me.god == 2) lv += 2;     // (Death Knights, the Dark Queen: Majere's)
    int col = lv <= 8 ? lv : lv < 14 ? 9 : 10;
    col = b.turn_minus > col ? 0 : col - b.turn_minus;
    const int roll = d.roll(20, 1);
    int count = -1, extra = 6, limit = 13, n = 0;
    const int my = me.team() ? 1 : 0;
    while (n < cap) {
        int best = -1, type = 0;
        for (int i = 0; i < b.n; ++i) {
            const Fighter& f = b.f[i];
            const int ut = f.rec[0xE9];
            if (!f.up() || !f.size || (f.fleeing && !f.panic) || (f.team() ? 1 : 0) == my || ut <= type || ut > limit) continue;
            if (!range(b, t, cleric, i, false, nullptr)) continue;
            best = i;
            type = ut;
        }
        if (best < 0 || count == 0) break;
        const int v = static_cast<int8_t>(t.turn[type * 11 + col]);
        if (count < 0) count = v < 0 ? d.roll(6, 1) + 6 : d.roll(12, 1);
        if (roll < (v < 0 ? -v : v)) {
            if (--limit < 1) break;
            continue;
        }
        Fighter& f = b.f[best];
        if (v > 0) {
            f.fleeing = true;
            f.panic = false;
            f.driven = true;                // (combat +0x10: Curse GAME.OVR 0x146D3)
            out[n++] = best;
        } else {
            f.rec[kHealth] = party::Gone;
            f.rec[kInCombat] = 0;
            if (f.size) f.down_size = f.size;   // (its skull on every square it stood on)
            f.size = 0;
            occupancy(b);
            out[n++] = best + 1000;
        }
        if (extra > 0) --extra;
        if (--count == 0 && extra > 0 && v < 0) ++count;
    }
    return n;
}

// Champions of Krynn's (rules_round4_facts.md T3; GAME.OVR 0x16021): a
// turn more this fight; d12 undead at most, one d20; the column the cleric's
// skill level itself (Majere's clerics + 2), 13 a row (DS 0x444); the
// highest undead type up to a limit (13 first, then the type taken): the
// roll at least |value| turns (> 0) or destroys (D*'s extras as Curse's),
// too low: types below it next
static int turn_undead_ck(Battle& b, const Tables& t, int cleric, create::Dice& d, int* out, int cap)
{
    Fighter& me = b.f[cleric];
    ++me.undead_turns;
    int count = d.roll(12, 1);
    const int roll = d.roll(20, 1);
    const int col = skill_level(me.rec, 0) + (me.god == 2 ? 2 : 0);
    int extra = 6, limit = 13, n = 0;
    const int my = me.team() ? 1 : 0;
    while (n < cap && count > 0) {
        int best = -1, type = 0;
        for (int i = 0; i < b.n; ++i) {
            const Fighter& f = b.f[i];
            const int ut = f.rec[0xE9];
            if (!f.up() || !f.size || (f.fleeing && !f.panic) || (f.team() ? 1 : 0) == my || ut <= type || ut > limit) continue;
            if (!range(b, t, cleric, i, false, nullptr)) continue;
            best = i;
            type = ut;
        }
        if (best < 0) break;
        const int at = type * 13 + col;
        const int v = at >= 0 && at < static_cast<int>(sizeof t.turn) ? static_cast<int8_t>(t.turn[at]) : 99;
        if (roll < (v < 0 ? -v : v)) {
            limit = type - 1;
            continue;
        }
        limit = type;
        Fighter& f = b.f[best];
        if (v > 0) {
            f.fleeing = true;
            f.panic = false;
            f.driven = true;                // (combat +0x10: Curse GAME.OVR 0x146D3)
            out[n++] = best;
        } else {
            f.rec[kHealth] = party::Gone;
            f.rec[kInCombat] = 0;
            if (f.size) f.down_size = f.size;   // (its skull on every square it stood on)
            f.size = 0;
            occupancy(b);
            out[n++] = best + 1000;
        }
        if (extra > 0) --extra;
        if (--count == 0 && extra > 0 && v < 0) ++count;
    }
    return n;
}

// Pool of Radiance with Paladins and Rangers on: a ranger's "giant class" (PHB p.24: bugbears, ettins,
// giants, gnolls, goblins, hobgoblins, kobolds, ogres, ogre magi, orcs and trolls). Pool's monsters have
// no class bits - its own race rules go by name (Tables::foe_names) - so: a name the program's table has
// for the dwarves', gnomes' and giants' rules (rows 0-16, its named leaders among them) or the gnomes'
// two, a name whose first word is one of the kinds, or whose last word is GIANT (a FIRE GIANT; not a
// GIANT LIZARD)
bool pool_giant_class(const Battle& b, const Rec& r)
{
    uint8_t rec[17];
    r.read(rec, 0, 16);
    const int n = rec[0];
    if (n < 1 || n > 15) return false;
    if (b.tables && b.tables->by_name) {
        const Tables& tt = *b.tables;
        for (int k = 0; k < 17; ++k)
            if (tt.foe_names[k][0] && tt.foe_names[k][0] < 16 && !memcmp(rec, tt.foe_names[k], tt.foe_names[k][0] + 1))
                return true;
        for (const uint8_t* nm : tt.dodge_names)
            if (nm[0] && nm[0] < 16 && !memcmp(rec, nm, nm[0] + 1)) return true;
    }
    char nm[16];
    memcpy(nm, rec + 1, static_cast<size_t>(n));
    nm[n] = 0;
    for (char* q = nm; *q; ++q)
        if (*q >= 'a' && *q <= 'z') *q = static_cast<char>(*q - 32);
    const char* sp = strchr(nm, ' ');
    const size_t first = sp ? static_cast<size_t>(sp - nm) : strlen(nm);
    static const char* const kKinds[] = {"KOBOLD", "GOBLIN", "HOBGOBLIN", "ORC", "GNOLL", "BUGBEAR", "OGRE", "TROLL", "ETTIN"};
    for (const char* k : kKinds)
        if (strlen(k) == first && !memcmp(nm, k, first)) return true;
    const char* last = strrchr(nm, ' ');
    last = last ? last + 1 : nm;
    return strcmp(last, "GIANT") == 0;
}

// Pool of Radiance with Paladins and Rangers on: a paladin of 3rd level and over turns undead as a cleric
// two levels lower (PHB p.22, 7) - Gateway's rule; the program's own Turn knows clerics alone
static bool pool_paladins(const Battle& b) { return b.fx && b.fx->race.pool_ranger && classes::pool_classes(); }

bool can_turn(const Battle& b, const Tables& t, const Fighter& f)
{
    if (!t.turn_known) return false;
    // (Darkness GAME.OVR 0x8D4B / Treasures 0x9DD5: skill levels - a human's
    // former cleric too; Death Knights 0x94CC: levels)
    if (t.turn_cols == 11)
        return (dk_skill(f.rec, t, 0) > 0 || dk_skill(f.rec, t, 3) > 2) && f.undead_turns < b.undead_loaded;
    switch (t.turn_rule) {
    case 2: {
        // (Champions, GAME.OVR 0xB73A: a cleric, or a former one whose new
        // class has passed it; fewer turns than the undead loaded)
        int k = 0;
        while (k < 7 && f.rec[0x109 + k] == 0) ++k;
        const bool past = f.rec[0x74] == 7 && f.rec[0x109 + k] > f.rec[0xE6];
        return (f.rec[0x109] > 0 || (f.rec[0x111] > 0 && past)) && f.undead_turns < b.undead_loaded;
    }
    case 1: return (skill_level(f.rec, 0) > 0 || skill_level(f.rec, 3) > 2) && !f.turned_undead;  // (Gateway GAME.OVR 0xC3A9)
    default:                                                          // (Curse: coab's menu, SkillLevel(Cleric))
        return (skill_level(f.rec, 0) > 0 || (pool_paladins(b) && skill_level(f.rec, 3) > 2)) && !f.turned_undead;
    }
}

int turn_undead(Battle& b, const Tables& t, int cleric, create::Dice& d, int* out, int cap)
{
    CYD_TEST_ACT(b, cleric, TurnUndead, -1, 0);
    Fighter& me = b.f[cleric];
    me.turned_undead = true;
    if (!t.turn_known) return 0;
    if (t.turn_cols == 11) return turn_undead_dk(b, t, cleric, d, out, cap);
    if (t.turn_rule == 2) return turn_undead_ck(b, t, cleric, d, out, cap);
    // The level (Curse's listing ovr014:1293 - the cleric's skill level, a
    // former cleric's level counting once passed; Gateway's GAME.OVR
    // 0x174C1 - the paladin's - 2 when more): 1-8 its column (Curse's and
    // Pool's: the cleric's own level's - a former cleric's column 0, the
    // original's; Game Fixes: the skill level's), 9-13 the ninth, else the
    // tenth (Gateway: none at 0)
    int lv = skill_level(me.rec, 0);
    const bool pal = pool_paladins(b) && skill_level(me.rec, 3) - 2 > lv;
    if ((t.turn_rule == 1 || pal) && skill_level(me.rec, 3) - 2 > lv) lv = skill_level(me.rec, 3) - 2;
    const int col = lv >= 1 && lv <= 8 ? (t.turn_rule == 1 || pal || rules::fix(rules::kFixCFormer) ? lv : me.rec[0x109]) : lv >= 9 && lv <= 13 ? 9 : 10;
    int count = d.roll(12, 1);
    const int roll = d.roll(20, 1);
    int extra = 6, n = 0;
    const int my = me.team() ? 1 : 0;
    while (count > 0 && n < cap) {
        // The weakest undead in sight
        int best = -1, type = 13;
        for (int i = 0; i < b.n; ++i) {
            const Fighter& f = b.f[i];
            const int ut = f.rec[0xE9];
            if (!f.up() || !f.size || (f.fleeing && !f.panic) || (f.team() ? 1 : 0) == my || ut == 0 || ut >= type) continue;
            if (!range(b, t, cleric, i, false, nullptr)) continue;
            best = i;
            type = ut;
        }
        if (best < 0 || (t.turn_rule == 1 && lv == 0)) break;
        const int v = static_cast<int8_t>(t.turn[type * (t.turn_cols ? t.turn_cols : 10) + col]);   // (0: unset - Curse's 10)
        if (roll < (v < 0 ? -v : v)) break;
        Fighter& f = b.f[best];
        if (v > 0) {
            f.fleeing = true;
            f.panic = false;
            f.driven = true;                // (combat +0x10: Curse GAME.OVR 0x146D3)
            out[n++] = best;
        } else {
            f.rec[kHealth] = party::Gone;
            f.rec[kInCombat] = 0;
            if (f.size) f.down_size = f.size;   // (its skull on every square it stood on)
            f.size = 0;
            occupancy(b);
            out[n++] = best + 1000;
        }
        if (extra > 0) --extra;
        if (--count == 0 && extra > 0 && v < 0) ++count;    // (D* only: the listing's turn_undead tests < 0)
    }
    return n;
}

Outcome finish(Battle& b, const Monster* monsters)
{
    (void)monsters;
    Outcome o;
    bool fled = false, killed = true, won = false;
    for (int i = 0; i < b.party_size; ++i) {
        const Fighter& f = b.f[i];
        const int s = f.status();
        if (s == party::Running) fled = true;
        // (a survivor is on the party's side: a charmed member standing alone
        // doesn't save it - coab CleanupPlayersStateAfterCombat's combat_team
        // test; Darkness GAME.OVR 0x4D45-0x4D7C, record 0x1EF hostile)
        if ((s == party::Running || s == party::Animated || s == party::Okay) && f.rec[kControl] < 0x80 && !f.team()) killed = false;
        if (s == party::Okay || s == party::Animated) won = true;
    }
    if (won) fled = false;
    o.result = killed ? Lost : fled ? Fled : Won;
    // The beaten enemies: experience and their coins
    for (int i = b.party_size; i < b.n; ++i) {
        const Fighter& f = b.f[i];
        if (f.gone || !f.team() || f.status() == party::Okay || f.status() == party::Running) continue;
        const int base = static_cast<int16_t>(f.rec[0x13C] | f.rec[0x13D] << 8);
        o.exp += f.rec[0x13E] * f.rec[0x12C] + base;
        for (int m = 0; m < 7; ++m) o.money[m] += f.rec[0xFB + m * 2] | f.rec[0xFC + m * 2] << 8;
    }
    return o;
}

// ---- Pictures in flight
namespace {
template <size_t N> bool listed(const uint8_t (&l)[N], int v)
{
    for (uint8_t x : l)
        if (x == v) return true;
    return false;
}
} // namespace

Shot shot_kind(const Facts& fx, int t)
{
    if (listed(fx.shot_pointed, t) || t == fx.shot_pointed2) return Shot::Pointed;
    if (listed(fx.shot_spinning, t)) return Shot::Spinning;
    if (listed(fx.shot_flask, t)) return Shot::Flask;
    if (listed(fx.shot_sling, t)) return Shot::Sling;
    return Shot::Rock;
}

Flight spell_flight(int pic, int delay)
{
    Flight fl;
    fl.pic = static_cast<uint8_t>(pic);
    fl.frames = 4;
    fl.delay = static_cast<uint8_t>(delay);
    // ready, ready mirrored, attack mirrored, attack
    fl.slot[0] = 0;
    fl.slot[1] = 2;
    fl.slot[2] = 3;
    fl.slot[3] = 1;
    return fl;
}

Flight shot_flight(const Battle& b, const Fighter& f, int ammo, int dir)
{
    Shot kind = Shot::Rock;
    if (b.fx && b.names && f.items) {
        const int w = weapon(f, *b.names);
        if (w >= 0 && shot_kind(*b.fx, f.items[w][0x2E]) == Shot::Sling) kind = Shot::Sling;
        else if (ammo >= 0 && ammo < f.n_items) kind = shot_kind(*b.fx, f.items[ammo][0x2E]);
        else if (w >= 0) kind = shot_kind(*b.fx, f.items[w][0x2E]);
    }
    Flight fl;
    switch (kind) {
    case Shot::Pointed:
        // One picture by direction: up / slanted / across, the attack picture
        // for the other way, mirrored for the slants to the west
        fl.frames = 1;
        fl.delay = 10;
        fl.sound = 0x0C;
        if (dir & 1) {
            fl.pic = 1;
            fl.slot[0] = static_cast<uint8_t>((dir == 3 || dir == 5 ? 1 : 0) | (dir == 5 || dir == 7 ? 2 : 0));
        } else {
            fl.pic = static_cast<uint8_t>(dir & 3);
            fl.slot[0] = dir >= 4 ? 1 : 0;
        }
        break;
    case Shot::Spinning:
        fl = spell_flight(3, 50);
        fl.sound = 9;
        break;
    case Shot::Flask:
        fl = spell_flight(4, 50);
        fl.sound = 6;
        break;
    case Shot::Sling:
    case Shot::Rock:
        fl.pic = kind == Shot::Sling ? 8 : 7;
        fl.frames = 2;
        fl.slot[1] = 1;
        fl.delay = kind == Shot::Sling ? 10 : 20;
        fl.sound = kind == Shot::Sling ? 6 : 9;
        // (Darkness / Treasures: one sound for every shot but the pointed
        // ones - GAME.OVR 0x20E42 / 0x28FDC, [0x3DFC] / [0x43B0]: a sling's too)
        if (b.fx && b.fx->shot_pointed2 != 0xFF) fl.sound = 9;
        break;
    }
    return fl;
}

void flight_begin(FlightPath& p, int x0, int y0, int x1, int y1)
{
    p.x = x0 * 3;
    p.y = y0 * 3;
    p.tx = x1 * 3;
    p.ty = y1 * 3;
    p.ax = p.tx > p.x ? p.tx - p.x : p.x - p.tx;
    p.ay = p.ty > p.y ? p.ty - p.y : p.y - p.ty;
    p.sx = p.tx > p.x ? 1 : p.tx < p.x ? -1 : 0;
    p.sy = p.ty > p.y ? 1 : p.ty < p.y ? -1 : 0;
    p.err = 0;
    const int steps = p.ax > p.ay ? p.ax : p.ay;
    p.left = steps - 1 >= 2 ? steps - 1 : 0;
}

bool flight_step(FlightPath& p)
{
    if (p.left <= 0) return false;
    --p.left;
    // One cell along the longer axis, the shorter one when its share adds up
    if (p.ax >= p.ay) {
        p.x += p.sx;
        p.err += 2 * p.ay;
        if (p.err >= p.ax) {
            p.y += p.sy;
            p.err -= 2 * p.ax;
        }
    } else {
        p.y += p.sy;
        p.err += 2 * p.ax;
        if (p.err >= p.ay) {
            p.x += p.sx;
            p.err -= 2 * p.ay;
        }
    }
    return true;
}

// ---- The computer's weapon
namespace {
int rate_item(const items::Names& names, const Battle::AiRate& rate, const Fighter* f, const Fighter* tg, const uint8_t* it,
              int hands_used)
{
    // (each step a byte, as the originals' - Curse GAME.OVR 0xCF70)
    const items::TypeInfo& ti = names.type(it[0x2E]);
    const Battle::AiRate& b_rate = rate;
    int r = (ti.dice * ti.sides) & 0xFF;
    const int plus = static_cast<int8_t>(it[0x32]);
    if (plus > 0) r = (r + 8 * plus) & 0xFF;
    if (ti.bonus > 0) r = (r + 2 * ti.bonus) & 0xFF;
    if (b_rate.holy && it[0x2E] == b_rate.holy && tg && static_cast<int8_t>(tg->rec[0xE9]) > 0) r = 8;
    if (ti.flags & 0x08) r = (r + (ti.attacks - 1) * 2) & 0xFF;
    if (ti.hands <= 1) r = (r + 3) & 0xFF;
    if (ti.hands + hands_used > (b_rate.hands_ge3 ? 2 : 3)) r = 0;
    if (b_rate.item_fx && f && it[0x3E] == 0x84 && (it[0x3D] & 0x0F) != f->rec[0x11B]) r = 0;
    if (b_rate.item_fx && it[0x3D] == 0x53) r = 0;
    if (it[0x36]) r = 0;
    // Darkness / Treasures (GAME.OVR 0xAFAA / 0xBE48, its effect tests on the
    // target): 0x7D +2, 0x3C +3, 0x50 / 0x51 / 0x67 +1 for a blow (the last
    // test wins), a missile the same or +1 for 0x29; 0x42 halves a blow-type
    // 0 / 1 weapon, 0x43 one over 0x7F
    if (b_rate.target_fx && f) {
        int need = 0, need_far = 0;
        bool half_lo = false, half_hi = false;
        if (tg) {
            if (tg->has(0x7D)) need = 2;
            if (tg->has(0x3C)) need = 3;
            if (tg->has(0x50) || tg->has(0x51) || tg->has(0x67)) need = 1;
            need_far = need;
            if (!need_far && tg->has(0x29)) need_far = 1;
            half_lo = tg->has(0x42);
            half_hi = tg->has(0x43);
        }
        if ((ti.blow <= 1 && half_lo) || (ti.blow > 0x7F && half_hi)) r >>= 1;
        const int want = (ti.flags & 0x18) ? need_far : need;
        if (b_rate.plus_unsigned ? it[0x32] < want : plus < want) r = 0;
    }
    if (b_rate.no_ranged && ti.range > 1) r = 0;
    return r;
}
} // namespace

int weapon_rating(const items::Names& names, const uint8_t* it, int hands_used)
{
    return rate_item(names, Battle::AiRate{}, nullptr, nullptr, it, hands_used);
}

int ai_rating(const Battle& b, int i, const uint8_t* it, int hands_used, int target)
{
    const Fighter* f = &b.f[i];
    if (target == -2) target = f->target;
    const Fighter* tg = target >= 0 && target < b.n ? &b.f[target] : nullptr;
    return rate_item(*b.names, b.rate, f, tg, it, hands_used);
}

namespace {
bool enemy_next_to(const Battle& b, int i)
{
    for (int k = 0; k < b.n; ++k)
        if (k != i && b.f[k].up() && b.f[k].size && b.f[k].team() != b.f[i].team() && adjacent(b, i, k)) return true;
    return false;
}
bool thrown_melee(const items::TypeInfo& ti) { return ti.range > 1 && (ti.flags & 0x14) == 0x14; }
} // namespace

bool missile_in_melee(const Battle& b, int i)
{
    const Fighter& f = b.f[i];
    if (!b.names || !f.items) return false;
    const int w = weapon(f, *b.names);
    if (w < 0) return false;
    const items::TypeInfo& ti = b.names->type(f.items[w][0x2E]);
    return ti.range > 1 && (ti.flags & 0x08) && !thrown_melee(ti) && enemy_next_to(b, i);
}

int expected_damage(const Battle::QuickFig& q, int ac, int side, int attacks_half, int ammo)
{
    // To hit: a 1 misses, a 20 hits, else roll + to-hit + side >= AC (attack's test)
    int hits = 1;
    for (int roll = 2; roll <= 19; ++roll)
        if (roll + q.hit + side >= ac) ++hits;
    // Attacks a round: half-attacks / 2 (3 = one and two by turns), at most the ammunition
    int att100 = attacks_half * 50;
    if (ammo >= 0 && ammo * 100 < att100) att100 = ammo * 100;
    // Damage a hit: the dice's average + the bonus, at least 0 (x 2: halves kept)
    int avg2 = q.dice * (q.sides + 1) + 2 * q.bonus;
    if (avg2 < 0) avg2 = 0;
    return att100 * hits * avg2 / 40;
}

int quick_weapon(const Battle& b, int i)
{
    const Fighter& f = b.f[i];
    const items::Names& n = *b.names;
    const Rec r = f.rec;
    const int held = weapon(f, n);
    if (held >= 0 && f.items[held][0x36]) return kKeep;                   // (cursed: it stays)
    int hands = r[0x185];
    for (int k = 0; k < f.n_items; ++k) {
        if (!f.items[k][0x34]) continue;
        const items::TypeInfo& ti = n.type(f.items[k][0x2E]);
        if (ti.slot == items::kSlotWeapon || ti.slot == 1) hands -= ti.hands;
    }
    if (hands < 0) hands = 0;
    const bool foe_next = enemy_next_to(b, i);
    const bool melee_ok = (f.qa & quickacts::kMelee) != 0;
    const bool missile_ok = (f.qa & quickacts::kMissile) && !b.gw_water && !b.underwater;
    const bool items_ok = (f.qa & quickacts::kItems) != 0;
    const int side = f.team() ? b.to_hit_monsters : b.to_hit_party;
    int best = kKeep, best_e = 0, best_held_e = -1;
    bool best_in_range = false;
    // Pass 0: what it can use now (a blow next to a foe, else a shot); pass
    // 1 - nothing to shoot with (Missile unticked, no ammunition, nothing it
    // can hurt): the melee weapon to go in with
    for (int pass = 0; pass < 2 && best == kKeep; ++pass) {
    const bool next_to = foe_next || pass == 1;
    if (pass == 1 && foe_next) break;
    // k = -1: bare hands (melee only)
    for (int k = -1; k < f.n_items; ++k) {
        const items::TypeInfo* ti = k >= 0 ? &n.type(f.items[k][0x2E]) : nullptr;
        if (ti && (ti->slot != items::kSlotWeapon || !(ti->classes & r[0x12B]))) continue;
        const bool oil = ti && n.oil() && f.items[k][0x2E] == n.oil();
        const bool holy = ti && b.fx && b.fx->gw.holy_water && f.items[k][0x2E] == b.fx->gw.holy_water;
        const bool ranged = ti && ti->range > 1;
        const bool thrown = ranged && (ti->flags & 0x10);
        const bool melee = !ti || ti->range <= 1 || thrown_melee(*ti) || (ti->flags & 0x04);
        // What it can do now: next to a foe, a blow (a thrown-and-melee weapon
        // as a blow); else a shot / throw
        bool shoot = false;
        if (next_to) {
            if (!melee_ok || !melee || (ranged && !thrown_melee(*ti) && !(ti->flags & 0x04))) continue;
            if (oil) continue;
        } else {
            if (!ranged) continue;
            if (oil ? !items_ok : !missile_ok) continue;
            shoot = true;
        }
        // Its ammunition: thrown - the pile; a launcher - its readied arrows / quarrels
        int ammo = -1;
        int ammo_plus = 0;
        if (shoot) {
            if (thrown) {
                ammo = f.items[k][0x39] ? f.items[k][0x39] : 1;
            } else if (ti->flags & 0x81) {
                for (int j = 0; j < f.n_items; ++j) {
                    if (!f.items[j][0x34]) continue;
                    const int t = f.items[j][0x2E];
                    if (((ti->flags & 0x01) && t == b.arrow) || ((ti->flags & 0x80) && t == b.quarrel)) {
                        ammo = f.items[j][0x39] ? f.items[j][0x39] : 1;
                        ammo_plus = static_cast<int8_t>(f.items[j][0x32]);
                    }
                }
                if (ammo < 0) continue;                 // (no arrows / quarrels readied)
            } else if ((ti->flags & 0xFF) != 0x0A) {
                continue;
            }
        }
        (void)ammo_plus;                                // (the figures already count the arrows' plus)
        Battle::QuickFig q;
        if (!b.quick_fig(b.quick_ctx, i, k, q)) continue;
        const int half = shoot ? (ti->attacks < 2 ? 2 : ti->attacks) : q.half;
        // The foes it could use it on now, the best of them
        int e_best = 0;
        bool in_range = false;
        for (int c = 0; c < b.n; ++c) {
            if (!seen_enemy(b, i, c)) continue;
            if (foe_next && !adjacent(b, i, c)) continue;
            if (k >= 0 && ai_rating(b, i, f.items[k], hands, c) <= 0) continue;   // (it can't hurt it, two hands too many)
            bool reach = true;
            if (shoot && b.tables) {
                int sq = 0;
                reach = range(b, *b.tables, i, c, false, &sq) && sq <= (ti->range - 1 > 1 ? ti->range - 1 : 1);
            }
            Battle::QuickFig qc = q;
            const Fighter& tg = b.f[c];
            if (ti && (tg.rec[kSize] > 0x80 || (tg.rec[kSize] & 7) > 1)) {
                qc.dice = ti->dice_large;
                qc.sides = ti->sides_large;
                qc.bonus += ti->bonus_large - ti->bonus;
            }
            // Holy water (Tom, 2026-11-25: "only against enemies that it would
            // damage. Throw it at a goblin, and they're just wet"): where the
            // game's undead take its 1d6 + 1 (PoolRad's / Gateway's 0x75), at
            // them alone; elsewhere its own dice (1d1 - 1: nothing)
            if (holy && b.fx->gw.holy) {
                if (!tg.has(b.fx->gw.holy)) continue;
                qc.dice = 1;
                qc.sides = 6;
                qc.bonus = 1;
            }
            const int e = expected_damage(qc, tg.rec[kAc], side, half, ammo);
            if ((reach && !in_range) || (reach == in_range && e > e_best)) {
                e_best = e;
                in_range = reach;
            }
        }
        if (e_best <= 0) continue;
        if (k == held) best_held_e = e_best;
        if ((in_range && !best_in_range) || (in_range == best_in_range && e_best > best_e)) {
            best = k;
            best_e = e_best;
            best_in_range = in_range;
        }
    }
    }
    if (best == kKeep) return kKeep;
    // (the one held as good as the best: no change)
    if (best == held || best_held_e >= best_e) return kKeep;
    return best;
}

int choose_weapon(const Battle& b, int i)
{
    const Fighter& f = b.f[i];
    if (!b.names || !f.items) return kKeep;
    if (f.qa_own && b.quick_fig) return quick_weapon(b, i);
    const items::Names& n = *b.names;
    const Rec r = f.rec;
    // The hands besides the weapon and shield held now
    int hands = r[0x185];
    for (int k = 0; k < f.n_items; ++k) {
        if (!f.items[k][0x34]) continue;
        const items::TypeInfo& ti = n.type(f.items[k][0x2E]);
        if (ti.slot == items::kSlotWeapon || ti.slot == 1) hands -= ti.hands;
    }
    if (hands < 0) hands = 0;
    int best_missile = -1, missile_r = 1, best_melee = -1;
    int melee_r = (r[0x11E] * r[0x120]) & 0xFF;
    if (static_cast<int8_t>(r[0x122]) > 0) melee_r = (melee_r + 2 * static_cast<int8_t>(r[0x122])) & 0xFF;
    for (int k = 0; k < f.n_items; ++k) {
        const items::TypeInfo& ti = n.type(f.items[k][0x2E]);
        if (ti.slot != items::kSlotWeapon || !(ti.classes & r[0x12B])) continue;
        const int rating = ai_rating(b, i, f.items[k], hands);
        if ((ti.flags & 0x18) && rating > missile_r) {
            best_missile = k;
            missile_r = rating;
        }
        if (!(ti.flags & 0x08) && rating > melee_r) {
            best_melee = k;
            melee_r = rating;
        }
    }
    int want = best_melee;
    // (Quick Actions: Missile unticked - no missile weapon readied; Melee
    // unticked - the missile weapon whenever it can shoot; Gateway under
    // water: none - its chooser GAME.OVR 0xEB39)
    if (!(f.qa & quickacts::kMissile) || b.gw_water) best_missile = -1;
    // (Quick Actions, Missile ticked for one of the player's own: the best
    // loaded launcher or sling - not a thrown item, oil and holy water among
    // them - whenever no foe is next to it; the games' rating otherwise)
    // (not only when the best missile by its target's rating hurts it:
    // that target out of sight, one in sight the launcher can hurt)
    if (f.qa_shoot && !b.gw_water && !enemy_next_to(b, i)) {
        int best_l = -1, l_r = 0;
        for (int k = 0; k < f.n_items; ++k) {
            const items::TypeInfo& ti = n.type(f.items[k][0x2E]);
            if (ti.slot != items::kSlotWeapon || !(ti.classes & r[0x12B]) || !(ti.flags & 0x08) || (ti.flags & 0x10) || ti.range <= 1) continue;
            bool loaded = (ti.flags & 0xFF) == 0x0A;
            for (int j = 0; !loaded && j < f.n_items; ++j) {
                if (!f.items[j][0x34]) continue;
                const int t = f.items[j][0x2E];
                if (((ti.flags & 0x01) && t == b.arrow) || ((ti.flags & 0x80) && t == b.quarrel)) loaded = true;
            }
            // (its turn target only while it is a foe up in sight: none up at
            // all - the last foes dying - no launcher readied)
            int rating = seen_enemy(b, i, f.target) ? ai_rating(b, i, f.items[k], hands) : 0;
            // (its target one it can't hurt - Darkness's iron golem, a foe
            // needing a better plus, out of sight - another foe in sight it
            // can: it shoots that one, think below)
            for (int c = 0; c < b.n && rating <= 0; ++c)
                if (seen_enemy(b, i, c)) rating = ai_rating(b, i, f.items[k], hands, c);
            if (loaded && rating > 0 && (best_l < 0 || rating > l_r)) {
                best_l = k;
                l_r = rating;
            }
        }
        if (best_l >= 0) {
            const int held = weapon(f, n);
            if (held == best_l || (held >= 0 && f.items[held][0x36])) return kKeep;
            return best_l;
        }
    }
    if (best_missile >= 0 && (missile_r > melee_r / 2 || !(f.qa & quickacts::kMelee))) {
        const items::TypeInfo& ti = n.type(f.items[best_missile][0x2E]);
        // What it shoots: itself (thrown), its readied arrows / quarrels, or nothing (a sling)
        bool loaded = (ti.flags & 0x10) != 0 || (ti.flags & 0xFF) == 0x0A;
        for (int k = 0; !loaded && k < f.n_items; ++k) {
            if (!f.items[k][0x34]) continue;
            const int t = f.items[k][0x2E];
            if (((ti.flags & 0x01) && t == b.arrow) || ((ti.flags & 0x80) && t == b.quarrel)) loaded = true;
        }
        if (loaded && (thrown_melee(ti) || !enemy_next_to(b, i))) want = best_missile;
    }
    const int held = weapon(f, n);
    if (held == want || (held >= 0 && f.items[held][0x36])) return kKeep;
    return want;
}

// ---- Clouds that stay on the field
namespace {
// A cloud's squares: Stinking Cloud 2 x 2 from its square, Cloudkill it and the 8 round it
constexpr int kCloudDx[4] = {0, 1, 1, 0}, kCloudDy[4] = {0, 0, 1, 1};
int cloud_squares(bool poison) { return poison ? 9 : 4; }
int sq_dx(bool poison, int k) { return poison ? kDx[(k + 8) % 9] : kCloudDx[k]; }
int sq_dy(bool poison, int k) { return poison ? kDy[(k + 8) % 9] : kCloudDy[k]; }
uint8_t knives_g(const Battle& b) { return b.fx ? b.fx->dk.knives : 0; }
uint8_t acid_g(const Battle& b) { return b.fx ? b.fx->acid_ground : 0; }
uint8_t ground_of(const Battle& b, const Battle::Cloud& cl)
{
    return cl.poison ? poison_g(b) : cl.knives ? knives_g(b) : cl.acid ? acid_g(b) : cloud_g(b);
}
// What the ground under a cloud square really is (another cloud's memory)
int ground_under(const Battle& b, int x, int y)
{
    const int g = b.ground[y][x];
    if (g != cloud_g(b) && g != poison_g(b) && (!knives_g(b) || g != knives_g(b)) && (!acid_g(b) || g != acid_g(b)))
        return g;
    for (int c = 0; c < b.n_clouds; ++c) {
        const Battle::Cloud& cl = b.clouds[c];
        for (int k = 0; k < cloud_squares(cl.poison); ++k)
            if ((cl.present >> k & 1) && cl.x + sq_dx(cl.poison, k) == x && cl.y + sq_dy(cl.poison, k) == y)
                return cl.ground[k];
    }
    return g;
}
} // namespace

uint8_t body_ground(const Battle& b, const Fighter& f, bool placing)
{
    const Facts* x = b.fx;
    const int s = f.status();
    if (x && x->gone_no_body && s == party::Gone) return 0;
    if (x && x->stone_body && s == party::Stoned && (!placing || x->stone_at_place)) return x->stone_body;
    return x && x->body_ground ? x->body_ground : kBody;
}

bool is_body(const Battle& b, int g)
{
    const Facts* x = b.fx;
    return g && (g == (x && x->body_ground ? x->body_ground : kBody) || (x && x->stone_body && g == x->stone_body));
}

int ground_drawn(const Battle& b, int x, int y)
{
    if (!on_field(x, y)) return 0;
    const int g0 = b.ground[y][x];
    const uint8_t ov = b.fx ? b.fx->overlays : 0;
    auto over = [&](int g) { return g >= 0x1A && g < 0x22 && (ov >> (g - 0x1A) & 1); };
    if (!over(g0)) return g0;
    // (a cloud's square: what it lies on; a body's: the ground its member
    // fell on - the bodies' list, Darkness GAME.OVR 0x3E696)
    int g = ground_under(b, x, y);
    if (is_body(b, g))
        for (int j = 0; j < b.n; ++j) {
            const Fighter& o = b.f[j];
            if (o.member >= 0 && !o.size && o.x == x && o.y == y && o.ground) {
                g = o.ground;
                break;
            }
        }
    return over(g) ? 0 : g;
}

bool in_cloud(const Battle& b, int x, int y) { return on_field(x, y) && b.ground[y][x] == cloud_g(b); }
bool in_poison(const Battle& b, int x, int y) { return on_field(x, y) && b.ground[y][x] == poison_g(b); }
bool in_knives(const Battle& b, int x, int y) { return knives_g(b) && on_field(x, y) && b.ground[y][x] == knives_g(b); }

int cloud_fighters(const Battle& b, int x, int y, int* out, int cap, bool poison)
{
    int n = 0;
    for (int k = 0; k < cloud_squares(poison); ++k) {
        const int xx = x + sq_dx(poison, k), yy = y + sq_dy(poison, k);
        if (!on_field(xx, yy) || !b.who[yy][xx]) continue;
        const int f = b.who[yy][xx] - 1;
        bool seen = false;
        for (int j = 0; j < n; ++j) seen = seen || out[j] == f;
        if (!seen && n < cap) out[n++] = f;
    }
    return n;
}

bool lay_cloud(Battle& b, const Tables& t, int x, int y, int rounds, bool poison, bool knives)
{
    if (b.n_clouds >= Battle::kMaxClouds) return false;
    Battle::Cloud& cl = b.clouds[b.n_clouds];
    cl = Battle::Cloud{};
    cl.x = static_cast<uint8_t>(x);
    cl.y = static_cast<uint8_t>(y);
    cl.poison = poison;
    cl.knives = knives && !poison;
    cl.rounds = static_cast<uint8_t>(rounds < 1 ? 1 : rounds > 255 ? 255 : rounds);
    cl.level = cl.knives ? static_cast<uint8_t>(cl.rounds / 3) : cl.rounds;   // (the caster's level: its rounds; the knives' a third)
    for (int k = 0; k < cloud_squares(poison); ++k) {
        const int xx = x + sq_dx(poison, k), yy = y + sq_dy(poison, k);
        if (!on_field(xx, yy) || !b.ground[yy][xx] || tile(b, t, xx, yy)[0] == 0xFF) continue;
        cl.ground[k] = static_cast<uint8_t>(ground_under(b, xx, yy));
        cl.present = static_cast<uint16_t>(cl.present | 1 << k);
    }
    for (int k = 0; k < cloud_squares(poison); ++k)
        if (cl.present >> k & 1) b.ground[y + sq_dy(poison, k)][x + sq_dx(poison, k)] = ground_of(b, cl);
    ++b.n_clouds;
    return true;
}

Did breathe_cloud(Battle& b, int i, create::Dice& d)
{
    Fighter& f = b.f[i];
    if (!f.up() || helpless(b, f)) return Did::Unaffected;
    // Secret (GAME.OVR 0x36A3A): the undead (record 0xF2, here 0xE9), those
    // immune to poison (0x63) and the unliving (flags 2 & 8) breathe nothing;
    // its effects can't be dispelled (data 0xFF)
    const bool sec = b.fx && b.fx->secret;
    if (sec && (f.rec[0xE9] || hasx(f, b.fx->mon.no_poison) || (f.flags2 & 8))) return Did::Unaffected;
    // The Dark Queen's (DQK.EXE 0x805D-0x8200, round 11): the undead (type
    // 0x5C), one nauseous already, one with effect 0x8F or flags 2 & 0x18
    // breathe nothing; the save against poison - coughing (made) or nausea,
    // each for 1d4 + 1 (rolled after the save; the effects' minutes, as the
    // clock counts them), data 0xFF
    if (b.fx && b.fx->q_cloud_proof) {
        if (f.rec[0xE9] || f.has(b.fx->held[3]) || hasx(f, b.fx->q_cloud_proof) || (f.flags2 & 0x18)) return Did::Unaffected;
        const bool saved = saving_throw(f, 0, 0, d);
        give_aff(f, saved ? b.fx->cough : b.fx->held[3], d.roll(4, 1) + 1, 0xFF, false);
        return saved ? Did::Word2 : Did::Word;
    }
    const int data = sec ? 0xFF : 0;
    if (saving_throw(f, 0, 0, d)) {
        if (b.fx && b.fx->cough) give_aff(f, b.fx->cough, 1, data, false);      // coughing for a round
        return Did::Word2;
    }
    if (b.fx) give_aff(f, b.fx->held[3], d.roll(4, 1) + 1, data, false);
    return Did::Word;
}

bool breathe_poison(Battle& b, int i, create::Dice& d)
{
    Fighter& f = b.f[i];
    if (!f.up()) return false;
    const int hd = f.rec[0xE5];
    bool dies = false;
    if (hd <= 4) dies = true;
    else if (hd == 5) dies = !saving_throw(f, 0, -4, d);
    else if (hd == 6) dies = !saving_throw(f, 0, 0, d);
    if (!dies) return false;
    // poisoned (data 0xFF) and dead: Slow / Neutralize Poison can bring them
    // back (listing ovr024 in_poison_cloud: effect 0x37 in every branch)
    if (b.fx && b.fx->mon.poisoned) give_aff(f, b.fx->mon.poisoned, 0, 0xFF, false);
    damage(b, i, f.hp() + 10);                       // dead
    return true;
}

// Darkness's Blade Barrier (R2; GAME.OVR 0x328A2): the spell's kind 8,
// magic resistance (its cloud's caster level), then 8d8 - no save
int knives_cut(Battle& b, int i, create::Dice& d, bool* down)
{
    *down = false;
    Fighter& f = b.f[i];
    if (!b.fx || !f.up() || !in_knives(b, f.x, f.y)) return 0;
    int level = 12;
    for (int c = 0; c < b.n_clouds; ++c)
        if (b.clouds[c].knives) level = b.clouds[c].level;
    Harm h;
    h.kind = 8;
    h.level = level;
    h.spell = 0x65;
    h.spell_level = 6;
    if (resists(b, i, 0, h, d)) return 0;
    h.dice = b.fx->dk.knife_n;
    return harm(b, i, d.roll(b.fx->dk.knife_sides, b.fx->dk.knife_n) & 0xFF, h, d, down);
}

// Champions' kapak's acid pool (GAME.OVR 0x12C1F)
bool lay_acid(Battle& b, const Tables& t, int x, int y, create::Dice& d)
{
    (void)t;
    if (!acid_g(b) || b.n_clouds >= Battle::kMaxClouds || !on_field(x, y) || !b.ground[y][x]) return false;
    Battle::Cloud& cl = b.clouds[b.n_clouds++];
    cl = Battle::Cloud{};
    cl.x = static_cast<uint8_t>(x);
    cl.y = static_cast<uint8_t>(y);
    cl.acid = true;
    cl.rounds = static_cast<uint8_t>(d.roll(6, 1));      // (its effect 0x50's time: 1d6)
    int g = ground_under(b, x, y);
    // (a fallen party member's body there: the ground under it - the bodies' table)
    for (int j = 0; j < b.n && is_body(b, g); ++j)
        if (b.f[j].member >= 0 && !b.f[j].size && b.f[j].x == x && b.f[j].y == y && b.f[j].ground) g = b.f[j].ground;
    cl.ground[0] = static_cast<uint8_t>(g);
    cl.present = 1;
    b.ground[y][x] = acid_g(b);
    return true;
}

int lay_acid_spread(Battle& b, const Tables& t, int x, int y, create::Dice& d)
{
    int n = 0;
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy) {
            const bool one = d.roll(2, 1) == 1;
            if (!one && (dx || dy)) continue;
            const int xx = x + dx, yy = y + dy;
            if (!on_field(xx, yy)) continue;
            const int g = b.ground[yy][xx];
            if (g >= kGroundValues || t.ground[g][0] != 1) continue;
            n += lay_acid(b, t, xx, yy, d);
        }
    return n;
}

bool on_acid(const Battle& b, int i)
{
    const Fighter& f = b.f[i];
    if (!acid_g(b) || !f.size) return false;
    int sx[4], sy[4];
    const int n = squares(f.size, sx, sy);
    for (int k = 0; k < n; ++k)
        if (on_field(f.x + sx[k], f.y + sy[k]) && b.ground[f.y + sy[k]][f.x + sx[k]] == acid_g(b)) return true;
    return false;
}

int acid_burn(Battle& b, int i, create::Dice& d, bool* down)
{
    *down = false;
    if (!b.f[i].up()) return 0;
    const int dmg = d.roll(6, 1);
    *down = damage(b, i, dmg);
    return dmg;
}

int clouds_round(Battle& b)
{
    int gone = 0;
    b.acid_gone = 0;
    for (int c = 0; c < b.n_clouds;) {
        Battle::Cloud& cl = b.clouds[c];
        if (cl.rounds > 1) {
            --cl.rounds;
            ++c;
            continue;
        }
        // It clears: the ground back (a body where a fallen party member lies)
        for (int k = 0; k < cloud_squares(cl.poison); ++k) {
            if (!(cl.present >> k & 1)) continue;
            const int xx = cl.x + sq_dx(cl.poison, k), yy = cl.y + sq_dy(cl.poison, k);
            b.ground[yy][xx] = cl.ground[k];
            for (int j = 0; j < b.n; ++j) {
                Fighter& o = b.f[j];
                const int st = o.status();
                const bool body = st == party::Unconscious || st == party::Dying || st == party::Dead ||
                                  st == party::Stoned;     // (not one who fled)
                if (o.member >= 0 && !o.size && body && o.x == xx && o.y == yy) {
                    o.ground = cl.ground[k];
                    b.ground[yy][xx] = 0x1F;
                }
            }
        }
        const bool acid = cl.acid;
        for (int j = c; j + 1 < b.n_clouds; ++j) b.clouds[j] = b.clouds[j + 1];
        --b.n_clouds;
        if (acid) ++b.acid_gone;
        else ++gone;
    }
    // The clouds still there stay cloud where they overlapped the one gone
    for (int c = 0; (gone || b.acid_gone) && c < b.n_clouds; ++c) {
        const Battle::Cloud& cl = b.clouds[c];
        for (int k = 0; k < cloud_squares(cl.poison); ++k)
            if (cl.present >> k & 1)
                b.ground[cl.y + sq_dy(cl.poison, k)][cl.x + sq_dx(cl.poison, k)] = ground_of(b, cl);
    }
    return gone;
}

namespace {

// Dispel Magic's chance against an effect (or cloud) of level `lvl` by a
// dispeller of level L (spell_facts.md 0x29)
int dispel_chance(int L, int lvl)
{
    if (L > lvl) return 50 + 5 * (L - lvl);
    if (L < lvl) return 50 - 2 * (lvl - L);
    return 50;
}

} // namespace

int dispel_clouds(Battle& b, int x, int y, int level, create::Dice& d)
{
    int ended = 0;
    for (int c = 0; c < b.n_clouds; ++c) {
        Battle::Cloud& cl = b.clouds[c];
        if (cl.resisted || cl.rounds <= 1 || cl.acid) continue;     // (the acid: no spell's)
        bool near = false;
        for (int k = 0; k < cloud_squares(cl.poison) && !near; ++k) {
            if (!(cl.present >> k & 1)) continue;
            const int ddx = cl.x + sq_dx(cl.poison, k) - x, ddy = cl.y + sq_dy(cl.poison, k) - y;
            near = ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1;
        }
        if (!near) continue;
        if (d.roll(100, 1) <= dispel_chance(level, cl.level)) {
            cl.rounds = 1;                  // it clears as the round ends
            ++ended;
        } else {
            cl.resisted = true;
        }
    }
    return ended;
}

// ---- Cones
namespace {
// The squares of a straight line from (x0, y0) to (x1, y1), the first left out
template <typename F> void line_squares(int x0, int y0, int x1, int y1, F each)
{
    const int ax = x1 > x0 ? x1 - x0 : x0 - x1, ay = y1 > y0 ? y1 - y0 : y0 - y1;
    const int sx = x1 > x0 ? 1 : x1 < x0 ? -1 : 0, sy = y1 > y0 ? 1 : y1 < y0 ? -1 : 0;
    int x = x0, y = y0, err = 0;
    while (x != x1 || y != y1) {
        int dir_x = 0, dir_y = 0;
        if (ax >= ay) {
            x += sx;
            dir_x = sx;
            err += 2 * ay;
            if (err >= ax) {
                y += sy;
                dir_y = sy;
                err -= 2 * ax;
            }
        } else {
            y += sy;
            dir_y = sy;
            err += 2 * ax;
            if (err >= ay) {
                x += sx;
                dir_x = sx;
                err -= 2 * ay;
            }
        }
        if (!each(x, y, dir_x, dir_y)) return;
    }
}
} // namespace

namespace {
// The cone's squares, each given to `each(x, y)`: its rays from the caster
template <typename F> bool cone_walk(const Battle& b, const Tables& t, int caster, int tx, int ty, int reach, int rays, F each)
{
    const Fighter& me = b.f[caster];
    const int x0 = me.x, y0 = me.y;
    if (tx == x0 && ty == y0) return 0;
    // The steps from the caster to the target, then the same steps on
    int sdx[64], sdy[64], ns = 0, cost = 0;
    line_squares(x0, y0, tx, ty, [&](int, int, int dx2, int dy2) {
        if (ns < 64) {
            sdx[ns] = dx2;
            sdy[ns] = dy2;
            ++ns;
        }
        cost += dx2 && dy2 ? 3 : 2;
        return true;
    });
    int ex = tx, ey = ty;
    for (int k = 0; ns && cost < reach * 2; k = (k + 1) % ns) {
        const int nx = ex + sdx[k], ny = ey + sdy[k];
        if (nx <= 0 || nx >= kW - 1 || ny <= 0 || ny >= kH - 1) break;
        ex = nx;
        ey = ny;
        cost += sdx[k] && sdy[k] ? 3 : 2;
    }
    // No further than the last square before a wall
    int lx = x0, ly = y0, last_dir = 8;
    line_squares(x0, y0, ex, ey, [&](int x, int y, int dx2, int dy2) {
        if (!on_field(x, y) || tile(b, t, x, y)[0] == 0xFF) return false;
        lx = x;
        ly = y;
        for (int dd = 0; dd < 8; ++dd)
            if (kDx[dd] == dx2 && kDy[dd] == dy2) last_dir = dd;
        return true;
    });
    if (lx == x0 && ly == y0) return false;
    auto ray = [&](int x1, int y1) {
        if (x1 < 0) x1 = 0;
        if (x1 >= kW) x1 = kW - 1;
        if (y1 < 0) y1 = 0;
        if (y1 >= kH) y1 = kH - 1;
        line_squares(x0, y0, x1, y1, [&](int x, int y, int, int) {
            if (on_field(x, y)) each(x, y);
            return true;
        });
    };
    ray(lx, ly);
    if (last_dir < 8) {
        const int right = ((last_dir & ~1) + 2) & 7, left = (((last_dir + 1) & ~1) + 6) & 7;
        if (rays >= 2) ray(lx + kDx[right], ly + kDy[right]);
        if (rays >= 3) ray(lx + kDx[left], ly + kDy[left]);
    }
    return true;
}
} // namespace

int cone(const Battle& b, const Tables& t, int caster, int tx, int ty, int reach, int rays, int* out, int cap)
{
    int n = 0;
    cone_walk(b, t, caster, tx, ty, reach, rays, [&](int x, int y) {
        if (!b.who[y][x]) return;
        const int f = b.who[y][x] - 1;
        if (f == caster) return;
        for (int j = 0; j < n; ++j)
            if (out[j] == f) return;
        if (n < cap) out[n++] = f;
    });
    return n;
}

void cloud_corner(const Battle& b, int caster, int* x, int* y)
{
    if (!rules::enh(rules::kEnhCloudNear) || caster < 0 || caster >= b.n) return;
    const Fighter& c = b.f[caster];
    if (c.x > *x && *x > 0) --*x;               // (the caster east of it: the cloud goes west)
    if (c.y > *y && *y > 0) --*y;               // (south of it: the cloud goes north)
}

void sleep_chances(const Battle& b, const int* who, int m, uint8_t affect, uint8_t* out)
{
    int taken[kMaxFighters] = {};
    const int lo = 4, hi = 16;                  // (4d4's least and most)
    for (int budget = lo; budget <= hi; ++budget) {
        int left = budget;
        for (int k = 0; k < m && k < kMaxFighters; ++k) {
            const Fighter& f = b.f[who[k]];
            const int cost = sleep_cost(f, b.fx && b.fx->secret);
            if (!f.up() || f.status() == party::Animated || (affect && f.has(affect)) || cost > left) continue;
            left -= cost;
            ++taken[k];
        }
    }
    for (int k = 0; k < m && k < kMaxFighters; ++k)
        out[k] = static_cast<uint8_t>(taken[k] == hi - lo + 1 ? 2 : taken[k] ? 1 : 0);
}

int shape_squares(const Battle& b, const Tables& t, int caster, const ShapeAsk& a, int ax, int ay, uint8_t* xy, int cap)
{
    int n = 0;
    auto add = [&](int x, int y) {
        if (!on_field(x, y) || n >= cap) return;
        for (int k = 0; k < n; ++k)
            if (xy[2 * k] == x && xy[2 * k + 1] == y) return;
        xy[2 * n] = static_cast<uint8_t>(x);
        xy[2 * n + 1] = static_cast<uint8_t>(y);
        ++n;
    };
    if (!on_field(ax, ay)) return 0;
    switch (a.kind) {
    case Shape::Area: {
        // (in_area's test, square by square)
        for (int y = ay - a.r; y <= ay + a.r; ++y)
            for (int x = ax - a.r; x <= ax + a.r; ++x) {
                int len;
                if (on_field(x, y) && b.ground[y][x] && tile(b, t, x, y)[0] != 0xFF &&
                    path_xy(b, t, ax, ay, x, y, false, &len) && len <= 2 * a.r + 1)
                    add(x, y);
            }
        break;
    }
    case Shape::Cloud:
    case Shape::Poison: {
        const bool poison = a.kind == Shape::Poison;
        if (!poison) cloud_corner(b, caster, &ax, &ay);
        for (int k = 0; k < cloud_squares(poison); ++k) {
            const int x = ax + sq_dx(poison, k), y = ay + sq_dy(poison, k);
            if (on_field(x, y) && b.ground[y][x] && tile(b, t, x, y)[0] != 0xFF) add(x, y);
        }
        break;
    }
    case Shape::Cone:
        cone_walk(b, t, caster, ax, ay, a.reach, a.rays, [&](int x, int y) {
            if (!(x == b.f[caster].x && y == b.f[caster].y)) add(x, y);
        });
        break;
    case Shape::Bolt: {
        int hits[kMaxFighters], ns = 0;
        BoltSeg segs[16];
        bolt_path(b, t, caster, ax, ay, a.reach, a.near_rule, hits, kMaxFighters, segs, &ns, 16);
        add(ax, ay);
        for (int k = 0; k < ns; ++k) {
            const BoltSeg& sg = segs[k];
            // (the bolt's own stepping along the segment)
            Stepper p(sg.x0, sg.y0, sg.x1, sg.y1);
            while (p.step())
                if (on_field(p.x, p.y) && b.ground[p.y][p.x] && tile(b, t, p.x, p.y)[0] != 0xFF) add(p.x, p.y);
        }
        break;
    }
    default:
        break;
    }
    return n;
}

// ---- The computer's special actions (monster_fx_facts.md 4)
void release_holds(Battle& b, int i)
{
    if (!b.fx || i < 0 || i >= b.n) return;
    Fighter& f = b.f[i];
    const MonFx& m = b.fx->mon;
    let_go(b, f, m.engulfing);
    let_go(b, f, m.hugging);
    let_go(b, f, m.sucking);
    let_go(b, f, m.holding);
    // (Gateway's list 0D 3A 8B 90 96 - GAME.OVR img 0x5F10: the stirge's hold
    // goes before it can drink; with the switch it holds on and drinks)
    if (!rules::fix(rules::kFixGHolds)) let_go(b, f, b.fx->gw.sucking);
    const uint8_t mine[2] = {m.suffocate, m.held_fast};
    for (uint8_t t : mine) {
        const int k = t ? find_aff(f, t) : -1;
        if (k >= 0) drop_aff(f, k);
    }
}

namespace {

// The spell rows' targeting, the computer choosing: an enemy it sees
// within `reach` squares (not one held, when skip_held), at random
int special_target(Battle& b, const Tables& t, int i, int reach, bool skip_held, create::Dice& d)
{
    int cand[kMaxFighters], n = 0;
    for (int c = 0; c < b.n; ++c) {
        int sq;
        if (!seen_enemy(b, i, c) || (skip_held && helpless(b, b.f[c]))) continue;
        if (!range(b, t, i, c, false, &sq) || sq > reach) continue;
        cand[n++] = c;
    }
    return n ? cand[d.roll(n, 1) - 1] : -1;
}

// The nearest enemy it sees (the beholder's)
int nearest_enemy(const Battle& b, const Tables& t, int i)
{
    int best = 9999, who = -1;
    for (int c = 0; c < b.n; ++c) {
        int sq;
        if (!seen_enemy(b, i, c) || !range(b, t, i, c, false, &sq)) continue;
        if (sq < best) {
            best = sq;
            who = c;
        }
    }
    return who;
}

int squares_to(const Battle& b, const Tables& t, int i, int c)
{
    int sq = 9999;
    range(b, t, i, c, true, &sq);
    return sq;
}

// A readied item with that name word (the medusa's mirror)
bool readied_word(const Fighter& f, uint8_t word)
{
    for (int k = 0; f.items && k < f.n_items; ++k)
        if (f.items[k][0x34] && (f.items[k][0x2F] == word || f.items[k][0x30] == word || f.items[k][0x31] == word))
            return true;
    return false;
}

} // namespace

int special(Battle& b, const Tables& t, int i, create::Dice& d, Event* out, int cap, bool* ends_turn)
{
    *ends_turn = false;
    if (!b.fx || i < 0 || i >= b.n) return 0;
    CYD_TEST_ACT(b, i, Special, -1, 0);
    Fighter& f = b.f[i];
    if (!f.up() || !f.size) return 0;
    const MonFx& m = b.fx->mon;
    set_actor(b, i);
    g_dice = &d;
    g_kind = 0;
    int n = 0;
    auto ev = [&](int who, Ev e, int to = -1) -> Event* {
        if (n >= cap) return nullptr;
        Event& x = out[n++];
        x = Event{};
        x.who = static_cast<uint8_t>(who);
        x.ev = e;
        x.to = static_cast<int8_t>(to);
        return &x;
    };
    // A picture flying from `from` to the square (COMSPR pic, frames, ms a step)
    auto fly = [&](int from, int x, int y, int pic, int frames, int delay, bool silent = false) {
        Event* e = ev(from, Ev::Fly);
        if (!e) return;
        e->kind = silent ? 1 : 0;               // (Fly: 1 = no sound of its own)
        e->x = static_cast<uint8_t>(x);
        e->y = static_cast<uint8_t>(y);
        e->pic = static_cast<uint8_t>(pic);
        e->frames = static_cast<uint8_t>(frames);
        e->delay = static_cast<uint8_t>(delay);
    };
    auto hurt = [&](int c, int amount, const Harm& h) {
        if (!b.f[c].up()) return;
        bool dn = false;
        const int done = harm(b, c, amount, h, d, &dn);
        Event* e = ev(c, done > 0 ? Ev::Damage : Ev::Unaffected);
        if (e) {
            e->amount = static_cast<int16_t>(done);
            e->kind = static_cast<uint8_t>(h.kind);
        }
        if (dn) ev(c, Ev::Down);
        g_kind = 0;
    };
    // Out of the fight (stoned, disintegrated, killed)
    auto remove = [&](int c, int status, Ev said) {
        Fighter& v = b.f[c];
        v.rec[kHp] = 0;
        v.rec[kHealth] = static_cast<uint8_t>(status);
        fall(b, c);
        ev(c, said);
    };
    // A breath's count: 3 a fight (set on every turn of the first round)
    auto breaths = [&](uint8_t type) -> uint8_t* {
        const int k = find_aff(f, type);
        if (k < 0) return nullptr;
        if (b.round == 0 || (m.secret_ways && f.aff[k][3] > 3)) f.aff[k][3] = 3;   // (Secret: over 3 too)
        return &f.aff[k][3];
    };
    Harm breath;
    breath.save = 3;
    breath.on_save = 2;
    // Secret's pseudo-spells' reaches (0: Curse's for each)
    const int reach_far = m.far_reach, reach_near = m.near_reach;
    // (Secret: a breath not with one of its own side on its path)
    auto friend_on = [&](const int* on, int k) {
        for (int j = 0; j < k; ++j)
            if (b.f[on[j]].team() == f.team()) return true;
        return false;
    };

    // Treasures' ice hound (0x9A, GAME.OVR 0x25649): its pick, if next to
    // it - 7 cold, a save against breath for half
    for (int hk = 0; hk < 2; ++hk) {
        const uint8_t ht = hk ? m.fire_hound : m.ice_breath;
        if (!ht || !hasx(f, ht)) continue;
        const int tg = special_target(b, t, i, 1, false, d);
        if (tg >= 0) {
            ev(i, hk ? Ev::HoundFire : Ev::BreathesIce);
            fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
            Harm h = breath;
            h.kind = hk ? 1 : 2;
            hurt(tg, 7, h);
            if (!f.up()) return n;
        }
    }
    // Death Knights' death knights (0x48, GAME.OVR 0x1D63B - event 0xF, the
    // holder's turn's start 0x933C): every foe on the field (the scan's
    // range 0xFF) not fear-proof (0x5C) saves against spells or is
    // terrified - Fear's effect, fleeing - at each of its turns, the afraid
    // too (the original asks them again and, its give 0x31C4A keeping one
    // for ever, adds another copy to the list: one here)
    if (m.terror && b.fx->fear && hasx(f, m.terror)) {
        for (int c = 0; c < b.n; ++c) {
            Fighter& v = b.f[c];
            if (c == i || !v.size || !v.up() || v.team() == f.team()) continue;
            if (hasx(v, m.no_fear) || saving_throw(v, 4, 0, d)) continue;
            const bool made_quick = v.member >= 0 && v.rec[0xF7] < 0x80 && !v.quick;
            if (!v.has(b.fx->fear)) give_aff(v, b.fx->fear, 0, made_quick ? 1 : 0, false);
            v.fleeing = true;
            v.panic = false;
            if (made_quick) v.quick = true;
            v.target = -1;
            ev(c, Ev::Terrified);
        }
    }
    // Death Knights' fire minion (0x46, GAME.OVR 0x1D430)
    if (m.fire_aura && hasx(f, m.fire_aura)) {
        for (int c = 0; c < b.n; ++c) {
            const Fighter& v = b.f[c];
            if (c == i || !v.size || !v.up()) continue;
            const int ddx = v.x - f.x, ddy = v.y - f.y;
            if (ddx < -1 || ddx > 1 || ddy < -1 || ddy > 1) continue;
            Harm h;
            h.kind = 1;
            hurt(c, d.roll(6, 1), h);
        }
        if (!f.up()) return n;
    }
    // Death Knights' death knights' one spell (0x4E, GAME.OVR 0x2EBA3): the
    // effect goes once the spell is cast (the front end's special_cast) -
    // while it's on, the spell is cast at 15th level (0x34EFB, fire15)
    if (m.cast_once && m.cast_spell && hasx(f, m.cast_once) && special_target(b, t, i, 12, false, d) >= 0) {
        *ends_turn = true;
        Event* e = ev(i, Ev::Cast, -1);
        if (e) e->amount = m.cast_spell;
        return n;
    }
    // Treasures' stone golem (0x93, GAME.OVR 0x24E74 - event 0xE)
    if (m.stone_golem && hasx(f, m.stone_golem)) {
        const int k0 = find_aff(f, m.stone_golem);
        if (k0 >= 0 && f.aff[k0][3] == 0xFF) {
            const int tg = special_target(b, t, i, 12, false, d);
            if (tg >= 0 && b.fx->slow && !b.f[tg].has(b.fx->slow)) {
                ev(i, Ev::Slows, tg);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                give_aff(b.f[tg], b.fx->slow, 6, 0xFF, false);
            }
        } else if (k0 >= 0) {
            if (--f.aff[k0][3] == 0xFF) ev(i, Ev::ToStone);
        }
    }
    // Treasures' white gorgimera (0x94, GAME.OVR 0x25025)
    if (m.gorgimera && hasx(f, m.gorgimera)) {
        const int k0 = find_aff(f, m.gorgimera);
        if (k0 >= 0 && f.aff[k0][3] != 0xFD) {
            --f.aff[k0][3];
            const int tg = special_target(b, t, i, 12, false, d);
            if (tg >= 0 && squares_to(b, t, i, tg) < 3) {
                *ends_turn = true;
                ev(i, Ev::GorgBreathes);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                if (!saving_throw(b.f[tg], 1, 0, d) && !hasx(b.f[tg], b.fx->dk.gaze_proof))
                    remove(tg, party::Stoned, Ev::TurnedStone);
                return n;
            }
        }
    }
    // Treasures' manticore (0x8F, GAME.OVR 0x248D7): six spines at its pick
    if (m.spines && hasx(f, m.spines)) {
        const int tg = special_target(b, t, i, 10, false, d);
        if (tg >= 0) {
            *ends_turn = true;
            fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
            for (int k = 0; k < 6 && b.f[tg].up() && f.up(); ++k) {
                const int r = d.roll(20, 1);
                const bool hit = r != 1 && (r == 20 || r + f.rec[0x199] >= b.f[tg].rec[0x19A]);
                if (!hit) {
                    ev(i, Ev::SpineMisses, tg);
                    continue;
                }
                ev(i, Ev::Spine, tg);
                Harm h;
                hurt(tg, d.roll(6, 1), h);
            }
            return n;
        }
    }
    // The stench (Champions' ghast, the Dark Queen's 0x89): every foe within
    // a square saves against spells or is affected - the -2 to hit given to
    // the stench's holder as the originals do, to the one affected with the
    // Game Fixes
    if (m.stench && hasx(f, m.stench)) {
        ev(i, Ev::EmitsStench);
        const bool fix = rules::fix(rules::kFixStench);
        for (int c = 0; c < b.n; ++c) {
            Fighter& v = b.f[c];
            if (c == i || !v.size || !v.up() || v.team() == f.team()) continue;
            const int ddx = v.x - f.x, ddy = v.y - f.y;
            if (ddx < -1 || ddx > 1 || ddy < -1 || ddy > 1) continue;
            if (saving_throw(v, 4, 0, d)) continue;
            if (v.has(fix ? m.stenched : m.stench_skip)) continue;
            ev(c, Ev::StenchAffected);
            if (m.stenched) give_aff(fix ? v : f, m.stenched, 0, 0xFF, false);
        }
        if (!f.up()) return n;
    }
    // The stone gaze (the hooded medusa): a save against petrification or
    // stoned; a readied mirror sends it back at the medusa
    if (hasx(f, m.stone_gaze)) {
        int tg = special_target(b, t, i, reach_far ? reach_far : 12, false, d);
        if (tg >= 0) {
            ev(i, Ev::Gazes);
            // (Darkness's gazes fly the lightning's picture, COMSPR 5 - its
            // slot 18, ovr 0x1BE0C; no sound: facts L7)
            const int gp = b.fx->dk.gaze_pic ? b.fx->dk.gaze_pic : 5;
            fly(i, b.f[tg].x, b.f[tg].y, gp, 4, 45, b.fx->dk.gaze_pic != 0);
            // (Secret's: sent back by its target's effect 0x48 - GAME.OVR 0x1250A)
            if (hasx(f, m.mirror_gaze) && ((m.mirror_word && readied_word(b.f[tg], m.mirror_word)) ||
                                           (m.reflect && hasx(b.f[tg], m.reflect)))) {
                ev(tg, Ev::Reflects);
                fly(tg, f.x, f.y, gp, 4, 45, b.fx->dk.gaze_pic != 0);
                tg = i;
            }
            if (!saving_throw(b.f[tg], 1, 0, d)) remove(tg, party::Stoned, Ev::GazeStoned);
            if (!f.up()) return n;
        }
    }
    const Facts::DarkFx& dk = b.fx->dk;
    // Darkness's paralysing gaze (0x72, ovr 0x1D6B4): "gazes..." at its pick;
    // sent back by a mirror (0x48) when the gazer has 0x3B, as the stone gaze;
    // a save against petrification at +3 - or gaze-proof (0x7E: the gaze's
    // kind 0x10 always saved) - else paralysed for 10 rounds ("paralyzed")
    if (dk.para_gaze && hasx(f, dk.para_gaze) && m.paralyzed) {
        int tg = special_target(b, t, i, reach_far ? reach_far : 12, false, d);
        if (tg >= 0) {
            ev(i, Ev::ParaGazes);
            const int gp = dk.gaze_pic ? dk.gaze_pic : 5;           // (ovr 0x1D735: slot 18)
            fly(i, b.f[tg].x, b.f[tg].y, gp, 4, 45, dk.gaze_pic != 0);
            if (hasx(f, m.mirror_gaze) && m.reflect && hasx(b.f[tg], m.reflect)) {
                ev(tg, Ev::Reflects);
                fly(tg, f.x, f.y, gp, 4, 45, dk.gaze_pic != 0);
                tg = i;
            }
            Fighter& v = b.f[tg];
            const bool proof = dk.gaze_proof && hasx(v, dk.gaze_proof);
            if (v.up() && !proof && !saving_throw(v, 1, 3, d)) {
                give_aff(v, m.paralyzed, 10, 12, false);
                ev(tg, Ev::Paralyzed);
            }
            if (!f.up()) return n;
        }
    }
    // Darkness's vampire gaze (0x7C, ovr 0x30898 - among the breaths): its
    // pick within 10 squares, "gazes", then Charm Person on it (its save; the
    // gaze-proof make it - kind 0x10) - the caller casts it at `to`; the turn is over
    if (dk.vamp_gaze && hasx(f, dk.vamp_gaze) && b.fx->charm) {
        const int tg = special_target(b, t, i, 10, false, d);
        if (tg >= 0) {
            *ends_turn = true;
            ev(i, Ev::VampGazes);
            fly(i, b.f[tg].x, b.f[tg].y, 5, 4, 50);         // (ovr 0x30917: slot 17 - the spell's - 50 a step)
            if (!(dk.gaze_proof && hasx(b.f[tg], dk.gaze_proof))) {
                Event* e = ev(i, Ev::Cast, tg);
                if (e) e->amount = 0x0A;
            } else {
                ev(tg, Ev::Unaffected);
            }
            return n;
        }
    }
    // Pool's vampire: its charming gaze at its pick in sight - a save
    // against spells at -2 or charmed, on its side for the fight
    if (hasx(f, m.charm_gaze) && b.fx->charm) {
        const int tg = pick_target(b, t, i, d);
        if (tg >= 0 && range(b, t, i, tg, false, nullptr)) {
            ev(i, Ev::CharmGaze);
            fly(i, b.f[tg].x, b.f[tg].y, 5, 4, 45);
            Fighter& v = b.f[tg];
            Harm h;
            h.level = 12;
            if (!resists(b, tg, b.fx->charm, h, d) && !saving_throw(v, 4, -2, d)) {
                const int was = find_aff(v, b.fx->charm);
                const int own = was >= 0 ? (v.aff[was][3] & 0x40) >> 6 : (v.team() ? 1 : 0);
                give_aff(v, b.fx->charm, 0, (f.team() << 7) | (own << 6) | 0x0C, false);
                v.rec[kTeam] = static_cast<uint8_t>(f.team());
                v.target = -1;
                ev(tg, Ev::Charmed);
            }
        }
    }
    // Pool's lightning breath (its ovr23 routine; the bronze dragon): 3 a
    // fight - after the first round only half its turns - a bolt of 10
    // squares at one it can reach as Lightning Bolt would; its maximum hit
    // points, a save against breath for half; the turn is over
    if (hasx(f, m.lightning_breath) && (b.round == 0 || d.roll(100, 1) > 50)) {
        const int tg = special_target(b, t, i, 10, false, d);
        if (tg >= 0) {
            *ends_turn = true;
            ev(i, Ev::Breathes);
            Harm h = breath;
            h.kind = 4;
            const int tx = b.f[tg].x, ty = b.f[tg].y;
            Event* e = ev(i, Ev::BoltFly);
            if (e) {
                e->x = static_cast<uint8_t>(tx);
                e->y = static_cast<uint8_t>(ty);
                e->pic = 6;
            }
            const int amount = f.hp_max();
            hurt(tg, amount, h);
            int on[32];
            const int k = bolt_path(b, t, i, tx, ty, 10, false, on, 32, b.bolt, &b.n_bolt, 16);
            for (int j = 0; j < k; ++j)
                if (on[j] != tg) hurt(on[j], amount, h);
            const int left = find_aff(f, m.lightning_breath);
            if (left >= 0) {
                if (f.aff[left][3] > 0xFD) --f.aff[left][3];
                else drop_aff(f, left);
            }
            return n;
        }
    }
    // The ankheg's acid: once a fight (its acid bite goes with it); the turn is over
    if (hasx(f, m.ankheg_spit)) {
        const int tg = pick_target(b, t, i, d);
        const int roll = d.roll(100, 1);
        if (roll <= 25 && tg >= 0 && squares_to(b, t, i, tg) < 4) {
            *ends_turn = true;
            ev(i, Ev::SpitsAcid);
            fly(i, b.f[tg].x, b.f[tg].y, 10, 1, 30);
            hurt(tg, d.roll(4, 8), breath);
            const uint8_t gone[2] = {m.ankheg_spit, m.acid_bite};
            for (uint8_t ty : gone) {
                const int k = ty ? find_aff(f, ty) : -1;
                if (k >= 0) drop_aff(f, k);
            }
            return n;
        }
    }
    // The giant slug's acid: 30% of its turns at one within 6 squares
    // (its maximum hit points, a save for half); it fights on
    if (hasx(f, m.slug_spit) && m.slug_secret) {
        // Secret's (GAME.OVR 0x13587): its pick within its pseudo-spell
        // 0x3D's reach; a chance of (11 - squares) x 10% - 10% in the first
        // round (its round count 0) - 4d8 acid, a breath save for half;
        // missed: "Spits and misses"
        const int tg = special_target(b, t, i, reach_far ? reach_far : 12, false, d);
        const int sq = tg >= 0 ? squares_to(b, t, i, tg) : 99;
        const int chance = tg < 0 || sq > 11 ? 0 : b.round == 0 ? 10 : (11 - sq) * 10;
        if (chance > 0 && d.roll(100, 1) <= chance) {
            ev(i, Ev::SpitsAcid);
            fly(i, b.f[tg].x, b.f[tg].y, 10, 1, 30);
            Harm h = breath;
            h.kind = 0x10;
            hurt(tg, d.roll(8, 4), h);
        } else if (chance > 0) {
            ev(i, Ev::SpitsMisses);
        }
    } else if (hasx(f, m.slug_spit)) {
        const int tg = special_target(b, t, i, 12, false, d);
        const int roll = d.roll(100, 1);
        if (tg >= 0 && squares_to(b, t, i, tg) < 7) {
            if (roll <= 30) {
                ev(i, Ev::SpitsAcid);
                fly(i, b.f[tg].x, b.f[tg].y, 10, 1, 30);
                hurt(tg, m.slug_d13 ? d.roll(13, 1) + 3 : f.hp_max(), breath);
            } else {
                ev(i, Ev::SpitsMisses);
            }
        }
    }
    // The beholder's eyes: up to 4, the nearest enemy; by its range the
    // first unused ray (disintegrate 2, stone 3, death 4, wounds 5 squares),
    // else the first unused spell (Fear, Slow, Sleep - the caller casts it)
    if (hasx(f, m.rays)) {
        bool used[7] = {};
        // (Darkness, GAME.OVR 0x23130: the computer's own pick - a random enemy
        // in sight, any distance - kept ray after ray while it's still in the
        // fight, else picked again; Curse / Pool / Secret: the nearest each time)
        const bool dk_pick = b.fx->dk.beholder != 0;
        int tg = dk_pick ? special_target(b, t, i, 0xFF, false, d) : nearest_enemy(b, t, i);
        for (int pass = 0; pass < 4 && tg >= 0; ++pass) {
            const int r = squares_to(b, t, i, tg);
            Fighter& v = b.f[tg];
            if (!used[0] && r <= 2) {
                used[0] = true;
                ev(i, Ev::RayDisintegrate);
                fly(i, v.x, v.y, 5, 1, 30);
                if (!saving_throw(v, 3, 0, d)) remove(tg, party::Gone, Ev::Disintegrated);
            } else if (!used[1] && r <= 3) {
                used[1] = true;
                ev(i, Ev::RayStone);
                fly(i, v.x, v.y, 10, 1, 30);
                if (!saving_throw(v, 1, 0, d)) remove(tg, party::Stoned, b.fx->dk.beholder ? Ev::RayStoned : Ev::Stoned);
            } else if (!used[2] && r <= 4) {
                used[2] = true;
                ev(i, Ev::RayDeath);
                fly(i, v.x, v.y, 5, 1, 30);
                if (!saving_throw(v, 0, 0, d)) remove(tg, party::Dead, Ev::Killed);
            } else if (!used[3] && r <= 5) {
                used[3] = true;
                ev(i, Ev::RayWounds);
                fly(i, v.x, v.y, 5, 1, 30);
                Harm h;
                hurt(tg, d.roll(8, 2) + 1, h);
            } else {
                int k = 0;
                while (k < 3 && (used[4 + k] || !m.ray_spells[k])) ++k;
                if (k == 3) break;
                used[4 + k] = true;
                Event* e = ev(i, Ev::Cast);
                if (e) e->amount = m.ray_spells[k];
                continue;
            }
            if (!dk_pick) tg = nearest_enemy(b, t, i);
            else if (!b.f[tg].up()) tg = special_target(b, t, i, 0xFF, false, d);
        }
    }
    // Acid breath (the black dragon): 3 a fight, a line of 6 squares - not
    // when one of its own side is on it; its maximum hit points, a save for half
    if (hasx(f, m.acid_breath)) {
        uint8_t* left = breaths(m.acid_breath);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg >= 0) {
            int on[kMaxFighters];
            const int k = cone(b, t, i, b.f[tg].x, b.f[tg].y, 6, 1, on, kMaxFighters);
            if (k && !friend_on(on, k)) {
                ev(i, Ev::BreathesAcid);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                Harm h = breath;
                h.kind = m.acid_kind ? m.acid_kind : 0x30;
                const int amount = f.hp_max();
                for (int j = 0; j < k; ++j) hurt(on[j], amount, h);
                --*left;
                *ends_turn = true;
                return n;
            }
        }
    }
    // Fire breath (the dracolich): 3 a fight, 3 lines of 9 squares, friends
    // or not; its maximum hit points, a save for half
    if (hasx(f, m.fire_breath)) {
        uint8_t* left = breaths(m.fire_breath);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg >= 0) {
            int on[kMaxFighters];
            const int k = cone(b, t, i, b.f[tg].x, b.f[tg].y, 9, 3, on, kMaxFighters);
            // (Secret's: none on its path, or one of its own side - no breath; GAME.OVR 0x328D5;
            // the Dark Queen's the same - 0x54C1F)
            if (!(m.secret_ways || b.fx->q.hooks || m.breath_check) || (k && !friend_on(on, k))) {
                ev(i, Ev::BreathesFire);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                Harm h = breath;
                h.kind = 0x21;
                const int amount = f.hp_max();
                for (int j = 0; j < k; ++j) hurt(on[j], amount, h);
                --*left;
                *ends_turn = true;
                return n;
            }
        }
    }
    // Darkness's big red dragon (GAME.OVR 0x305F4): the fire breath with
    // 24d10 + 12 (a byte's sum) in place of its hit points
    if (hasx(f, m.big_fire)) {
        uint8_t* left = breaths(m.big_fire);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg >= 0) {
            int on[kMaxFighters];
            const int k = cone(b, t, i, b.f[tg].x, b.f[tg].y, 9, 3, on, kMaxFighters);
            if (k && !friend_on(on, k)) {
                ev(i, Ev::BreathesFire);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                Harm h = breath;
                h.kind = 0x21;
                const int amount = (d.roll(10, 24) & 0xFF) + 12;
                for (int j = 0; j < k; ++j) hurt(on[j], amount, h);
                --*left;
                *ends_turn = true;
                return n;
            }
        }
    }
    // Darkness's green dragon (GAME.OVR 0x30261): poison breath - a line of
    // 3 squares toward its pick (pseudo-spell 0x3D's reach), then all within
    // 3 squares of the line's end but itself; its maximum hit points, a
    // breath save for half
    for (const uint8_t pty : {m.poison_breath, m.steam_breath}) {
    if (pty && hasx(f, pty)) {
        uint8_t* left = breaths(pty);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg >= 0) {
            int line[kMaxFighters];
            const int k0 = cone(b, t, i, b.f[tg].x, b.f[tg].y, 3, 1, line, kMaxFighters);
            if (!friend_on(line, k0)) {
                // the line's end: 3 squares from it toward the pick
                const int dx = b.f[tg].x - f.x, dy = b.f[tg].y - f.y;
                const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                const int steps = adx > ady ? adx : ady;
                const int ex = steps > 3 ? f.x + dx * 3 / steps : b.f[tg].x;
                const int ey = steps > 3 ? f.y + dy * 3 / steps : b.f[tg].y;
                int on[kMaxFighters];
                const int k = in_area(b, t, ex, ey, 3, on, kMaxFighters);
                ev(i, pty == m.poison_breath ? Ev::BreathesPoison : Ev::BreathesSteam);
                fly(i, ex, ey, 12, 1, 30);
                Harm h = breath;
                h.kind = 0x20;
                const int amount = f.hp_max();
                for (int j = 0; j < k; ++j)
                    if (on[j] != i) hurt(on[j], amount, h);
                --*left;
                *ends_turn = true;
                return n;
            }
        }
    }
    }
    // Darkness's blue dragon and electric spider (GAME.OVR 0x3045C):
    // lightning - a bolt (Lightning Bolt's reach, 10 squares) at its pick,
    // its maximum hit points, a save for half; every turn while it has breaths
    if (hasx(f, m.dk_lightning)) {
        uint8_t* left = breaths(m.dk_lightning);
        const int tg = left && *left ? special_target(b, t, i, 10, false, d) : -1;
        if (tg >= 0) {
            *ends_turn = true;
            ev(i, Ev::BreathesLightning);
            Harm h = breath;
            h.kind = 0x24;
            const int tx = b.f[tg].x, ty = b.f[tg].y;
            Event* e = ev(i, Ev::BoltFly);
            if (e) {
                e->x = static_cast<uint8_t>(tx);
                e->y = static_cast<uint8_t>(ty);
                e->pic = 6;
            }
            const int amount = f.hp_max();
            hurt(tg, amount, h);
            int on[32];
            const int k = bolt_path(b, t, i, tx, ty, 10, false, on, 32, b.bolt, &b.n_bolt, 16);
            for (int j = 0; j < k; ++j)
                if (on[j] != tg) hurt(on[j], amount, h);
            --*left;
            return n;
        }
    }
    // Secret's cold breath (the white dragons; GAME.OVR 0x327F9): as the
    // fire breath, 3 lines of 7 squares
    if (hasx(f, m.cold_breath)) {
        uint8_t* left = breaths(m.cold_breath);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg >= 0) {
            int on[kMaxFighters];
            const int k = cone(b, t, i, b.f[tg].x, b.f[tg].y, 7, 3, on, kMaxFighters);
            // (Secret's: none on its path, or one of its own side - no breath; GAME.OVR 0x328D5)
            if (!(m.secret_ways || b.fx->q.hooks || m.breath_check) || (k && !friend_on(on, k))) {
                ev(i, Ev::BreathesCold);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                Harm h = breath;
                h.kind = 0x22;
                const int amount = f.hp_max();
                for (int j = 0; j < k; ++j) hurt(on[j], amount, h);
                --*left;
                *ends_turn = true;
                return n;
            }
        }
    }
    // The Dark Queen's gorgon (0xC3 / 0xCB, DQK.EXE 0x527D9 / 0x520EB)
    if (m.q_gorgon && hasx(f, m.q_gorgon)) {
        const int k0 = find_aff(f, m.q_gorgon);
        if (k0 >= 0 && b.round == 0 && f.aff[k0][3] == 0xFF) f.aff[k0][3] = 4;
        if (k0 >= 0 && f.aff[k0][3] > 0 && f.aff[k0][3] != 0xFF) {
            --f.aff[k0][3];
            const int tg = special_target(b, t, i, 6, false, d);
            int on[kMaxFighters];
            const int k = tg >= 0 ? cone(b, t, i, b.f[tg].x, b.f[tg].y, 6, 2, on, kMaxFighters) : 0;
            if (k && !friend_on(on, k)) {
                ev(i, Ev::GorgonBreathes);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                for (int j = 0; j < k; ++j)
                    if (b.f[on[j]].up() && !saving_throw(b.f[on[j]], 1, 0, d)) remove(on[j], party::Stoned, Ev::GorgonStoned);
                *ends_turn = true;
                return n;
            }
        }
    }
    // The Dark Queen's eye of the deep (0xC6 / 0xD1, DQK.EXE 0x52472 / 0x52A7C)
    if (m.q_ray13 && hasx(f, m.q_ray13)) {
        const int k0 = find_aff(f, m.q_ray13);
        if (k0 >= 0 && ((b.round + 1) % 6 == 0 || f.aff[k0][3] > 1)) f.aff[k0][3] = 1;
        if (k0 >= 0 && f.aff[k0][3] > 0) {
            const int tg = special_target(b, t, i, 13, false, d);
            int on[kMaxFighters];
            const int k = tg >= 0 ? cone(b, t, i, b.f[tg].x, b.f[tg].y, 13, 1, on, kMaxFighters) : 0;
            if (k && !friend_on(on, k)) {
                ev(i, Ev::FlashesRay);
                fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
                for (int j = 0; j < k; ++j) {
                    if (!b.f[on[j]].up() || saving_throw(b.f[on[j]], 3, 0, d)) continue;
                    Harm h;
                    bool dn = false;
                    const int done = harm(b, on[j], d.roll(4, 4), h, d, &dn);
                    g_kind = 0;
                    if (Event* e = done > 0 ? ev(on[j], Ev::Damage) : nullptr) e->amount = static_cast<int16_t>(done);
                    if (dn) {
                        b.f[on[j]].rec[kHealth] = party::Gone;
                        ev(on[j], Ev::RayGone);
                    }
                }
                --f.aff[k0][3];
                *ends_turn = true;
                return n;
            }
        }
    }
    if (m.q_eye && hasx(f, m.q_eye)) {
        const int tg = special_target(b, t, i, 3, false, d);
        int on[kMaxFighters];
        const int k = tg >= 0 ? cone(b, t, i, b.f[tg].x, b.f[tg].y, 3, 2, on, kMaxFighters) : 0;
        if (k && !friend_on(on, k)) {
            ev(i, Ev::EyeGazes);
            for (int j = 0; j < k; ++j) {
                Fighter& v = b.f[on[j]];
                if (!v.up()) continue;
                if (saving_throw(v, 0, 0, d)) ev(on[j], Ev::Unaffected);
                else if (m.paralyzed) {
                    give_aff(v, m.paralyzed, d.roll(4, 2), 0xFF, false);
                    ev(on[j], Ev::EyeStunned);
                }
            }
            *ends_turn = true;
            return n;
        }
    }
    // The Dark Queen's death breath (0xB4) and Baldric's paralysis or cold
    // (0xCA) - its breath handler 0x54A51
    for (int kind = 0; kind < 2; ++kind) {
        const uint8_t ty = kind ? m.para_breath : m.death_breath;
        if (!hasx(f, ty)) continue;
        uint8_t* left = breaths(ty);
        const int tg = left && *left ? special_target(b, t, i, 6, true, d) : -1;
        if (tg < 0) continue;
        const bool para = kind && d.roll(2, 1) == 2;      // (random(2) = 1)
        int on[kMaxFighters];
        const int k = kind == 0 ? cone(b, t, i, b.f[tg].x, b.f[tg].y, 8, 1, on, kMaxFighters)
                      : para    ? cone(b, t, i, b.f[tg].x, b.f[tg].y, 5, 3, on, kMaxFighters)
                                : cone(b, t, i, b.f[tg].x, b.f[tg].y, 7, 3, on, kMaxFighters);
        if (!k || friend_on(on, k)) continue;
        ev(i, kind == 0 ? Ev::BreathesDeath : para ? Ev::BreathesPara : Ev::BreathesCold);
        fly(i, b.f[tg].x, b.f[tg].y, 5, 1, 30);
        if (para) {
            for (int j = 0; j < k; ++j) {
                Fighter& v = b.f[on[j]];
                const bool saved = saving_throw(v, 3, 0, d);
                if (hasx(v, m.no_paralyze) || !m.paralyzed) continue;
                if (saved) ev(on[j], Ev::Unaffected);
                else {
                    give_aff(v, m.paralyzed, 10, 12, false);
                    ev(on[j], Ev::Paralyzed);
                }
            }
        } else {
            Harm h = breath;
            h.kind = kind == 0 ? 0x60 : 0x22;
            const int amount = f.hp_max();
            for (int j = 0; j < k; ++j) hurt(on[j], amount, h);
        }
        --*left;
        *ends_turn = true;
        return n;
    }
    // Secret's pyrohydra (GAME.OVR 0x12D5F): while the round is within its
    // attacks byte, at one next to it: "Breathes Fire", 8 (a save for half)
    // - its round count 0 in the first round (set at the fight's setup,
    // GAME.OVR 0x10095, + 1 after each round): nothing then; its target the
    // one it last aimed at (its fight data's target, 0x12D97)
    if (hasx(f, m.pyro_fire) && b.round >= 1 && f.rec[0x11C] >= b.round) {
        const int tg = f.target >= 0 && f.target < b.n && b.f[f.target].up() && b.f[f.target].team() != f.team() ? f.target : -1;
        if (tg >= 0 && squares_to(b, t, i, tg) < 2) {
            ev(i, Ev::HoundFire);
            fly(i, b.f[tg].x, b.f[tg].y, 10, 1, 30);
            Harm h = breath;
            h.kind = 1;
            hurt(tg, 8, h);
        }
    }
    // Secret's umber hulk (GAME.OVR 0x12FAF): its gaze at one next to it -
    // a save against spells or confused 1d10 + 2 rounds ("stares blankly")
    if (hasx(f, m.confuse_gaze) && b.fx->sp.confuse) {
        const int tg = special_target(b, t, i, reach_near ? reach_near : 12, false, d);
        if (tg >= 0 && squares_to(b, t, i, tg) < 2) {
            ev(i, Ev::Gazes);
            if (b.fx->dk.gaze_pic) fly(i, b.f[tg].x, b.f[tg].y, b.fx->dk.gaze_pic, 4, 45, true);   // (ovr 0x1C4C6)
            else fly(i, b.f[tg].x, b.f[tg].y, 0x2D, 4, 45);
            Fighter& v = b.f[tg];
            if (!saving_throw(v, 4, 0, d)) {
                give_aff(v, b.fx->sp.confuse, d.roll(10, 1) + 2, f.rec[kTeam], false);
                ev(tg, Ev::StaresBlankly);
            }
            if (!f.up()) return n;
        }
    }
    // The hell hound: half its turns, next to its pick: 7 fire (a save for half)
    // (Secret's, GAME.OVR 0x13457: every turn at one next to it (its
    // pseudo-spell 0x44's reach), 7 fire and breath; it fights on)
    if (hasx(f, m.hound_fire)) {
        const int tg = special_target(b, t, i, reach_near ? reach_near : 12, false, d);
        const int roll = m.secret_ways ? 1 : d.roll(100, 1);
        if (roll <= 50 && tg >= 0 && squares_to(b, t, i, tg) < 2) {
            *ends_turn = !m.secret_ways;
            ev(i, Ev::HoundFire);
            fly(i, b.f[tg].x, b.f[tg].y, 10, 1, 30);
            Harm h = breath;
            h.kind = m.secret_ways ? 0x21 : 1;
            hurt(tg, 7, h);
            if (!m.secret_ways) return n;
        }
    }
    // Thrown lightning (Tyranthraxus): the first 4 rounds, 16d6 to the one
    // aimed at, a second 16d6 to those on the bolt on from it (10 squares);
    // a save against spells for half
    if (hasx(f, m.lightning) && b.round < 4) {
        *ends_turn = true;
        ev(i, Ev::ThrowsLightning);
        const int inv = b.fx->invisible ? find_aff(f, b.fx->invisible) : -1;
        if (inv >= 0) drop_aff(f, inv);
        const int tg = special_target(b, t, i, 10, false, d);
        if (tg >= 0) {
            // As Lightning Bolt (its routine), but 10 squares long, no near rule, a second roll for the path
            Harm h;
            h.kind = 0x0C;
            h.level = 6;
            h.dice = 16;
            h.save = 4;
            h.on_save = 2;
            const int tx = b.f[tg].x, ty = b.f[tg].y;
            Event* e = ev(i, Ev::BoltFly);
            if (e) {
                e->x = static_cast<uint8_t>(tx);
                e->y = static_cast<uint8_t>(ty);
                e->pic = 6;
            }
            hurt(tg, d.roll(6, 16), h);
            int on[32];
            const int k = bolt_path(b, t, i, tx, ty, 10, false, on, 32, b.bolt, &b.n_bolt, 16);
            const int second = d.roll(6, 16);
            for (int j = 0; j < k; ++j) hurt(on[j], second, h);
        }
        return n;
    }
    return n;
}

} // namespace combat
