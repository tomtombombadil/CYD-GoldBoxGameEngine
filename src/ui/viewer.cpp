#include "viewer.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <strings.h>

#include "app/features.h"
#include "app/library.h"
#include "engine/dax.h"
#include "engine/font.h"
#include "engine/games.h"
#include "engine/hlib.h"
#include "engine/icon.h"
#include "engine/jpeg_thumb.h"
#include "engine/inflate.h"
#include "engine/journal.h"
#include "engine/resample.h"
#include "engine/rules.h"
#include "engine/pdf.h"
#include "engine/picture.h"
#include "engine/profile.h"
#include "engine/quickacts.h"
#include "engine/text.h"
#include "frame.h"
#include "platform/memlog.h"
#include "hal/panel_prefs.h"
#include "hal/bigstack.h"
#include "hal/crashinfo.h"
#include "hal/qemu.h"
#include "hal/sdcard.h"
#include "game/look.h"
#include "logui.h"
#include "sendlog.h"
#include "pdfview.h"
#include "game/companion.h"
#include "game/music_make.h"
#include "game/tidy.h"
#include "game/play.h"
#include "game/walk.h"
#include "ui.h"

namespace viewer {

namespace {

enum class Screen : uint8_t { Home, Files, Resources, Blocks, View, Look, Walk, Play, Journal, Pdf, GameMenu, Settings, Logs,
                               GameSettings, Dev };

Env       env_;
Settings* cfg = nullptr;
Screen    screen = Screen::Home;
bool      dirty = true;            // redraw the current screen

// ---- Settings, one screen everywhere (Tom, 2026-10-12: "the chooser's
// settings and the game settings ... should be the same (except the game
// specific settings)"): from Home, a game's page and the in-game Game
// menu's Settings tab the same keys - the board's (brightness, volume,
// game sound, colours, rotation, touch, logs, the board / memory line),
// the engine comforts (all games), and where a game is in hand its own
// (Game Fixes, for a game the engine fixes mistakes of). Below them As
// Original / All On; Dev Tools from a game's page, Back to Game in the
// game; pages with arrows bottom right. (The code: after Dev Tools.)
enum class SetFrom : uint8_t { Home, Game, InGame };
SetFrom set_from = SetFrom::Home;
enum SetItem : uint8_t { kBright, kVolume, kSound, kMusic, kInvert, kSwap, kRotate, kCalibrate, kScale, kLogs, kHand, kStrip, kInfo };
struct SetEntry {
    bool    comfort = false;    // a Comfort (below), else a SetItem
    uint8_t id = 0;
};
SetEntry set_help;              // the key whose help is up (set_help_on)
extern const char* help_name;   // (a key of the pages' own - an AD&D 1E Rule, a Game Fix: its words)
extern const char* help_body;
bool     set_help_on = false;
bool     pool_warn = false;      // the help up is Paladins and Rangers' warning (it was just turned on)
const char* set_name(const SetEntry& e);
const char* set_help_text(const SetEntry& e);
ui::Rect game_settings_area();
// The menu pages (Tom, 2026-11-17 - his tree, v0.209.0): the Game key in a
// game and Home's Settings open the same pages - each up to 8 keys (2 x 4),
// Back in the bottom-left corner (Back to Game on the game's top page), the
// page arrows in the bottom-right one when there are more. In a game the top
// page is Display, Audio, Game Play, Journal, Cheats, Quick Actions, System,
// Exit Game; at Home Display, Audio, Game Play, Cheats (its switch) and
// System. Game Play: Original Games, Enhancements, AD&D 1E Rules, Game
// Fixes (in a game Every Game and that game's page; at Home every game's).
enum class Page : uint8_t { Top, Display, Audio, Play, Enhance, Adnd, FixGames, Fixes, Journal, Cheats, Quick, System,
                            Device, Editor };
Page    page = Page::Top;
int     page_pg = 0;                // the page's screenful (a page of more than 8 keys)
uint8_t fix_game = 0;               // the Fixes page's game (games::Game; 0: Every Game)
int  menu_page = 0;                 // the Journal page's list page
bool from_menu = false;             // the journal / book screens go back to the menu
char menu_note[160] = {};
bool in_game_menu();
ui::Rect pg_back();
void page_back();
void draw_set_entry(const ui::Rect& cell, const SetEntry& e);
bool set_has_help(const SetEntry& e);
ui::Rect journal_area();


// Home
library::GameDir   game_dirs[library::kMaxGames];
int                n_games = 0;
library::ScanResult scan_result = library::ScanResult::NoCard;
int                home_page = 0;
int                game_sel = 0;

// The asset viewer's tables (Files / Blocks / View): on the heap only
// while those screens are open - the Play Test needs the memory
// (v0.21.1: linking WiFi took ~23 KB of static RAM)
struct Assets {
    char        files[library::kMaxFiles][library::kNameLen];
    dax::Index  index_;
    pic::Header pic_hdr[dax::kMaxEntries];   // picture, or an animation's first frame
    bool        is_pic[dax::kMaxEntries];    // something to draw (picture or animation)
    bool        is_anim[dax::kMaxEntries];   // an animation (PIC, SPRIT...); pic_hdr.frames = its frames
    bool        is_vga[dax::kMaxEntries];    // a 256-colour picture (Pools of Darkness)
    bool        is_font[dax::kMaxEntries];   // the game's 8x8 font (block 201 of an 8X8D file)
    font::Font  cur_font;
    pic::Anim   cur_anim;                    // the animation being viewed
    pic::Rgb    pal[256];                    // a 256-colour picture's palette
    // An HLIB game's library (The Dark Queen of Krynn): its entries as
    // blocks (index_.count of them; is_pic / pic_hdr.frames as above)
    struct HlBlock {
        uint32_t pos, len;
        uint16_t id;
        uint16_t w, h;          // a picture: its first part's size
        uint8_t  what;          // HlData, HlPicture (a library of parts), HlPart, HlColours
    } hl[dax::kMaxEntries];
    int         hl_colours = -1;             // the library's own colour entry (block number), -1 none
    uint8_t     hl_px[hlib::kMaxWidth], hl_seen[hlib::kMaxWidth], hl_ega[256];
};
Assets* A = nullptr;
enum : uint8_t { HlData, HlPicture, HlPart, HlColours };
bool hl_file = false;                    // the open file is an HLIB library
char hl_part_info[48] = "";              // the part on show: size, kind, hot spot

// Files of the chosen game (A->files)
int   n_files = 0;
int   file_page = 0;
int   file_sel = 0;

// The open DAX file
fs::File           cur_file;
library::FileSource* src = nullptr;
alignas(library::FileSource) uint8_t src_mem[sizeof(library::FileSource)];
dax::Status        index_status = dax::Status::Ok;
int                cur_anim_block = -1;
int                block_page = 0;
int                block_sel = 0;    // entry number in index_

// Walk test
const char* walk_error = nullptr;
// Play test
const char* play_error = nullptr;
int play_depth = 4;                 // the game screen's depth while the Play Test is open (play::canvas_depth)

// Screen test
int         look_page = 0;
const char* look_error = nullptr;   // why it couldn't open

// Block view
int  frame_no = 0;
int  hex_page = 0;
bool show_info = false;    // 320x240: info line over the picture (middle tap)

// ---- helpers ---------------------------------------------------------------

struct Pager {
    int count, per_page, page;
    int pages() const { return count == 0 ? 1 : (count + per_page - 1) / per_page; }
    int first() const { return page * per_page; }
};

void close_file();
void list_files();

// The asset viewer's tables: made for Files / Blocks / View, gone anywhere
// else (the game screens need the memory)
const char* const kScreenNames[] = {"Home", "the game page", "Resource Test", "Resource Test blocks", "Resource Test picture",
                                    "Screen Test", "Walk Test", "Play", "Journal", "Journal PDF", "the Game menu",
                                    "Settings", "Logs", "Game Settings", "Dev Tools"};
void strip_clear();     // (the 5.0" Companion Strip: below)
void go(Screen s)
{
    if (s != Screen::Play) strip_clear();      // (the strip shows the game's companion only)
    {
        char t[48];
        const int i = static_cast<int>(s);
        snprintf(t, sizeof t, "to %s", i >= 0 && i < (int)(sizeof kScreenNames / sizeof *kScreenNames) ? kScreenNames[i] : "?");
        memlog::note(t);
    }
#if defined(CYD_QEMU)
    Serial.printf("[qemu] screen %d at %lu ms: heap free %u, largest block %u\n", static_cast<int>(s), (unsigned long)millis(),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#endif
    // (the canvas is 4 bits a pixel except while the Resource Test shows a
    // 256-colour picture, and while a VGA game plays in 256 colours - its
    // depth until the Play Test closes; back to 4 anywhere else)
    if (s != Screen::View) frame::set_depth(play_depth);
    const bool assets = s == Screen::Resources || s == Screen::Blocks || s == Screen::View;
    if (assets && !A) {
        A = new (std::nothrow) Assets;
        if (A) list_files();
        else s = Screen::Home;            // (not enough memory: stays at the library)
    } else if (!assets && A) {
        close_file();
        delete A;
        A = nullptr;
    }
    // Drags: the Settings slider, the journal entry and book pictures;
    // the Logs screen sets its own
    if (s != Screen::Logs)
        ui::allow_drag(s == Screen::Settings || s == Screen::GameSettings || s == Screen::GameMenu ||
                       s == Screen::Journal || s == Screen::Pdf);
    // The one Settings screen: where it was opened from (its game keys, its
    // bottom keys)
    if (s == Screen::GameSettings) s = Screen::Settings;      // (no game page's own Settings since v0.209.0)
    if (s == Screen::Settings) set_from = SetFrom::Home;
    if (s == Screen::GameMenu) set_from = SetFrom::InGame;
    if (s != screen) set_help_on = false;
    screen = s;
    dirty = true;
}

void close_file()
{
    if (src) {
        src->~FileSource();
        src = nullptr;
    }
    if (cur_file) cur_file.close();
}

int wrap_text(int x, int y, int w, const char* s, ui::Font font, uint16_t col, bool draw, int max_lines = 0);

void rescan();
void clean_up();
// Rescan makes everything again (Tom, 2026-10-31: "a manual rescan should
// force rebuilding of things") - the journals, the programs' copies, the
// pictures - never "ready (made by an earlier scan)"
bool scan_forced = false;

// An animation block in either format (the 4-bit games', Gateway's)
bool any_anim(const dax::Entry& en, pic::Anim& a)
{
    {
        dax::RleReader r(*src, A->index_, en);
        if (pic::parse_anim(r, en.raw_size, a)) return true;
    }
    dax::RleReader r(*src, A->index_, en);
    return pic::parse_anim(r, en.raw_size, a, true);
}

// An HLIB library (The Dark Queen of Krynn's .TLB / .GLB): its entries as
// the blocks - pictures (a library of parts, or one part of a library of
// tiles), colours, data
bool open_hlib()
{
    A->index_.count = 0;
    A->hl_colours = -1;
    hlib::Library lib;
    const hlib::Status st = hlib::open(*src, 0, src->size(), lib);
    if (st != hlib::Status::Ok) {
        index_status = st == hlib::Status::ReadError ? dax::Status::ReadError : dax::Status::BadIndex;
        return false;
    }
    index_status = dax::Status::Ok;
    const bool tiles = strcmp(lib.kind, "TILE") == 0, pictures = strcmp(lib.kind, "HLIB") == 0;
    int n = 0;
    for (int i = lib.first_item(); i < lib.count && n < dax::kMaxEntries; ++i) {
        Assets::HlBlock& b = A->hl[n];
        b = Assets::HlBlock{};
        if (!hlib::entry(*src, lib, i, b.pos, b.len)) continue;
        const int id = hlib::id_of(*src, lib, i);
        b.id = static_cast<uint16_t>(id < 0 ? i : id);
        b.what = HlData;
        A->is_pic[n] = A->is_anim[n] = A->is_vga[n] = A->is_font[n] = false;
        A->pic_hdr[n] = pic::Header{};
        hlib::Colours c;
        hlib::Part p;
        if (pictures && hlib::is_library(*src, b.pos, b.len)) {
            // A picture: its parts are its frames (entry 0: its colours)
            hlib::Library sub;
            if (hlib::open(*src, b.pos, b.len, sub) == hlib::Status::Ok && strcmp(sub.kind, "TILE") == 0) {
                b.what = HlPicture;
                int frames = 0;
                for (int k = 0; k < sub.count; ++k) {
                    uint32_t pp, pl;
                    if (!hlib::entry(*src, sub, k, pp, pl) || hlib::read_colours(*src, pp, pl, c) ||
                        !hlib::read_part(*src, pp, pl, p))
                        continue;
                    if (!frames) { b.w = static_cast<uint16_t>(p.width()); b.h = p.height; }
                    ++frames;
                }
                A->is_pic[n] = frames > 0;
                A->pic_hdr[n].frames = static_cast<uint8_t>(frames > 255 ? 255 : frames);
            }
        } else if (tiles && hlib::read_colours(*src, b.pos, b.len, c)) {
            b.what = HlColours;
            if (A->hl_colours < 0) A->hl_colours = n;
        } else if (tiles && hlib::read_part(*src, b.pos, b.len, p)) {
            b.what = HlPart;
            b.w = static_cast<uint16_t>(p.width());
            b.h = p.height;
            A->is_pic[n] = true;
            A->pic_hdr[n].frames = 1;
        }
        ++n;
    }
    A->index_.count = n;
    cur_anim_block = -1;
    Serial.printf("[viewer] HLIB %s: %d entries (%s)\n", A->files[file_sel], n, lib.kind);
    return true;
}

bool open_file(int i)
{
    close_file();
    char path[160];
    library::path_of(game_dirs[game_sel].data_dir, A->files[i], path, sizeof path);
    cur_file = sd_fs().open(path, "r");
    if (!cur_file) {
        index_status = dax::Status::ReadError;
        A->index_.count = 0;
        return false;
    }
    src = new (src_mem) library::FileSource(cur_file);
    hl_file = game_dirs[game_sel].format == library::Format::Hlib;
    if (hl_file) return open_hlib();
    index_status = dax::read_index(*src, A->index_);
    for (int e = 0; e < A->index_.count; ++e) {
        A->is_pic[e] = A->is_anim[e] = A->is_vga[e] = A->is_font[e] = false;
        const dax::Entry& en = A->index_.entries[e];
        if (en.id == font::kBlockId && en.raw_size == font::kBlockBytes) {
            // Shown as a sheet of its glyphs plus a line of text
            A->is_pic[e] = A->is_font[e] = true;
            A->pic_hdr[e] = pic::Header{};
            A->pic_hdr[e].height = pic::kScreenH;
            A->pic_hdr[e].width_cols = pic::kScreenW / 8;
            A->pic_hdr[e].frames = 1;
            continue;
        }
        {
            dax::RleReader r(*src, A->index_, en);
            uint8_t hdr[pic::kHeaderSize];
            const size_t got = r.read(hdr, sizeof hdr);
            if (got == sizeof hdr) A->is_pic[e] = pic::parse_header(hdr, en.raw_size, A->pic_hdr[e]);
            pic::VgaHeader vh;
            if (!A->is_pic[e] && got >= pic::kVgaHeaderSize && pic::parse_vga_header(hdr, en.raw_size, vh)) {
                A->is_pic[e] = A->is_vga[e] = true;
                A->pic_hdr[e] = pic::Header{};
                A->pic_hdr[e].height = vh.height;
                A->pic_hdr[e].width_cols = vh.width_cols;
                A->pic_hdr[e].frames = static_cast<uint8_t>(vh.frames > 255 ? 255 : vh.frames);
            }
        }
        if (!A->is_pic[e]) {
            if (any_anim(en, A->cur_anim)) {
                A->is_pic[e] = A->is_anim[e] = true;
                A->pic_hdr[e] = A->cur_anim.frame[0];
                A->pic_hdr[e].frames = static_cast<uint8_t>(A->cur_anim.frames);
            }
        }
    }
    cur_anim_block = -1;
    Serial.printf("[viewer] %s: %s, %d blocks\n", path, dax::status_text(index_status), A->index_.count);
    return index_status == dax::Status::Ok;
}

// Bottom row of n keys; returns which key a tap hit, or -1.
int bottom_hit(const ui::Tap& t, int n)
{
    for (int i = 0; i < n; ++i)
        if (ui::bottom_key(i, n).contains(t.x, t.y)) return i;
    return -1;
}

void draw_pager_keys(const Pager& p, const char* middle = nullptr)
{
    const int n = middle ? 3 : 2;
    ui::key(ui::bottom_key(0, n), "< Prev", p.page > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    if (middle) ui::key(ui::bottom_key(1, n), middle);
    ui::key(ui::bottom_key(n - 1, n), "Next >", p.page + 1 < p.pages() ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
}

// Pager keys: returns true if the page changed (or middle key -> *middle_hit)
bool pager_tap(const ui::Tap& t, Pager& p, int* page, bool has_middle = false, bool* middle_hit = nullptr)
{
    const int n = has_middle ? 3 : 2;
    const int k = bottom_hit(t, n);
    if (k == 0 && p.page > 0) { --*page; return true; }
    if (k == n - 1 && p.page + 1 < p.pages()) { ++*page; return true; }
    if (has_middle && k == 1 && middle_hit) *middle_hit = true;
    return false;
}

// ---- Home ------------------------------------------------------------------

// One game a page (Tom: names are long, icons should be big): its GOG icon
// as large as fits (GOG's 256 px PNG scaled to 128 px on 320x240, 192 px on
// 480x320), the full title and its folder beside it - or the Launcher's box
// art filling the page, the name over it (Tom, 2026-10-12, v0.103.0).
// Rescan and Settings small in the header; the page's left third goes to
// the game before, the right third to the next (round from the last to the
// first), the middle opens the game; faint triangles at the sides say so.

// Home's header: taller on 320x240 (36), so the box art (2016 x 1284: 320 x
// 204) fills the rest exactly; 480x320 keeps 40 and the art's bottom is cut
int home_header_h() { return ui::large() ? 40 : 36; }
ui::Rect home_key(int i)                        // 0 Rescan, 1 Settings: right-justified in the header
{
    static const char* kLabel[2] = {"Rescan", "Settings"};
    const int gp = ui::gap(), pad = ui::large() ? 20 : 12;
    const int h = home_header_h() - gp * 2;
    const int w1 = ui::text_width(kLabel[1], ui::Font::Small) + pad;
    const int w0 = ui::text_width(kLabel[0], ui::Font::Small) + pad;
    const int x1 = ui::width() - gp - w1;
    return i == 1 ? ui::Rect{x1, gp, w1, h} : ui::Rect{x1 - gp - w0, gp, w0, h};
}
// Everything under the header
ui::Rect home_card()
{
    const int top = home_header_h();
    return {0, top, ui::width(), ui::height() - top};
}

// The faint triangles at the page's sides (Tom: a clue, not a key - the
// eye goes to the picture): a hollow triangle a side, a 1 px cream line
// over a fainter dark one, blended into the picture's rows as they're drawn
struct Hints {
    static constexpr int kW = 22, kH = 34;
    int     x[2] = {}, y = 0;                   // the boxes' top left (card coordinates)
    uint8_t cream[2][kH][kW], dark[2][kH][kW];  // alpha 0-255
    int     h = 0;
} *hints = nullptr;

int hint_size() { return ui::large() ? 26 : 20; }
int hint_margin() { return (ui::large() ? 10 : 7) + hint_size() * 3 / 10; }      // the centre's distance from the edge
// The page less the triangles' strips (the icon and the name stay inside)
int home_pad() { return hint_margin() + hint_size() * 3 / 10 + ui::gap(); }
ui::Rect home_inner()
{
    const ui::Rect c = home_card();
    return {c.x + home_pad(), c.y, c.w - home_pad() * 2, c.h};
}

float seg_dist(float px, float py, float ax, float ay, float bx, float by)
{
    const float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
    float t = (vx * wx + vy * wy) / (vx * vx + vy * vy);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const float dx = wx - t * vx, dy = wy - t * vy;
    return sqrtf(dx * dx + dy * dy);
}

void hints_setup(const ui::Rect& card)
{
    if (!hints) hints = new (std::nothrow) Hints;
    if (!hints) return;
    const int s = hint_size(), m = hint_margin();
    const float w = s * 0.55f;
    hints->h = Hints::kH;
    hints->y = card.h / 2 - Hints::kH / 2;
    for (int k = 0; k < 2; ++k) {
        const float cx = k == 0 ? m : card.w - m, cy = card.h / 2.0f, dir = k == 0 ? -1.0f : 1.0f;
        const float ax = cx + dir * w / 2, ay = cy;                 // the point
        const float bx = cx - dir * w / 2, by = cy - s / 2.0f, ccx = bx, ccy = cy + s / 2.0f;
        hints->x[k] = static_cast<int>(cx) - Hints::kW / 2;
        for (int yy = 0; yy < Hints::kH; ++yy)
            for (int xx = 0; xx < Hints::kW; ++xx) {
                const float px = hints->x[k] + xx + 0.5f, py = hints->y + yy + 0.5f;
                float d = seg_dist(px, py, ax, ay, bx, by);
                const float d2 = seg_dist(px, py, bx, by, ccx, ccy), d3 = seg_dist(px, py, ccx, ccy, ax, ay);
                if (d2 < d) d = d2;
                if (d3 < d) d = d3;
                const float c = 1.0f - d, k2 = 2.0f - d;
                hints->cream[k][yy][xx] = static_cast<uint8_t>(c > 0 ? (c > 1 ? 1 : c) * 160 : 0);
                hints->dark[k][yy][xx] = static_cast<uint8_t>(k2 > 0 ? (k2 > 1 ? 1 : k2) * 90 : 0);
            }
    }
}

inline uint16_t blend565(uint16_t p, int r, int g, int b, int a)
{
    const int pr = (p >> 11) & 31, pg = (p >> 5) & 63, pb = p & 31;
    const int nr = (pr * (255 - a) + (r >> 3) * a) / 255, ng = (pg * (255 - a) + (g >> 2) * a) / 255,
              nb = (pb * (255 - a) + (b >> 3) * a) / 255;
    return static_cast<uint16_t>(nr << 11 | ng << 5 | nb);
}

// The triangles into row y (card coordinates) of the picture
void hints_blend(uint16_t* row, int y, int w)
{
    if (!hints || y < hints->y || y >= hints->y + hints->h) return;
    const int yy = y - hints->y;
    for (int k = 0; k < 2; ++k)
        for (int xx = 0; xx < Hints::kW; ++xx) {
            const int x = hints->x[k] + xx;
            if (x < 0 || x >= w) continue;
            if (hints->dark[k][yy][xx]) row[x] = blend565(row[x], 0, 0, 0, hints->dark[k][yy][xx]);
            if (hints->cream[k][yy][xx]) row[x] = blend565(row[x], 240, 230, 200, hints->cream[k][yy][xx]);
        }
}

// As big as fits (Tom: bigger is better): the card's height, at most half
// its width, at most the 256 px original
int icon_size(const ui::Rect& card)
{
    int sz = card.h - ui::gap() * 2;
    if (sz > card.w / 2) sz = card.w / 2;
    if (sz > icon::kMaxOut) sz = icon::kMaxOut;
    return sz < 16 ? 0 : sz;
}

// A picture file made by the scan: its header says this kind and size and
// it's all there (bpp bytes a pixel)
bool pic_file_ok(fs::File& f, const char* magic, int w, int h, int bpp)
{
    uint8_t hdr[8];
    return f.read(hdr, 8) == 8 && memcmp(hdr, magic, 4) == 0 && (hdr[4] | hdr[5] << 8) == w &&
           (hdr[6] | hdr[7] << 8) == h && f.size() == 8u + static_cast<size_t>(w) * h * bpp;
}

// The library's notes about its picture files in the memory log, each once
// a session (S3, v0.103.0: Tom saw the box art made again at every page)
void cache_note(const char* what, const char* path)
{
    static uint32_t noted[8];
    uint32_t h = 2166136261u;
    for (const char* p = what; *p; ++p) h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
    for (const char* p = path; *p; ++p) h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
    for (uint32_t n : noted)
        if (n == h) return;
    static int next = 0;
    noted[next] = h;
    next = (next + 1) % 8;
    char line[200];
    snprintf(line, sizeof line, "library: %s %s", what, path);
    memlog::note(line);
    Serial.printf("[library] %s %s\n", what, path);
}

// The icon, a row at a time, blended onto the card's colour; and / or
// written to the icon file in /GOLDBOX/_CYD/<folder>/ (made once, at the
// screen's size - Tom: decoding GOG's .dll every time was slow)
struct IconDraw {
    int x, y;
    uint8_t br, bg, bb, dim;
    bool draw;
    fs::File out;
    lgfx::rgb888_t line[icon::kMaxOut];
};

void icon_row(int y, const uint8_t* rgba, int w, void* ctx)
{
    IconDraw& d = *static_cast<IconDraw*>(ctx);
    if (d.out) sd_write(d.out, rgba, static_cast<size_t>(w) * 4);
    if (!d.draw) return;
    for (int x = 0; x < w; ++x) {
        const uint8_t* p = rgba + x * 4;
        const int a = d.dim ? p[3] / 2 : p[3];
        d.line[x] = lgfx::rgb888_t((p[0] * a + d.br * (255 - a)) / 255, (p[1] * a + d.bg * (255 - a)) / 255,
                                   (p[2] * a + d.bb * (255 - a)) / 255);
    }
    ui::gfx().pushImage(d.x, d.y + y, w, 1, d.line);
}

void icon_file(const library::GameDir& g, int px, char* out, size_t cap)
{
    char name[24];
    snprintf(name, sizeof name, "ICON%d.BIN", px);
    library::cache_path(g, name, out, cap);
}

void icon_colours(IconDraw& d, ui::KeyStyle st)
{
    const uint16_t c = style::kBackground;
    d.br = ((c >> 11) & 31) * 255 / 31;
    d.bg = ((c >> 5) & 63) * 255 / 63;
    d.bb = (c & 31) * 255 / 31;
    d.dim = st == ui::KeyStyle::Dim;
}

// Decodes the game's icon from the player's own GOG file at px square:
// drawn at (x, y) when draw, saved as the icon file when save. False if
// there's none or it can't be read.
bool render_icon(const library::GameDir& g, int x, int y, int px, ui::KeyStyle st, bool draw, bool save,
                 const char** why = nullptr)
{
    const char* dummy;
    if (!why) why = &dummy;
    *why = "";
    if (!g.icon[0]) return false;
    char path[160];
    snprintf(path, sizeof path, "%s/%s", games::kRootDir, g.icon);
    fs::File f = sd_fs().open(path, "r");
    if (!f) {
        *why = "its file couldn't be opened";
        return false;
    }
    library::FileSource src(f);
    icon::Found fo;
    bool ok = icon::find(src, fo);
    if (!ok) *why = "no picture found in its file";
    if (ok) {
        const uint32_t t0 = millis();
        uint8_t* window = fo.png ? static_cast<uint8_t*>(malloc(inflate::kWindow)) : nullptr;
        IconDraw* d = new (std::nothrow) IconDraw;
        ok = d && (!fo.png || window);
        if (!ok) *why = "not enough memory just now";
        char cache[160];
        icon_file(g, px, cache, sizeof cache);
        if (ok) {
            d->x = x;
            d->y = y;
            d->draw = draw;
            icon_colours(*d, st);
            if (save && library::make_cache_dirs(g)) {
                d->out = sd_fs().open(cache, "w");
                const uint8_t hdr[8] = {'I', 'C', 'N', '1', static_cast<uint8_t>(px), static_cast<uint8_t>(px >> 8),
                                        static_cast<uint8_t>(px), static_cast<uint8_t>(px >> 8)};
                if (d->out) d->out.write(hdr, sizeof hdr);
                else cache_note("couldn't open for writing:", cache);
            }
            if (draw) ui::card_draw_begin();
            ok = icon::render(src, fo, px, px, window, icon_row, d);
            if (draw) ui::card_draw_end();
            if (!ok) *why = "it couldn't be decoded (or memory ran short)";
            if (d->out) {
                d->out.close();
                if (!ok) sd_fs().remove(cache);
            }
        }
        delete d;
        free(window);
        Serial.printf("[library] icon %s: %dx%d%s -> %d px, %s, %lu ms\n", path, fo.w, fo.h, fo.png ? " png" : "", px,
                      ok ? "ok" : "failed", (unsigned long)(millis() - t0));
    }
    f.close();
    return ok;
}

// Draws the game's icon at (x, y), px square, from the icon file the scan
// made (Tom, v0.103.1: never decoded while the page shows - the scan, or
// the start after a card / size without them, makes the files); false
// when there's none
bool draw_icon(const library::GameDir& g, int x, int y, int px, ui::KeyStyle st)
{
    if (!g.icon[0]) return false;
    char cache[160];
    icon_file(g, px, cache, sizeof cache);
    fs::File f = sd_fs().open(cache, "r");
    if (!f) return false;
    bool ok = pic_file_ok(f, "ICN1", px, px, 4);
    if (!ok) cache_note("not a picture file of this size:", cache);
    IconDraw* d = ok ? new (std::nothrow) IconDraw : nullptr;
    uint8_t* row = ok ? static_cast<uint8_t*>(heap_caps_malloc(static_cast<size_t>(px) * 4,
                                                                  MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT))
                      : nullptr;
    if (d && row) {
        d->x = x;
        d->y = y;
        d->draw = true;
        icon_colours(*d, st);
        ui::card_draw_begin();
        for (int r = 0; r < px && ok; ++r) {
            ok = f.read(row, static_cast<size_t>(px) * 4) == static_cast<size_t>(px) * 4;
            if (ok) icon_row(r, row, px, d);
        }
        ui::card_draw_end();
    } else {
        ok = false;
    }
    free(row);
    delete d;
    f.close();
    return ok;
}

// ---- The Launcher's box art (Tom, 2026-10-12): the Steam / SNEG
// collection's Launcher folder on the card holds each game's box art
// (2016 px JPEGs); the scan makes a picture of each at the library page's
// size (BOX<w>x<h>.BIN in the game's _CYD folder: RGB565 rows, as the
// icons are made once) and the page shows it in place of the icon, the
// game's name over it. A card in a board of another size gets its own on
// first show.
void box_file(const library::GameDir& g, int w, int h, char* out, size_t cap)
{
    char name[24];
    snprintf(name, sizeof name, "ART%dx%d.BIN", w, h);   // (v0.103.0: top-justified; the BOX files were centred)
    library::cache_path(g, name, out, cap);
}

struct BoxMake {
    int       x = 0, y = 0;
    bool      draw = false;
    fs::File  out;
    bool      write_ok = true;
    uint16_t  line[480];
};

bool box_row(int y, const uint8_t* rgb, int w, void* ctx)
{
    BoxMake& b = *static_cast<BoxMake*>(ctx);
    if (w > 480) w = 480;
    for (int x = 0; x < w; ++x) {
        const uint8_t* p = rgb + x * 3;
        b.line[x] = static_cast<uint16_t>((p[0] >> 3) << 11 | (p[1] >> 2) << 5 | (p[2] >> 3));
    }
    if (b.out && sd_write(b.out, reinterpret_cast<const uint8_t*>(b.line), static_cast<size_t>(w) * 2) !=
                     static_cast<size_t>(w) * 2)
        b.write_ok = false;
    if (b.draw) {
        hints_blend(b.line, y, w);
        ui::gfx().pushImage(b.x, b.y + y, w, 1, reinterpret_cast<const lgfx::rgb565_t*>(b.line));
    }
    return true;
}

// Makes the box art picture w x h from the player's Launcher file: saved
// as the box file when save, drawn at (x, y) when draw
bool make_box(const library::GameDir& g, int x, int y, int w, int h, bool draw, bool save, const char** why = nullptr)
{
    const char* dummy;
    if (!why) why = &dummy;
    *why = "";
    if (!g.box[0] || w <= 0 || h <= 0 || w > 480) return false;
    char path[160];
    snprintf(path, sizeof path, "%s/%s", games::kRootDir, g.box);
    fs::File f = sd_fs().open(path, "r");
    if (!f) {
        *why = "its file couldn't be opened";
        return false;
    }
    const uint32_t t0 = millis();
    library::FileSource src(f);
    jthumb::Info in;
    bool ok = jthumb::probe(src, in);
    if (!ok) *why = "not a JPEG this board reads";
    BoxMake* b = ok ? new (std::nothrow) BoxMake : nullptr;
    jthumb::Fit* fit = ok ? new (std::nothrow) jthumb::Fit : nullptr;
    char cache[160];
    box_file(g, w, h, cache, sizeof cache);
    if (ok) {
        ok = b && fit && fit->begin(in.out_w, in.out_h, w, h, box_row, b, true);     // (Tom: top-justified)
        if (!ok) *why = "not enough memory just now";
    }
    if (ok) {
        b->x = x;
        b->y = y;
        b->draw = draw;
        if (save) {
            if (!library::make_cache_dirs(g)) cache_note("couldn't make the folder for", cache);
            else {
                b->out = sd_fs().open(cache, "w");
                const uint8_t hdr[8] = {'B', 'O', 'X', '1', static_cast<uint8_t>(w), static_cast<uint8_t>(w >> 8),
                                        static_cast<uint8_t>(h), static_cast<uint8_t>(h >> 8)};
                if (!b->out) cache_note("couldn't open for writing:", cache);
                else if (b->out.write(hdr, sizeof hdr) != sizeof hdr) b->write_ok = false;
            }
        }
        if (draw) ui::card_draw_begin();
        ok = jthumb::decode(
                 src, [](int, const uint8_t* rgb, int, void* ctx) { return static_cast<jthumb::Fit*>(ctx)->add(rgb); },
                 fit, &in) &&
             fit->finish();
        if (draw) ui::card_draw_end();
        if (!ok) *why = "it couldn't be decoded (or memory ran short)";
        if (b->out) {
            b->out.close();
            if (ok && !b->write_ok) cache_note("a write fell short (card full?):", cache);
            if (!ok || !b->write_ok) sd_fs().remove(cache);
        }
    }
    delete fit;
    delete b;
    f.close();
    Serial.printf("[library] box art %s: %dx%d -> %dx%d, %s, %lu ms\n", path, in.width, in.height, w, h,
                  ok ? "ok" : "failed", (unsigned long)(millis() - t0));
    return ok;
}

// Draws the box art filling the card from the picture file the scan made
// (Tom, v0.103.1: never made while the page shows); false when there's none
bool draw_box(const library::GameDir& g, const ui::Rect& r)
{
    if (!g.box[0]) return false;
    char cache[160];
    box_file(g, r.w, r.h, cache, sizeof cache);
    fs::File f = sd_fs().open(cache, "r");
    if (!f) return false;
    const size_t row_bytes = static_cast<size_t>(r.w) * 2;
    bool ok = pic_file_ok(f, "BOX1", r.w, r.h, 2);
    if (!ok) cache_note("not a picture file of this size:", cache);
    // Several rows a read (the card's reads are the slow part), in internal
    // RAM: on the S3 a big block would be in the PSRAM, where the card's
    // DMA isn't trusted
    int rows = 8;
    uint16_t* buf = nullptr;
    while (ok && rows > 1 &&
           !(buf = static_cast<uint16_t*>(heap_caps_malloc(row_bytes * rows, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT))))
        rows /= 2;
    if (ok && !buf) buf = static_cast<uint16_t*>(heap_caps_malloc(row_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (buf) {
        ui::card_draw_begin();
        for (int y = 0; y < r.h && ok; y += rows) {
            const int n = r.h - y < rows ? r.h - y : rows;
            ok = f.read(reinterpret_cast<uint8_t*>(buf), row_bytes * n) == row_bytes * n;
            if (ok) {
                for (int k = 0; k < n; ++k) hints_blend(buf + k * r.w, y + k, r.w);
                ui::gfx().pushImage(r.x, r.y + y, r.w, n, reinterpret_cast<const lgfx::rgb565_t*>(buf));
            }
        }
        ui::card_draw_end();
        if (!ok) cache_note("couldn't be read:", cache);
    } else {
        ok = false;
    }
    free(buf);
    f.close();
    return ok;
}

// The game's name over its box art (Tom: centred), each line outlined in
// black so it reads on any picture
void box_title(const ui::Rect& r, const char* title, uint16_t col)
{
    const ui::Font f = ui::Font::Large;
    const int maxw = r.w - ui::gap() * 6, lh = ui::line_h(f);
    char lines[4][48];
    int n = 0;
    const char* p = title;
    while (*p && n < 4) {
        while (*p == ' ') ++p;
        char cur[48] = "";
        const char* q = p;
        const char* end = p;
        while (*q) {
            const char* w = q;
            while (*w && *w != ' ') ++w;
            char trial[48];
            snprintf(trial, sizeof trial, "%.*s", static_cast<int>(w - p), p);
            if (cur[0] && ui::text_width(trial, f) > maxw) break;
            snprintf(cur, sizeof cur, "%s", trial);
            end = w;
            q = w;
            while (*q == ' ') ++q;
        }
        if (end == p) break;
        snprintf(lines[n++], sizeof lines[0], "%s", cur);
        p = end;
    }
    const int o = ui::large() ? 2 : 1;
    int y = r.y + (r.h - n * lh) / 2;
    for (int i = 0; i < n; ++i, y += lh) {
        const int x = r.x + (r.w - ui::text_width(lines[i], f)) / 2;
        for (int dy = -o; dy <= o; ++dy)
            for (int dx = -o; dx <= o; ++dx)
                if (dx || dy) ui::text(x + dx, y + dy, lines[i], 0x0000, f);
        ui::text(x, y, lines[i], col, f);
    }
}

// Prints text word-wrapped into width w from (x, y); returns the y after it.
// max_lines 0 = no limit; with draw false it only measures.
int wrap_text(int x, int y, int w, const char* s, ui::Font font, uint16_t col, bool draw, int max_lines)
{
    const int lh = ui::line_h(font);
    char line[96];
    int lines = 0;
    while (*s && (max_lines == 0 || lines < max_lines)) {
        int n = 0, cut = 0;
        while (s[n] && n < (int)sizeof line - 1) {
            line[n] = s[n];
            line[n + 1] = 0;
            if (ui::text_width(line, font) > w) break;
            if (s[n] == ' ') cut = n;
            ++n;
        }
        if (s[n] && cut > 0) n = cut;
        if (n == 0) n = 1;
        line[n] = 0;
        if (draw) ui::text(x, y, line, col, font);
        y += lh;
        ++lines;
        s += n;
        while (*s == ' ') ++s;
    }
    return y;
}

// ---- Card scan ---------------------------------------------------------------
// Only at the first boot with a card (no saved library) and on Rescan Card
// (Tom, 2026-10-09). A scrolling list says what it finds and makes; the
// same lines go to /GOLDBOX/_CYD/SCAN.TXT.

struct ScanScreen {
    static constexpr int kLines = 32;
    char     line[kLines][100];
    int      n = 0;
    fs::File log;
    bool     log_paused = false;     // closed for a while (scan_log_pause): the card's 3 file slots
    char     pending[200] = {};      // the last line, written to the log once it's final
    int      last_parts = 0;         // screen lines the last one took (wrapped)
};
ScanScreen* scr = nullptr;

int scan_lh() { return ui::line_h(ui::Font::Small) + 3; }
int scan_top() { return ui::header_h() + ui::gap() * 2; }
int scan_rows() { return (ui::height() - scan_top() - ui::gap()) / scan_lh(); }

void scan_draw_row(int i)       // line i (of those kept) in its place on screen
{
    const int first = scr->n > scan_rows() ? scr->n - scan_rows() : 0;
    const int y = scan_top() + (i - first) * scan_lh();
    ui::gfx().fillRect(0, y, ui::width(), scan_lh(), style::kBackground);
    const bool last = i == scr->n - 1;
    ui::text(ui::gap() * 3, y, scr->line[i], last ? style::kText : style::kTextMuted, ui::Font::Small);
}

void scan_draw_all()
{
    ui::gfx().fillRect(0, scan_top(), ui::width(), ui::height() - scan_top(), style::kBackground);
    const int first = scr->n > scan_rows() ? scr->n - scan_rows() : 0;
    for (int i = first; i < scr->n; ++i) scan_draw_row(i);
}

void scan_flush_log()
{
    if (scr->log && scr->pending[0]) scr->log.printf("%s\n", scr->pending);
    scr->pending[0] = 0;
}

// The card mounts with 3 file slots (CLAUDE.md): a journal being made holds
// three of its own (the PDF or Game.dat, JOURNAL.DAT, a JE_NNN.jpg), so
// SCAN.TXT is closed meanwhile and opened again to add the rest - with it
// open the pictures couldn't be opened and the journals were made without
// them. (Lines said meanwhile only replace the last one on screen.)
void scan_log_pause()
{
    if (!scr) return;
    scan_flush_log();
    if (scr->log) {
        scr->log.close();
        scr->log_paused = true;
    }
}

void scan_log_resume()
{
    if (!scr || !scr->log_paused) return;
    scr->log_paused = false;
    char path[160];
    library::cache_path("SCAN.TXT", path, sizeof path);
    scr->log = sd_fs().open(path, "a");
}

// One line of the list (wrapped if it's too wide); replace = it takes the
// place of the last one ("Looking in CURSE..." -> "Found Curse of ...")
void scan_say(const char* text, bool replace, void*)
{
#if defined(CYD_QEMU)
    Serial.printf("[scan] %s\n", text);       // (the emulator's log: the scan's lines as they come)
#endif
    if (!scr) return;
    if (replace && scr->n > 0) {
        scr->n -= scr->last_parts < scr->n ? scr->last_parts : scr->n;
    } else {
        scan_flush_log();
    }
    strlcpy(scr->pending, text, sizeof scr->pending);
    const int w = ui::width() - ui::gap() * 6;
    const char* s = text;
    bool cont = false;
    scr->last_parts = 0;
    while (*s) {
        char part[100];
        int n = 0, cut = 0;
        if (cont) part[n++] = ' ', part[n++] = ' ';
        const int start = n;
        while (s[n - start] && n < (int)sizeof part - 1) {
            part[n] = s[n - start];
            part[n + 1] = 0;
            if (ui::text_width(part, ui::Font::Small) > w) break;
            if (part[n] == ' ') cut = n;
            ++n;
        }
        if (s[n - start] && cut > start) n = cut;
        part[n] = 0;
        s += n - start;
        while (*s == ' ') ++s;
        if (scr->n == ScanScreen::kLines) {
            memmove(scr->line[0], scr->line[1], sizeof scr->line[0] * (ScanScreen::kLines - 1));
            --scr->n;
        }
        strlcpy(scr->line[scr->n++], part, sizeof scr->line[0]);
        ++scr->last_parts;
        cont = true;
    }
    // Redraw: the whole list when it scrolled, else the newest lines
    if (scr->n > scan_rows() || replace) scan_draw_all();
    else for (int i = 0; i < scr->n; ++i) scan_draw_row(i);
}

// JOURNAL.DAT is written piece by piece, wherever the pieces go
struct SdOutput : journal::Output {
    fs::File f;
    bool write_at(uint32_t pos, const uint8_t* d, size_t n) override
    {
        yield();            // a long job: let the system's own tasks run
        return f.seek(pos) && sd_write(f, d, n) == n;      // (PSRAM buffers bounced: the S3's SD/MMC DMA)
    }
};

struct JournalProgress {
    const char* title;
};

void journal_progress(int done, int total, void* ctx)
{
    char line[100];
    snprintf(line, sizeof line, "Processing the %s journal: page %d of %d", static_cast<JournalProgress*>(ctx)->title,
             done, total);
    scan_say(line, true, nullptr);
    delay(1);
}

// The journal's entries, made once from the player's own PDF (Tom: on the
// board, during the scan; a PDF it doesn't know is reported, not guessed)
void prepare_journal_now(const library::GameDir& g);

// A guard round it: if the board restarted while reading this journal last
// time, this scan leaves it alone (and says so); the next Rescan Card tries
// again
void prepare_journal(const library::GameDir& g)
{
    char try_path[160];
    library::cache_path(g, "JOURNAL.TRY", try_path, sizeof try_path);
    if (sd_fs().exists(try_path)) {
        sd_fs().remove(try_path);
        char line[200];
        snprintf(line, sizeof line,
                 "The board restarted while reading the %s journal last time: skipped this time (Rescan tries "
                 "again)", games::title(g.game));
        scan_say(line, false, nullptr);
        return;
    }
    library::make_cache_dirs(g);
    fs::File tf = sd_fs().open(try_path, "w");
    if (tf) {
        tf.print("reading the journal\n");
        tf.close();
    }
    if (scr && scr->log) scr->log.flush();
    prepare_journal_now(g);
    sd_fs().remove(try_path);
}

// The Steam / SNEG releases: the Gold Box Companion's journal - each
// entry's text, and its JE_NNN.jpg pictures (Tom, 2026-10-10: text reads
// better on these screens than the page scans, and needs less memory)
struct GbcJpegs : journal::GbcPictures {
    const library::GameDir* g = nullptr;
    const char* dir = nullptr;          // (or this folder: the Companion in /GOLDBOX/GBC)
    fs::File f;
    library::FileSource* src = nullptr;
    ~GbcJpegs() { close(); }
    void close() override
    {
        delete src;
        src = nullptr;
        if (f) f.close();
    }
    dax::ByteSource* open(int number) override
    {
        close();
        char name[24], path[200];
        snprintf(name, sizeof name, "JE_%03d.jpg", number);
        if (dir) snprintf(path, sizeof path, "%s/%s", dir, name);
        else if (!library::gbc_path(*g, name, path, sizeof path)) return nullptr;
        f = sd_fs().open(path, "r");
        if (!f) return nullptr;
        src = new (std::nothrow) library::FileSource(f);
        return src;
    }
};

void gbc_progress(int done, int total, void* ctx)
{
    char line[100];
    snprintf(line, sizeof line, "Processing the %s journal: entry %d of %d", static_cast<JournalProgress*>(ctx)->title,
             done, total);
    scan_say(line, true, nullptr);
    delay(1);
}

// The typeset journals (the Steam / SNEG PDFs - Tom, 2026-10-31): the
// PDF's own text, read by the scan into BOOK.TXT (the book view) and its
// numbered sections (tavern tales, proclamations, entries) into SECT.TMP
// for JOURNAL.DAT
struct SectText : journal::ExtraText {
    char path[160] = {};
    fs::File f;
    library::FileSource* src = nullptr;
    ~SectText()
    {
        close();
        close_pdf();
    }
    dax::ByteSource* open() override
    {
        close();
        f = sd_fs().open(path, "r");
        if (!f) return nullptr;
        src = new (std::nothrow) library::FileSource(f);
        return src;
    }
    void close() override
    {
        delete src;
        src = nullptr;
        if (f) f.close();
    }
    // The PDF (a section shown as its page's picture - the Dark Queen's letter), in the text file's slot
    char pdf[200] = {};
    fs::File pf;
    library::FileSource* psrc = nullptr;
    dax::ByteSource* open_pdf() override
    {
        close_pdf();
        if (!pdf[0]) return nullptr;
        pf = sd_fs().open(pdf, "r");
        if (!pf) return nullptr;
        psrc = new (std::nothrow) library::FileSource(pf);
        return psrc;
    }
    void close_pdf() override
    {
        delete psrc;
        psrc = nullptr;
        if (pf) pf.close();
    }
};

struct NoGameDat : dax::ByteSource {
    uint32_t size() const override { return 0; }
    size_t read_at(uint32_t, uint8_t*, size_t) override { return 0; }
};

void book_progress(int done, int total, void* ctx)
{
    char line[100];
    snprintf(line, sizeof line, "Reading the %s journal's text: page %d of %d", static_cast<JournalProgress*>(ctx)->title,
             done, total);
    scan_say(line, true, nullptr);
    delay(1);
}

// Whether the game's BOOK.TXT is there and whole
bool book_ready(const library::GameDir& g)
{
    char path[160];
    library::cache_path(g, "BOOK.TXT", path, sizeof path);
    fs::File f = sd_fs().open(path, "r");
    if (!f) return false;
    library::FileSource src(f);
    const bool ok = journal::book_pages(src) > 0;
    f.close();
    return ok;
}

// Why the book view can't open (open_book failed)
const char* book_missing_text()
{
    const library::GameDir& g = game_dirs[game_sel];
    if (!g.journal[0])
        return "There is no journal PDF in this game's folder. GOG's install folder has one (the Steam / SNEG "
               "release's is in Documentation): copy the whole folder to the card, then Rescan.";
    bool scanned = false;                 // (a scanned edition the tables know: by its size)
    for (int i = 0; i < journal::kTableCount; ++i) scanned = scanned || journal::kTables[i]->pdf_size == g.journal_size;
    if (g.gbc[0] || !scanned)
        return "The journal PDF's text isn't on the card yet (or couldn't be read - the scan's log says why): tap "
               "Rescan on the library page to read it.";
    return "The journal PDF couldn't be read as a book of scanned pages (or there wasn't the memory just now).";
}

// The id JOURNAL.DAT has ("" when there's none)
void journal_id(const library::GameDir& g, char* out, size_t cap)
{
    out[0] = 0;
    char path[160];
    library::cache_path(g, "JOURNAL.DAT", path, sizeof path);
    fs::File f = sd_fs().open(path, "r");
    if (!f) return;
    library::FileSource src(f);
    journal::Info info;
    if (journal::read_info(src, info)) strlcpy(out, info.pdf_id, cap);
    f.close();
}

// The id a Steam / SNEG journal's JOURNAL.DAT is made with: Game.dat's and
// the PDF's sizes ("gbc7": v0.221.9's - the Dark Queen's letter a picture; "gbc6": v0.221.6's - the Steam journals' text corrected; "gbc5": v0.221.3's - the PDF's text
// read with its standard fonts' widths; "gbc4": v0.162's,
// with the PDF's sections; "gbc3": v0.161's, Game.dat's entries only - both made again)
bool gbc_journal_id(const library::GameDir& g, char* id, size_t cap)
{
    char path[200];
    if (!library::gbc_path(g, "Game.dat", path, sizeof path)) return false;
    fs::File f = sd_fs().open(path, "r");
    if (!f) return false;
    const unsigned dat = static_cast<unsigned>(f.size());
    f.close();
    snprintf(id, cap, "gbc7:%u:%u", dat, g.journal[0] ? static_cast<unsigned>(g.journal_size) : 0u);
    return true;
}

// A journal made by an older version, to make again at the start (no
// Rescan needed): a Steam / SNEG one without the PDF's text
bool journal_stale(const library::GameDir& g)
{
    if (!g.gbc[0]) return false;
    char want[32], have[36];
    if (!gbc_journal_id(g, want, sizeof want)) return false;
    journal_id(g, have, sizeof have);
    // (none at all: never made, or a failure the log reported - the next
    // Rescan tries; not every start)
    // ... and only one an older version made: a "gbc7" one without its
    // book (the text couldn't be read - memory) waits for a Rescan rather
    // than slowing every start
    if (!have[0]) return false;
    return strncmp(have, "gbc7:", 5) != 0;
}

// The PDF's text into BOOK.TXT, its sections into SECT.TMP (sect_path)
bool read_book(const library::GameDir& g, journal::Section* secs, journal::BookInfo& info, char* sect_path,
               size_t sect_cap)
{
    char pdf_path[200], book_path[160];
    snprintf(pdf_path, sizeof pdf_path, "%s/%s", games::kRootDir, g.journal);
    library::cache_path(g, "BOOK.TXT", book_path, sizeof book_path);
    library::cache_path(g, "SECT.TMP", sect_path, sect_cap);
    if (!library::make_cache_dirs(g)) return false;
    fs::File pf = sd_fs().open(pdf_path, "r");
    if (!pf) return false;
    SdOutput bo, so;
    bo.f = sd_fs().open(book_path, "w");
    so.f = sd_fs().open(sect_path, "w");
    JournalProgress jp{games::title(g.game)};
    library::FileSource src(pf);
    bool ok = bo.f && so.f && journal::make_book(src, bo, so, secs, journal::kMaxSections, info, book_progress, &jp);
    if (bo.f) bo.f.close();
    if (so.f) so.f.close();
    pf.close();
    // (a scanned book has no text: not a book to show as text)
    if (ok && info.chars < 400) ok = false;
    if (!ok) {
        sd_fs().remove(book_path);
        sd_fs().remove(sect_path);
    }
    memlog::note(ok ? "journal: the PDF's text read" : "journal: the PDF's text not read");
    return ok;
}

// What read_book found, for the log
void say_book(const library::GameDir& g, const journal::BookInfo& info, bool ok, uint32_t ms)
{
    char line[220];
    const char* title = games::title(g.game);
    if (ok) {
        char what[96] = "";
        size_t o = 0;
        static const char* const kNames[4] = {"journal entries", "tavern tales", "proclamations", "introduction"};
        for (int i = 0; i < 4; ++i)
            if (info.count[i] && o < sizeof what)
                o += static_cast<size_t>(snprintf(what + o, sizeof what - o, ", %d %s", info.count[i],
                                                  i == 3 ? "the introduction" : kNames[i]));
        snprintf(line, sizeof line, "Read the %s journal's text: %d pages%s (%lu s)", title, info.pages, what,
                 static_cast<unsigned long>(ms / 1000));
    } else if (info.no_memory) {
        snprintf(line, sizeof line, "The %s journal PDF's text couldn't be read: not enough memory (free %u KB, largest "
                 "block %u KB). Tap Rescan to try again.", title,
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
                 (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
    } else {
        snprintf(line, sizeof line, "The %s journal PDF's text couldn't be read (%d of its pages read).", title,
                 info.pages);
    }
    scan_say(line, true, nullptr);
}

void prepare_journal_gbc(const library::GameDir& g)
{
    char line[200], path[200], id[32];
    const char* title = games::title(g.game);
    if (!gbc_journal_id(g, id, sizeof id)) return;
    char out_path[160];
    library::cache_path(g, "JOURNAL.DAT", out_path, sizeof out_path);
    {
        char have[36];
        journal_id(g, have, sizeof have);
        if (!scan_forced && strcmp(have, id) == 0 && (!g.journal[0] || book_ready(g))) {
            snprintf(line, sizeof line, "The %s journal is ready (made by an earlier scan)", title);
            scan_say(line, false, nullptr);
            return;
        }
    }
    // The PDF's text first (its tavern tales and the like aren't in
    // Game.dat; the book view shows the rest)
    journal::Section* secs = g.journal[0] ? new (std::nothrow) journal::Section[journal::kMaxSections] : nullptr;
    journal::BookInfo binfo;
    SectText sect;
    bool have_book = false;
    if (secs) {
        snprintf(line, sizeof line, "Reading the %s journal's text...", title);
        scan_say(line, false, nullptr);
        scan_log_pause();
        const uint32_t t0 = millis();
        have_book = read_book(g, secs, binfo, sect.path, sizeof sect.path);
        scan_log_resume();
        say_book(g, binfo, have_book, millis() - t0);
        sect.items = secs;
        snprintf(sect.pdf, sizeof sect.pdf, "%s/%s", games::kRootDir, g.journal);
        sect.n = have_book ? binfo.sections : 0;
    } else if (g.journal[0]) {
        scan_say("Not enough memory to read the journal PDF's text now.", false, nullptr);
    }
    snprintf(line, sizeof line, "Processing the %s journal (the Gold Box Companion's)...", title);
    scan_say(line, false, nullptr);
    scan_log_pause();
    bool ok = library::gbc_path(g, "Game.dat", path, sizeof path);
    fs::File f = ok ? sd_fs().open(path, "r") : fs::File();
    SdOutput out;
    ok = ok && f && library::make_cache_dirs(g);
    if (ok) out.f = sd_fs().open(out_path, "w");
    GbcJpegs pics;
    pics.g = &g;
    JournalProgress jp{title};
    const uint32_t t0 = millis();
    if (ok && out.f) {
        library::FileSource src(f);
        ok = journal::make_gbc(src, pics, id, out, gbc_progress, &jp, have_book ? &sect : nullptr);
    } else {
        ok = false;
    }
    pics.close();
    sect.close();
    if (out.f) out.f.close();
    if (f) f.close();
    if (sect.path[0]) sd_fs().remove(sect.path);
    delete[] secs;
    scan_log_resume();
    if (ok)
        snprintf(line, sizeof line, "Prepared the %s journal from the Gold Box Companion%s (%lu s)", title,
                 have_book ? " and the PDF" : "", static_cast<unsigned long>((millis() - t0) / 1000));
    else {
        sd_fs().remove(out_path);
        snprintf(line, sizeof line, "The %s journal couldn't be processed (card full, or not enough memory).", title);
    }
    scan_say(line, true, nullptr);
}

// A typeset journal PDF without the Gold Box Companion (no table for it:
// not a scanned edition the engine knows): its text, its sections the
// journal's entries
void prepare_journal_text(const library::GameDir& g)
{
    char line[200], id[32];
    const char* title = games::title(g.game);
    snprintf(id, sizeof id, "text1:%u", static_cast<unsigned>(g.journal_size));
    char out_path[160];
    library::cache_path(g, "JOURNAL.DAT", out_path, sizeof out_path);
    {
        char have[36];
        journal_id(g, have, sizeof have);
        if (!scan_forced && strcmp(have, id) == 0 && book_ready(g)) {
            snprintf(line, sizeof line, "The %s journal is ready (made by an earlier scan)", title);
            scan_say(line, false, nullptr);
            return;
        }
    }
    journal::Section* secs = new (std::nothrow) journal::Section[journal::kMaxSections];
    if (!secs) {
        scan_say("Not enough memory to read the journal PDF's text now.", false, nullptr);
        return;
    }
    journal::BookInfo binfo;
    SectText sect;
    snprintf(line, sizeof line, "Reading the %s journal's text...", title);
    scan_say(line, false, nullptr);
    scan_log_pause();
    uint32_t t0 = millis();
    const bool have_book = read_book(g, secs, binfo, sect.path, sizeof sect.path);
    scan_log_resume();
    if (!have_book && !binfo.no_memory) {
        // Neither a scanned edition this engine knows nor typeset text
        snprintf(line, sizeof line,
                 "The %s journal is an edition this engine doesn't know yet (size %u): its entries can't be shown.",
                 title, static_cast<unsigned>(g.journal_size));
        scan_say(line, true, nullptr);
        delete[] secs;
        return;
    }
    say_book(g, binfo, have_book, millis() - t0);
    bool ok = have_book && binfo.sections > 0;
    if (ok) {
        scan_log_pause();
        SdOutput out;
        out.f = sd_fs().open(out_path, "w");
        sect.items = secs;
        snprintf(sect.pdf, sizeof sect.pdf, "%s/%s", games::kRootDir, g.journal);
        sect.n = binfo.sections;
        NoGameDat none;
        GbcJpegs pics;
        pics.g = &g;
        JournalProgress jp{title};
        ok = out.f && journal::make_gbc(none, pics, id, out, gbc_progress, &jp, &sect);
        sect.close();
        if (out.f) out.f.close();
        if (!ok) sd_fs().remove(out_path);
        scan_log_resume();
    }
    if (sect.path[0]) sd_fs().remove(sect.path);
    delete[] secs;
    if (have_book) {
        snprintf(line, sizeof line, ok ? "Prepared the %s journal from its PDF's text" :
                 "The %s journal's entries couldn't be found in its PDF's text: the book view shows it", title);
        scan_say(line, false, nullptr);
    }
}

void prepare_journal_now(const library::GameDir& g)
{
    if (g.gbc[0]) {
        prepare_journal_gbc(g);         // (the text, rather than the PDF's page pictures)
        return;
    }
    char line[160], path[200];
    const char* title = games::title(g.game);
    snprintf(path, sizeof path, "%s/%s", games::kRootDir, g.journal);
    fs::File f = sd_fs().open(path, "r");
    if (!f) return;
    library::FileSource src(f);
    pdf::Doc* doc = new (std::nothrow) pdf::Doc;
    const bool readable = doc && pdf::open(src, *doc);
    const journal::Table* t = readable ? journal::find_table(src.size(), doc->id) : nullptr;
    if (!t && readable) {
        // Not a scanned edition the tables know: typeset text? (the Steam /
        // SNEG PDFs copied without their Gold Box Companion)
        delete doc;
        f.close();
        prepare_journal_text(g);
        return;
    }
    if (!t) {
        snprintf(line, sizeof line,
                 readable ? "The %s journal is an edition this engine doesn't know yet (size %u, id %s): its entries "
                            "can't be shown."
                          : "The %s journal can't be read as a PDF.",
                 title, static_cast<unsigned>(src.size()), doc ? doc->id : "");
        scan_say(line, false, nullptr);
        delete doc;
        f.close();
        return;
    }
    delete doc;
    int nj = 0, nt = 0, np = 0;
    for (int i = 0; i < t->n_entries; ++i) (t->entries[i].kind == 'T' ? nt : t->entries[i].kind == 'P' ? np : nj)++;
    // The Gold Box Companion copied to /GOLDBOX/GBC (as for its icons): its
    // pictures of the map entries when it has them (Tom, 2026-10-24: the
    // Treasures maps' scans are 72 dpi; the Steam / SNEG Companion's
    // Games folders have JE_NNN.jpg pictures, GOG's has none)
    char gbc_dir[160];
    snprintf(gbc_dir, sizeof gbc_dir, "%s/GBC/Games/%02d. %s", games::kRootDir, games::list_order(g.game),
             games::title(g.game));
    int maps = 0;
    for (int i = 0; i < t->n_entries; ++i) {
        if (!(t->entries[i].flags & journal::kMap)) continue;
        char je[200];
        snprintf(je, sizeof je, "%s/JE_%03d.jpg", gbc_dir, t->entries[i].number);
        maps += sd_fs().exists(je) ? 1 : 0;
    }
    char out_path[160];
    library::cache_path(g, "JOURNAL.DAT", out_path, sizeof out_path);
    {
        fs::File old = sd_fs().open(out_path, "r");
        if (old) {
            library::FileSource os(old);
            journal::Info info;
            // (made the same way: this table, the colours of revision 1 on,
            // the Companion's pictures there are now)
            const bool ready = !scan_forced && journal::read_info(os, info) && strcmp(info.pdf_id, t->pdf_id) == 0 &&
                               info.entries == t->n_entries && info.revision >= journal::kRevision &&
                               info.maps == maps;
            old.close();
            if (ready) {
                snprintf(line, sizeof line, "The %s journal is ready (made by an earlier scan)", title);
                scan_say(line, false, nullptr);
                f.close();
                return;
            }
        }
    }
    snprintf(line, sizeof line, "Processing the %s journal... (memory: %u free, %u in one piece)", title,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
    scan_say(line, false, nullptr);
    scan_log_pause();
    SdOutput out;
    bool ok = library::make_cache_dirs(g);
    if (ok) out.f = sd_fs().open(out_path, "w");
    JournalProgress jp{title};
    GbcJpegs pics;
    pics.g = &g;
    pics.dir = gbc_dir;
    const uint32_t t0 = millis();
    ok = ok && out.f && journal::make(src, *t, out, journal_progress, &jp, maps ? &pics : nullptr);
    pics.close();
    if (out.f) out.f.close();
    f.close();
    scan_log_resume();
    if (ok) {
        char procl[24] = "";
        if (np) snprintf(procl, sizeof procl, ", %d proclamations", np);     // (Pool's City Hall)
        snprintf(line, sizeof line, "Prepared the %s journal: %d journal entries, %d tavern tales%s (%lu s)", title, nj,
                 nt, procl, static_cast<unsigned long>((millis() - t0) / 1000));
        if (maps) {
            scan_say(line, false, nullptr);
            snprintf(line, sizeof line, "  %d map%s from the Gold Box Companion's pictures", maps, maps == 1 ? "" : "s");
        }
    } else {
        sd_fs().remove(out_path);
        snprintf(line, sizeof line, "The %s journal couldn't be processed (card full, or not enough memory).", title);
    }
    scan_say(line, true, nullptr);
}

// The scan's second part: the icons at this screen's size, the journals
// (deep decoding: run_on_big_stack)
// Whether the game's library picture for this screen size is on the card
// (its box art, else its icon; true when it has neither)
bool picture_ready(const library::GameDir& g)
{
    char path[160];
    fs::File f;
    bool ok = true;
    if (g.box[0]) {
        const ui::Rect card = home_card();
        box_file(g, card.w, card.h, path, sizeof path);
        f = sd_fs().open(path, "r");
        ok = f && pic_file_ok(f, "BOX1", card.w, card.h, 2);
    } else if (g.icon[0]) {
        const int px = icon_size(home_inner());
        if (!px) return true;
        icon_file(g, px, path, sizeof path);
        f = sd_fs().open(path, "r");
        ok = f && pic_file_ok(f, "ICN1", px, px, 4);
    }
    if (f) f.close();
    return ok;
}

// The library page's pictures for this screen size: the icons and the
// Launcher's box art (only_missing: those without a good file yet).
// The count that couldn't be made.
int prepare_pictures(bool only_missing)
{
    int failed = 0;
    const int px = icon_size(home_inner());
    const ui::Rect card = home_card();
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        if (!g.icon[0] || !px || g.box[0]) continue;      // (the box art stands in for it)
        if (only_missing && picture_ready(g)) continue;
        scan_say("Preparing the game icon...", false, nullptr);
        char line[160];
        const char* why = "";
        const bool ok = render_icon(g, 0, 0, px, ui::KeyStyle::Normal, false, true, &why);
        if (ok)
            snprintf(line, sizeof line, "Prepared the %s icon", games::short_title(g.game));
        else
            snprintf(line, sizeof line, "The %s icon wasn't prepared: %s (free %u KB, largest block %u KB). The next start tries again.",
                     games::short_title(g.game), why, (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
        if (!ok) ++failed;
        scan_say(line, true, nullptr);
    }
    // The Launcher's box art, at the library page's size
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        if (!g.box[0]) continue;
        if (only_missing && picture_ready(g)) continue;
        scan_say("Preparing the box art...", false, nullptr);
        char line[160];
        const char* why = "";
        char cache[160];
        box_file(g, card.w, card.h, cache, sizeof cache);
        const bool made = make_box(g, 0, 0, card.w, card.h, false, true, &why);
        if (made && !sd_fs().exists(cache))
            snprintf(line, sizeof line, "The %s box art was made but couldn't be saved on the card (see Memory log).",
                     games::short_title(g.game));
        else if (made)
            snprintf(line, sizeof line, "Prepared the %s box art", games::short_title(g.game));
        else
            snprintf(line, sizeof line, "The %s box art wasn't prepared: %s. The next start tries again.",
                     games::short_title(g.game), why);
        if (!made || !sd_fs().exists(cache)) ++failed;
        scan_say(line, true, nullptr);
    }
    return failed;
}

// Each game program's unpacked copy (_CYD/<folder>/PROGRAM.BIN): Play then
// reads the program's facts straight from it (Tom, 2026-10-24: slow starts)
void prepare_programs()
{
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        if (g.format != library::Format::Dax || !play::available(g.game)) continue;
        scan_say("Preparing the game program...", false, nullptr);
        char cdir[160], line[160];
        snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, g.folder);
        const uint32_t t0 = millis();
        bool made = false;
        if (scan_forced) {
            char old[200];
            snprintf(old, sizeof old, "%s/PROGRAM.BIN", cdir);
            if (sd_fs().exists(old)) sd_fs().remove(old);
        }
        const bool ok = library::make_cache_dirs(g) && play::prepare_program(g.data_dir, g.game, cdir, &made);
        if (ok)
            snprintf(line, sizeof line, "%s the %s program (%lu ms)", made ? "Prepared" : "Checked",
                     games::short_title(g.game), (unsigned long)(millis() - t0));
        else
            snprintf(line, sizeof line, "The %s program wasn't prepared: Play reads it packed (slower to start).",
                     games::short_title(g.game));
        scan_say(line, true, nullptr);
    }
}

// Each game's own files the engine keeps (Tom, 2026-11-29: made by the scan, never on demand) -
// play::prepare_game: the Character Editor's item catalogue, GOG Secret's save folder (the saves moved in)
bool game_files_ready(const library::GameDir& g)
{
    if (!play::available(g.game)) return true;
    char cdir[160];
    snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, g.folder);
    return play::game_prepared(cdir);
}
int prepare_games(bool only_missing)
{
    int failed = 0;
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        if (!play::available(g.game) || (only_missing && game_files_ready(g))) continue;
        scan_say("Preparing the game's items...", false, nullptr);
        char cdir[160], line[160];
        snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, g.folder);
        if (scan_forced) {
            char old[200];
            snprintf(old, sizeof old, "%s/ITEMCAT.BIN", cdir);
            if (sd_fs().exists(old)) sd_fs().remove(old);
        }
        const uint32_t t0 = millis();
        bool made = false;
        const bool ok = library::make_cache_dirs(g) && play::prepare_game(g.data_dir, g.game, cdir, &made);
        if (ok)
            snprintf(line, sizeof line, "%s the %s items (%lu ms)", made ? "Prepared" : "Checked", games::short_title(g.game),
                     (unsigned long)(millis() - t0));
        else
            snprintf(line, sizeof line, "The %s items weren't prepared (the Character Editor's Add Item is empty).",
                     games::short_title(g.game));
        if (!ok) ++failed;
        scan_say(line, true, nullptr);
    }
    return failed;
}

// The games' music (Tom, 2026-11-14): each song of a game's MUSIC.DAX (the
// Dark Queen's: its XMIDI songs)
// rendered once into _CYD/<folder>/MUSIC<n>.WAV (game/music_make), which
// Play streams where the game plays it
bool music_ready(const library::GameDir& g)
{
    if (!play::available(g.game)) return true;
    char cdir[160];
    snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, g.folder);
    return musicfiles::ready(g.data_dir, cdir, profile::first(g.game));
}

int prepare_music(bool only_missing)
{
    int failed = 0;
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        if (!play::available(g.game)) continue;
        if (only_missing && music_ready(g)) continue;
        char cdir[160];
        snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, g.folder);
        if (!library::make_cache_dirs(g)) continue;
        failed += musicfiles::make(g.data_dir, cdir, profile::first(g.game), games::short_title(g.game), !only_missing,
                                   [](const char* l, bool replace, void* u) { scan_say(l, replace, u); }, nullptr);
    }
    return failed;
}

void prepare_made(void*)
{
    prepare_programs();
    prepare_games(false);
    prepare_pictures(false);
    for (int i = 0; i < n_games; ++i)
        if (game_dirs[i].journal[0] || game_dirs[i].gbc[0]) prepare_journal(game_dirs[i]);
    prepare_music(false);
}

void rescan()
{
    scr = new (std::nothrow) ScanScreen;
    ui::clear();
    ui::header("Scanning Your Card", false);
    close_file();
    sd_lost();               // forget a card that was pulled; sd_begin retries
    if (scr && sd_begin()) {
        char path[160];
        snprintf(path, sizeof path, "%s/%s", games::kRootDir, library::kCacheDir);
        if (sd_fs().exists(games::kRootDir) && (sd_fs().exists(path) || sd_fs().mkdir(path))) {
            library::cache_path("SCAN.TXT", path, sizeof path);
            scr->log = sd_fs().open(path, "w");
            if (!scr->log) cache_note("couldn't open for writing:", path);
            if (scr->log) scr->log.printf("CYD BYOG Gold Box Engine %s (%s), %s - card scan\n\n", env_.version, env_.build, BOARD_NAME);
        }
    }
    scan_result = library::scan(game_dirs, library::kMaxGames, &n_games, scan_say, nullptr);
    home_page = 0;

    // The library first: whatever happens while the icons and journals are
    // made, the board doesn't scan again on its own
    if (scan_result == library::ScanResult::Ok) {
        const bool saved = library::save_library(game_dirs, n_games);
        if (!saved) memlog::note("library: LIBRARY.BIN couldn't be saved - the board scans again at every start");
        scan_say(saved ? "Saved the library: the board won't scan again until you tap Rescan."
                       : "The library couldn't be saved on the card.",
                 false, nullptr);
    }
    // What the board makes from the player's files, once (icons, journals:
    // PNG / PDF / JPEG decoding, on a stack of its own)
    scan_forced = true;
    const bool made_ok = run_on_big_stack(prepare_made, nullptr);
    scan_forced = false;
    if (!made_ok)
        scan_say("Not enough memory to make the icons and journal pictures now: tap Rescan to try again.", false,
                 nullptr);
    scan_say("Done. Look through the list, then tap Continue.", false, nullptr);
    // The list stays up to be read (Tom, 2026-10-09): the whole log,
    // scrolling, until Continue
    char* fallback = nullptr;
    if (scr) {
        scan_flush_log();
        if (scr->log) {
            scr->log.close();
        } else {
            // No log on the card (no card): the lines kept on screen
            fallback = static_cast<char*>(malloc(ScanScreen::kLines * 101));
            if (fallback) {
                fallback[0] = 0;
                for (int i = 0; i < scr->n; ++i) {
                    strcat(fallback, scr->line[i]);
                    strcat(fallback, "\n");
                }
            }
        }
    }
    delete scr;
    scr = nullptr;
    logui::open(true, fallback);
    free(fallback);
    go(Screen::Logs);
}

// Clean Up Game Files (Tom, 2026-11-24; game/tidy.h has the rules): every
// game found has what the engine never reads taken out of its folder - DOSBox,
// the installers, the Steam launcher's and the Gold Box Companion's own files
// - its game files, saves and PDFs kept; the Launcher folder down to the box
// art. Its lines scroll as the scan's do, every file in _CYD/CLEANUP.TXT,
// then that report with Continue.
void clean_up()
{
    scr = new (std::nothrow) ScanScreen;
    ui::clear();
    ui::header("Cleaning Up Game Files", false);
    close_file();
    if (!sd_begin()) {
        scan_say("No SD card found.", false, nullptr);
    } else if (scr) {
        char path[160];
        library::cache_path("CLEANUP.TXT", path, sizeof path);
        scr->log = sd_fs().open(path, "w");
        if (scr->log) scr->log.printf("CYD BYOG Gold Box Engine %s (%s), %s - Clean Up Game Files\n\n", env_.version, env_.build, BOARD_NAME);
    }
    // (each file's line into the report only - the screen gets each game's sum)
    tidy::Say detail = [](const char* line, void*) {
        if (scr && scr->log) scr->log.printf("  %s\n", line);
    };
    tidy::Report all;
    for (int i = 0; i < n_games; ++i) {
        const library::GameDir& g = game_dirs[i];
        char line[120];
        snprintf(line, sizeof line, "Cleaning up %s...", games::title(g.game));
        scan_say(line, false, nullptr);
        scan_flush_log();
        tidy::Report r;
        tidy::clean_game(g.folder, g.data_dir, true, r, detail, nullptr);
        snprintf(line, sizeof line, "%s: %d file%s removed (%.1f MB)%s", games::short_title(g.game), r.files,
                 r.files == 1 ? "" : "s", r.bytes / 1048576.0, r.failed ? " - some couldn't be" : "");
        scan_say(line, true, nullptr);
        all.files += r.files, all.bytes += r.bytes, all.folders += r.folders, all.left += r.left,
            all.failed += r.failed;
    }
    {
        scan_say("Cleaning up the Launcher folder...", false, nullptr);
        scan_flush_log();
        tidy::Report r;
        tidy::clean_launcher(true, r, detail, nullptr);
        char line[120];
        snprintf(line, sizeof line, "Launcher: %d file%s removed (%.1f MB) - its box art kept", r.files,
                 r.files == 1 ? "" : "s", r.bytes / 1048576.0);
        scan_say(line, true, nullptr);
        all.files += r.files, all.bytes += r.bytes, all.folders += r.folders, all.failed += r.failed;
    }
    char line[200];
    snprintf(line, sizeof line, "Done: %d file%s and %d folder%s removed, %.1f MB freed. Game files, saves and "
             "PDFs are all still there.", all.files, all.files == 1 ? "" : "s", all.folders, all.folders == 1 ? "" : "s",
             all.bytes / 1048576.0);
    scan_say(line, false, nullptr);
    if (all.left) {
        snprintf(line, sizeof line, "%d file%s the engine doesn't know left alone (listed in this report).", all.left,
                 all.left == 1 ? "" : "s");
        scan_say(line, false, nullptr);
    }
    if (all.failed) scan_say("Some files couldn't be removed (listed in this report).", false, nullptr);
    if (scr) {
        scan_flush_log();
        if (scr->log) scr->log.close();
    }
    delete scr;
    scr = nullptr;
    snprintf(line, sizeof line, "Clean Up Game Files: %d files, %d folders, %.1f MB", all.files, all.folders,
             all.bytes / 1048576.0);
    memlog::note(line);
    logui::open_report("Clean Up Game Files", "CLEANUP.TXT");
    go(Screen::Logs);
}

// The start after a card without this screen's pictures (a card scanned
// by an older version, or in a board of another size): the scan's picture
// step for the missing ones, its lines shown and added to the scan log -
// the library page itself only ever shows the files (Tom, v0.103.1)
void make_missing_pictures(bool pictures, bool journals, bool music, bool files = false)
{
    scr = new (std::nothrow) ScanScreen;
    ui::clear();
    ui::header(pictures ? "Preparing Pictures" : journals ? "Preparing Journals" : music ? "Preparing Music" : "Preparing Games",
               false);
    if (scr) {
        char path[160];
        library::cache_path("SCAN.TXT", path, sizeof path);
        scr->log = sd_fs().open(path, "a");
        if (scr->log)
            scr->log.printf("\nCYD BYOG Gold Box Engine %s (%s), %s - the library's pictures for %dx%d\n\n", env_.version,
                            env_.build, BOARD_NAME, ui::width(), ui::height());
    }
    struct Job {
        int failed;
        bool pictures, journals, music, files;
    } job{-1, pictures, journals, music, files};
    if (pictures) scan_say("Making the library's pictures for this screen (once)...", false, nullptr);
    // A journal an older version made (a Steam / SNEG one without the PDF's
    // tavern tales and book - v0.162): made again now, so no Rescan is needed
    if (journals) scan_say("Bringing the journals up to date (once)...", false, nullptr);
    // The games' music (made by the scan since 2026-11-14): a card scanned
    // before gets it now, once
    if (music) scan_say("Rendering the games' music (once; it takes a while)...", false, nullptr);
    // The games' own files (the item catalogue, Secret's save folder - since v0.245.0): a card scanned before
    if (files) scan_say("Preparing the games' items (once)...", false, nullptr);
    if (!run_on_big_stack(
            [](void* p) {
                Job& j = *static_cast<Job*>(p);
                j.failed = j.pictures ? prepare_pictures(true) : 0;
                for (int i = 0; j.journals && i < n_games; ++i)
                    if (journal_stale(game_dirs[i])) prepare_journal(game_dirs[i]);
                if (j.music) j.failed = (j.failed > 0 ? j.failed : 0) + prepare_music(true);
                if (j.files) j.failed = (j.failed > 0 ? j.failed : 0) + prepare_games(true);
            },
            &job))
        scan_say("Not enough memory to make the pictures and journals now: the next start tries again.", false, nullptr);
    if (scr) {
        scan_flush_log();
        if (scr->log) scr->log.close();
    }
    delete scr;
    scr = nullptr;
    if (job.failed != 0) {
        // (a problem stays up until tapped: the scan log, Continue)
        logui::open(true, nullptr);
        go(Screen::Logs);
    } else {
        go(Screen::Home);
    }
}

void draw_home()
{
    ui::clear();
    // The header: title left, Rescan and Settings small at the right
    const int hh = home_header_h(), gp = ui::gap();
    ui::gfx().fillRect(0, 0, ui::width(), hh, style::kHeader);
    ui::gfx().drawFastHLine(0, hh - 1, ui::width(), style::kKeyEdge);
    char title[48];
    snprintf(title, sizeof title, "Gold Box Library  %s", env_.version);
    ui::text(gp * 2, (hh - ui::line_h()) / 2, title, style::kText);
    ui::key_small(home_key(1), "Settings");
    const ui::Rect card = home_card();
    if (scan_result != library::ScanResult::Ok || n_games == 0) {
        const int x = gp * 3;
        int y = card.y + gp * 3;
        const int lh = ui::line_h() + 4;
        const char* first = scan_result == library::ScanResult::NoCard ? "No SD card found."
                          : scan_result == library::ScanResult::NoRootFolder ? "No GOLDBOX folder on the card."
                          : "No game files in GOLDBOX.";
        ui::text(x, y, first, style::kGold);
        y += lh * 3 / 2;
        y = wrap_text(x, y, ui::width() - x * 2,
                      "Copy each game's whole install folder from your GOG games into a GOLDBOX folder on a FAT32 "
                      "microSD card, for example:", ui::Font::Normal, style::kText, true);
        y += lh / 2;
        ui::text(x, y, "/GOLDBOX/Curse of the Azure Bonds", style::kGold);
        y += lh * 3 / 2;
        ui::text(x, y, "then tap here to scan the card.", style::kText);
        return;
    }
    if (home_page >= n_games) home_page = n_games - 1;
    const library::GameDir& g = game_dirs[home_page];
    const bool hlib = g.format == library::Format::Hlib;
    const int pad = home_pad();                 // (the text keeps clear of the triangles)
    if (n_games > 1) hints_setup(card);
    else {
        delete hints;
        hints = nullptr;
    }
    // The triangles first, on black (Tom, v0.103.0: they came only with the
    // picture); a picture blends its own in as it's drawn
    if (n_games > 1) {
        const int s = hint_size(), m = hint_margin(), cy = card.y + card.h / 2, w = s * 55 / 100;
        ui::gfx().drawTriangle(m - w / 2, cy, m + w / 2, cy - s / 2, m + w / 2, cy + s / 2, style::kTextMuted);
        const int rx = card.w - m;
        ui::gfx().drawTriangle(rx + w / 2, cy, rx - w / 2, cy - s / 2, rx - w / 2, cy + s / 2, style::kTextMuted);
    }
    // The Launcher's box art: the whole page, the name over it
    if (g.box[0] && draw_box(g, card)) {
        box_title({card.x + pad, card.y, card.w - pad * 2, card.h}, games::title(g.game),
                  hlib ? style::kTextMuted : style::kGold);
        return;
    }
    // The icon and the lines beside it
    const ui::KeyStyle st = hlib ? ui::KeyStyle::Dim : ui::KeyStyle::Normal;
    const ui::Rect inner = home_inner();
    const int ipx = g.icon[0] ? icon_size(inner) : 0;
    const int ix = inner.x, iy = inner.y + (inner.h - ipx) / 2;
    const int tx = ipx ? ix + ipx + gp * 3 : inner.x + gp * 2;
    const int tw = inner.x + inner.w - tx;      // text stays inside this box
    // The text block, centred top to bottom; every line wraps
    char l1[48], l2[48], l3[48];
    snprintf(l1, sizeof l1, "Folder: %s", g.folder);
    if (hlib) snprintf(l2, sizeof l2, "Newer format");
    else snprintf(l2, sizeof l2, "%d game files", g.dax_files);
    snprintf(l3, sizeof l3, "Game %d of %d", home_page + 1, n_games);
    const uint16_t tcol = hlib ? style::kTextMuted : style::kText;
    const ui::Font sf = ui::Font::Small;
    const int title_h = wrap_text(tx, 0, tw, games::title(g.game), ui::Font::Large, tcol, false, 4);
    const int sub_h = wrap_text(tx, 0, tw, l1, sf, 0, false) + wrap_text(tx, 0, tw, l2, sf, 0, false) +
                      wrap_text(tx, 0, tw, l3, sf, 0, false);
    int y = card.y + (card.h - (title_h + gp * 2 + sub_h + gp * 2)) / 2;
    if (y < card.y) y = card.y;
    y = wrap_text(tx, y, tw, games::title(g.game), ui::Font::Large, tcol, true, 4) + gp * 2;
    y = wrap_text(tx, y, tw, l1, sf, style::kTextMuted, true) + gp;
    y = wrap_text(tx, y, tw, l2, sf, style::kTextMuted, true) + gp;
    wrap_text(tx, y, tw, l3, sf, style::kTextMuted, true);
    if (ipx) draw_icon(g, ix, iy, ipx, st);
}

bool playable();
void start_play();
void tap_home(const ui::Tap& t)
{
    if (home_key(1).contains(t.x, t.y)) {
        page = Page::Top;
        page_pg = 0;
        go(Screen::Settings);
        return;
    }
    // (no card or no games: Rescan Card is in Settings - System; a tap on the
    // page does it too, so the first card needs no hunting)
    if (scan_result != library::ScanResult::Ok || n_games == 0) {
        if (home_card().contains(t.x, t.y)) rescan();
        return;
    }
    if (scan_result != library::ScanResult::Ok || n_games == 0) return;
    const ui::Rect card = home_card();
    if (!card.contains(t.x, t.y)) return;
    // The thirds: the game before, the game, the next one (round - Tom)
    const int third = card.w / 3;
    if (t.x < card.x + third) {
        if (n_games > 1) {
            home_page = (home_page + n_games - 1) % n_games;
            dirty = true;
        }
    } else if (t.x >= card.x + card.w - third) {
        if (n_games > 1) {
            home_page = (home_page + 1) % n_games;
            dirty = true;
        }
    } else {
        // (Tom, 2026-11-17: straight into the game - its settings are in its
        // menu; a game the engine can't play yet: its note)
        game_sel = home_page;
        file_page = 0;
        if (playable()) start_play();
        else go(Screen::Files);
    }
}

// ---- Files -----------------------------------------------------------------

void list_files()
{
    n_files = !A ? 0
            : game_dirs[game_sel].format == library::Format::Dax
            ? library::list_dax(game_dirs[game_sel].data_dir, A->files, library::kMaxFiles)
            : library::list_hlib(game_dirs[game_sel].data_dir, A->files, library::kMaxFiles);
}

int file_cols() { return ui::large() ? 4 : 3; }
constexpr int kFileRows = 4;

// The game's page (Tom, 2026-10-11, v0.72.0): Play and Settings; the tests
// (Resource / Screen / Walk) are under Settings -> Dev Tools. A game the
// engine doesn't play yet: its note and Settings (its files in Dev Tools).
bool playable() { return profile::ready(game_dirs[game_sel].game); }
// A release the engine knows (its tests run), maybe still being built
bool known() { return look::available(game_dirs[game_sel].game); }
int chooser_keys() { return playable() ? 2 : 1; }
ui::Rect chooser_key(int i)
{
    if (!playable()) return ui::grid_cell(2, 2, 2, false);
    return ui::grid_cell(i, 2, 1, false);
}

void draw_files()
{
    ui::clear();
    ui::header(games::title(game_dirs[game_sel].game), true);
    if (!playable()) {
        // The Dark Queen of Krynn and Unlimited Adventures; other games
        // the engine doesn't play yet
        const int x = ui::gap() * 3, wdt = ui::width() - ui::gap() * 6;
        const bool hlib = game_dirs[game_sel].format == library::Format::Hlib;
        wrap_text(x, ui::header_h() + ui::gap() * 3, wdt,
                  hlib    ? "Its files are .TLB / .GLB libraries, a newer format: the engine can't play it yet, but its "
                              "files can be looked at in Settings, Dev Tools."
                  : known() ? "The engine is still being built for this game: what works so far is in Settings, Dev Tools "
                              "(the tests and the Play Test)."
                            : "The engine can't play this game yet; its files can be looked at in Settings, Dev Tools.",
                  ui::Font::Normal, style::kText, true);
        ui::key_big(chooser_key(0), "Settings", "Engine options");
        return;
    }
    ui::key_big(chooser_key(0), "Play", "Play the game");
    ui::key_big(chooser_key(1), "Settings", "Engine options");
}

void canvas_park_path(char* out, size_t cap);

void apply_options();
void apply_sound();          // (Settings' Game Sound and Volume to play)

// The player's Pools of Darkness folder on the card (its font is the third
// Game Font choice); false if there's none
bool darkness_dir(char* out, size_t cap)
{
    for (int g = 0; g < n_games; ++g)
        if (game_dirs[g].game == games::Game::PoolsOfDarkness && game_dirs[g].format == library::Format::Dax) {
            snprintf(out, cap, "%s/%s", games::kRootDir, game_dirs[g].data_dir);
            return true;
        }
    out[0] = 0;
    return false;
}

void present_play();
// The VGA palette of a game in 256 colours (play::palette) to the panel's
// colours; true: they changed (all: whenever there is one)
bool play_palette(bool all)
{
    const pic::Rgb* pal = nullptr;
    if (!play::palette(&pal, all)) return false;
    for (int i = 0; i < 256; ++i) frame::set_palette(i, pal[i]);
    return true;
}
// The screen a tap on Play shows at once (Tom, 2026-10-24: "put something
// on the screen so the user knows the game is loading and the device is
// not locked up"): it stays until the game's first screen is drawn
void draw_loading(games::Game g)
{
    ui::clear();
    ui::header(games::title(g), false);
    char line[96];
    snprintf(line, sizeof line, "Loading %s...", games::title(g));
    const int x = ui::gap() * 3, w = ui::width() - ui::gap() * 6;
    const int body = ui::height() - ui::header_h();
    const int lh = wrap_text(x, 0, w, line, ui::Font::Large, style::kText, false);
    const int sh = ui::line_h(ui::Font::Normal);
    int y = ui::header_h() + (body - lh - sh * 2) / 2;
    if (y < ui::header_h() + ui::gap()) y = ui::header_h() + ui::gap();
    wrap_text(x, y, w, line, ui::Font::Large, style::kGold, true);
    wrap_text(x, y + lh + sh, w, "This can take a few seconds.", ui::Font::Normal, style::kTextMuted, true);
}

void start_play()
{
    draw_loading(game_dirs[game_sel].game);
    if (frame::parked()) {
        // The game screen still on the card (after the journal book, short
        // of memory then): it has to come back before any game screen
        char path[96];
        canvas_park_path(path, sizeof path);
        if (!frame::unpark(path)) {
            play_error = "Not enough memory for the game screen just now. Tap Back; restarting the board frees it.";
            go(Screen::Play);
            return;
        }
    }
    frame::set_scale(frame::Scale::One);    // the game's screen: 1:1 at the top left
    frame::set_left(true);
    frame::set_ega_palette();
    char cdir[160];
    library::make_cache_dirs(game_dirs[game_sel]);
    snprintf(cdir, sizeof cdir, "%s/%s/%s", games::kRootDir, library::kCacheDir, game_dirs[game_sel].folder);
    apply_sound();
    char dd[160];
    darkness_dir(dd, sizeof dd);
    play::set_darkness_dir(dd);
    apply_options();
    // The earlier game's folder on the card: its characters can be added
    // (Curse takes Pool's, Secret Curse's, Darkness Secret's - its Load and Add)
    play::set_import_dir("");
    const games::Game here = game_dirs[game_sel].game;
    const games::Game earlier = here == games::Game::CurseOfTheAzureBonds     ? games::Game::PoolOfRadiance
                              : here == games::Game::SecretOfTheSilverBlades ? games::Game::CurseOfTheAzureBonds
                              : here == games::Game::PoolsOfDarkness         ? games::Game::SecretOfTheSilverBlades
                              : here == games::Game::TreasuresOfTheSavageFrontier ? games::Game::GatewayToTheSavageFrontier
                              : here == games::Game::DeathKnightsOfKrynn     ? games::Game::ChampionsOfKrynn
                              : here == games::Game::DarkQueenOfKrynn        ? games::Game::DeathKnightsOfKrynn
                                                                              : here;
    for (int g = 0; earlier != here && g < n_games; ++g)
        if (game_dirs[g].game == earlier && game_dirs[g].format == library::Format::Dax) {
            char pd[160], sv[170];
            snprintf(pd, sizeof pd, "%s/%s", games::kRootDir, game_dirs[g].data_dir);
            // Its saves: the game folder's SAVE (Steam / SNEG's POOL.CFG
            // "C:\POOLRAD\SAVE\", Curse's "C:\SAVE\"); GOG's Pool: the
            // game folder itself
            snprintf(sv, sizeof sv, "%s/SAVE", pd);
            play::set_import_dir(sd_fs().exists(sv) ? sv : pd);
            break;
        }
    // The game screen's depth: a byte a pixel for a VGA game in 256 colours
    // (Pools of Darkness on the boards with PSRAM; short of memory: its EGA
    // mode on the 4-bit canvas)
    play_depth = play::canvas_depth(here);
    if (!frame::set_depth(play_depth)) play_depth = 4;
    play_error = play::open(game_dirs[game_sel].data_dir, game_dirs[game_sel].game, frame::canvas(), cdir);
    play::set_present_now(present_play);       // (a message up before slow work - "Saving to slot A...")
    go(Screen::Play);
}

void tap_files(const ui::Tap& t)
{
    if (ui::back_rect().contains(t.x, t.y)) { go(Screen::Home); return; }
    int k = -1;
    for (int i = 0; i < chooser_keys(); ++i)
        if (chooser_key(i).contains(t.x, t.y)) k = i;
    if (k < 0) return;
    if (!playable() || k == 1) {
        page = Page::Top;
        page_pg = 0;
        go(Screen::Settings);
        return;
    }
    start_play();
}

// ---- Dev Tools (Settings -> Dev Tools): the tests ---------------------------
// Resource / Screen / Walk Test; a game still being built: its Play Test too
int dev_keys()
{
    if (known()) return playable() ? 3 : 4;
    return 1;           // the Resource Test (an HLIB game's too - engine/hlib.*)
}
ui::Rect dev_key(int i) { return ui::grid_cell(i, 2, 2, false); }

void draw_dev()
{
    ui::clear();
    ui::header("Dev Tools", true);
    static const char* const kKeys[4][2] = {{"Resource Test", "The game's files"},
                                            {"Screen Test", "Pictures and screens"},
                                            {"Walk Test", "Walk the maps"},
                                            {"Play Test", "As far as it goes"}};
    for (int i = 0; i < dev_keys(); ++i) ui::key_big(dev_key(i), kKeys[i][0], kKeys[i][1]);
}

void tap_dev(const ui::Tap& t)
{
    if (ui::back_rect().contains(t.x, t.y)) { go(Screen::GameSettings); return; }
    int k = -1;
    for (int i = 0; i < dev_keys(); ++i)
        if (dev_key(i).contains(t.x, t.y)) k = i;
    if (k < 0) return;
    if (k == 0) {
        file_page = 0;
        go(Screen::Resources);
        return;
    }
    if (k == 3) {
        start_play();
        return;
    }
    if (frame::parked()) {
        char path[96];
        canvas_park_path(path, sizeof path);
        if (!frame::unpark(path)) return;
    }
    if (k == 2) {
        walk_error = walk::open(game_dirs[game_sel].data_dir, game_dirs[game_sel].game);
        frame::set_scale(frame::Scale::One);    // the game's screen: 1:1 at the top left
        frame::set_left(true);
        go(Screen::Walk);
        return;
    }
    look_error = look::open(game_dirs[game_sel].data_dir, game_dirs[game_sel].game);
    look_page = 0;
    frame::set_scale(frame::Scale::One);    // the game's screen: always 1:1
    go(Screen::Look);
}

// The Resource Test: the game's .DAX files, a page at a time; one opens
// its blocks
void draw_resources()
{
    ui::clear();
    Pager p{n_files, file_cols() * kFileRows, file_page};
    char title[80];
    snprintf(title, sizeof title, "%s Files  %d/%d", games::short_title(game_dirs[game_sel].game), p.page + 1, p.pages());
    ui::header(title, true);
    for (int i = 0; i < p.per_page && p.first() + i < n_files; ++i) {
        // Every file here is a .DAX: show the name without it, so it fits
        // (an HLIB game's: without its DISKn/ folder)
        char label[library::kNameLen];
        const char* nm = A->files[p.first() + i];
        const char* slash = strrchr(nm, '/');
        strlcpy(label, slash ? slash + 1 : nm, sizeof label);
        const size_t n = strlen(label);
        if (n > 4 && strcasecmp(label + n - 4, ".DAX") == 0) label[n - 4] = 0;
        ui::key(ui::grid_cell(i, file_cols(), kFileRows), label);
    }
    draw_pager_keys(p);
}

void tap_resources(const ui::Tap& t)
{
    if (ui::back_rect().contains(t.x, t.y)) { go(Screen::Dev); return; }
    Pager p{n_files, file_cols() * kFileRows, file_page};
    if (pager_tap(t, p, &file_page)) {
        dirty = true;
        return;
    }
    for (int i = 0; i < p.per_page && p.first() + i < n_files; ++i) {
        if (ui::grid_cell(i, file_cols(), kFileRows).contains(t.x, t.y)) {
            file_sel = p.first() + i;
            open_file(file_sel);
            block_page = 0;
            go(Screen::Blocks);
            return;
        }
    }
}

// ---- Blocks ----------------------------------------------------------------

int block_cols() { return ui::large() ? 5 : 4; }
constexpr int kBlockRows = 4;

void draw_blocks()
{
    ui::clear();
    Pager p{A->index_.count, block_cols() * kBlockRows, block_page};
    char title[80];
    snprintf(title, sizeof title, "%s  %d blocks  %d/%d", A->files[file_sel], A->index_.count, p.page + 1, p.pages());
    ui::header(title, true);
    if (index_status != dax::Status::Ok) {
        ui::text(ui::gap() * 3, ui::header_h() + ui::gap() * 3, dax::status_text(index_status), style::kWarn);
    }
    for (int i = 0; i < p.per_page && p.first() + i < A->index_.count; ++i) {
        const int e = p.first() + i;
        const dax::Entry& en = A->index_.entries[e];
        char label[16], sub[24];
        snprintf(label, sizeof label, "#%u", hl_file ? A->hl[e].id : en.id);
        if (hl_file) {
            const Assets::HlBlock& b = A->hl[e];
            if (b.what == HlColours) snprintf(sub, sizeof sub, "Colours");
            else if (A->is_pic[e] && A->pic_hdr[e].frames > 1) snprintf(sub, sizeof sub, "%dx%d x%d", b.w, b.h, A->pic_hdr[e].frames);
            else if (A->is_pic[e]) snprintf(sub, sizeof sub, "%dx%d", b.w, b.h);
            else snprintf(sub, sizeof sub, "%lu B", (unsigned long)b.len);
        } else if (A->is_font[e]) {
            snprintf(sub, sizeof sub, "Font");
        } else if (A->is_pic[e]) {
            snprintf(sub, sizeof sub, "%dx%d x%d", A->pic_hdr[e].width_px(), A->pic_hdr[e].height, A->pic_hdr[e].frames);
        } else {
            snprintf(sub, sizeof sub, "%u B", en.raw_size);
        }
        ui::key2(ui::grid_cell(i, block_cols(), kBlockRows), label, sub,
                 A->is_pic[e] ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    }
    draw_pager_keys(p);
}

void tap_blocks(const ui::Tap& t)
{
    if (ui::back_rect().contains(t.x, t.y)) {
        close_file();
        go(Screen::Resources);
        return;
    }
    Pager p{A->index_.count, block_cols() * kBlockRows, block_page};
    if (pager_tap(t, p, &block_page)) { dirty = true; return; }
    for (int i = 0; i < p.per_page && p.first() + i < A->index_.count; ++i) {
        if (ui::grid_cell(i, block_cols(), kBlockRows).contains(t.x, t.y)) {
            block_sel = p.first() + i;
            frame_no = 0;
            hex_page = 0;
            go(Screen::View);
            return;
        }
    }
}

// ---- Block view ------------------------------------------------------------

// Keys under the picture: on 320x240 and 480x320 at 1:1. At 1.5x the
// picture fills 480x300 and the picture itself is the control: left third
// = previous, right third = next, middle = back.
bool view_has_keys() { return frame::area().y + frame::area().h + ui::key_h() <= ui::height(); }

ui::Rect view_key(int i)
{
    const ui::Rect a = frame::area();
    const int top = a.y + a.h + 2;
    const int gp = ui::gap();
    const int h = ui::height() - top - gp;
    const int kh = h > ui::key_h() ? ui::key_h() : h;
    const int w = (ui::width() - gp * 4) / 3;
    return {gp + i * (w + gp), ui::height() - kh - gp, w, kh};
}

void view_info(char* out, size_t cap)
{
    const dax::Entry& en = A->index_.entries[block_sel];
    if (hl_file) {
        const Assets::HlBlock& b = A->hl[block_sel];
        const char* nm = strrchr(A->files[file_sel], '/');
        nm = nm ? nm + 1 : A->files[file_sel];
        if (A->is_pic[block_sel])
            snprintf(out, cap, "%s #%u  %s  part %d/%d", nm, b.id, hl_part_info, frame_no + 1, A->pic_hdr[block_sel].frames);
        else
            snprintf(out, cap, "%s #%u  %lu bytes%s", nm, b.id, (unsigned long)b.len, b.what == HlColours ? " (colours)" : "");
    } else if (A->is_font[block_sel]) {
        snprintf(out, cap, "%s #%u  the game's font: %d glyphs of 8x8", A->files[file_sel], en.id, font::kGlyphs);
    } else if (A->is_anim[block_sel] && cur_anim_block == block_sel) {
        const pic::Header& h = A->cur_anim.frame[frame_no];
        snprintf(out, cap, "%s #%u  %dx%d  frame %d/%d  at %u,%u  delay %lu", A->files[file_sel], en.id, h.width_px(),
                 h.height, frame_no + 1, A->cur_anim.frames, h.x_cell, h.y_cell, (unsigned long)A->cur_anim.delay[frame_no]);
    } else if (A->is_pic[block_sel]) {
        const pic::Header& h = A->pic_hdr[block_sel];
        snprintf(out, cap, "%s #%u  %dx%d  frame %d/%d  at %u,%u", A->files[file_sel], en.id, h.width_px(), h.height,
                 frame_no + 1, h.frames, h.x_cell, h.y_cell);
    } else {
        snprintf(out, cap, "%s #%u  %u bytes (%u packed)", A->files[file_sel], en.id, en.raw_size, en.comp_size);
    }
}

int hex_bytes_per_line() { return ui::large() ? 16 : 12; }
int hex_lines()
{
    const int top = ui::header_h() + ui::gap();
    const int bottom = ui::height() - ui::key_h() - ui::gap() * 2;
    return (bottom - top) / 10;
}

void draw_hex()
{
    ui::clear();
    char title[128];
    view_info(title, sizeof title);
    ui::header(title, true);
    const dax::Entry& en = A->index_.entries[block_sel];
    const int per_line = hex_bytes_per_line(), lines = hex_lines();
    const int per_page = per_line * lines;
    const uint32_t size = hl_file ? A->hl[block_sel].len : en.raw_size;
    const int pages = size == 0 ? 1 : static_cast<int>((size + per_page - 1) / per_page);
    if (hex_page >= pages) hex_page = 0;
    const uint32_t from = static_cast<uint32_t>(hex_page) * per_page;
    // (a DAX block unpacked; an HLIB entry as it is stored)
    dax::RleReader r(*src, A->index_, hl_file ? dax::Entry{} : en);
    hlib::EntryReader hr(*src, A->hl[block_sel].pos, hl_file ? A->hl[block_sel].len : 0);
    if (hl_file) hr.skip(from); else r.skip(from);
    const int top = ui::header_h() + ui::gap();
    for (int l = 0; l < lines; ++l) {
        uint8_t b[16];
        const size_t got = hl_file ? hr.read(b, per_line) : r.read(b, per_line);
        if (got == 0) break;
        char line[96];
        int o = snprintf(line, sizeof line, "%04X ", hex_page * per_page + l * per_line);
        for (int i = 0; i < per_line; ++i)
            o += (i < (int)got) ? snprintf(line + o, sizeof line - o, "%02X ", b[i]) : snprintf(line + o, sizeof line - o, "   ");
        for (size_t i = 0; i < got; ++i) line[o++] = (b[i] >= 32 && b[i] < 127) ? static_cast<char>(b[i]) : '.';
        line[o] = 0;
        ui::text(ui::gap(), top + l * 10, line, style::kText, ui::Font::Mono);
    }
    char pg[24];
    snprintf(pg, sizeof pg, "Page %d/%d", hex_page + 1, pages);
    ui::key(ui::bottom_key(0, 3), "< Block");
    ui::key(ui::bottom_key(1, 3), pg, pages > 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    ui::key(ui::bottom_key(2, 3), "Block >");
}

// The font: every glyph in a grid (glyph number = row * 20 + column), then
// some text printed with it
void draw_font_sheet(pic::Canvas& c)
{
    c.clear(0);
    for (int g = 0; g < font::kGlyphs; ++g) {
        const int x = 2 + (g % 20) * 16, y = 2 + (g / 20) * 16;
        c.fill(x - 1, y - 1, 10, 10, 1);
        font::draw_glyph(c, A->cur_font, g, x, y, 15, 1);
    }
    font::draw_text(c, A->cur_font, "THE QUICK BROWN FOX JUMPS OVER", 1, 20, 14, 0);
    font::draw_text(c, A->cur_font, "THE LAZY DOG. 0123456789 !?:,'\"-", 1, 21, 14, 0);
    font::draw_text(c, A->cur_font, "Mixed Case Prints In Capitals", 1, 23, 11, 0);
}

// An HLIB picture (The Dark Queen of Krynn): frame_no = which part, centred.
// VGA parts in 256 colours with the picture's (or the library's) colours
// over the EGA ones; when there's no memory for a byte a pixel, in 16
// colours through the picture's EGA table - what the 16-colour boards will
// draw (queen_facts.md: the EGA install's pictures are exactly that).
// EGA parts (a player's EGA install) in 16 colours.
bool hl_draw()
{
    const Assets::HlBlock& b = A->hl[block_sel];
    hl_part_info[0] = 0;
    // The part, and where its colours are
    uint32_t pp = b.pos, pl = b.len, cp = 0, cl = 0;
    if (b.what == HlPicture) {
        hlib::Library sub;
        if (hlib::open(*src, b.pos, b.len, sub) != hlib::Status::Ok) return false;
        int frame = 0;
        bool found = false;
        hlib::Colours c;
        hlib::Part p;
        for (int k = 0; k < sub.count && !found; ++k) {
            uint32_t ep, el;
            if (!hlib::entry(*src, sub, k, ep, el)) continue;
            if (hlib::read_colours(*src, ep, el, c)) {
                if (!cl) { cp = ep; cl = el; }
                continue;
            }
            if (!hlib::read_part(*src, ep, el, p)) continue;
            if (frame++ == frame_no) { pp = ep; pl = el; found = true; }
        }
        if (!found) return false;
    } else if (A->hl_colours >= 0) {
        cp = A->hl[A->hl_colours].pos;
        cl = A->hl[A->hl_colours].len;
    }
    hlib::Part p;
    if (!hlib::read_part(*src, pp, pl, p)) return false;
    snprintf(hl_part_info, sizeof hl_part_info, "%dx%d kind %02X at %d,%d", p.width(), p.height, p.kind, p.x, p.y);
    hlib::Colours c;
    const bool have_colours = cl && hlib::read_colours(*src, cp, cl, c);
    // 256 colours when it's a VGA part and there's memory for them
    bool vga = !p.ega() && frame::set_depth(8);
    if (!p.ega() && !vga) frame::set_depth(4);
    if (vga)
        for (int i = 16; i < 256; ++i) frame::set_palette(i, pic::Rgb{0, 0, 0});   // (entries it doesn't set: black)
    for (int i = 0; i < 256; ++i) A->hl_ega[i] = static_cast<uint8_t>(i < 16 ? i : 0);
    if (have_colours) {
        uint8_t rgb[3];
        if (c.vga && vga) {
            for (int i = 0; i < c.count; ++i)
                if (hlib::colour_rgb(*src, c, i, rgb)) frame::set_palette(c.first + i, pic::Rgb{rgb[0], rgb[1], rgb[2]});
        } else if (c.vga) {
            uint8_t* t = A->hl_ega + c.first;          // (first + count <= 256: read_colours checks)
            hlib::ega_table(*src, c, t, 256 - c.first);
            // a picture with its own first 16 colours: the EGA screen takes them
            if (c.first == 0)
                for (int i = 0; i < 16 && i < c.count; ++i)
                    if (hlib::colour_rgb(*src, c, i, rgb)) frame::set_palette(i, pic::Rgb{rgb[0], rgb[1], rgb[2]});
        } else if (c.first == 0) {
            for (int i = 0; i < 16; ++i)
                if (hlib::colour_rgb(*src, c, i, rgb)) frame::set_palette(i, pic::Rgb{rgb[0], rgb[1], rgb[2]});
        }
    }
    if (!p.ega() && !vga) strlcat(hl_part_info, " (16 colours)", sizeof hl_part_info);
    pic::Canvas& cv = frame::canvas();
    cv.clear(0);
    if (!p.drawable()) {
        strlcat(hl_part_info, " (not decoded yet)", sizeof hl_part_info);
        return true;
    }
    hlib::Pixels* px = new (std::nothrow) hlib::Pixels(*src, p);
    if (!px) return false;
    bool ok = px->ok();
    const int x0 = (pic::kScreenW - p.width()) / 2, y0 = (pic::kScreenH - p.height) / 2;
    for (int r = 0; ok && r < p.height; ++r) {
        ok = px->row(A->hl_px, A->hl_seen);
        const int y = y0 + r;
        if (!ok || y < 0 || y >= pic::kScreenH) continue;
        for (int x = 0; x < p.width(); ++x) {
            const int sx = x0 + x;
            if (sx < 0 || sx >= pic::kScreenW || !A->hl_seen[x]) continue;
            const uint8_t v = A->hl_px[x];
            cv.set(sx, y, p.ega() || vga ? v : A->hl_ega[v]);
        }
    }
    delete px;
    return ok;
}

// PIC and FINAL files store animation frames as changes from the first one
bool xor_frames()
{
    return strncasecmp(A->files[file_sel], "PIC", 3) == 0 || strncasecmp(A->files[file_sel], "FINAL", 5) == 0;
}

void draw_picture()
{
    frame::set_depth(A->is_vga[block_sel] ? 8 : 4);     // (256 colours need a byte a pixel)
    pic::Canvas& c = frame::canvas();
    c.clear(0);
    const pic::Header& h = A->pic_hdr[block_sel];
    const int x = (pic::kScreenW - h.width_px()) / 2, y = (pic::kScreenH - h.height) / 2;
    bool ok;
    frame::set_ega_palette();
    if (hl_file) {
        ok = hl_draw();
    } else if (A->is_font[block_sel]) {
        ok = font::load(*src, A->index_, A->cur_font);
        if (ok) draw_font_sheet(c);
    } else if (A->is_vga[block_sel]) {
        // Its own palette: entries it doesn't set stay black
        pic::Rgb* pal = A->pal;
        for (int i = 0; i < 256; ++i) pal[i] = pic::Rgb{0, 0, 0};
        dax::RleReader r(*src, A->index_, A->index_.entries[block_sel]);
        uint8_t hdr[pic::kVgaHeaderSize];
        pic::VgaHeader vh;
        ok = r.read(hdr, sizeof hdr) == sizeof hdr && pic::parse_vga_header(hdr, A->index_.entries[block_sel].raw_size, vh) &&
             pic::read_vga_palette(r, vh, pal);
        for (int i = 0; i < 256; ++i) frame::set_palette(i, pal[i]);
        if (ok) {
            dax::RleReader r2(*src, A->index_, A->index_.entries[block_sel]);
            ok = pic::draw_vga(r2, vh, frame_no, c, x, y);
        }
    } else if (A->is_anim[block_sel]) {
        if (cur_anim_block != block_sel) {
            any_anim(A->index_.entries[block_sel], A->cur_anim);
            cur_anim_block = block_sel;
        }
        // Frames keep their positions relative to the first frame
        const pic::Header& f0 = A->cur_anim.frame[0];
        const pic::Header& fh = A->cur_anim.frame[frame_no];
        const int fx = x + (fh.x_cell - f0.x_cell) * 8, fy = y + (fh.y_cell - f0.y_cell) * 8;
        ok = pic::draw_anim(*src, A->index_, A->index_.entries[block_sel], A->cur_anim, frame_no, xor_frames(), c, fx, fy);
    } else {
        dax::RleReader r(*src, A->index_, A->index_.entries[block_sel]);
        r.skip(pic::kHeaderSize);
        ok = pic::draw(r, h, frame_no, c, x, y);
    }
    ui::clear();
    frame::present();

    char info[128];
    view_info(info, sizeof info);
    if (!ok) strlcat(info, "  (data short)", sizeof info);
    const ui::Rect a = frame::area();
    if (view_has_keys()) {
        const ui::Rect k0 = view_key(0);
        if (k0.y - (a.y + a.h) >= ui::line_h(ui::Font::Small) + 4) {
            ui::text(ui::gap(), a.y + a.h + 3, info, style::kTextMuted, ui::Font::Small);
        } else if (show_info) {
            // No room under the picture: a bar over its top
            const int lh = ui::line_h(ui::Font::Small) + 4;
            ui::gfx().fillRect(a.x, a.y, a.w, lh, style::kHeader);
            ui::text(a.x + 2, a.y + 2, info, style::kText, ui::Font::Small);
        }
        ui::key(view_key(0), "< Prev");
        ui::key(view_key(1), "Back");
        ui::key(view_key(2), "Next >");
    } else {
        ui::text(ui::gap(), a.y + a.h + 3, info, style::kTextMuted, ui::Font::Small);
    }
}

void draw_view()
{
    if (!src || block_sel >= A->index_.count) { go(Screen::Blocks); return; }
    if (A->is_pic[block_sel]) draw_picture(); else draw_hex();
}

// Step to the previous / next frame, then block
void step(int dir)
{
    if (A->is_pic[block_sel]) {
        const int nf = frame_no + dir;
        if (nf >= 0 && nf < A->pic_hdr[block_sel].frames) { frame_no = nf; dirty = true; return; }
    }
    const int nb = block_sel + dir;
    if (nb < 0 || nb >= A->index_.count) return;
    block_sel = nb;
    hex_page = 0;
    frame_no = dir < 0 && A->is_pic[nb] ? A->pic_hdr[nb].frames - 1 : 0;
    dirty = true;
}

void back_to_blocks()
{
    block_page = block_sel / (block_cols() * kBlockRows);
    go(Screen::Blocks);
}

void tap_view(const ui::Tap& t)
{
    if (!A->is_pic[block_sel]) {
        if (ui::back_rect().contains(t.x, t.y)) { back_to_blocks(); return; }
        const int k = bottom_hit(t, 3);
        if (k == 0) step(-1);
        if (k == 2) step(1);
        if (k == 1) { ++hex_page; dirty = true; }
        return;
    }
    if (view_has_keys()) {
        if (view_key(0).contains(t.x, t.y)) { step(-1); return; }
        if (view_key(1).contains(t.x, t.y)) { back_to_blocks(); return; }
        if (view_key(2).contains(t.x, t.y)) { step(1); return; }
    }
    const ui::Rect a = frame::area();
    if (!a.contains(t.x, t.y)) return;
    const int third = (t.x - a.x) * 3 / a.w;
    if (third == 0) step(-1);
    else if (third == 2) step(1);
    else if (!view_has_keys()) back_to_blocks();
    else { show_info = !show_info; dirty = true; }
}

// ---- Screen test -----------------------------------------------------------

void draw_look()
{
    if (look_error) {
        ui::clear();
        ui::header("Screen Test", true);
        // The message, wrapped at spaces to the screen width
        const int x = ui::gap() * 3, maxw = ui::width() - x * 2;
        int y = ui::header_h() + ui::gap() * 3;
        const char* s = look_error;
        while (*s) {
            char line[96];
            int n = 0, cut = 0;
            while (s[n] && n < (int)sizeof line - 1) {
                line[n] = s[n];
                line[n + 1] = 0;
                if (ui::text_width(line) > maxw) break;
                if (s[n] == ' ') cut = n;
                ++n;
            }
            if (s[n] && cut > 0) n = cut;
            line[n] = 0;
            ui::text(x, y, line, style::kText);
            y += ui::line_h() + 4;
            s += n;
            while (*s == ' ') ++s;
        }
        return;
    }
    frame::set_ega_palette();
    look::enter(look_page, frame::canvas());
    ui::clear();
    frame::present();
    char info[128];
    snprintf(info, sizeof info, "%d/%d  %s  (%s)", look_page + 1, look::pages(), look::page_name(look_page),
             look::source());
    const ui::Rect a = frame::area();
    if (view_has_keys()) {
        if (view_key(0).y - (a.y + a.h) >= ui::line_h(ui::Font::Small) + 4)
            ui::text(ui::gap(), a.y + a.h + 3, info, style::kTextMuted, ui::Font::Small);
        ui::key(view_key(0), "< Prev", look_page > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key(view_key(1), "Back");
        ui::key(view_key(2), "Next >", look_page + 1 < look::pages() ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    } else {
        ui::text(ui::gap(), a.y + a.h + 3, info, style::kTextMuted, ui::Font::Small);
    }
}

void leave_look()
{
    look::close();
    look_error = nullptr;
    // The game screen is always 1:1 here; back to the viewer's own choice
    frame::set_scale(cfg->scale_15x ? frame::Scale::OneAndHalf : frame::Scale::One);
    go(Screen::Dev);
}

// Pool's title lightning: palette entry `index` shown as `colour` (-1: as
// itself again); the whole canvas again when it changes
int flash_index = -1, flash_colour = -1;
void show_flash(int index, int colour, bool show = true)
{
    if (colour == flash_colour) return;
    if (flash_index >= 0) frame::set_palette(flash_index, pic::kEga[flash_index]);
    flash_colour = colour;
    flash_index = colour >= 0 ? index : -1;
    if (colour >= 0) frame::set_palette(index, pic::kEga[colour]);
    if (show) frame::present();
}

void present(const look::Rows& r)
{
    if (r.y1 > r.y0) frame::present_rows(r.y0, r.y1);
}

void look_step(int dir)
{
    const int np = look_page + dir;
    if (np >= 0 && np < look::pages()) { look_page = np; dirty = true; }
}

void tap_look(const ui::Tap& t)
{
    if (look_error) {
        if (ui::back_rect().contains(t.x, t.y)) leave_look();
        return;
    }
    if (view_has_keys()) {
        if (view_key(0).contains(t.x, t.y)) { look_step(-1); return; }
        if (view_key(1).contains(t.x, t.y)) { leave_look(); return; }
        if (view_key(2).contains(t.x, t.y)) { look_step(1); return; }
    }
    // Taps on the game screen go to the page (title: next picture; text:
    // go on, menu line)
    int cx, cy;
    if (frame::to_canvas(t.x, t.y, cx, cy)) present(look::tap(cx, cy, millis(), frame::canvas()));
}

// ---- Walk test --------------------------------------------------------------

// Controls under the game screen (SPEC section 4). 480x320 (Tom,
// 2026-10-10): under the game screen a movement pad of 3 x 2 (turn left,
// forward, turn right / side-step left, turn around, side-step right) and
// a cursor pad (Up, Left, Select, Right, Down - small words, so they don't
// look like the movement arrows: the highlighted thing on the game screen,
// menus and lists); beside them, under the Companion map, Game (the
// engine's Menu) / Look / Esc stacked (the Play Test: Game / Look only -
// Tom, 2026-10-12: no Esc in the game, Exit Game is in the Game menu). 320x240: one row - the Walk Test's
// 8 keys; the Play Test's 9 slots showing either the movement keys (Side-
// step Left, Turn Left, Forward, Turn Right, Side-step Right, Turn Around,
// Menu Keys, Map, Game) or the cursor keys (Up, Down, Select - two slots
// wide -, Left, Right, Move Keys, Map, Game; Tom, v0.52.0 - Esc moved to
// the Game menu, 2026-10-10 - Game last, the menu's Esc became Exit Game):
// the movement keys while the party can walk (play::walking), the cursor
// keys otherwise; Menu Keys / Move Keys swap them by hand until the game's
// state changes. A fighter moving or aiming by hand (play::fight_pad) gets
// the fight's keys instead: the 8 ways and Select (320x240: a row of 10 in
// the numeric keypad's order, then Game; 480x320: a 3 x 3 pad in the
// movement pad's place). Since 2026-11-06 (Tom) the Settings' Right Hand /
// Left Hand decides the order: walk_key below (the orders above: Left Hand's
// movement and fight rows).
enum WalkKey { kWTurnL, kWStepL, kWFwd, kWStepR, kWTurnR, kWAround, kWArea, kWNext, kWEsc,
               kWUp, kWLeft, kWSel, kWRight, kWDown, kWCursor, kWMove, kWMap,
               // a fight's own keys (Tom, 2026-10-10): the 8 ways (0 north ... 7
               // north-west) and Select, while a fighter moves or aims by hand
               kWD0, kWD1, kWD2, kWD3, kWD4, kWD5, kWD6, kWD7, kWFSel, kWKeys };
constexpr int kWMoveKeys = kWUp;        // the Walk Test has no cursor keys

enum class Row : uint8_t { Walk, Move, Cursor, Fight, Over };
bool pad_fight = false;                 // 480x320: the fight's pad shown in the movement pad's place
bool pad_over = false;                  // ... for an overland's steps (Tom, 2026-11-27: the fight's layout)
// An overland whose keys step - the fight's 8-way pad for them (Tom, 2026-11-27: "We should be able to use the
// Combat movement button layout"; PoolRad's wilderness: its diagonals greyed)
bool over_pad() { return play::move_keys() != play::MoveKeys::Turns && !play::fight_pad(); }
Row row = Row::Walk;                    // what 320x240's row shows

bool comp_on();         // (below: the Companion Views comfort is on)

// 480x320: where the movement pad (or the fight's 3 x 3 pad) starts - the
// left half for Right Hand, the right half for Left Hand (the cursor pad in
// the other half; the Companion and Game / Look stay on the right)
int move_pad_x()
{
    const int gp = ui::gap(), pad_w = (pic::kScreenW - gp * 3) / 2;
    return cfg->left_hand ? gp * 2 + pad_w : gp;
}

ui::Rect walk_key(int k)
{
    const int gp = ui::gap();
    const int top = pic::kScreenH + gp;
    const int h_all = ui::height() - top - gp;
    if (!ui::large()) {
        if (row == Row::Walk) {
            // Row of 8: StepL TurnL Fwd TurnR StepR Around Area Esc (Next Map: menu / panel tap)
            static const int kOrder[kWKeys] = {1, 0, 2, 4, 3, 5, 6, -1, 7, -1, -1, -1, -1, -1, -1, -1, -1,
                                               -1, -1, -1, -1, -1, -1, -1, -1, -1};
            const int i = kOrder[k];
            if (i < 0) return ui::Rect{};
            const int w = (pic::kScreenW - gp * 9) / 8;
            return {gp + i * (w + gp), top, w, h_all};
        }
        // The Play Test's rows (Tom, 2026-11-06: Right Hand / Left Hand - the
        // other keys at the tapping hand's side, so the hand covers less of
        // the game): each row its keys in order from the left with their
        // widths. Left Hand's cursor row is Right Hand's mirrored; the
        // movement and fight rows keep the arrows' order and put Game / Map /
        // Menu Keys at the other end.
        constexpr int kMaxSeg = 11;
        int keys[kMaxSeg], ws[kMaxSeg], n = 0;
        auto add = [&](int key, int w) { keys[n] = key; ws[n] = w; ++n; };
        const bool left = cfg->left_hand;
        if (row == Row::Fight || row == Row::Over) {
            // The numeric keypad's order: 7 8 9 4 Select 6 1 2 3 (an overland: Menu Keys in Select's place)
            static const int kPad[9] = {kWD7, kWD0, kWD1, kWD6, kWFSel, kWD2, kWD5, kWD4, kWD3};
            // Companion Views (Tom, 2026-11-01): a Map key for the battlefield.
            // The arrows narrow; Select, Map and Game just wide enough for
            // their words (the small font: "Select" 36 px, "Game" 24)
            const bool map = comp_on() || row == Row::Over;
            const int sel_w = map ? 42 : 52, map_w = map ? 26 : 0, gaps = gp * (map ? 12 : 11);
            const int dw = (pic::kScreenW - gaps - sel_w - map_w - (map ? 30 : 40)) / 8;
            const int game_w = pic::kScreenW - gaps - sel_w - map_w - dw * 8;
            if (!left) { add(kWArea, game_w); if (map) add(kWMap, map_w); }
            for (int key : kPad) add(key == kWFSel && row == Row::Over ? kWCursor : key, key == kWFSel ? sel_w : dw);
            if (left) { if (map) add(kWMap, map_w); add(kWArea, game_w); }
        } else {
            const int w = (pic::kScreenW - gp * 10) / 9;
            if (row == Row::Move) {
                // Side-step Left, Turn Left, Forward, Turn Right, Side-step Right, Turn Around
                static const int kArrows[6] = {kWStepL, kWTurnL, kWFwd, kWTurnR, kWStepR, kWAround};
                if (!left) { add(kWArea, w); add(kWMap, w); add(kWCursor, w); }
                for (int key : kArrows) add(key, w);
                if (left) { add(kWCursor, w); add(kWMap, w); add(kWArea, w); }
            } else {
                // Right Hand: Game Map Move-Keys Up Down Left Right Select. Select
                // (Tom, v0.66.1) gives 8 px so each direction key is 2 wider
                // ("Right" fits); its text still fits the rest
                constexpr int kGive = 8, kEach = kGive / 4;
                const int dw = w + kEach, sw = w * 2 + gp - kGive;
                static const int kOrder[8] = {kWArea, kWMap, kWMove, kWUp, kWDown, kWLeft, kWRight, kWSel};
                for (int j = 0; j < 8; ++j) {
                    const int key = kOrder[left ? 7 - j : j];
                    add(key, key == kWSel ? sw : key >= kWUp && key <= kWDown ? dw : w);
                }
            }
        }
        int x = gp;
        for (int j = 0; j < n; ++j) {
            if (keys[j] == k) return {x, top, ws[j], h_all};
            x += ws[j] + gp;
        }
        return ui::Rect{};
    }
    if (k == kWCursor || k == kWMove || k == kWMap) return ui::Rect{};
    const int pad_w = (pic::kScreenW - gp * 3) / 2;
    const int kw = (pad_w - gp * 2) / 3;
    const int mh = (h_all - gp) / 2;                    // the movement pad: 2 rows
    // A fight's pad in the movement pad's place: 3 x 3, Select in the middle
    // (the numeric keypad: 7 8 9 / 4 5 6 / 1 2 3)
    const bool fight_key = k >= kWD0 && k <= kWFSel;
    const bool pad = pad_fight || pad_over;
    if (fight_key != pad && (fight_key || k <= kWAround)) return ui::Rect{};
    if (k == kWFSel && pad_over) return ui::Rect{};     // (an overland: no Select in the pad's middle)
    if (fight_key) {
        static const int kCol[9] = {1, 2, 2, 2, 1, 0, 0, 0, 1}, kRow[9] = {0, 0, 1, 2, 2, 2, 1, 0, 1};
        const int fh = (h_all - gp * 2) / 3;
        return ui::Rect{move_pad_x() + kCol[k - kWD0] * (kw + gp), top + kRow[k - kWD0] * (fh + gp), kw, fh};
    }
    const int ch = (h_all - gp * 2) / 3;                // the cursor pad: 3 rows
    const int mx0 = move_pad_x();                       // Right Hand: the movement pad left, the cursor pad right
    auto move = [&](int col, int r) { return ui::Rect{mx0 + col * (kw + gp), top + r * (mh + gp), kw, mh}; };
    const int cx0 = mx0 == gp ? gp * 2 + pad_w : gp;
    auto cur = [&](int col, int r) { return ui::Rect{cx0 + col * (kw + gp), top + r * (ch + gp), kw, ch}; };
    const int sx = pic::kScreenW + gp, sw = ui::width() - sx - gp;
    // The Play Test: Game and Look only, each half the height - no Esc (Tom,
    // 2026-10-12: a stray tap left the game; Exit Game is in the Game menu).
    // The Walk Test (a Dev Tool) keeps its Esc.
    const bool play_side = screen == Screen::Play;
    const int sh = play_side ? (h_all - gp) / 2 : ch;
    auto side = [&](int r) { return ui::Rect{sx, top + r * (sh + gp), sw, sh}; };
    switch (k) {
    case kWTurnL:  return move(0, 0);
    case kWFwd:    return move(1, 0);
    case kWTurnR:  return move(2, 0);
    case kWStepL:  return move(0, 1);
    case kWAround: return move(1, 1);
    case kWStepR:  return move(2, 1);
    case kWUp:     return cur(1, 0);
    case kWLeft:   return cur(0, 1);
    case kWSel:    return cur(1, 1);
    case kWRight:  return cur(2, 1);
    case kWDown:   return cur(1, 2);
    case kWArea:   return side(0);
    case kWNext:   return side(1);
    case kWEsc:    return play_side ? ui::Rect{} : side(2);
    }
    return ui::Rect{};
}

// Where the Companion strip draws the map (480x320)
constexpr int kCompCell = 9, kCompMapY = 30, kCompPlayMapY = 2;   // (the Walk Test's map under its two lines)

// The map's one legend line (Tom, 2026-11-10 / 14): the colours' words in their colours
void draw_map_legend(lgfx::LovyanGFX& g, int x, int y, bool places = false)
{
    g.setFont(&fonts::Font0);
    g.setTextDatum(lgfx::textdatum_t::top_left);
    // (Tom, 2026-11-14: the words alone, in their colours)
    if (places) {
        // (PoolRad's wilderness: no doors there - its places instead)
        g.setTextColor(style::kPlace);
        g.drawString("Place", x, y);
        return;
    }
    // (no words for the doors - Tom, 2026-11-27: the symbols say it, gold is every door's colour)
}
int comp_map_x() { return pic::kScreenW + (ui::width() - pic::kScreenW - kCompCell * geo::kSize) / 2; }

// What the Companion strip shows: the Walk Test's or the Play Test's party
struct MapSource {
    const geo::Map* (*map)();
    int (*x)();
    int (*y)();
    int (*dir)();
    void (*describe)(char*, char*, int);
    bool teleport;      // a tap on a square moves the party there (Walk Test)
    bool (*place)(int, int);    // a place on that square (null: none)
    bool (*walked)(int, int, int);  // that side is a secret door (play::map_secret; null: none)
    bool (*arch)(int, int, int) = nullptr;     // that side is an archway (play::map_arch; null: none)
};
bool walk_any_side(int, int, int) { return true; }    // (the Walk Test: every secret door shown, as before)
const MapSource kWalkMap{walk::map, walk::pos_x, walk::pos_y, walk::dir, walk::describe, true, nullptr, walk_any_side};
const MapSource kPlayMap{play::map, play::pos_x, play::pos_y, play::dir, play::describe, false, play::map_place,
                         play::map_secret, play::map_arch};

// Any place on the map now shown (the legend's "Place")
bool map_has_places(const MapSource& ms)
{
    if (!ms.place) return false;
    for (int y = 0; y < geo::kSize; ++y)
        for (int x = 0; x < geo::kSize; ++x)
            if (ms.place(x, y)) return true;
    return false;
}

// 320x240's Play Test row: the movement keys while the party can walk, the
// cursor keys otherwise; row_flip: Cursor / Move swapped them by hand
// (until play::walking() changes)
bool row_flip = false, row_walking = false;

// 320x240's Map key (v0.52.0): the Companion's map over the game screen
// until the next tap; the game waits meanwhile
bool map_shown = false;

// The keys beside the map (480x320) / at the row's end: Area or Game,
// Next Map or Look, Esc (the strip is redrawn with the map)
const char* side_keys[2] = {"Area", "Next Map"};
void redraw_side_keys()
{
    // 320x240's row: the small text of the other keys (Tom, v0.66.1)
    auto side = [](const ui::Rect& r, const char* s, ui::KeyStyle st = ui::KeyStyle::Normal) {
        if (ui::large()) ui::key(r, s, st);
        else ui::key_small(r, s, st);
    };
    side(walk_key(kWArea), side_keys[0]);
    if (ui::large()) ui::key(walk_key(kWNext), side_keys[1]);
    if (walk_key(kWEsc).w > 0) side(walk_key(kWEsc), "Esc");
    if (walk_key(kWMap).w > 0) side(walk_key(kWMap), "Map", map_shown ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
}

void draw_map_grid(lgfx::LovyanGFX& g, const geo::Map& map, const MapSource& ms, int mx, int my, int cell);

// The Gold Box Companion strip (480x320): the whole map, the party arrow
void draw_companion(const MapSource& ms = kWalkMap)
{
    if (!ui::large()) return;
    LGFX& g = ui::gfx();
    const int x0 = pic::kScreenW, w = ui::width() - x0;
    ui::clear_area({x0, 0, w, ui::height()});
    g.drawFastVLine(x0, 0, ui::height(), style::kKeyEdge);
    // The Walk Test (a Dev Tool): where the party is, for troubleshooting.
    // The game: the map at the top, one legend line (Tom, 2026-11-10: no
    // area / script / map lines, no "Gold: door" or "Tap:Party")
    if (ms.teleport) {
        char l1[48], l2[48];
        ms.describe(l1, l2, sizeof l1);
        ui::text(x0 + 6, 2, l1, style::kTextMuted, ui::Font::Small);
        ui::text(x0 + 6, 2 + ui::line_h(ui::Font::Small), l2, style::kTextMuted, ui::Font::Small);
    }
    const geo::Map* m = ms.map();
    if (!m) {
        redraw_side_keys();
        return;
    }
    const int cell = kCompCell, my = ms.teleport ? kCompMapY : kCompPlayMapY;
    draw_map_grid(g, *m, ms, comp_map_x(), my, cell);
    const int ly = my + cell * geo::kSize + 3;
    if (ms.teleport) ui::text(x0 + 6, ly, "Tap a square to go there", style::kTextMuted, ui::Font::Small);
    else draw_map_legend(g, x0 + 6, ly, map_has_places(ms));
    redraw_side_keys();
}

// The map's walls and doors, the party a triangle pointing the way it faces.
// Black behind (Tom, 2026-10-10: the best contrast); walls a pixel wide,
// doors a 3-pixel band on the wall line a quarter short at each end, so the
// wall shows there (Tom, v0.84.0 / 2026-11-27: a door in a wall; a one-way
// door half of one and an arrow, an archway an opening with serifs); drawn after the walls
// so a neighbour's wall doesn't cover them. A secret door (a passage drawn
// as the area's ordinary wall - the data has no mark of its own; SPEC 12)
// is the maps' S on the wall line. The party: bright green (Tom).
// The secret door's S (5 x 7; the wall line through its middle)
constexpr uint8_t kSecretS[7] = {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E};

void draw_map_grid(lgfx::LovyanGFX& g, const geo::Map& map, const MapSource& ms, int mx, int my, int cell)
{
    const geo::Map* m = &map;
    const int span = cell * geo::kSize + 1;
    const uint16_t plain = geo::plain_walls(map);
    g.fillRect(mx, my, span, span, style::kBackground);
    auto clip_fill = [&](int rx, int ry, int rw, int rh, uint16_t col) {
        if (rx < mx) { rw -= mx - rx; rx = mx; }
        if (ry < my) { rh -= my - ry; ry = my; }
        if (rx + rw > mx + span) rw = mx + span - rx;
        if (ry + rh > my + span) rh = my + span - ry;
        if (rw > 0 && rh > 0) g.fillRect(rx, ry, rw, rh, col);
    };
    for (int pass = 0; pass < 2; ++pass)
        for (int y = 0; y < geo::kSize; ++y)
            for (int x = 0; x < geo::kSize; ++x) {
                const int sx = mx + x * cell, sy = my + y * cell;
                for (int d = 0; d < 8; d += 2) {
                    const int w = geo::wall(*m, x, y, d);
                    if (!w) continue;
                    const int door = geo::door(*m, x, y, d);
                    if ((door != 0) != (pass == 1)) continue;
                    const bool across = d == 0 || d == 4;           // a wall along x
                    const int lx = d == 2 ? sx + cell : sx, ly = d == 4 ? sy + cell : sy;
                    // The wall line (under a door too: its ends show)
                    if (across) g.drawFastHLine(lx, ly, cell + 1, style::kText);
                    else g.drawFastVLine(lx, ly, cell + 1, style::kText);
                    if (!door) continue;
                    // (the map look, Tom 2026-11-27: every door leaves a little wall at each end)
                    const int q = cell / 4, n = cell - 2 * q + 1;
                    if (ms.arch && ms.arch(x, y, d)) {
                        // An archway (Tom, 2026-11-27): an opening in the wall line, a serif across the line
                        // where each piece of wall ends, a pixel of wall clear of the corner; too small for that,
                        // a plain opening
                        const int a = (cell + 3) / 4, gap = cell - 2 * a + 1;
                        if (a < 3 || gap < 2) {
                            if (across) clip_fill(lx + q, ly, n, 1, style::kBackground);
                            else clip_fill(lx, ly + q, 1, n, style::kBackground);
                        } else if (across) {
                            clip_fill(lx + a, ly, gap, 1, style::kBackground);
                            clip_fill(lx + a - 1, ly - 1, 1, 3, style::kText);
                            clip_fill(lx + a + gap, ly - 1, 1, 3, style::kText);
                        } else {
                            clip_fill(lx, ly + a, 1, gap, style::kBackground);
                            clip_fill(lx - 1, ly + a - 1, 3, 1, style::kText);
                            clip_fill(lx - 1, ly + a + gap, 3, 1, style::kText);
                        }
                        continue;
                    }
                    // A one-way door (Tom, 2026-11-27): passable from this square, the same wall solid from the
                    // next - half a door on this side, an arrow into the next square pointing away from the wall
                    const int nx = x + geo::dx(d), ny = y + geo::dy(d), back = (d + 4) & 7;
                    const bool oneway = nx >= 0 && ny >= 0 && nx < geo::kSize && ny < geo::kSize &&
                                        geo::wall(*m, nx, ny, back) && !geo::door(*m, nx, ny, back);
                    const int here = d == 0 || d == 6 ? 1 : -1;     // (this square below / right of the line: +1)
                    auto arrow = [&]() {
                        if (!oneway || cell < 7) return;
                        const int len = cell / 2 > 3 ? cell / 2 : 3, mid = cell / 2, out = -here;
                        for (int k = 0; k < len; ++k) {
                            const int t = 2 + k;
                            if (across) clip_fill(lx + mid, ly + out * t, 1, 1, style::kGold);
                            else clip_fill(lx + out * t, ly + mid, 1, 1, style::kGold);
                        }
                        for (int k = 1; k <= 2; ++k) {
                            const int t = 1 + len - k;
                            if (across) {
                                clip_fill(lx + mid - k, ly + out * t, 1, 1, style::kGold);
                                clip_fill(lx + mid + k, ly + out * t, 1, 1, style::kGold);
                            } else {
                                clip_fill(lx + out * t, ly + mid - k, 1, 1, style::kGold);
                                clip_fill(lx + out * t, ly + mid + k, 1, 1, style::kGold);
                            }
                        }
                    };
                    if (door == 1 && (plain >> w & 1)) {
                        // Drawn as the area's wall: a secret door only where the square's step script lets
                        // the party through (play::map_secret - the kobold caves' rock, Tom 2026-11-22)
                        if (!ms.walked || !ms.walked(x, y, d)) continue;
                        // A secret door: the S across the middle of the line, turned on a wall running up
                        // and down (Tom, 2026-11-27)
                        for (int r = 0; r < 7; ++r)
                            for (int c = 0; c < 5; ++c)
                                if (kSecretS[r] >> (4 - c) & 1) {
                                    if (across) clip_fill(lx + cell / 2 - 2 + c, ly - 3 + r, 1, 1, style::kCyan);
                                    else clip_fill(lx - 3 + (6 - r), ly + cell / 2 - 2 + c, 1, 1, style::kCyan);
                                }
                        arrow();
                        continue;
                    }
                    // A door: 3 pixels across the wall line, a little wall left at each end (locked: red -
                    // codes 2 and 3 alike, Tom); a one-way door the half on this square's side
                    const uint16_t col = door == 1 ? style::kGold : style::kWarn;
                    if (oneway) {
                        if (across) clip_fill(lx + q, here > 0 ? ly : ly - 1, n, 2, col);
                        else clip_fill(here > 0 ? lx : lx - 1, ly + q, 2, n, col);
                        arrow();
                    } else if (across) clip_fill(lx + q, ly - 1, n, 3, col);
                    else clip_fill(lx - 1, ly + q, 3, n, col);
                }
            }
    // The places (PoolRad's wilderness): a square in the middle of theirs
    if (ms.place) {
        const int ps = cell / 2 > 2 ? cell / 2 : 2;
        for (int y = 0; y < geo::kSize; ++y)
            for (int x = 0; x < geo::kSize; ++x)
                if (ms.place(x, y))
                    g.fillRect(mx + x * cell + (cell - ps + 1) / 2, my + y * cell + (cell - ps + 1) / 2, ps, ps,
                               style::kPlace);
    }
    // The party: an arrowhead the way it faces, fitted between the square's walls a pixel clear of each
    // (Tom, 2026-11-27: balanced every way round) - its tip two pixels wide where the room across is even
    {
        const int sx = mx + ms.x() * cell, sy = my + ms.y() * cell;
        const int dir = ms.dir(), fx = geo::dx(dir), fy = geo::dy(dir);
        const int na = cell - 1, np = cell - 1, len = na - 2, base = np % 2 == 0 ? 2 : 1;
        for (int i = 0; i < len; ++i) {
            int wd = base + 2 * (i / 2);
            if (wd > np - 2) wd = np - 2;
            if (wd < 1) wd = 1;
            const int a = 1 + (np - wd) / 2, along = (fx > 0 || fy > 0) ? na - 1 - i : 2 + i;
            if (fx) g.drawFastVLine(sx + along, sy + a, wd, style::kParty);
            else g.drawFastHLine(sx + a, sy + along, wd, style::kParty);
        }
    }
}

bool draw_battle_page();    // (below: in a fight, Companion Views on - the battlefield instead)

// 320x240's Map key: the map over the game screen, what the 480x320
// Companion strip shows beside it
void map_page_party(int x, int w);
bool comp_on();
void draw_map_page()
{
    if (draw_battle_page()) return;
    LGFX& g = ui::gfx();
    g.fillRect(0, 0, pic::kScreenW, pic::kScreenH, style::kBackground);     // (black: the map's)
    // (Tom, 2026-11-14, from the mockups: the map in the corner at 11 px a
    // square, its legend under it, the party beside it - the panel's own
    // rows, icons and all - with Companion Views on; no "tap to go back")
    const int cell = 11, mx = 0, my = 0, side = mx + cell * geo::kSize + 3;
    const geo::Map* m = kPlayMap.map();
    if (m) {
        draw_map_grid(g, *m, kPlayMap, mx, my, cell);
        draw_map_legend(g, 2, my + cell * geo::kSize + 2, map_has_places(kPlayMap));
    } else {
        wrap_text(4, 4, side - 8, "No map here.", ui::Font::Normal, style::kText, true);
    }
    if (comp_on()) map_page_party(side, pic::kScreenW - side);
}

play::MoveKeys pad_look = play::MoveKeys::Turns;   // (the movement keys as last drawn)
void draw_walk_keys(const char* side_label, const char* area_label, bool cursor)
{
    side_keys[0] = area_label;
    side_keys[1] = side_label;
    pad_fight = cursor && play::fight_pad();
    pad_over = cursor && ui::large() && over_pad();
    if (ui::large()) {
        // (the movement pad's place: its keys or the fight's - cleared first)
        const int gp = ui::gap();
        ui::clear_area({move_pad_x() - gp, pic::kScreenH, (pic::kScreenW - gp * 3) / 2 + gp * 2, ui::height() - pic::kScreenH});
    }
    if (!ui::large()) {
        // The row: cleared first (it changes between the movement and cursor keys)
        row = !cursor ? Row::Walk
              : pad_fight ? Row::Fight
              : play::walking() == row_flip ? Row::Cursor : over_pad() ? Row::Over : Row::Move;
        // (v0.64.0: the keys forgotten too - the movement row's Forward key, under the cursor row's
        // Select, took Select's tap ring: a small key's ghost on it)
        ui::clear_area({0, pic::kScreenH, pic::kScreenW, ui::height() - pic::kScreenH});
    }
    if (pad_fight) {
        for (int k = kWD0; k <= kWD7; ++k) ui::key_compass(walk_key(k), k - kWD0);
        ui::key_small(walk_key(kWFSel), "Select");
    } else if (pad_over || row == Row::Over) {
        // (an overland's steps: every way the game has a key for - PoolRad's wilderness the four arrows)
        pad_look = play::move_keys();
        for (int k = kWD0; k <= kWD7; ++k)
            ui::key_compass(walk_key(k), k - kWD0,
                            pad_look == play::MoveKeys::Steps4 && (k - kWD0) & 1 ? ui::KeyStyle::Dim : ui::KeyStyle::Normal);
    } else if (row != Row::Cursor || ui::large()) {
        // (an overland's keys as they act there - Tom, 2026-11-22: PoolRad's turn keys greyed, Turn
        // Around a down arrow; Champions' / the Dark Queen's turn keys their diagonal steps)
        pad_look = play::move_keys();
        if (pad_look == play::MoveKeys::Turns) {
            ui::key_arrow(walk_key(kWTurnL), ui::Arrow::TurnLeft);
            ui::key_arrow(walk_key(kWTurnR), ui::Arrow::TurnRight);
        } else if (pad_look == play::MoveKeys::Steps4) {
            ui::key_arrow(walk_key(kWTurnL), ui::Arrow::TurnLeft, ui::KeyStyle::Dim);
            ui::key_arrow(walk_key(kWTurnR), ui::Arrow::TurnRight, ui::KeyStyle::Dim);
        } else {
            ui::key_compass(walk_key(kWTurnL), 7);
            ui::key_compass(walk_key(kWTurnR), 1);
        }
        ui::key_arrow(walk_key(kWStepL), ui::Arrow::Left);
        ui::key_arrow(walk_key(kWFwd), ui::Arrow::Forward);
        ui::key_arrow(walk_key(kWStepR), ui::Arrow::Right);
        ui::key_arrow(walk_key(kWAround), pad_look == play::MoveKeys::Turns ? ui::Arrow::TurnAround : ui::Arrow::Back);
    }
    if (cursor && (ui::large() || row == Row::Cursor) && row != Row::Fight) {
        ui::key_small(walk_key(kWUp), "Up");
        ui::key_small(walk_key(kWLeft), "Left");
        ui::key_small(walk_key(kWSel), "Select");
        ui::key_small(walk_key(kWRight), "Right");
        ui::key_small(walk_key(kWDown), "Down");
    }
    if (!ui::large() && (row == Row::Move || row == Row::Over)) ui::key_small(walk_key(kWCursor), "Menu\nKeys");
    if (!ui::large() && row == Row::Cursor) ui::key_small(walk_key(kWMove), "Move\nKeys");
    redraw_side_keys();
}

void leave_walk()
{
    walk::close();
    walk_error = nullptr;
    frame::set_left(false);
    frame::set_scale(cfg->scale_15x ? frame::Scale::OneAndHalf : frame::Scale::One);
    go(Screen::Dev);
}

void draw_walk()
{
    if (walk_error) {
        ui::clear();
        ui::header("Walk Test", true);
        int y = ui::header_h() + ui::gap() * 3;
        wrap_text(ui::gap() * 3, y, ui::width() - ui::gap() * 6, walk_error, ui::Font::Normal, style::kText, true);
        return;
    }
    frame::set_ega_palette();
    walk::draw(frame::canvas());
    ui::clear();
    frame::present();
    draw_walk_keys("Next Map", "Area", false);
    draw_companion();
}

void tap_walk(const ui::Tap& t)
{
    if (walk_error) {
        if (ui::back_rect().contains(t.x, t.y)) leave_walk();
        return;
    }
    static const walk::Act kActs[kWMoveKeys] = {walk::Act::TurnLeft, walk::Act::StepLeft, walk::Act::Forward,
                                            walk::Act::StepRight, walk::Act::TurnRight, walk::Act::TurnAround,
                                            walk::Act::Area, walk::Act::NextMap, walk::Act::Forward};
    for (int k = 0; k < kWMoveKeys; ++k) {
        const ui::Rect r = walk_key(k);
        if (r.w == 0 || !r.contains(t.x, t.y)) continue;
        if (k == kWEsc) { leave_walk(); return; }
        walk::act(kActs[k], frame::canvas());
        frame::present();
        if (k == kWNext || k == kWArea || ui::large()) draw_companion();
        return;
    }
    if (ui::large() && t.x >= comp_map_x() && t.y >= kCompMapY && t.x < comp_map_x() + kCompCell * geo::kSize &&
        t.y < kCompMapY + kCompCell * geo::kSize) {
        walk::teleport((t.x - comp_map_x()) / kCompCell, (t.y - kCompMapY) / kCompCell);
        walk::draw(frame::canvas());
        frame::present();
        draw_companion();
        return;
    }
    int cx, cy;
    if (frame::to_canvas(t.x, t.y, cx, cy) && walk::tap(cx, cy, frame::canvas())) {
        frame::present();
        draw_companion();
    }
}

// ---- Play test --------------------------------------------------------------
// A new game run by the game's own scripts. The same controls as the Walk
// Test; 480x320's side column has Look in place of Next Map (320x240: Look
// is on the game's menu line).

int play_last_x = -1, play_last_y = -1, play_last_dir = -1;
const geo::Map* play_last_map = nullptr;

// The keyboard for the game's questions (INPUT NUMBER / STRING). 320x240:
// the letters over the top of the game screen (the text window and the
// menu line, where the typing shows, stay in sight), Del / Space / Enter
// under it. 480x320: the letters under the game screen, Del / Space /
// Enter in the Companion strip.
constexpr char kKbChars[] = "1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM'.?";
constexpr int  kKbCols = 10, kKbRows = 4, kKbKeys = kKbCols * kKbRows;
enum KbAction { kKbDel = kKbKeys, kKbSpace, kKbEnter, kKbAll };
bool kb_shown = false;

ui::Rect kb_key(int k)
{
    const int gp = 2;
    if (k < kKbKeys) {
        const int col = k % kKbCols, row = k / kKbCols;
        const int x0 = 0, w = ui::large() ? ui::width() : pic::kScreenW;
        const int y0 = ui::large() ? pic::kScreenH : 0;
        const int h = ui::large() ? ui::height() - pic::kScreenH : text::kTextArea.y0 * 8;
        const int kw = (w - gp) / kKbCols, kh = (h - gp) / kKbRows;
        return {x0 + gp + col * kw, y0 + gp + row * kh, kw - gp, kh - gp};
    }
    const int i = k - kKbKeys;
    if (ui::large()) {
        const int x0 = pic::kScreenW, w = ui::width() - x0, h = pic::kScreenH / 3;
        return {x0 + gp, gp + i * h, w - gp * 2, h - gp * 2};
    }
    const int top = pic::kScreenH + gp, w = pic::kScreenW / 3;
    return {gp + i * w, top, w - gp * 2, ui::height() - top - gp};
}

bool kb_usable(int k, play::Input in)
{
    if (in != play::Input::Number) return true;
    return k >= kKbKeys ? k != kKbSpace : (kKbChars[k] >= '0' && kKbChars[k] <= '9');
}

void draw_keyboard()
{
    LGFX& g = ui::gfx();
    const play::Input in = play::input();
    // (the keys that were there forgotten: the tap ring goes on the keyboard's keys only)
    if (ui::large()) {
        ui::clear_area({0, pic::kScreenH, ui::width(), ui::height() - pic::kScreenH});
        ui::clear_area({pic::kScreenW, 0, ui::width() - pic::kScreenW, pic::kScreenH});
    } else {
        ui::clear_area({0, 0, pic::kScreenW, text::kTextArea.y0 * 8});
        ui::clear_area({0, pic::kScreenH, ui::width(), ui::height() - pic::kScreenH});
    }
    for (int k = 0; k < kKbAll; ++k) {
        char label[2] = {k < kKbKeys ? kKbChars[k] : '\0', '\0'};
        const char* l = k < kKbKeys ? label : k == kKbDel ? "Del" : k == kKbSpace ? "Space" : "Enter";
        ui::key(kb_key(k), l, kb_usable(k, in) ? (k == kKbEnter ? ui::KeyStyle::Lit : ui::KeyStyle::Normal)
                                               : ui::KeyStyle::Dim);
    }
}

bool tap_keyboard(const ui::Tap& t)
{
    const play::Input in = play::input();
    for (int k = 0; k < kKbAll; ++k) {
        if (!kb_key(k).contains(t.x, t.y)) continue;
        if (!kb_usable(k, in)) return true;
        const char c = k < kKbKeys ? kKbChars[k] : k == kKbDel ? '\b' : k == kKbSpace ? ' ' : '\n';
        play::input_key(c, frame::canvas());
        return true;
    }
    return true;     // the keyboard takes every tap while it is up
}

// ---- The engine's Menu (Play Test) ----------------------------------------
// Tom (2026-10-09): the Menu key (where the Walk Test has Area) opens the
// engine's own screen, tabbed along the top: Journal (the entries and
// tavern tales the game has mentioned so far - tap one to read it) and
// Journal PDF (the book). More tabs as the engine grows. Back to Game at
// the bottom.



ui::Rect journal_area();
bool open_journal(char kind, int number);
bool open_book();

int menu_row_h() { return ui::line_h(ui::Font::Normal) + ui::gap() * 2; }
int menu_rows() { return journal_area().h / menu_row_h(); }
int menu_pages()
{
    const int n = play::journal_seen_count(), r = menu_rows();
    return r > 0 && n > 0 ? (n + r - 1) / r : 1;
}

void open_menu()
{
    from_menu = true;
    page = Page::Top;
    page_pg = 0;
    menu_note[0] = 0;
    go(Screen::GameMenu);
}

void leave_menu()
{
    if (frame::parked()) {
        // (the Logs / the book left the game screen on the card and there was
        // no memory to bring it back then: again now - the game can't draw
        // without it)
        char path[96];
        canvas_park_path(path, sizeof path);
        if (!frame::unpark(path)) {
            strlcpy(menu_note, "Not enough memory for the game screen just now. Try Back to Game again.",
                    sizeof menu_note);
            go(Screen::GameMenu);
            return;
        }
    }
    from_menu = false;
    go(Screen::Play);
}

void close_book();
void leave_play();

// The Game menu's Exit Game: out of the Play Test (no question - the UI
// rules; the game is saved in camp, as the originals)
void menu_esc()
{
    close_book();
    from_menu = false;
    leave_play();
}

// The Sounds tab: the game's sound effects to hear, Tandy or PC speaker
// (the Settings choice; Tom: to compare them)
struct SoundKey {
    uint8_t     id;
    const char* name;
};
constexpr SoundKey kSoundKeys[] = {
    {0x0A, "Step"},  {0x07, "Hit"},       {0x09, "Miss"},      {0x0C, "Missile"},
    {0x06, "Sling"}, {0x02, "Spell"},     {0x03, "Magic Hit"}, {0x04, "Magic Stars"},
    {0x0B, "Fireball"}, {0x08, "Lightning"}, {0x05, "Death"}, {0x0D, "Title"},
};
constexpr int kSoundKeyCount = sizeof kSoundKeys / sizeof kSoundKeys[0];

void draw_volume(const ui::Rect& r);
bool tap_volume(const ui::Rect& r, int x);
void draw_game_sound(const ui::Rect& r);
void tap_game_sound(const ui::Rect& r);

// i < 0: the top row - -1 Game Sound, -3 AdLib Music (a key each), -2
// Volume + Mute (two keys' width)
ui::Rect sound_key(int i)
{
    const ui::Rect a = journal_area();
    const int gp = ui::gap(), cols = 4, rows = kSoundKeyCount / cols + 1;
    const int w = (a.w - gp * (cols + 1)) / cols, h = (a.h - gp * (rows + 1)) / rows;
    // (the top row: three equal keys on 480x320; on 320x240 Volume half the
    // row - its - / + and the percentage need it)
    const int w3 = ui::large() ? (a.w - gp * 4) / 3 : w;
    if (i == -1) return {a.x + gp, a.y + gp, w3, h};
    if (i == -3) return {a.x + gp * 2 + w3, a.y + gp, w3, h};
    if (i == -2) return {a.x + gp * 3 + w3 * 2, a.y + gp, a.w - gp * 4 - w3 * 2, h};
    return {a.x + gp + (i % cols) * (w + gp), a.y + gp + (i / cols + 1) * (h + gp), w, h};
}

void draw_sounds()
{
    draw_game_sound(sound_key(-1));
    draw_volume(sound_key(-2));
    ui::key2(sound_key(-3), "AdLib Music", cfg->music_off ? "Off" : "On", cfg->music_off ? ui::KeyStyle::Normal : ui::KeyStyle::Lit);
    // (the effects to hear: the game's own driver plays them - in a game only)
    for (int i = 0; in_game_menu() && i < kSoundKeyCount; ++i) ui::key(sound_key(i), kSoundKeys[i].name);
    if (!in_game_menu()) {
        const ui::Rect k = sound_key(0);
        wrap_text(k.x + ui::gap(), k.y + ui::gap(), journal_area().w - ui::gap() * 4,
                  "In a game this page also plays each of its sound effects.", ui::Font::Small, style::kTextMuted, true);
    }
}

void tap_sounds(const ui::Tap& t)
{
    if (sound_key(-3).contains(t.x, t.y)) {
        cfg->music_off = !cfg->music_off;
        play::set_music(!cfg->music_off);
        settings_save(*cfg);
        ui::key2(sound_key(-3), "AdLib Music", cfg->music_off ? "Off" : "On", cfg->music_off ? ui::KeyStyle::Normal : ui::KeyStyle::Lit);
        return;
    }
    if (sound_key(-2).contains(t.x, t.y)) {
        tap_volume(sound_key(-2), t.x);
        return;
    }
    if (sound_key(-1).contains(t.x, t.y)) {
        tap_game_sound(sound_key(-1));
        return;
    }
    for (int i = 0; in_game_menu() && i < kSoundKeyCount; ++i)
        if (sound_key(i).contains(t.x, t.y)) {
            play::sound_test(kSoundKeys[i].id);
            return;
        }
}

// ---- The engine comforts' switches (Tom, 2026-10-11, v0.72.0) ----------------
// One set for all games (settings.h comforts_off), on the one Settings
// screen (below); a comfort compiled out (app/features.h) isn't listed.
enum Comfort { kCFont, kCGallery, kCBigIcon, kCMoreGuys, kCPortrait, kCRolls, kCCampFix, kCCompanion, kCMaxHp, kCQuick,
               kCJoin, kCSaveInfo, kCKeepMem, kCCoins, kCOil, kCAddInfo, kCNoRaceLimits, kCThrownStr, kCBundles, kCAutoId, kCWeak, kCStackAc, kCAreas, kCCloud, kCPoolCls, kComforts };

bool comfort_built(int c)
{
    switch (c) {
    case kCFont: return CYD_CLEAR_FONT;
    case kCGallery: return CYD_ICON_GALLERY;
    case kCBigIcon: return CYD_BIG_ICON_PREVIEW && !ui::large();       // (480x320: always - no key)
    case kCMoreGuys: return CYD_MORE_CHARACTERS;
    case kCPortrait: return CYD_ICON_PORTRAIT;
    case kCRolls: return CYD_COMBAT_ROLLS;
    case kCCampFix: return CYD_CAMP_FIX;
    case kCCompanion: return CYD_COMPANION_VIEWS;
    case kCMaxHp: return CYD_MAX_HP;
    case kCNoRaceLimits: return CYD_NO_RACE_LIMITS;
    case kCAutoId: return CYD_AUTO_IDENTIFY;
    case kCWeak: return CYD_WEAK_ENEMIES;
    case kCStackAc: return CYD_STACKED_AC;
    case kCQuick: return CYD_QUICK_ACTIONS;
    case kCJoin: return CYD_AUTO_JOIN;
    case kCSaveInfo: return CYD_SAVE_INFO;
    case kCKeepMem: return CYD_KEEP_MEMORIZING;
    case kCCoins: return CYD_COIN_EXCHANGE;
    case kCOil: return CYD_OIL_BURNS;
    case kCAddInfo: return CYD_ADD_INFO;
    case kCThrownStr: return CYD_THROWN_STRENGTH;
    case kCBundles: return CYD_SCROLL_BUNDLES;
    case kCAreas: return CYD_AREA_PREVIEW;
    case kCCloud: return CYD_CLOUD_NEAR;
    case kCPoolCls: return CYD_POOL_CLASSES;
    default: return true;
    }
}
// (bits 8 on: comforts_off2's, 16 on: comforts_off3's)
uint32_t comfort_bit(int c)
{
    static const uint32_t kBits[kComforts] = {0, kOffGallery, kOffBigIcon, kOffMoreGuys, kOffPortrait, kOffRolls,
                                              kOff2CampFix << 8, kOff2Companion << 8, 0, kOff2Quick << 8,
                                              kOff2AutoJoin << 8, kOff2SaveInfo << 8, kOff2KeepMem << 8, kOffCoins,
                                              kOffOil, static_cast<uint32_t>(kOff3AddInfo) << 16, 0,
                                              static_cast<uint32_t>(kOff3ThrownStr) << 16,
                                              static_cast<uint32_t>(kOff3Bundles) << 16, 0, 0, 0,
                                              static_cast<uint32_t>(kOff3AreaPreview) << 16,
                                              static_cast<uint32_t>(kOff3CloudNear) << 16, 0};
    return kBits[c];
}
uint32_t comforts_off()
{
    return static_cast<uint32_t>(cfg->comforts_off | cfg->comforts_off2 << 8 | cfg->comforts_off3 << 16);
}
void set_comforts_off(uint32_t v)
{
    cfg->comforts_off = static_cast<uint8_t>(v);
    cfg->comforts_off2 = static_cast<uint8_t>(v >> 8);
    cfg->comforts_off3 = static_cast<uint8_t>(v >> 16);
}
bool comfort_on(int c)
{
    if (c == kCBigIcon) return ui::large() || (CYD_BIG_ICON_PREVIEW && cfg->large_icons != 0);   // (320x240: off unless chosen - it covers the editor)
    if (!comfort_built(c)) return false;
    if (c == kCFont) return cfg->game_font != kFontGame;                   // (the game's own unless chosen - Tom)
    if (c == kCNoRaceLimits) return cfg->no_race_limits != 0;                // (a cheat: off unless chosen - Tom)
    if (c == kCAutoId) return cfg->auto_identify != 0;
    if (c == kCWeak) return cfg->weak_enemies != 0;
    if (c == kCStackAc) return cfg->stacked_ac != 0;
    if (c == kCPoolCls) return cfg->pool_classes != 0;                     // (off unless chosen - Tom, 2026-12-06)
    if (c == kCMaxHp) return cfg->max_hp != 0;                             // (a cheat: off unless chosen - Tom)
    return !(comforts_off() & comfort_bit(c));
}
bool quick_on() { return comfort_on(kCQuick); }

// The AD&D 1E Rules on (rules::Adnd bits) and the Game Fixes off, as the Settings keep them
uint16_t adnd_on() { return CYD_ADND_RULES ? static_cast<uint16_t>(rules::kAdndAll & ~settings_rules_off(*cfg)) : 0; }
rules::FixSet fixes_off_now() { return CYD_ITEM_FIXES ? settings_fixes_off(*cfg) : rules::FixSet::all(); }

void apply_options()
{
    play::Options o;
    o.gallery = comfort_on(kCGallery);
    o.demo_tap = CYD_DEMO_TAP_STOPS;            // (Tom, 2026-11-17: no switch - always)
    o.more_guys = comfort_on(kCMoreGuys);
    o.portrait = comfort_on(kCPortrait);
    o.item_fixes = CYD_ITEM_FIXES;              // (each fix its own switch: fixes_off)
    o.fixes_off = fixes_off_now();
    o.rolls = comfort_on(kCRolls);
    o.camp_fix = comfort_on(kCCampFix);
    o.cheats = CYD_CHEATS;                      // (the Cheats page is always there - Tom)
    o.max_hp = comfort_on(kCMaxHp);
    o.no_race_limits = comfort_on(kCNoRaceLimits);
    o.auto_identify = comfort_on(kCAutoId);
    o.weak_enemies = comfort_on(kCWeak);
    o.stacked_ac = comfort_on(kCStackAc);
    o.quick_acts = comfort_on(kCQuick);
    o.read_time = CYD_READ_TIME;                // (Tom, 2026-11-17: no switch - always)
    o.auto_join = comfort_on(kCJoin);
    o.save_info = comfort_on(kCSaveInfo);
    o.add_info = comfort_on(kCAddInfo);
    o.keep_mem = comfort_on(kCKeepMem);
    o.coin_exchange = comfort_on(kCCoins);
    o.oil_burns = comfort_on(kCOil);
    o.thrown_str = comfort_on(kCThrownStr);
    o.scroll_bundles = comfort_on(kCBundles);
    o.area_preview = comfort_on(kCAreas);
    o.cloud_near = comfort_on(kCCloud);
    o.pool_classes = comfort_on(kCPoolCls);
    o.adnd = adnd_on();
    o.font = comfort_on(kCFont) ? cfg->game_font : kFontGame;
    play::set_options(o);
}

// The Enhancements page's switches, in Tom's order
int comfort_list(int* out)
{
    static const uint8_t kOrder[] = {kCFont, kCRolls, kCAreas, kCCompanion, kCSaveInfo, kCAddInfo, kCJoin, kCKeepMem,
                                     kCCampFix, kCCoins, kCOil, kCThrownStr, kCBundles, kCCloud, kCPoolCls, kCMoreGuys, kCPortrait, kCGallery, kCBigIcon};
    int n = 0;
    for (uint8_t c : kOrder)
        if (comfort_built(c)) out[n++] = c;
    return n;
}

// Cell i of the switches' grid (2 columns, 4 rows) in area a
ui::Rect comfort_cell(const ui::Rect& a, int i)
{
    const int gp = ui::gap(), cols = 2, rows = 4;
    const int w = (a.w - gp * (cols + 1)) / cols, h = (a.h - gp * (rows + 1)) / rows;
    return {a.x + gp + (i % cols) * (w + gp), a.y + gp + (i / cols) * (h + gp), w, h};
}
// A cell's switch and its "?" (Tom, v0.84.0: what the option does, in a
// pop-up) at its right
int comfort_help_w() { return ui::large() ? 34 : 26; }
ui::Rect comfort_key(const ui::Rect& cell) { return {cell.x, cell.y, cell.w - comfort_help_w(), cell.h}; }
ui::Rect comfort_qmark(const ui::Rect& cell)
{
    return {cell.x + cell.w - comfort_help_w(), cell.y, comfort_help_w(), cell.h};
}

const char* const kComfortNames[kComforts] = {"Game Font",       "Icon Gallery",    "Large Icon",     "More Characters",
                                              "Icon Portrait",   "Show Rolls",      "Camp Fix",       "Map / Party", 
                                              "Max Hit Points",  "Quick Actions",   "Auto Join Items", "Savegame Info",
                                              "Keep Memorizing", "Coin Exchange",   "Flasks of Oil",
                                              "Character Info",  "No Race Limits",  "Thrown Strength", "Scroll Bundles",
                                              "Auto-Identify",   "Weak Enemies",    "Stacked AC Bonuses", "Spell Areas",
                                              "Cloud Placement", "Paladins & Rangers"};

// What each option does (sentence case; Tom, v0.84.0)
const char* comfort_help_text(int c)
{
    switch (c) {
    case kCFont:
        return "The letters the game's text is printed in. Original: the game's own. Clear: the engine's upright, "
               "bold letters with real lower case, easier to read on a small screen. Clear Caps: the same letters, "
               "all capitals, as the games print. Darkness: the font from your own Pools of Darkness (only when it "
               "is on the card). It can change mid-game: the text on screen changes too.";
    case kCGallery:
        return "The icon editor (Alter - Icon, and Create New Character) opens on a showcase: pages of ready-made combat icons, "
               "heads, weapons and colour schemes to pick from, made from your game's own pictures - and the Gold Box "
               "Companion's icons when its GBC folder is on the card. Edit opens the game's own editor. Off: the "
               "game's editor straight away, as the original.";
    case kCBigIcon:
        return "The icon editor also shows the new icon as large as fits, beside the editor on 480x320 and over its "
               "empty right side on 320x240. Tap it to see the ready or the action pose. The game's own icons are "
               "only 24 pixels square.";
    case kCMoreGuys:
        return "Add Character also lists the members of your saved games, and the characters in the earlier "
               "game's folder on the card (Pool of Radiance characters for Curse, Curse's for Silver Blades). "
               "Off: only what the original lists.";
    case kCPortrait:
        return "View Character shows the character's combat icon three times its size, in a frame of the game's "
               "own tiles, where a portrait would go when the game has none. Where the game has a portrait (Pool of Radiance: every "
               "character) the portrait comes first: tap it to swap to the icon and back. Tap the icon for its "
               "action pose. Off: as the original.";
    case kCRolls:
        return "In a fight, under each message, the dice it tells of: the roll as it came up, the modifiers' "
               "total and the result - \"To Hit: 17+2=19\" and \"Needed: 14\" (the modifiers counted from THAC0 "
               "20, the total needed 20 less the target's AC), \"Damage: 4+3=7\" when it hits. A spell shows its "
               "target's saving throw and its damage as rolled, before saves and resistances. An attack of several "
               "blows (three darts) shows each one, misses too. Off: as the "
               "original.";
    case kCCampFix:
        return "Pool of Radiance's camp gets Fix, as every later game has it: the party's clerics cast their "
               "healing spells, rest and memorize them again until everyone is healed (or their spells run "
               "out), the time passing as it does - a wandering monster can break the rest off. The other "
               "games' camps have Fix already. Off: Pool's camp as the original.";
    case kCQuick:
        return "Choose what each party member may do when Quick (an NPC: the computer) plays it in a "
               "fight: melee, missiles, spells, items, bandaging first, moving, turning undead, guarding. "
               "The choices are on this page, kept by the character's name for every saved "
               "game and the later games. Your own characters start with everything but Bandage First and "
               "Spells ticked - Quick as the game's own; Spells ticked is the original's Magic On (its "
               "Alt-M): Quick casts that character's spells. NPCs start with all but Bandage First ticked - "
               "the game's own AI. Off: as the original - Quick plays as the game's own.";
    case kCJoin:
        return "An item you take from a treasure joins a pile of the same thing its taker already "
               "carries - arrows with arrows, +1 arrows with +1 arrows, the same potions - as the game's "
               "own Join would, so it needs no slot of its own. Off: as the original - each take is a "
               "new item (16 at most); Join them by hand.";
    case kCSaveInfo:
        return "Save Which Game shows the slots that hold a save in white, the empty ones in grey. While "
               "Save or Load Which Game asks, the text box above the menu tells of the highlighted slot's "
               "save - when it was saved (on a device with a clock), where the party is, each member's "
               "levels, hit points and state - and Map / Party's Party view shows that party. Off: as "
               "the original.";
    case kCNoRaceLimits:
        return "A cheat: no race stops a class's levels - an elf fighter trains past level 7, a new character "
               "starts at the levels its experience gives. Each game's own last level of a class stays. Off "
               "(the default): the games' limits by race, Strength and Intelligence.";
    case kCAutoId:
        return "A cheat: every item that comes into the party - taken from a treasure, bought, given or traded - "
               "comes in identified, its full name shown as after a shop's Id, and joins a known pile of the "
               "same. Items already carried stay as they are. Off (the default): as the original.";
    case kCWeak:
        return "A cheat: every foe in a fight, and any that joins it, has 1 hit point - a blow that lands fells "
               "it. Experience and treasure as the game gives; breath that does the breather's hit points does "
               "1. The party's own side is left alone. Off (the default): as the original.";
    case kCStackAc:
        return "A cheat: every armour class bonus adds up - a ring of protection counts over magic armour too, "
               "so do cloaks of protection, and two rings both count. Armour or bracers: the better one, as the "
               "game. Off (the default): as the original - no ring or cloak over magic armour.";
    case kCMaxHp:
        return "A cheat: a new character's hit points and each level gained by training (a training hall "
               "or the Cheats tab's Trainer) get the most their hit dice can give - 10 a fighter, 8 a "
               "cleric, 6 a thief, 4 a magic-user - instead of a roll; the rest of the game's sum stays "
               "(Constitution, multi-classes' share). Off (the default): rolled, "
               "as the original.";
    case kCCoins:
        return "Any mix of coins pays a price, with exact change, and the shopkeeper changes coins up: after a "
               "purchase, after pooling the party's money at a shop, temple or other paid service, and when it's "
               "shared out again, the money is kept in the highest coins - so copper doesn't weigh anyone down. "
               "Off: as the originals (some take certain prices in platinum alone). PoolRad, Curse, Secret, "
               "Gateway and Champions - the games with five kinds of coins (Champions' by its own worths: "
               "50 silver, 10 copper, 5 bronze, 2 platinum to a steel piece).";
    case kCAddInfo:
        return "While Add Character to Party lists your characters, the empty half of the screen shows the "
               "highlighted one as the game's View Character does: name, race, class and levels, the six "
               "ability scores, armour class, hit points, THAC0, the readied weapon and armour, and the "
               "combat icon. Off: as the original.";
    case kCThrownStr:
        return "A thrown weapon adds its thrower's Strength bonus to its damage - darts and javelins, and a "
               "dagger, hand axe or spear when thrown. The AD&D 1st edition books give missiles no Strength (DMG "
               "p.64). Off: darts and javelins get none, and with the AD&D 1E Rules' Thrown Weapons neither does a "
               "thrown dagger, axe or spear (the originals give those their Strength).";
    case kCPoolCls:
        if (pool_warn)
            return "Paladins and Rangers are now offered in Pool of Radiance. Saved games and characters with a "
                   "paladin or a ranger will likely NOT work in the original game, and those characters might "
                   "not import into Curse of the Azure Bonds outside this engine. Tap the key again to turn it off.";
        return "Pool of Radiance only. Create New Character offers humans the Paladin and the Ranger (half-elves "
               "the Ranger and the Cleric/Ranger) - classes the game has names and tables for but never offers. As in Curse and the "
               "1st edition books: a paladin's better saves, Protection from Evil, Heal and Cure on View, Turn "
               "Undead from 3rd level; a ranger's two hit dice and extra damage against giant-kind; both to 8th "
               "level. Saves with them will likely NOT work in the original game, and the characters might not "
               "import into Curse outside this engine. Off (the default): as the original.";
    case kCCloud:
        return "Stinking Cloud (and Pools of Darkness's Blade Barrier) fills 2 x 2 squares. The square you aim at "
               "becomes the cloud's square nearest the caster, and the cloud spreads away from them - aim at the "
               "front row of foes and it covers the rows behind, not your own line. Monsters' clouds the same. "
               "Off: as the originals - the aimed square is always the cloud's top-left, the cloud spreading east "
               "and south whatever side the caster stands on.";
    case kCAreas:
        return "In a fight, while a caster aims an area spell, the squares it will take are dotted in yellow, "
               "the shape's edge drawn round them, and they follow the aim as it moves - so a Fireball, Ice "
               "Storm or Stinking Cloud can be lined up on the foes and off your own side. Cones (Cone of "
               "Cold, Fear) show their rays from the caster, a Lightning Bolt its path, bounces off walls "
               "included. Off: as the original - only the aim's box.";
    case kCBundles:
        return "Join on a scroll ties the character's scrolls into one item, a Bundle of Scrolls (up to 10), as "
               "Secret of the Silver Blades does in every game: one slot for them all, Use lists every spell in it, "
               "Halve splits it, Id won't look inside. Secret always has them. Off: the other games' Join leaves "
               "scrolls alone; a bundle made before stays one, shown as its first scroll, until it's on again. "
               "The Dark Queen's saves keep a bundle's scrolls as scrolls (the original drops bundles), the engine "
               "ties them up again as it loads - off, they load as scrolls.";
    case kCOil:
        return "A thrown flask of oil bursts into flames: fire damage, as an ordinary firebomb would - a troll it "
               "brings down stays down. Off: as the originals, a plain blow.";
    case kCKeepMem:
        return "Rest memorizes again the spells cast, as the originals do, and a rest that is interrupted - "
               "the watch, a wandering monster - keeps your list of spells to be memorized: the next camp's "
               "Memorize asks \"Memorize these spells?\" with them and its Rest learns them. Off: as the "
               "originals - the list is forgotten when the camp breaks.";
    case kCCompanion:
        return "480x320: a tap on the Map / Party panel beside the game (the map) shows the party - each "
               "member's icon, name, hit points with a bar and what ails or helps them - and, in a fight, "
               "the whole battlefield: green the party and allies, red the enemies, grey walls, blinking "
               "those asleep, held or down, the game screen's part outlined in blue. A fight starts on the "
               "battlefield and the panel goes back to your view after it. 320x240: in a fight the Map key "
               "shows the battlefield over the game screen. Off: the map only, as before.";
    }
    return "";
}

// The help's font samples: a line in a game font, its pixels s x s
void font_sample(int x, int y, int s, const font::Font& f, const char* txt)
{
    const int n = static_cast<int>(strlen(txt));
    uint8_t* px = static_cast<uint8_t*>(malloc(static_cast<size_t>(n) * 64));
    if (!px) return;
    pic::Canvas cv{px, n * 8, 8};
    cv.clear(0);
    font::draw_text(cv, f, txt, 0, 0, 15, 0);
    LGFX& g = ui::gfx();
    g.startWrite();
    for (int j = 0; j < 8; ++j)
        for (int i = 0; i < n * 8; ++i)
            if (px[j * n * 8 + i]) g.fillRect(x + i * s, y + j * s, s, s, style::kText);
    g.endWrite();
    free(px);
}

// The game's own font (block 201 of an 8X8D file in `dir`); false: none
bool load_game_font(const char* dir, font::Font& out)
{
    static const char* const kFiles[] = {"8X8D1.DAX", "8X8D5.DAX", "8X8D0.DAX"};
    dax::Index* idx = new (std::nothrow) dax::Index;
    if (!idx) return false;
    bool ok = false;
    for (const char* nm : kFiles) {
        char path[192];
        snprintf(path, sizeof path, "%s/%s", dir, nm);
        fs::File f = sd_fs().open(path, "r");
        if (!f) continue;
        library::FileSource src(f);
        ok = dax::read_index(src, *idx) == dax::Status::Ok && font::load(src, *idx, out);
        f.close();
        if (ok) break;
    }
    delete idx;
    return ok;
}
void draw_set_help()
{
    ui::clear();
    const SetEntry e = set_help;
    const int gp = ui::gap(), m = gp * 2;
    LGFX& g = ui::gfx();
    const ui::Rect box{m, m, ui::width() - m * 2, ui::height() - m * 2};
    g.drawRoundRect(box.x, box.y, box.w, box.h, ui::large() ? 8 : 6, style::kGold);
    const int x = box.x + gp * 2, w = box.w - gp * 4;
    int y = box.y + gp * 2;
    ui::text(x, y, help_name ? help_name : set_name(e), style::kGold);
    y += ui::line_h() + gp;
    y = wrap_text(x, y, w, help_body ? help_body : set_help_text(e), ui::Font::Small, style::kText, true) + gp * 2;
    if (e.comfort && e.id == kCFont) {
        // Each font, as it prints (the player's own fonts from the card)
        font::Font* base = new (std::nothrow) font::Font();
        font::Font* alt = new (std::nothrow) font::Font();
        if (base && alt) {
            char dir[160];
            snprintf(dir, sizeof dir, "%s/%s", games::kRootDir, game_dirs[game_sel].data_dir);
            const bool have = load_game_font(dir, *base);
            char dd[160];
            const bool dark = darkness_dir(dd, sizeof dd) && load_game_font(dd, *alt);
            const int s = ui::large() ? 2 : 1;
            const char* sample = "The Party Rests. 1,234 Gold";
            const char* const kLabel[4] = {"Original", "Clear", "Clear Caps", "Darkness"};
            static const uint8_t kLetters[4] = {font::kGameLetters, font::kClearLetters, font::kClearCapsLetters,
                                                font::kAltLetters};
            for (int k = 0; k < 4; ++k) {
                ui::text(x, y, kLabel[k], style::kTextMuted, ui::Font::Small);
                y += ui::line_h(ui::Font::Small) + 1;
                if (k == 3 && !dark) {
                    ui::text(x, y, "(needs Pools of Darkness on the card)", style::kTextMuted, ui::Font::Small);
                    y += ui::line_h(ui::Font::Small) + gp;
                    continue;
                }
                if (k == 0 && !have) {
                    ui::text(x, y, "(the game's font file wasn't found)", style::kTextMuted, ui::Font::Small);
                    y += ui::line_h(ui::Font::Small) + gp;
                    continue;
                }
                font::Font& f = *base;
                font::set_letters(f, kLetters[k], alt);
                font_sample(x, y, s, f, sample);
                font::set_letters(f, font::kGameLetters, alt);
                y += 8 * s + gp;
            }
        }
        delete base;
        delete alt;
    }
    const int lh = ui::line_h(ui::Font::Small);
    ui::text(x, box.y + box.h - gp - lh, "Tap to close.", style::kTextMuted, ui::Font::Small);
}
// A tap while the help is up puts it away (true: the screen wants drawing)
bool set_help_tap()
{
    if (!set_help_on) return false;
    set_help_on = false;
    pool_warn = false;
    return true;
}

// A comfort's key tapped: on / off (Game Font: the next font)
void toggle_comfort(int c)
{
    if (c == kCBigIcon) {
        cfg->large_icons = !cfg->large_icons;
    } else if (c == kCFont) {
        // Original -> Clear -> Clear Caps -> Pools of Darkness (when its
        // folder is on the card: the player's own font) -> Original
        char dd[160];
        const uint8_t next = cfg->game_font == kFontGame        ? kFontClear
                           : cfg->game_font == kFontClear     ? kFontClearCaps
                           : cfg->game_font == kFontClearCaps ? kFontDarkness
                                                              : kFontGame;
        cfg->game_font = next == kFontDarkness && !darkness_dir(dd, sizeof dd) ? kFontGame : next;
    } else if (c == kCMaxHp) {
        cfg->max_hp = !cfg->max_hp;
    } else if (c == kCNoRaceLimits) {
        cfg->no_race_limits = !cfg->no_race_limits;
    } else if (c == kCAutoId) {
        cfg->auto_identify = !cfg->auto_identify;
    } else if (c == kCWeak) {
        cfg->weak_enemies = !cfg->weak_enemies;
    } else if (c == kCStackAc) {
        cfg->stacked_ac = !cfg->stacked_ac;
    } else if (c == kCPoolCls) {
        cfg->pool_classes = !cfg->pool_classes;
    } else {
        set_comforts_off(comforts_off() ^ comfort_bit(c));
    }
    settings_save(*cfg);
    apply_options();
}
void toggle_adnd(uint16_t bit)
{
    settings_set_rules_off(*cfg, static_cast<uint16_t>(settings_rules_off(*cfg) ^ bit));
    settings_save(*cfg);
    apply_options();
}
void toggle_fix(int k)
{
    {
        rules::FixSet f = settings_fixes_off(*cfg);
        f.flip(k);
        settings_set_fixes_off(*cfg, f);
    }
    settings_save(*cfg);
    apply_options();
}

// Original Games (Tom, 2026-11-17): on - every Enhancement, AD&D 1E Rule,
// Game Fix and the cheats' switch (Max Hit Points) off, the game's own font;
// the player's own choices kept and given back when it goes off again. While
// it is on each switch can still be turned on by itself (the Cheats page's
// actions are never touched - Tom: they are things the player fires). The
// board's settings (brightness, sound, hand ...) are never touched.
void toggle_original()
{
    if (!cfg->original) {
        cfg->saved_comforts_off = cfg->comforts_off;
        cfg->saved_comforts_off2 = cfg->comforts_off2;
        cfg->saved_comforts_off3 = cfg->comforts_off3;
        cfg->saved_rules_off = cfg->rules_off;
        cfg->saved_rules_off2 = cfg->rules_off2;
        settings_set_fixes_off(*cfg, settings_fixes_off(*cfg), true);
        cfg->saved_max_hp = cfg->max_hp;
        cfg->saved_no_race_limits = cfg->no_race_limits;
        cfg->saved_auto_identify = cfg->auto_identify;
        cfg->saved_weak_enemies = cfg->weak_enemies;
        cfg->saved_stacked_ac = cfg->stacked_ac;
        cfg->saved_pool_classes = cfg->pool_classes;
        cfg->saved_game_font = cfg->game_font;
        cfg->saved_large_icons = cfg->large_icons;
        uint32_t all = 0;
        for (int c = 0; c < kComforts; ++c) all |= comfort_bit(c);
        set_comforts_off(all);
        settings_set_rules_off(*cfg, rules::kAdndAll);
        settings_set_fixes_off(*cfg, rules::FixSet::all());
        cfg->max_hp = 0;
        cfg->no_race_limits = 0;
        cfg->auto_identify = 0;
        cfg->weak_enemies = 0;
        cfg->stacked_ac = 0;
        cfg->pool_classes = 0;
        cfg->game_font = kFontGame;
        cfg->large_icons = 0;
        cfg->original = 1;
    } else {
        cfg->comforts_off = cfg->saved_comforts_off;
        cfg->comforts_off2 = cfg->saved_comforts_off2;
        cfg->comforts_off3 = cfg->saved_comforts_off3;
        cfg->rules_off = cfg->saved_rules_off;
        cfg->rules_off2 = cfg->saved_rules_off2;
        settings_set_fixes_off(*cfg, settings_fixes_off(*cfg, true));
        cfg->max_hp = cfg->saved_max_hp;
        cfg->no_race_limits = cfg->saved_no_race_limits;
        cfg->auto_identify = cfg->saved_auto_identify;
        cfg->weak_enemies = cfg->saved_weak_enemies;
        cfg->stacked_ac = cfg->saved_stacked_ac;
        cfg->pool_classes = cfg->saved_pool_classes;
        cfg->game_font = cfg->saved_game_font;
        cfg->large_icons = cfg->saved_large_icons;
        cfg->original = 0;
    }
    settings_save(*cfg);
    apply_options();
}
// ---- The game's page's Settings (Screen::GameSettings): the one Settings
// screen with the game's own keys and Dev Tools (below)
ui::Rect game_settings_area()
{
    const int top = ui::header_h();
    return {0, top, ui::width(), ui::height() - top - ui::key_h() - ui::gap() * 2};
}


// ---- The Cheats tab (Tom, 2026-11-01; features.h CYD_CHEATS) ----------------
// Healer, Merchant, Sanctuary, Trainer - each the game's own screen
// (play::cheat_open), only while the party stands at the exploring menu -
// and the Max Hit Points switch (the Settings key's, CYD_MAX_HP; any time);
// two columns; Back to Game
struct CheatKey {
    const char* name;
    const char* sub;
};
constexpr int kCheatOpen = 4;
constexpr CheatKey kCheatKeys[kCheatOpen] = {
    {"Healer", "Temple cures, all free"},
    {"Merchant", "Shops' goods, Id free"},
    {"Sanctuary", "Rest never interrupted"},
    {"Trainer", "Every class, free"},
};
// (in a game the Character Editor's key after the four - CYD_CHAR_EDITOR; the switches on a screen of their own
// - Tom, 2026-11-30: with Auto-Identify and Weak Enemies the keys passed what a screen holds; the arrows bottom
// right page between them. At Home only the switches.)
struct CheatSwitch {
    int comfort;
    const char* name;
    const char* on;
};
constexpr CheatSwitch kCheatSwitches[] = {
    {kCMaxHp, "Max Hit Points", "On: level-ups"},
    {kCNoRaceLimits, "No Race Limits", "On: levels"},
    {kCAutoId, "Auto-Identify", "On: items known"},
    {kCWeak, "Weak Enemies", "On: foes 1 HP"},
    {kCStackAc, "Stacked AC Bonuses", "On: all add"},
};
ui::Rect pg_arrow(int i);
int cheat_pg = 0;
int cheat_switches(int* out)
{
    int n = 0;
    for (int i = 0; i < static_cast<int>(sizeof kCheatSwitches / sizeof kCheatSwitches[0]); ++i)
        if (comfort_built(kCheatSwitches[i].comfort)) out[n++] = i;
    return n;
}
int cheat_game_keys() { return kCheatOpen + (CYD_CHAR_EDITOR ? 1 : 0); }
int cheat_screens()
{
    int sw[8];
    const int n = cheat_switches(sw);
    return in_game_menu() ? (n ? 2 : 1) : 1;
}
bool cheat_on_switches() { return !in_game_menu() || cheat_pg > 0; }
void open_editor();
ui::Rect cheat_key(int i)
{
    const ui::Rect a = journal_area();
    const int gp = ui::gap(), top = a.y + ui::line_h(ui::Font::Small) * 2 + gp * 3;
    const int rows = 3;                 // (the same size on both screens: the game's five keys need three rows)
    int h = (a.y + a.h - top - gp * (rows + 1)) / rows;
    if (h > ui::key_h() * 2) h = ui::key_h() * 2;
    const int all = ui::large() ? ui::width() * 9 / 10 : ui::width() - gp * 4;
    const int w = (all - gp) / 2;
    const int x0 = (ui::width() - all) / 2;
    return {x0 + (i % 2) * (w + gp), top + (i / 2) * (h + gp), w, h};
}
void draw_cheats()
{
    ui::key(pg_back(), "Back");
    if (cheat_pg >= cheat_screens()) cheat_pg = 0;
    const ui::Rect a = journal_area();
    const bool game = in_game_menu();
    const bool ready = game && play::cheats_ready();
    const bool sws = cheat_on_switches();
    const int x = ui::gap() * 3, w = ui::width() - ui::gap() * 6;
    wrap_text(x, a.y + ui::gap(), w,
              sws ? (game ? "Switches for the whole game, at any time." :
                            "Healer, Merchant, Sanctuary and Trainer are on this page in a game's menu.")
              : ready ? "The game's own screens, without their costs or dangers."
                      : "Only at the exploring or travel menu - not in a fight, camp or shop.",
              ui::Font::Small, sws || ready ? style::kText : style::kTextMuted, true);
    if (!sws) {
        for (int i = 0; i < kCheatOpen; ++i)
            ui::key2(cheat_key(i), kCheatKeys[i].name, kCheatKeys[i].sub, ready ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        if (CYD_CHAR_EDITOR)            // (Tom, 2026-11-29: "a warning to save the game before using" it)
            ui::key2(cheat_key(kCheatOpen), "Character Editor", "Save your game first",
                     play::edit_ready() ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    } else {
        int sw[8];
        const int n = cheat_switches(sw);
        for (int k = 0; k < n; ++k) {
            const CheatSwitch& cs = kCheatSwitches[sw[k]];
            const bool on = comfort_on(cs.comfort);
            ui::key2(cheat_key(k), cs.name, on ? cs.on : "Off", on ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
        }
    }
    if (cheat_screens() > 1) {
        ui::key_arrow(pg_arrow(0), ui::Arrow::Left, cheat_pg > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key_arrow(pg_arrow(1), ui::Arrow::Right, cheat_pg < cheat_screens() - 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    }
}
void tap_cheats(const ui::Tap& t)
{
    if (pg_back().contains(t.x, t.y)) {
        cheat_pg = 0;
        page_back();
        return;
    }
    if (cheat_screens() > 1) {
        if (pg_arrow(0).contains(t.x, t.y)) {
            if (cheat_pg > 0) --cheat_pg, dirty = true;
            return;
        }
        if (pg_arrow(1).contains(t.x, t.y)) {
            if (cheat_pg < cheat_screens() - 1) ++cheat_pg, dirty = true;
            return;
        }
    }
    if (cheat_on_switches()) {
        int sw[8];
        const int n = cheat_switches(sw);
        for (int k = 0; k < n; ++k)
            if (cheat_key(k).contains(t.x, t.y)) {
                toggle_comfort(kCheatSwitches[sw[k]].comfort);      // (the Settings key's switch)
                dirty = true;
                return;
            }
        return;
    }
    if (CYD_CHAR_EDITOR && cheat_key(kCheatOpen).contains(t.x, t.y)) {
        if (play::edit_ready()) open_editor();     // (dimmed: the note says why)
        return;
    }
    for (int i = 0; i < kCheatOpen; ++i) {
        if (!cheat_key(i).contains(t.x, t.y)) continue;
        if (!play::cheats_ready()) return;          // (dimmed: the note says why)
        cheat_pg = 0;
        leave_menu();
        if (screen == Screen::Play) play::cheat_open(i, frame::canvas());
        return;
    }
}


// ---- The Quick tab (Tom, 2026-11-09; features.h CYD_QUICK_ACTIONS) -----------
// Quick Actions in the engine's own look, the whole screen under the tab bar
// (Tom: "I intended it for the game/settings menu of the engine where you
// could use smaller fonts and be more descriptive"): the party down the
// left - every member, its NPCs marked "NPC" - and the chosen one's eight
// switches on the right as keys with a box (ticked: a lit key, the box
// filled and checked), the full words; under them what the switch last
// tapped does (or a line about the chosen character); bottom: Back to Game
// and the "?" (the whole story). A tap on a name chooses it; a tap on a
// switch flips it and QUICK.TXT is written at once (play::quick_toggle - the
// switches' logic and file are the game's, src/game). Nothing of the game
// screen is touched: no canvas parked (the tab's own memory: none past the
// file's read, a moment).
int  qt_rows = 0;               // the party's members (play::quick_begin)
int  qt_sel = 0;                // the one shown
int  qt_col = -1;               // the switch last tapped (-1: none yet)
bool qt_help = false;           // the "?" page up
bool qt_failed = false;         // the last toggle wasn't written

ui::Rect pg_back();
ui::Rect pg_corner();
ui::Rect qt_back_rect() { return pg_back(); }
ui::Rect qt_help_rect() { return pg_corner(); }
// Quick Actions on / off (Tom, 2026-11-17: "toggle button at top"): the
// header's right; off, the page's names and switches are dimmed and do nothing
ui::Rect qt_onoff_rect()
{
    const int w = ui::large() ? 150 : 104;
    return {ui::width() - w - ui::gap(), 2, w, ui::header_h() - 4};
}
// The names' column and the switches' (the switches' keys, then the strip)
int qt_list_w() { return ui::width() * 3 / 8; }
ui::Rect qt_name_rect(int r)
{
    const ui::Rect a = journal_area();
    const int gp = ui::gap(), n = qt_rows > 0 ? qt_rows : 1;
    int h = (a.h - gp * (n + 1)) / n;
    if (h > ui::key_h()) h = ui::key_h();
    return {gp, a.y + gp + r * (h + gp), qt_list_w() - gp, h};
}
int qt_key_h()
{
    const ui::Rect a = journal_area();
    // (the strip under the keys: 4 lines of the small text - 5 on 320x240,
    // whose small font is narrow: a switch's words and the card's note)
    const int gp = ui::gap(), strip = ui::line_h(ui::Font::Small) * (ui::large() ? 4 : 5) + gp;
    int h = (a.h - strip - gp * 5) / 4;
    if (h > ui::key_h()) h = ui::key_h();
    return h;
}
ui::Rect qt_key_rect(int k)
{
    const ui::Rect a = journal_area();
    const int gp = ui::gap(), x0 = qt_list_w() + gp, w = (ui::width() - x0 - gp * 2) / 2, h = qt_key_h();
    return {x0 + (k % 2) * (w + gp), a.y + gp + (k / 2) * (h + gp), w, h};
}
ui::Rect qt_strip_rect()
{
    const ui::Rect a = journal_area();
    const ui::Rect last = qt_key_rect(quickacts::kCols - 1);
    const int x0 = qt_key_rect(0).x, y = last.y + last.h + ui::gap();
    return {x0, y, last.x + last.w - x0, a.y + a.h - y};
}

// A name key: the name at its left, "NPC" at its right for the computer's
void qt_draw_name(int r)
{
    const ui::Rect k = qt_name_rect(r);
    const bool lit = r == qt_sel;
    ui::key(k, "", !quick_on() ? ui::KeyStyle::Dim : lit ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
#if defined(CYD_QEMU)
    Serial.printf("[qemu] name %d at %d,%d\n", r, k.x + k.w / 2, k.y + k.h / 2);
#endif
    char nm[24];
    if (!play::quick_name(r, nm, sizeof nm)) nm[0] = 0;
    const int pad = ui::gap() + 1, lh = ui::line_h(ui::Font::Small), y = k.y + (k.h - lh) / 2;
    int right = k.x + k.w - pad;
    if (play::quick_npc(r)) {
        const int w = ui::text_width("NPC", ui::Font::Small);
        right -= w;
        ui::text(right, y, "NPC", lit ? style::kText : style::kGold, ui::Font::Small);
        right -= ui::gap();
    }
    // (a name too long for the room: cut, never over the NPC mark)
    while (nm[0] && k.x + pad + ui::text_width(nm, ui::Font::Small) > right) nm[strlen(nm) - 1] = 0;
    ui::text(k.x + pad, y, nm, style::kText, ui::Font::Small);
}

// A switch's key: a box at its left (ticked: filled and checked) and the
// column's full name (two lines when it doesn't fit one: "Bandage" /
// "First")
void qt_draw_key(int k)
{
    const ui::Rect r = qt_key_rect(k);
    const bool on = (play::quick_get(qt_sel) >> k & 1) != 0;
    ui::key(r, "", !quick_on() ? ui::KeyStyle::Dim : on ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
#if defined(CYD_QEMU)
    Serial.printf("[qemu] switch '%s' at %d,%d\n", quickacts::kName[k], r.x + r.w / 2, r.y + r.h / 2);
#endif
    LGFX& g = ui::gfx();
    const int gp = ui::gap(), bs = ui::large() ? 18 : 12;
    const int bx = r.x + gp + 1, by = r.y + (r.h - bs) / 2;
    g.fillRect(bx, by, bs, bs, on ? style::kText : style::kBackground);
    g.drawRect(bx, by, bs, bs, style::kText);
    if (on) {
        // a check mark, 2 px thick (3 on 480x320)
        const int t = ui::large() ? 3 : 2;
        for (int i = 0; i < t; ++i) {
            g.drawLine(bx + bs / 5, by + bs / 2 + i - 1, bx + bs * 2 / 5, by + bs * 3 / 4 + i - 1, style::kBackground);
            g.drawLine(bx + bs * 2 / 5, by + bs * 3 / 4 + i - 1, bx + bs * 4 / 5, by + bs / 4 + i - 1, style::kBackground);
        }
    }
    const char* name = quickacts::kName[k];
    const int tx = bx + bs + gp + 1, room = r.x + r.w - gp - tx;
    // (one font for all eight: the normal one when every name fits a line
    // in it, else the small one - a name that still doesn't fit on two lines)
    ui::Font f = ui::Font::Normal;
    for (int i = 0; i < quickacts::kCols; ++i)
        if (ui::text_width(quickacts::kName[i], ui::Font::Normal) > room) f = ui::Font::Small;
    const int lh = ui::line_h(f);
    const char* sp = strchr(name, ' ');
    if (ui::text_width(name, f) <= room || !sp) {
        ui::text(tx, r.y + (r.h - lh) / 2, name, style::kText, f);
        return;
    }
    char first[16];
    const size_t n = static_cast<size_t>(sp - name) < sizeof first - 1 ? static_cast<size_t>(sp - name) : sizeof first - 1;
    memcpy(first, name, n);
    first[n] = 0;
    const int top = r.y + (r.h - lh * 2 - 1) / 2;
    ui::text(tx, top, first, style::kText, f);
    ui::text(tx, top + lh + 1, sp + 1, style::kText, f);
}

void qt_draw_strip()
{
    const ui::Rect s = qt_strip_rect();
    ui::gfx().fillRect(s.x, s.y, s.w, s.h, style::kBackground);
    const int lh = ui::line_h(ui::Font::Small);
    int lines = s.h / lh;
    if (qt_failed && lines > 1) {
        // (the card didn't take the file: said on the strip's last line, the
        // switch's words above it)
        --lines;
        ui::text(s.x + 2, s.y + lines * lh, "Not kept on the card.", style::kGold, ui::Font::Small);
    }
    char line[200];
    const char* text = line;
    if (qt_col >= 0) {
        text = quickacts::kDesc[qt_col];
    } else {
        char nm[24];
        if (!play::quick_name(qt_sel, nm, sizeof nm)) nm[0] = 0;
        if (play::quick_npc(qt_sel))
            snprintf(line, sizeof line, "%s is an NPC, the computer's: as it starts all is ticked but Bandage First - the "
                     "game's own AI. Tap a switch to see what it does.", nm);
        else
            snprintf(line, sizeof line, "What Quick may do for %s in a fight. Tap a switch to flip it and see what it does; "
                     "tap a name for another.", nm);
    }
    wrap_text(s.x + 2, s.y, s.w - 4, text, ui::Font::Small, qt_col >= 0 ? style::kText : style::kTextMuted, true, lines);
}

// The "?": the whole story, the screen's own (a tap closes it)
const char* const kQuickHelp[] = {
    "Quick plays a character in a fight. Here you choose, for each member of the party, what Quick may do "
    "with it: tap a name, then tick or untick its switches. Each change is kept at once, by the character's "
    "name, for every saved game and the later games.",
    "Your own characters start with everything ticked but Bandage First and Spells - the game's own Quick. "
    "Spells is the original's Magic On (its Alt-M in a fight), a character at a time. Bandage First "
    "unticked: the game's own order.",
    "NPCs (marked NPC) are the computer's: they start with everything ticked but Bandage First - Spells too, "
    "the game's own AI for them, so nothing changes. Unticking limits them (the originals had no way to).",
    "Settings - Quick Actions off: every character as the original.",
};

void draw_quick_help()
{
    ui::clear();
    const int gp = ui::gap(), m = gp * 2;
    LGFX& g = ui::gfx();
    const ui::Rect box{m, m, ui::width() - m * 2, ui::height() - m * 2};
    g.drawRoundRect(box.x, box.y, box.w, box.h, ui::large() ? 8 : 6, style::kGold);
    const int x = box.x + gp * 2, w = box.w - gp * 4;
    int y = box.y + gp * 2;
    ui::text(x, y, "Quick Actions", style::kGold);
    y += ui::line_h() + gp;
    for (const char* p : kQuickHelp) y = wrap_text(x, y, w, p, ui::Font::Small, style::kText, true) + gp;
    const int lh = ui::line_h(ui::Font::Small);
    ui::text(x, box.y + box.h - gp - lh, "Tap to close.", style::kTextMuted, ui::Font::Small);
}

void draw_quick()
{
    ui::key(qt_back_rect(), "Back");
    ui::key2(qt_onoff_rect(), "Quick Actions", quick_on() ? "On" : "Off", quick_on() ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    ui::key_help(qt_help_rect());
#if defined(CYD_QEMU)
    Serial.printf("[qemu] key '?' at %d,%d\n", qt_help_rect().x + qt_help_rect().w / 2, qt_help_rect().y + qt_help_rect().h / 2);
#endif
    for (int r = 0; r < qt_rows; ++r) qt_draw_name(r);
    for (int k = 0; k < quickacts::kCols; ++k) qt_draw_key(k);
    qt_draw_strip();
}

// The tab chosen: the party's rows from the game (a note when it can't be)
void open_quick()
{
    page = Page::Quick;
    menu_note[0] = 0;
    qt_help = false;
    qt_failed = false;
    qt_col = -1;
    qt_rows = play::quick_ready() ? play::quick_begin() : 0;
    if (qt_rows <= 0)
        strlcpy(menu_note, "Quick Actions: not while the game asks for typing, or with no party.", sizeof menu_note);
    if (qt_sel >= qt_rows) qt_sel = 0;
    dirty = true;
}

void page_back();
void tap_quick(const ui::Tap& t)
{
    if (qt_back_rect().contains(t.x, t.y)) {
        page_back();
        return;
    }
    if (qt_onoff_rect().contains(t.x, t.y)) {
        toggle_comfort(kCQuick);
        dirty = true;
        return;
    }
    if (!quick_on()) return;
    if (qt_help_rect().contains(t.x, t.y)) {
        qt_help = true;
        dirty = true;
        return;
    }
    for (int r = 0; r < qt_rows; ++r)
        if (qt_name_rect(r).contains(t.x, t.y)) {
            if (r == qt_sel) return;
            const int was = qt_sel;
            qt_sel = r;
            qt_col = -1;
            qt_failed = false;
            qt_draw_name(was);
            qt_draw_name(r);
            for (int k = 0; k < quickacts::kCols; ++k) qt_draw_key(k);
            qt_draw_strip();
            return;
        }
    for (int k = 0; k < quickacts::kCols; ++k)
        if (qt_key_rect(k).contains(t.x, t.y)) {
            qt_failed = !play::quick_toggle(qt_sel, k);
            qt_col = k;
            qt_draw_key(k);                 // (drawn again: the ring goes with the old look)
            qt_draw_strip();
            return;
        }
}

// ---- The Character Editor (Tom, 2026-11-29; features.h CYD_CHAR_EDITOR) ----
// The Cheats page's key, where the other cheats open (play::edit_ready). The
// engine does the work (play::edit_*, play_edit.inc); this page only draws:
// the header row - the member (< name >) and the limits (Game / None); five
// tabs - Stats, Items, Add Item, Spells, Effects; the tab's rows (a page at a
// time, the arrows bottom right); a line for what happened (at first the
// warning: save before editing); Back keeps the changes, Undo All puts the
// party back as it was when the page opened. Typed values and the name: a
// keyboard of the page's own (the whole screen; OK / Cancel).
enum class EdTab : uint8_t { Stats, Items, Add, Spells, Effects };
constexpr int kEdTabs = 5;
const char* const kEdTabName[kEdTabs] = {"Stats", "Items", "Add Item", "Spells", "Effects"};
bool  ed_on = false;            // a session open (play::edit_begin)
int   ed_m = 0;                 // the member shown
EdTab ed_tab = EdTab::Stats;
int   ed_pg = 0;                // the tab's page of rows
int   ed_sel = -1;              // Items: the item chosen
bool  ed_magic = true;          // Add Item: magic items only
int   ed_cat = 0;               // Add Item: the list's length
char  ed_msg[96] = {};          // the line above the bottom keys ("" = the warning)
bool  ed_msg_bad = false;
// the keyboard: -2 the name, -3 a letter to find (Add Item), >= 0 a field typed
int   ed_kb = -1;
char  ed_kb_text[24] = {};

void page_back();
ui::Rect pg_arrow(int i);
ui::Rect pg_mid();
int ed_row_h() { return ui::large() ? 30 : 22; }
ui::Rect ed_top_rect(int i)            // 0 "<", 1 the name, 2 ">", 3 the limits
{
    const int gp = ui::gap(), h = ui::header_h() - 4, aw = h * 5 / 4, lw = ui::large() ? 120 : 84;
    const int nx = gp + aw + gp, nw = ui::width() - lw - gp * 2 - nx - aw - gp;
    switch (i) {
    case 0: return {gp, 2, aw, h};
    case 1: return {nx, 2, nw, h};
    case 2: return {nx + nw + gp, 2, aw, h};
    default: return {ui::width() - lw - gp, 2, lw, h};
    }
}
ui::Rect ed_tab_rect(int i)
{
    const ui::Rect a = journal_area();
    const int gp = ui::gap(), w = (ui::width() - gp * (kEdTabs + 1)) / kEdTabs;
    return {gp + i * (w + gp), a.y + gp / 2, w, ed_row_h()};
}
int ed_msg_lines() { return 2; }
ui::Rect ed_msg_rect()
{
    const ui::Rect a = journal_area();
    const int lh = ui::line_h(ui::Font::Small), h = lh * ed_msg_lines();
    return {ui::gap() * 2, a.y + a.h - h, ui::width() - ui::gap() * 4, h};
}
// The rows' room: under the tabs (Items: its action keys at the room's foot; Add Item: its keys at the top)
ui::Rect ed_rows_area()
{
    const ui::Rect t = ed_tab_rect(0), m = ed_msg_rect();
    const int y = t.y + t.h + ui::gap();
    return {ui::gap(), y, ui::width() - ui::gap() * 2, m.y - ui::gap() / 2 - y};
}
int ed_rows_top()
{
    return ed_tab == EdTab::Add ? 1 : 0;      // (Add Item's first row: Magic Only, Find)
}
int ed_rows_room()
{
    const int n = ed_rows_area().h / (ed_row_h() + 2);
    return n - ed_rows_top() - (ed_tab == EdTab::Items ? 1 : 0);
}
ui::Rect ed_row_rect(int r)            // r: from the area's top (the tab's own rows counted)
{
    const ui::Rect a = ed_rows_area();
    return {a.x, a.y + r * (ed_row_h() + 2), a.w, ed_row_h()};
}
int ed_count()
{
    switch (ed_tab) {
    case EdTab::Stats: return play::edit_fields(ed_m) + 1;          // (+1: the name, first)
    case EdTab::Items: return play::edit_items(ed_m);
    case EdTab::Add: return ed_cat;
    case EdTab::Spells: return play::edit_spells(ed_m, false);
    case EdTab::Effects: return play::edit_effects(ed_m);
    }
    return 0;
}
int ed_pages()
{
    const int room = ed_rows_room(), n = ed_count();
    return room > 0 && n > room ? (n + room - 1) / room : 1;
}
// Stats: a row's value and its - / + keys
ui::Rect ed_step_rect(int r, int dir)
{
    const ui::Rect row = ed_row_rect(r);
    const int w = row.h * 3 / 2, gp = ui::gap();
    return {row.x + row.w - (dir > 0 ? w : w * 2 + gp), row.y, w, row.h};
}
ui::Rect ed_value_rect(int r)
{
    const ui::Rect row = ed_row_rect(r), minus = ed_step_rect(r, -1);
    const int x = row.x + row.w * 9 / 20;
    return {x, row.y, minus.x - ui::gap() - x, row.h};
}
// Items: the action keys (the chosen item's)
constexpr int kEdActs = 6;
const char* const kEdActName[kEdActs] = {"Ready", "Remove", "Id", "Uncurse", "-1", "+1"};
const play::ItemAct kEdAct[kEdActs] = {play::ItemAct::Ready, play::ItemAct::Remove, play::ItemAct::Identify,
                                       play::ItemAct::Uncurse, play::ItemAct::Less, play::ItemAct::More};
ui::Rect ed_act_rect(int i)
{
    const ui::Rect a = ed_rows_area();
    const int gp = ui::gap(), h = ed_row_h(), w = (a.w - gp * (kEdActs - 1)) / kEdActs;
    return {a.x + i * (w + gp), a.y + a.h - h, w, h};
}
ui::Rect ed_add_key(int i)             // Add Item's 0 Magic Only / All, 1 Find
{
    const ui::Rect r = ed_row_rect(0);
    const int gp = ui::gap(), w = (r.w - gp) / 2;
    return {r.x + i * (w + gp), r.y, w, r.h};
}
ui::Rect ed_undo_rect() { return pg_mid(); }

void ed_say(const char* m, bool bad)
{
    strlcpy(ed_msg, m, sizeof ed_msg);
    ed_msg_bad = bad;
}

void draw_editor_row(int r, int k)
{
    const ui::Rect row = ed_row_rect(r);
    const int gp = ui::gap(), lh = ui::line_h(ui::Font::Small), ty = row.y + (row.h - lh) / 2;
    char nm[48];
    switch (ed_tab) {
    case EdTab::Stats: {
        if (k == 0) {
            if (!play::edit_member_name(ed_m, nm, sizeof nm)) nm[0] = 0;
            ui::text(row.x + gp, ty, "Name", style::kTextMuted, ui::Font::Small);
            ui::key(ed_value_rect(r), nm);
            return;
        }
        play::EditField f{};
        if (!play::edit_field(ed_m, k - 1, f)) return;
        ui::text(row.x + gp, ty, f.label, style::kTextMuted, ui::Font::Small);
        ui::key(ed_value_rect(r), f.shown, f.kind == play::EditKind::Choice ? ui::KeyStyle::Dim : ui::KeyStyle::Normal);
        ui::key(ed_step_rect(r, -1), "-", f.can_down ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key(ed_step_rect(r, 1), "+", f.can_up ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        return;
    }
    case EdTab::Items: {
        play::EditItem it{};
        if (!play::edit_item(ed_m, k, it)) return;
        char line[64];
        snprintf(line, sizeof line, "%s%s%s%s", it.readied ? "* " : "", it.name, it.cursed ? " (cursed)" : "",
                 it.unknown ? " (?)" : "");
        ui::key(row, "", k == ed_sel ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
        ui::text(row.x + gp * 2, ty, line, style::kText, ui::Font::Small);
        return;
    }
    case EdTab::Add:
        if (!play::edit_catalogue_name(k, nm, sizeof nm)) return;
        break;
    case EdTab::Spells: {
        if (!play::edit_spell_name(ed_m, false, k, nm, sizeof nm)) return;
        // (its level at the right - Tom, 2026-12-12: "nothing to tell you what level the spell is")
        char hd[32];
        int lv = 0;
        for (int j = k; j >= 0 && !lv; --j)
            if (play::edit_spell_heading(ed_m, false, j, hd, sizeof hd) && hd[0]) {
                const char* q = strstr(hd, "Level ");
                lv = q ? atoi(q + 6) : 0;
            }
        ui::key(row, "");
        ui::text(row.x + gp * 2, ty, nm, style::kText, ui::Font::Small);
        if (lv) {
            snprintf(hd, sizeof hd, "Level %d", lv);
            ui::text(row.x + row.w - gp * 2 - ui::text_width(hd, ui::Font::Small), ty, hd, style::kTextMuted, ui::Font::Small);
        }
        return;
    }
    case EdTab::Effects:
        if (!play::edit_effect_name(ed_m, k, nm, sizeof nm)) return;
        break;
    }
    ui::key(row, "");
    ui::text(row.x + gp * 2, ty, nm, style::kText, ui::Font::Small);
}

void draw_editor_kb();
void draw_editor()
{
    if (ed_kb != -1) {
        draw_editor_kb();
        return;
    }
    // (the header row: the member and the limits)
    ui::gfx().fillRect(0, 0, ui::width(), ui::header_h(), style::kBackground);
    char nm[24];
    if (!play::edit_member_name(ed_m, nm, sizeof nm)) nm[0] = 0;
    const int members = play::edit_members();
    ui::key_arrow(ed_top_rect(0), ui::Arrow::Left, members > 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    ui::key(ed_top_rect(1), nm, ui::KeyStyle::Lit);
    ui::key_arrow(ed_top_rect(2), ui::Arrow::Right, members > 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    const bool game = play::edit_game_limits();
    ui::key2(ed_top_rect(3), "Limits", game ? "Game's" : "None", game ? ui::KeyStyle::Normal : ui::KeyStyle::Lit);
    for (int i = 0; i < kEdTabs; ++i)
        ui::key_small(ed_tab_rect(i), kEdTabName[i], static_cast<int>(ed_tab) == i ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    const int room = ed_rows_room(), n = ed_count(), top = ed_rows_top();
    if (ed_pg >= ed_pages()) ed_pg = ed_pages() - 1;
    if (ed_pg < 0) ed_pg = 0;
    if (ed_tab == EdTab::Add) {
        ui::key(ed_add_key(0), ed_magic ? "Magic Items" : "All Items", ed_magic ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
        ui::key(ed_add_key(1), "Find A-Z");
    }
    for (int r = 0; r < room && ed_pg * room + r < n; ++r) draw_editor_row(top + r, ed_pg * room + r);
    if (n == 0) {
        const char* none = ed_tab == EdTab::Items ? "Nothing carried."
                         : ed_tab == EdTab::Add ? "The game's items aren't prepared yet: Settings - System - Rescan Card makes them."
                         : ed_tab == EdTab::Spells ? "No spells to learn just now (the levels with slots, the spells "
                                                     "the classes may use)."
                                                   : "No effects the game names.";
        wrap_text(ed_row_rect(top).x + ui::gap(), ed_row_rect(top).y, ed_rows_area().w - ui::gap() * 2, none,
                  ui::Font::Small, style::kTextMuted, true);
    }
    if (ed_tab == EdTab::Items) {
        const bool any = ed_sel >= 0 && ed_sel < n;
        for (int i = 0; i < kEdActs; ++i) ui::key_small(ed_act_rect(i), kEdActName[i], any ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    }
    const ui::Rect m = ed_msg_rect();
    wrap_text(m.x, m.y, m.w,
              ed_msg[0] ? ed_msg : "Save your game first: every change acts at once. Undo All puts them back.",
              ui::Font::Small, ed_msg[0] ? (ed_msg_bad ? style::kGold : style::kText) : style::kGold, true, ed_msg_lines());
    ui::key(pg_back(), "Back");
    ui::key(ed_undo_rect(), "Undo All");
    if (ed_pages() > 1) {
        ui::key_arrow(pg_arrow(0), ui::Arrow::Left, ed_pg > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key_arrow(pg_arrow(1), ui::Arrow::Right, ed_pg < ed_pages() - 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    }
}

// The page opened (the Cheats page's key): the engine's session
void open_editor()
{
    page = Page::Editor;
    menu_note[0] = 0;
    ed_msg[0] = 0;
    ed_kb = -1;
    ed_pg = 0;
    ed_sel = -1;
    ed_on = play::edit_begin();
    if (!ed_on) strlcpy(menu_note, "The Character Editor: only at the exploring or travel menu, with a party - and with "
                                   "memory for it.", sizeof menu_note);
    if (ed_m >= play::edit_members()) ed_m = 0;
    if (ed_tab == EdTab::Add) ed_cat = play::edit_catalogue(ed_magic);
    dirty = true;
}
// Back: the changes kept (the session's end)
void close_editor(bool keep)
{
    if (ed_on) play::edit_end(keep);
    ed_on = false;
}

void ed_set_tab(EdTab t)
{
    ed_tab = t;
    ed_pg = 0;
    ed_sel = -1;
    ed_msg[0] = 0;
    if (t == EdTab::Add) {
        ed_cat = play::edit_catalogue(ed_magic);
        if (!ed_cat) ed_say("The game's items aren't prepared: Settings - System - Rescan Card.", true);
    }
}

void ed_kb_open(int what)
{
    ed_kb = what;
    ed_kb_text[0] = 0;
    dirty = true;
}
bool ed_kb_number() { return ed_kb >= 0; }
ui::Rect ed_kb_key(int k)              // kKbChars' 40 keys, then Del, Space, Cancel, OK
{
    const int gp = 2, top = ui::header_h() + ui::line_h() + ui::gap() * 2;
    const int h = ui::height() - top - gp, kh = (h - gp) / 5, kw = (ui::width() - gp) / kKbCols;
    if (k < kKbKeys) return {gp + (k % kKbCols) * kw, top + (k / kKbCols) * kh, kw - gp, kh - gp};
    const int i = k - kKbKeys, w = (ui::width() - gp) / 4;
    return {gp + i * w, top + 4 * kh, w - gp, kh - gp};
}
bool ed_kb_usable(int k)
{
    if (k >= kKbKeys) return !(k == kKbKeys + 1 && ed_kb != -2);     // (Space: the name's only)
    const char c = kKbChars[k];
    if (ed_kb == -3) return (c >= 'A' && c <= 'Z');
    if (ed_kb_number()) return c >= '0' && c <= '9';
    return true;
}
void draw_editor_kb()
{
    ui::clear();
    char head[64];
    if (ed_kb == -2) strlcpy(head, "Name", sizeof head);
    else if (ed_kb == -3) strlcpy(head, "Find the items starting with", sizeof head);
    else {
        play::EditField f{};
        if (play::edit_field(ed_m, ed_kb, f)) snprintf(head, sizeof head, "%s (%ld-%ld)", f.label, (long)f.lo, (long)f.hi);
        else head[0] = 0;
    }
    ui::header(head, false);
    const int y = ui::header_h() + ui::gap();
    char shown[32];
    snprintf(shown, sizeof shown, "%s_", ed_kb_text);
    ui::text(ui::gap() * 3, y, shown, style::kText);
    static const char* const kLast[4] = {"Del", "Space", "Cancel", "OK"};
    for (int k = 0; k < kKbKeys + 4; ++k) {
        char label[2] = {k < kKbKeys ? kKbChars[k] : '\0', '\0'};
        ui::key(ed_kb_key(k), k < kKbKeys ? label : kLast[k - kKbKeys],
                !ed_kb_usable(k) ? ui::KeyStyle::Dim : k == kKbKeys + 3 ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    }
}
void ed_kb_done(bool ok)
{
    const int what = ed_kb;
    ed_kb = -1;
    dirty = true;
    if (!ok) return;
    if (what == -2) {
        if (ed_kb_text[0] && play::edit_set_name(ed_m, ed_kb_text)) ed_say("Name changed.", false);
        return;
    }
    if (what >= 0) {
        if (!ed_kb_text[0]) return;
        play::EditField f{};
        const long v = atol(ed_kb_text);
        const bool did = play::edit_set(ed_m, what, static_cast<int32_t>(v));
        play::edit_field(ed_m, what, f);
        char line[96];
        snprintf(line, sizeof line, did ? "%s: %s%s" : "%s: not changed%s", f.label, did ? f.shown : "",
                 did && f.value != v ? " (held to its bounds)" : "");
        ed_say(line, !did || f.value != v);
    }
}
void tap_editor_kb(const ui::Tap& t)
{
    for (int k = 0; k < kKbKeys + 4; ++k) {
        if (!ed_kb_key(k).contains(t.x, t.y)) continue;
        if (!ed_kb_usable(k)) return;
        const size_t n = strlen(ed_kb_text);
        const size_t most = ed_kb == -2 ? 15 : ed_kb == -3 ? 1 : 10;
        if (k < kKbKeys) {
            if (ed_kb == -3) {
                // (a letter: the first item starting with it)
                const int at = play::edit_catalogue_find(kKbChars[k]);
                ed_kb = -1;
                if (at >= 0) ed_pg = at / (ed_rows_room() > 0 ? ed_rows_room() : 1);
                char line[48];
                snprintf(line, sizeof line, at >= 0 ? "The %c's." : "No item starts with %c.", kKbChars[k]);
                ed_say(line, at < 0);
                dirty = true;
                return;
            }
            if (n < most) {
                ed_kb_text[n] = kKbChars[k];
                ed_kb_text[n + 1] = 0;
            }
        } else if (k == kKbKeys) {
            if (n) ed_kb_text[n - 1] = 0;
        } else if (k == kKbKeys + 1) {
            if (n && n < most && ed_kb_text[n - 1] != ' ') {
                ed_kb_text[n] = ' ';
                ed_kb_text[n + 1] = 0;
            }
        } else {
            ed_kb_done(k == kKbKeys + 3);
            return;
        }
        dirty = true;
        return;
    }
}

void tap_editor(const ui::Tap& t)
{
    if (ed_kb != -1) {
        tap_editor_kb(t);
        return;
    }
    if (pg_back().contains(t.x, t.y)) {
        page_back();
        return;
    }
    if (ed_undo_rect().contains(t.x, t.y)) {
        // (the party as it was when the page opened; the page goes on with a new session)
        close_editor(false);
        ed_on = play::edit_begin();
        ed_say("Undone: the party is as it was when the editor opened.", false);
        if (ed_tab == EdTab::Add) ed_cat = play::edit_catalogue(ed_magic);
        dirty = true;
        return;
    }
    const int members = play::edit_members();
    for (int i = 0; i < 3; i += 2)
        if (ed_top_rect(i).contains(t.x, t.y) && members > 1) {
            ed_m = (ed_m + (i ? 1 : members - 1)) % members;
            ed_pg = 0;
            ed_sel = -1;
            ed_msg[0] = 0;
            dirty = true;
            return;
        }
    if (ed_top_rect(3).contains(t.x, t.y)) {
        play::edit_set_limits(!play::edit_game_limits());
        ed_say(play::edit_game_limits() ? "Game limits: each game's own bounds."
                                        : "No limits: only what each value's storage holds (255 for a byte).",
               false);
        dirty = true;
        return;
    }
    for (int i = 0; i < kEdTabs; ++i)
        if (ed_tab_rect(i).contains(t.x, t.y)) {
            if (static_cast<int>(ed_tab) != i) ed_set_tab(static_cast<EdTab>(i));
            dirty = true;
            return;
        }
    if (ed_pages() > 1) {
        if (pg_arrow(0).contains(t.x, t.y)) {
            if (ed_pg > 0) --ed_pg, ed_sel = -1, dirty = true;
            return;
        }
        if (pg_arrow(1).contains(t.x, t.y)) {
            if (ed_pg < ed_pages() - 1) ++ed_pg, ed_sel = -1, dirty = true;
            return;
        }
    }
    if (ed_tab == EdTab::Add) {
        if (ed_add_key(0).contains(t.x, t.y)) {
            ed_magic = !ed_magic;
            ed_cat = play::edit_catalogue(ed_magic);
            ed_pg = 0;
            dirty = true;
            return;
        }
        if (ed_add_key(1).contains(t.x, t.y)) {
            ed_kb_open(-3);
            return;
        }
    }
    if (ed_tab == EdTab::Items)
        for (int i = 0; i < kEdActs; ++i)
            if (ed_act_rect(i).contains(t.x, t.y)) {
                if (ed_sel < 0) return;
                char why[64] = {};
                const bool did = play::edit_item_act(ed_m, ed_sel, kEdAct[i], why, sizeof why);
                if (kEdAct[i] == play::ItemAct::Remove && did) ed_sel = -1;
                char line[96];
                snprintf(line, sizeof line, did ? "%s: done." : why[0] ? "%s: %s." : "%s: not now.", kEdActName[i], why);
                ed_say(line, !did);
                dirty = true;
                return;
            }
    const int room = ed_rows_room(), top = ed_rows_top(), n = ed_count();
    for (int r = 0; r < room && ed_pg * room + r < n; ++r) {
        const int k = ed_pg * room + r;
        if (!ed_row_rect(top + r).contains(t.x, t.y)) continue;
        char nm[48], line[96];
        switch (ed_tab) {
        case EdTab::Stats:
            if (k == 0) {
                if (ed_value_rect(top + r).contains(t.x, t.y)) ed_kb_open(-2);
                return;
            }
            for (int dir = -1; dir <= 1; dir += 2)
                if (ed_step_rect(top + r, dir).contains(t.x, t.y)) {
                    if (!play::edit_step(ed_m, k - 1, dir)) ed_say("At its bound.", true);
                    else ed_msg[0] = 0;
                    dirty = true;
                    return;
                }
            if (ed_value_rect(top + r).contains(t.x, t.y)) {
                play::EditField f{};
                if (play::edit_field(ed_m, k - 1, f) && f.kind == play::EditKind::Number) ed_kb_open(k - 1);
                else ed_say("A choice: - and + step through the game's words.", false);
                dirty = true;
            }
            return;
        case EdTab::Items:
            ed_sel = ed_sel == k ? -1 : k;
            ed_msg[0] = 0;
            dirty = true;
            return;
        case EdTab::Add: {
            char why[64] = {};
            play::edit_catalogue_name(k, nm, sizeof nm);
            if (play::edit_catalogue_add(ed_m, k, why, sizeof why)) snprintf(line, sizeof line, "Given: %s.", nm);
            else snprintf(line, sizeof line, "Not given: %s.", why[0] ? why : "no room");
            ed_say(line, why[0] != 0);
            dirty = true;
            return;
        }
        case EdTab::Spells:
            play::edit_spell_name(ed_m, false, k, nm, sizeof nm);
            snprintf(line, sizeof line, play::edit_spell_learn(ed_m, k) ? "Learnt: %s (in the spell book)." : "Not learnt: %s.", nm);
            ed_say(line, false);
            dirty = true;
            return;
        case EdTab::Effects:
            play::edit_effect_name(ed_m, k, nm, sizeof nm);
            snprintf(line, sizeof line, play::edit_effect_remove(ed_m, k) ? "Taken off: %s." : "Not taken off: %s.", nm);
            ed_say(line, false);
            dirty = true;
            return;
        }
    }
}

// ---- The menu pages (Tom's tree, 2026-11-17; their declarations above) -----
bool in_game_menu() { return set_from == SetFrom::InGame; }

enum ItemKind : uint8_t { kIFolder, kIBoard, kIComfort, kIAdnd, kIFix, kIFixGame, kIAction, kIOriginal };
enum Act : uint8_t { kAExit, kARescan, kADevice, kALogScan, kALogRestart, kALogError, kALogMemory, kASend, kAClean };
struct Item {
    uint8_t kind, id;
};
constexpr int kMaxItems = 48;
constexpr int kPerScreen = 8;               // 2 columns, 4 rows

const char* page_name(Page p)
{
    switch (p) {
    case Page::Top: return in_game_menu() ? "Game Menu" : "Settings";
    case Page::Display: return "Display";
    case Page::Audio: return "Audio";
    case Page::Play: return "Game Play";
    case Page::Enhance: return "Enhancements";
    case Page::Adnd: return "AD&D 1E Rules";
    case Page::FixGames: return "Game Fixes";
    case Page::Fixes: return "Game Fixes";
    case Page::Journal: return "Journal";
    case Page::Cheats: return "Cheats";
    case Page::Quick: return "Quick Actions";
    case Page::Editor: return "Character Editor";
    case Page::System: return "System";
    case Page::Device: return "Device Info";
    }
    return "";
}
Page page_parent(Page p)
{
    switch (p) {
    case Page::Enhance:
    case Page::Adnd:
    case Page::FixGames: return Page::Play;
    case Page::Fixes: return Page::FixGames;
    case Page::Device: return Page::System;
    case Page::Editor: return Page::Cheats;
    default: return Page::Top;
    }
}

// The Game Fixes' games, in the series' order (0: Every Game)
constexpr games::Game kFixGameList[] = {
    games::Game::Unknown, games::Game::PoolOfRadiance, games::Game::CurseOfTheAzureBonds,
    games::Game::SecretOfTheSilverBlades, games::Game::PoolsOfDarkness, games::Game::GatewayToTheSavageFrontier,
    games::Game::TreasuresOfTheSavageFrontier, games::Game::ChampionsOfKrynn, games::Game::DeathKnightsOfKrynn,
    games::Game::DarkQueenOfKrynn};
const char* fix_game_name(uint8_t g)
{
    switch (static_cast<games::Game>(g)) {
    case games::Game::PoolOfRadiance: return "PoolRad";
    case games::Game::CurseOfTheAzureBonds: return "Curse";
    case games::Game::SecretOfTheSilverBlades: return "Secret";
    case games::Game::PoolsOfDarkness: return "Darkness";
    case games::Game::GatewayToTheSavageFrontier: return "Gateway";
    case games::Game::TreasuresOfTheSavageFrontier: return "Treasures";
    case games::Game::ChampionsOfKrynn: return "Champions";
    case games::Game::DeathKnightsOfKrynn: return "Knights";
    case games::Game::DarkQueenOfKrynn: return "Queen";
    default: return "Every Game";
    }
}
constexpr uint16_t kEveryGame = 0x3FE;      // (the fixes' games: 1 << each of the nine)
bool fix_on_page(const rules::FixInfo& f, uint8_t g)
{
    if (g == 0) return f.games == kEveryGame;
    return f.games != kEveryGame && (f.games >> g & 1);
}

int page_items(Page p, Item* out)
{
    int n = 0;
    auto add = [&](uint8_t kind, uint8_t id) {
        if (n < kMaxItems) out[n++] = {kind, id};
    };
    switch (p) {
    case Page::Top:
        add(kIFolder, static_cast<uint8_t>(Page::Display));
        add(kIFolder, static_cast<uint8_t>(Page::Audio));
        add(kIFolder, static_cast<uint8_t>(Page::Play));
        if (in_game_menu()) add(kIFolder, static_cast<uint8_t>(Page::Journal));
        if (CYD_CHEATS) add(kIFolder, static_cast<uint8_t>(Page::Cheats));
        if (in_game_menu() && CYD_QUICK_ACTIONS) add(kIFolder, static_cast<uint8_t>(Page::Quick));
        add(kIFolder, static_cast<uint8_t>(Page::System));
        if (in_game_menu()) add(kIAction, kAExit);
        break;
    case Page::Display:
        add(kIBoard, kBright);
        add(kIBoard, kHand);
        add(kIBoard, kRotate);
        add(kIBoard, kInvert);
        add(kIBoard, kSwap);
        add(kIBoard, kCalibrate);
#if defined(BOARD_SIDE_STRIP)
        add(kIBoard, kStrip);
#endif
        break;
    case Page::Play:
        add(kIOriginal, 0);
        add(kIFolder, static_cast<uint8_t>(Page::Enhance));
        if (CYD_ADND_RULES) add(kIFolder, static_cast<uint8_t>(Page::Adnd));
        if (CYD_ITEM_FIXES) add(kIFolder, static_cast<uint8_t>(Page::FixGames));
        break;
    case Page::Enhance: {
        int list[kComforts];
        const int c = comfort_list(list);
        for (int i = 0; i < c; ++i) add(kIComfort, static_cast<uint8_t>(list[i]));
        break;
    }
    case Page::Adnd:
        for (int k = 0; k < rules::kAdndCount; ++k) add(kIAdnd, static_cast<uint8_t>(k));
        break;
    case Page::FixGames:
        add(kIFixGame, 0);
        for (games::Game g : kFixGameList)
            if (g != games::Game::Unknown && (!in_game_menu() || g == game_dirs[game_sel].game))
                add(kIFixGame, static_cast<uint8_t>(g));
        break;
    case Page::Fixes:
        for (int k = 0; k < rules::kFixCount; ++k)
            if (fix_on_page(rules::fix_info(k), fix_game)) add(kIFix, static_cast<uint8_t>(k));
        break;
    case Page::System:
        add(kIAction, kARescan);
        add(kIAction, kAClean);
        add(kIAction, kADevice);
        add(kIAction, kALogScan);
        add(kIAction, kALogRestart);
        add(kIAction, kALogError);
        add(kIAction, kALogMemory);
        add(kIAction, kASend);
        break;
    default: break;
    }
    return n;
}
// A page of keys (not one of its own look: the sounds, the journal, cheats,
// Quick Actions, the device's lines)
bool page_is_grid(Page p)
{
    return p != Page::Audio && p != Page::Journal && p != Page::Cheats && p != Page::Quick && p != Page::Device &&
           p != Page::Editor;
}
int page_screens(Page p)
{
    Item it[kMaxItems];
    const int n = page_items(p, it);
    return n > kPerScreen ? (n + kPerScreen - 1) / kPerScreen : 1;
}

// The bottom corners: Back left, the page arrows right (or the Quick page's "?")
ui::Rect pg_arrow(int i)
{
    const int w = ui::key_h() * 5 / 4, gp = ui::gap();
    return {ui::width() - gp - (2 - i) * (w + gp) + gp, ui::height() - ui::key_h() - gp, w, ui::key_h()};
}
const char* back_label();
ui::Rect pg_back()
{
    const int gp = ui::gap();
    int w = (pg_arrow(0).x - gp * 3) / 2;
    const int need = ui::text_width(back_label(), ui::Font::Normal) + gp * 6;    // ("Back to Game" on 320x240)
    if (w < need) w = need;
    return {gp, ui::height() - ui::key_h() - gp, w, ui::key_h()};
}
ui::Rect pg_mid()               // (between Back and the arrows: the Journal page's book)
{
    const ui::Rect b = pg_back();
    const int gp = ui::gap();
    return {b.x + b.w + gp, b.y, pg_arrow(0).x - gp - (b.x + b.w + gp), b.h};
}
ui::Rect pg_corner()
{
    const ui::Rect l = pg_arrow(0), r = pg_arrow(1);
    return {r.x + r.w - l.h, l.y, l.h, l.h};
}
const char* back_label() { return page == Page::Top ? (in_game_menu() ? "Back to Game" : "Back") : "Back"; }

const char* item_name(const Item& it)
{
    switch (it.kind) {
    case kIFolder: return page_name(static_cast<Page>(it.id));
    case kIBoard: return set_name(SetEntry{false, it.id});
    case kIComfort: return kComfortNames[it.id];
    case kIAdnd: return rules::adnd_info(it.id).name;
    case kIFix: return rules::fix_info(it.id).name;
    case kIFixGame: return fix_game_name(it.id);
    case kIOriginal: return "Original Games";
    case kIAction:
        switch (it.id) {
        case kAExit: return "Exit Game";
        case kARescan: return "Rescan Card";
        case kAClean: return "Clean Up Game Files";
        case kADevice: return "Device Info";
        case kALogScan: return "Card Log";
        case kALogRestart: return "Restart Log";
        case kALogError: return "Error Log";
        case kALogMemory: return "Memory Log";
        case kASend: return "Send Logs";
        }
    }
    return "";
}
bool item_switch(const Item& it) { return it.kind == kIAdnd || it.kind == kIFix || it.kind == kIOriginal; }
bool item_on(const Item& it)
{
    if (it.kind == kIAdnd) return (adnd_on() & rules::adnd_info(it.id).bit) != 0;
    if (it.kind == kIFix) return !fixes_off_now().has(it.id);
    if (it.kind == kIOriginal) return cfg->original != 0;
    return false;
}
const char* original_help()
{
    // (Tom's words, 2026-11-17)
    return "On: the games play exactly as they were published. No corrections or alterations, except those to "
           "make the games work on this device. This disables all the toggles under Enhancements, AD&D 1E "
           "Rules, Game Fixes, and Cheats. They can be enabled individually should you like. Disabling this "
           "option will return your toggles/choices to where they were before enabling it.";
}

// The "?" of a key that isn't a board key or a comfort (those: set_help)
const char* help_name = nullptr;
const char* help_body = nullptr;

void draw_item(const ui::Rect& cell, const Item& it)
{
    switch (it.kind) {
    case kIBoard: draw_set_entry(cell, SetEntry{false, it.id}); return;
    case kIComfort: draw_set_entry(cell, SetEntry{true, it.id}); return;
    default: break;
    }
    if (item_switch(it)) {
        const bool on = item_on(it);
        ui::key2(comfort_key(cell), item_name(it), on ? "On" : "Off", on ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
        ui::key_help(comfort_qmark(cell));
        return;
    }
    ui::key(cell, item_name(it));
}

void draw_audio_page();
void tap_audio_page(const ui::Tap& t);
void draw_journal_page();
void tap_journal_page(const ui::Tap& t);
void draw_device_page();

void draw_game_menu()
{
    if (set_help_on) {
        draw_set_help();
        return;
    }
    if (page == Page::Quick && qt_help) {
        draw_quick_help();
        return;
    }
    ui::clear();
    char title[48];
    if (page == Page::Fixes) snprintf(title, sizeof title, "Game Fixes: %s", fix_game_name(fix_game));
    else strlcpy(title, page_name(page), sizeof title);
    ui::header(title, false);
    switch (page) {
    case Page::Audio: draw_audio_page(); return;
    case Page::Journal: draw_journal_page(); return;
    case Page::Cheats: draw_cheats(); return;
    case Page::Device: draw_device_page(); return;
    case Page::Editor:
        if (!menu_note[0]) {
            draw_editor();
            return;
        }
        ui::key(pg_back(), "Back");
        wrap_text(ui::gap() * 3, journal_area().y + ui::gap() * 2, ui::width() - ui::gap() * 6, menu_note,
                  ui::Font::Normal, style::kText, true);
        return;
    case Page::Quick:
        if (!menu_note[0]) {
            draw_quick();
            return;
        }
        ui::key(pg_back(), "Back");
        wrap_text(ui::gap() * 3, journal_area().y + ui::gap() * 2, ui::width() - ui::gap() * 6, menu_note,
                  ui::Font::Normal, style::kText, true);
        return;
    default: break;
    }
    Item it[kMaxItems];
    const int n = page_items(page, it);
    const int screens = page_screens(page);
    if (page_pg >= screens) page_pg = screens - 1;
    if (page_pg < 0) page_pg = 0;
    const int first = page_pg * kPerScreen;
    for (int i = 0; i < kPerScreen && first + i < n; ++i) draw_item(comfort_cell(journal_area(), i), it[first + i]);
    if (n == 0) wrap_text(ui::gap() * 3, journal_area().y + ui::gap() * 2, ui::width() - ui::gap() * 6,
                          "Nothing here for this game.", ui::Font::Normal, style::kTextMuted, true);
    ui::key(pg_back(), back_label());
    if (screens > 1) {
        ui::key_arrow(pg_arrow(0), ui::Arrow::Left, page_pg > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key_arrow(pg_arrow(1), ui::Arrow::Right, page_pg < screens - 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    }
}

// The logs from the menu: the game screen waits on the card meanwhile (as for
// the book) - the logs and Send Logs' QR code get its memory
void open_log(int which)            // 0-3 a log, 4 Send Logs
{
    if (in_game_menu()) {
        char cpath[96];
        canvas_park_path(cpath, sizeof cpath);
        frame::park(cpath);          // false: the canvas stays (less memory for the logs)
    }
    logui::open_one(which, in_game_menu());
    go(Screen::Logs);
}

void close_book();
void page_back()
{
    if (page == Page::Top) {
        if (in_game_menu()) leave_menu();
        else go(Screen::Home);
        return;
    }
    if (page == Page::Journal) close_book();
    if (page == Page::Editor) close_editor(true);
    page = page_parent(page);
    page_pg = 0;
    menu_note[0] = 0;
    dirty = true;
}
void open_page(Page p)
{
    page = p;
    page_pg = 0;
    menu_note[0] = 0;
    if (p == Page::Quick) open_quick();
    if (p == Page::Journal) {
        const int r = menu_rows();
        // (the page with the latest entry first)
        menu_page = r > 0 && play::journal_seen_count() ? (play::journal_seen_count() - 1) / r : 0;
    }
    dirty = true;
}

void do_action(uint8_t a)
{
    switch (a) {
    case kAExit: menu_esc(); return;
    case kARescan:
        // (in a game: out of it first - the scan remakes the files the game reads)
        if (in_game_menu()) menu_esc();
        rescan();
        return;
    case kAClean:
        // (in a game: out of it first - its files are what this goes through)
        if (in_game_menu()) menu_esc();
        clean_up();
        return;
    case kADevice: open_page(Page::Device); return;
    case kALogScan: open_log(0); return;
    case kALogRestart: open_log(1); return;
    case kALogError: open_log(2); return;
    case kALogMemory: open_log(3); return;
    case kASend: open_log(4); return;
    }
}

bool tap_board_item(int id, const ui::Rect& r, int tx);

void tap_game_menu(const ui::Tap& t)
{
    if (set_help_tap()) {
        help_name = help_body = nullptr;
        dirty = true;
        return;
    }
    if (page == Page::Quick && qt_help) {      // (the "?" page: a tap closes it)
        qt_help = false;
        dirty = true;
        return;
    }
    switch (page) {
    case Page::Audio: tap_audio_page(t); return;
    case Page::Journal: tap_journal_page(t); return;
    case Page::Cheats: tap_cheats(t); return;
    case Page::Device:
        if (pg_back().contains(t.x, t.y)) page_back();
        return;
    case Page::Editor:
        if (menu_note[0]) {
            if (pg_back().contains(t.x, t.y)) page_back();
        } else {
            tap_editor(t);
        }
        return;
    case Page::Quick:
        if (menu_note[0]) {
            if (pg_back().contains(t.x, t.y)) page_back();
        } else {
            tap_quick(t);
        }
        return;
    default: break;
    }
    if (pg_back().contains(t.x, t.y)) {
        page_back();
        return;
    }
    const int screens = page_screens(page);
    if (screens > 1) {
        if (pg_arrow(0).contains(t.x, t.y)) {
            if (page_pg > 0) --page_pg, dirty = true;
            return;
        }
        if (pg_arrow(1).contains(t.x, t.y)) {
            if (page_pg < screens - 1) ++page_pg, dirty = true;
            return;
        }
    }
    Item it[kMaxItems];
    const int n = page_items(page, it);
    const int first = page_pg * kPerScreen;
    for (int i = 0; i < kPerScreen && first + i < n; ++i) {
        const ui::Rect cell = comfort_cell(journal_area(), i);
        if (!cell.contains(t.x, t.y)) continue;
        const Item e = it[first + i];
        switch (e.kind) {
        case kIFolder: open_page(static_cast<Page>(e.id)); return;
        case kIFixGame:
            fix_game = e.id;
            page = Page::Fixes;
            page_pg = 0;
            dirty = true;
            return;
        case kIAction: do_action(e.id); return;
        case kIBoard:
        case kIComfort: {
            const SetEntry se{e.kind == kIComfort, e.id};
            if (set_has_help(se) && comfort_qmark(cell).contains(t.x, t.y)) {
                set_help = se;
                set_help_on = true;
                dirty = true;
                return;
            }
            if (se.comfort) {
                toggle_comfort(se.id);
                if (se.id == kCPoolCls && cfg->pool_classes) {
                    // (Tom, 2026-12-06: turned on, it says what it means for the saves)
                    pool_warn = true;
                    set_help = se;
                    set_help_on = true;
                }
            }
            else if (!tap_board_item(se.id, set_has_help(se) ? comfort_key(cell) : cell, t.x)) return;
            dirty = true;
            return;
        }
        default: break;
        }
        // A switch of the AD&D 1E Rules, the Game Fixes, or Original Games
        if (comfort_qmark(cell).contains(t.x, t.y)) {
            help_name = item_name(e);
            help_body = e.kind == kIAdnd ? rules::adnd_info(e.id).help
                      : e.kind == kIFix  ? rules::fix_info(e.id).help
                                         : original_help();
            set_help = SetEntry{false, 0xFF};
            set_help_on = true;
            dirty = true;
            return;
        }
        if (e.kind == kIAdnd) toggle_adnd(rules::adnd_info(e.id).bit);
        else if (e.kind == kIFix) toggle_fix(e.id);
        else toggle_original();
        dirty = true;
        return;
    }
}

// ---- The Audio page (Tom: today's sounds page as it is) - Game Sound,
// AdLib Music, Volume across the top, the games' effects to hear under them
void draw_audio_page()
{
    ui::key(pg_back(), "Back");
    draw_sounds();
}
void tap_audio_page(const ui::Tap& t)
{
    if (pg_back().contains(t.x, t.y)) {
        page_back();
        return;
    }
    tap_sounds(t);
}

// ---- The Journal page: the entries the game has mentioned so far (a tap
// reads one) and the whole book (the journal PDF, or its text)
bool book_here() { return in_game_menu() && game_dirs[game_sel].journal[0] != 0; }
void draw_journal_page()
{
    const ui::Rect a = journal_area();
    const int pages = menu_note[0] ? 1 : menu_pages();
    ui::key(pg_back(), "Back");
    if (book_here()) ui::key(pg_mid(), "Whole Journal");
    if (pages > 1) {
        ui::key_arrow(pg_arrow(0), ui::Arrow::Left, menu_page > 0 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
        ui::key_arrow(pg_arrow(1), ui::Arrow::Right, menu_page < pages - 1 ? ui::KeyStyle::Normal : ui::KeyStyle::Dim);
    }
    const int x = ui::gap() * 3, wdt = ui::width() - ui::gap() * 6;
    if (menu_note[0]) {
        wrap_text(x, a.y + ui::gap() * 2, wdt, menu_note, ui::Font::Normal, style::kText, true);
        return;
    }
    const int n = play::journal_seen_count();
    if (n == 0) {
        wrap_text(x, a.y + ui::gap() * 2, wdt,
                  "No journal entries yet. When the game tells you to read one, it is listed here.",
                  ui::Font::Normal, style::kText, true);
        return;
    }
    const int r = menu_rows(), rh = menu_row_h();
    for (int i = 0; i < r; ++i) {
        const int k = menu_page * r + i;
        char kind;
        int num;
        if (!play::journal_seen(k, &kind, &num)) break;
        char line[40];
        journal::mention_name(kind, num, line, sizeof line);     // ("Introduction": Gateway's start)
        const int y = a.y + i * rh;
        ui::text(x, y + ui::gap(), line, k == n - 1 ? style::kGold : style::kText);
        if (i + 1 < r) ui::gfx().drawFastHLine(x, y + rh - 1, wdt, style::kKeyEdge);
    }
}
void tap_journal_page(const ui::Tap& t)
{
    if (pg_back().contains(t.x, t.y)) {
        page_back();
        return;
    }
    if (book_here() && pg_mid().contains(t.x, t.y)) {
        if (!open_book()) {
            strlcpy(menu_note, book_missing_text(), sizeof menu_note);
            dirty = true;
        }
        return;
    }
    const int pages = menu_note[0] ? 1 : menu_pages();
    if (pages > 1) {
        if (pg_arrow(0).contains(t.x, t.y)) {
            if (menu_page > 0) --menu_page, dirty = true;
            return;
        }
        if (pg_arrow(1).contains(t.x, t.y)) {
            if (menu_page < pages - 1) ++menu_page, dirty = true;
            return;
        }
    }
    if (menu_note[0]) return;
    const ui::Rect a = journal_area();
    if (!a.contains(t.x, t.y)) return;
    const int i = menu_page * menu_rows() + (t.y - a.y) / menu_row_h();
    char kind;
    int num;
    if (play::journal_seen(i, &kind, &num) && !open_journal(kind, num)) {
        strlcpy(menu_note, "Not enough memory to show the journal entry just now.", sizeof menu_note);
        dirty = true;
    }
}

// ---- Device Info (Tom, 2026-11-17): this software, the games found and
// their releases (Steam, GOG or unknown), what we know of the board
const char* release_name(const library::GameDir& g)
{
    // (the Steam / SNEG releases: the DAX files in <folder>/GAME/<SHORT>, the
    // Gold Box Companion beside them; GOG's: its goggame-<id> icon)
    if (strstr(g.data_dir, "/GAME/") || g.gbc[0]) return "Steam";
    if (strstr(g.icon, "goggame")) return "GOG";
    return "unknown release";
}
void draw_device_page()
{
    ui::key(pg_back(), "Back");
    const ui::Rect a = journal_area();
    const int x = ui::gap() * 3, w = ui::width() - ui::gap() * 6;
    const ui::Font f = ui::Font::Small;
    const int lh = ui::line_h(f) + 1;
    int y = a.y + ui::gap();
    char l[96];
    auto line = [&](const char* s, uint16_t col) {
        if (y + lh <= a.y + a.h) y = wrap_text(x, y, w, s, f, col, true);
    };
    snprintf(l, sizeof l, "Gold Box Game Engine %s (%s)", env_.version, env_.build);
    line(l, style::kGold);
    snprintf(l, sizeof l, "Board: %s", BOARD_NAME);
    line(l, style::kText);
    char ps[24];
    if (ESP.getPsramSize()) snprintf(ps, sizeof ps, "PSRAM %u KB", (unsigned)(ESP.getPsramSize() / 1024));
    else snprintf(ps, sizeof ps, "no PSRAM");
    snprintf(l, sizeof l, "%s, screen %d x %d, %s", ESP.getChipModel(), ui::width(), ui::height(), ps);
    line(l, style::kText);
    snprintf(l, sizeof l, "Memory free %u KB, largest block %u KB",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
    line(l, style::kText);
    y += lh / 2;
    if (in_game_menu()) {
        const library::GameDir& g = game_dirs[game_sel];
        snprintf(l, sizeof l, "%s: %s", games::title(g.game), release_name(g));
        line(l, style::kGold);
        snprintf(l, sizeof l, "Folder: %s", g.folder);
        line(l, style::kText);
        return;
    }
    line("Games on the card:", style::kGold);
    for (int i = 0; i < n_games; ++i) {
        snprintf(l, sizeof l, "%s: %s", games::title(game_dirs[i].game), release_name(game_dirs[i]));
        line(l, style::kText);
    }
}


// ---- Journal ------------------------------------------------------------
// An entry of the Adventurer's Journal (or a tavern tale): the pictures the
// card scan made from the player's own journal PDF (_CYD/<folder>/
// JOURNAL.DAT). Tom, 2026-10-24: each piece at its own width (a heading
// paragraph across the page, then the column's pieces), Zoom = Column (a
// piece across the screen) or Whole (each piece all on the screen), and
// Turn on a map (a quarter turn: its long side along the screen's).
// Prev / Next a screenful (stopping at a piece's start); Back to the game.

constexpr int kMaxJournalPieces = 8;
constexpr int kPieceGap = 6;              // white between an entry's pieces

// Zoom levels (picture entries): a piece across the screen; each piece
// whole on it. (Text entries: Small / Medium / Large text.)
enum { kZoomColumn = 0, kZoomWhole = 1 };
const char* const kZoomSlim[2] = {"Column", "Whole"};
const char* const kTextSlim[3] = {"Small", "Medium", "Large"};
const char* const kGameSlim[2] = {"Normal", "Large"};      // (the game's look: 8 x 8 text, or twice that)

// A piece's rows from JOURNAL.DAT
struct JournalRows : resample::RowSource {
    library::FileSource* src = nullptr;
    journal::PieceInfo p;
    bool row(int y, uint8_t* out) override
    {
        return src && src->read_at(p.offset + static_cast<uint32_t>(y) * p.w, out, static_cast<size_t>(p.w)) ==
                          static_cast<size_t>(p.w);
    }
};

struct JournalView {
    char     kind = 'J';
    int      number = 0;
    int      top = 0;                     // first row on screen (shown pixels)
    int      zoom = kZoomColumn;          // text entries: 0-2 (Small / Medium / Large)
    bool     turn = false;                // Turn (a map's pictures a quarter turn left)
    bool     map = false;                 // the entry is a map: Turn offered
    bool     have = false;
    bool     has_pdf = false;             // the game's folder has a journal PDF (the book view)
    char     why[220] = {};
    journal::Info info;
    int      count = 0;
    journal::PieceInfo piece[kMaxJournalPieces];
    int      black[kMaxJournalPieces] = {};   // each picture's levels (journal::black_point)
    int64_t  k[kMaxJournalPieces] = {};       // shown pixels per scan pixel x 65536
    int      out_w[kMaxJournalPieces] = {}, out_h[kMaxJournalPieces] = {};
    int      y0[kMaxJournalPieces] = {};      // where each piece starts (shown pixels)
    int      maxw = 0;                    // the widest picture (scan pixels)
    int      total_h = 0;
    uint8_t* cache = nullptr;             // the scaler's rows (Scaler::cache_bytes(maxw))
    resample::Scaler sc;
    JournalRows rows;
    int      sc_piece = -1;               // the piece the scaler is set for
    uint8_t  pal[256][3];
    int      pal_black = -1;
    uint8_t  rgb[resample::Scaler::kMaxShown * 3];
    lgfx::rgb888_t line[resample::Scaler::kMaxShown];
    // Text pieces (the Gold Box Companion's, Steam / SNEG): laid out in the
    // engine's font, Zoom picks its size; an entry can mix text and pictures
    // (Pool of Radiance: text, the map, more text)
    bool     text_mode = false;           // only text: Zoom names text sizes
    char*    text = nullptr;              // the text pieces, each 0-terminated
    int      text_at[kMaxJournalPieces] = {};   // piece i's text in it (-1: a picture)
    int      l0[kMaxJournalPieces] = {}, ln[kMaxJournalPieces] = {};   // piece i's lines
    int      n_lines = 0;
    uint16_t line_at[1000], line_len[1000];  // line_len 0: a paragraph's gap
    int      line_px = 16;
    // The book as text (a typeset journal PDF - the Steam / SNEG releases):
    // BOOK.TXT's page book_page of book_pages, one text piece
    bool     book = false;
    int      book_page = 0, book_pages = 0;
    // The game's look (Tom, 2026-10-31): text drawn on the game's own text
    // screen - its border, black inside, the game font chosen in Settings -
    // in the borrowed game canvas (jg_begin); top is then a line number
    bool     game = false;
    ~JournalView()
    {
        free(text);
        free(cache);
    }
};
JournalView* jv = nullptr;
constexpr int kMaxLines = 999;            // (line_at's size - 1)

// ---- The journal's text in the game's look -------------------------------
// Tom, 2026-10-31: "display the text on a black background using the game
// font (the same one chosen in the settings) ... the screen included the
// game border". Text entries (journal entries, tavern tales,
// proclamations) and the typeset book's text pages are drawn into the game
// canvas itself - the frame the game puts round a full-screen text, the
// text in 8 x 8 cells (Zoom: Normal 38 x 22, Large 2x: 19 x 11), wrapped
// at words - shown 1:1 on 320x240 and 1.5x on 480x320 (as the Resource
// Test's 1.5x), its top 24 rows (row 24, the menu line, isn't needed). The
// game screen waits on the card meanwhile (SCREEN.TMP: written once, read
// back into the same memory when the viewer closes) - no memory beyond
// what the viewer had. Picture entries (the scanned GOG journals) keep the
// paper look; the old text look is the fallback when the canvas can't be
// borrowed (no game open, the canvas parked, the card won't take it).
bool jg_saved = false;                    // the game screen is on the card; the canvas is the viewer's
int  jg_zoom = 0;                         // 0 Normal, 1 Large (kept while the board runs)
constexpr int kJgRows = 24;               // canvas cell rows shown (the border's 0-23)
int jg_scale() { return jg_zoom + 1; }
int jg_cols() { return 38 / jg_scale(); }
int jg_lines() { return 22 / jg_scale(); }
bool game_look() { return screen == Screen::Journal && jv && jv->have && jv->game; }
void jg_path(char* out, size_t cap) { library::cache_path("SCREEN.TMP", out, cap); }

// The canvas borrowed (the game screen to the card) and the text screen's
// frame drawn in it; false: the old look (nothing changed)
bool jg_begin()
{
    if (jg_saved) return true;
    if (play_error || frame::parked()) return false;
    char path[96];
    jg_path(path, sizeof path);
    if (!frame::save(path)) {
        memlog::note("journal: game screen not saved - text in the engine's look");
        return false;
    }
    if (!play::text_screen(frame::canvas())) return false;      // (no game: the canvas untouched)
    jg_saved = true;
    return true;
}

// The game screen back (the canvas as it was) and the game's 1:1 layout
void jg_end()
{
    if (!jg_saved) return;
    jg_saved = false;
    char path[96];
    jg_path(path, sizeof path);
    if (!frame::parked() && !frame::restore(path)) {
        // (the game's next screen draws over it; the text that waited is lost)
        memlog::note("journal: game screen not read back from the card - blank until the game draws");
        frame::canvas().fill_black(0, 0, pic::kScreenW, pic::kScreenH);
    }
    frame::set_scale(frame::Scale::One);
    frame::set_left(true);
}

// top kept in range: at most the last page's start (pages of jg_lines()
// lines, as a book's - the last one may end early)
void jg_clamp()
{
    const int rows = jg_lines();
    const int max_top = jv->n_lines > 0 ? (jv->n_lines - 1) / rows * rows : 0;
    if (jv->top > max_top) jv->top = max_top;
    if (jv->top < 0) jv->top = 0;
}

// The text pieces in lines of jg_cols() characters, broken at spaces; a
// paragraph's end (and a piece's) a blank line, never two in a row or one
// at the top
void jg_layout()
{
    JournalView& v = *jv;
    const int cols = jg_cols();
    v.n_lines = 0;
    auto gap = [&](int at) {
        if (v.n_lines == 0 || v.line_len[v.n_lines - 1] == 0 || v.n_lines >= kMaxLines) return;
        v.line_at[v.n_lines] = static_cast<uint16_t>(at);
        v.line_len[v.n_lines++] = 0;
    };
    for (int i = 0; i < v.count; ++i) {
        if (v.text_at[i] < 0) continue;
        const char* t = v.text;
        const int start = v.text_at[i];
        const int n = start + static_cast<int>(strlen(t + start));
        int p0 = start;
        while (p0 < n && v.n_lines < kMaxLines) {
            int end = p0;                              // this paragraph: [p0, end)
            while (end < n && t[end] != '\n') ++end;
            int p = p0;
            while (p < end && t[p] == ' ') ++p;
            while (p < end && v.n_lines < kMaxLines) {
                int fit = end - p <= cols ? end : p + cols;
                if (fit < end) {
                    int k = fit;                       // the last space that ends a line here
                    while (k > p && t[k] != ' ') --k;
                    if (k > p) fit = k;                // (else a word longer than a line: cut)
                }
                int len = fit - p;
                while (len > 0 && t[p + len - 1] == ' ') --len;
                if (len > 0) {
                    v.line_at[v.n_lines] = static_cast<uint16_t>(p);
                    v.line_len[v.n_lines++] = static_cast<uint16_t>(len);
                }
                p = fit;
                while (p < end && t[p] == ' ') ++p;
            }
            gap(end);
            p0 = end + 1;
        }
        gap(n);
    }
    while (v.n_lines > 0 && v.line_len[v.n_lines - 1] == 0) --v.n_lines;
    jg_clamp();
}

// The page shown: the lines from top in the canvas, its rows to the panel
void jg_draw()
{
    JournalView& v = *jv;
    pic::Canvas& c = frame::canvas();
    const int sc = jg_scale();
    c.fill_black(8, 8, pic::kScreenW - 16, 22 * 8);
    for (int r = 0; r < jg_lines() && v.top + r < v.n_lines; ++r) {
        const int k = v.top + r;
        if (v.line_len[k]) play::text_line(c, v.text + v.line_at[k], v.line_len[k], 8, 8 + r * 8 * sc, sc);
    }
    frame::set_left(false);
    frame::set_scale(ui::large() ? frame::Scale::OneAndHalf : frame::Scale::One);
    frame::present_rows(0, kJgRows * 8);
}

// Pages: "2 of 3" from the line on top
void jg_pages(int* at, int* pages)
{
    const int rows = jg_lines();
    *pages = jv->n_lines > 0 ? (jv->n_lines - 1) / rows + 1 : 1;
    *at = jv->top + rows >= jv->n_lines ? *pages : jv->top / rows + 1;
}

constexpr int kTextPad = 8;               // a text entry's margins
ui::Font journal_text_font()
{
    if (jv->text_mode) return jv->zoom == 0 ? ui::Font::Small : jv->zoom == 2 ? ui::Font::Large : ui::Font::Normal;
    return jv->zoom == kZoomWhole ? ui::Font::Small : ui::Font::Normal;
}

// Dragging the picture (Tom, 2026-10-09): it moves when the stylus lifts
// (redrawing a scan as it moves would be too slow); taps on its edges too
int  pan_x = 0, pan_y = 0;
bool panning = false;
bool pan_done(int* dx, int* dy)
{
    int x, y;
    const bool on = ui::drag(x, y);
    pan_x += x;
    pan_y += y;
    if (on) {
        panning = true;
        return false;
    }
    const bool done = panning;
    panning = false;
    *dx = pan_x;
    *dy = pan_y;
    pan_x = pan_y = 0;
    return done;
}

// The book view (the journal PDF's pages): a column at a time by default
// (Tom, 2026-10-24)
int  pdf_page = 1;
pdfview::Fit pdf_fit_level = pdfview::Fit::Column;
pdfview::View pdf_v;

ui::Rect journal_area()
{
    const int top = ui::header_h() + 2;
    return {0, top, ui::width(), ui::height() - top - ui::key_h() - ui::gap() * 2};
}
// The viewers - a journal entry, the book (Tom, 2026-10-10): no title bar
// (Back is in the bottom row) and a slim row of keys about 57% of the usual
// height; the page numbers sit in the row between Prev and Next
int slim_h() { return ui::large() ? (game_look() ? 28 : 32) : 22; }   // (480x320: under the 1.5x text screen's 288 rows)
int slim_gap() { return ui::large() ? (game_look() ? 2 : 4) : 3; }
ui::Rect slim_key(int i, int n)
{
    const int gp = slim_gap();
    const int w = (ui::width() - gp * (n + 1)) / n;
    return {gp + i * (w + gp), ui::height() - slim_h() - gp, w, slim_h()};
}
int slim_hit(const ui::Tap& t, int n)
{
    for (int i = 0; i < n; ++i)
        if (slim_key(i, n).contains(t.x, t.y)) return i;
    return -1;
}
ui::Rect view_area() { return {0, 0, ui::width(), ui::height() - slim_h() - slim_gap() * 2}; }
// The page numbers' cell (two small lines, not a key)
void slim_label(const ui::Rect& r, const char* a, const char* b)
{
    const int lh = ui::line_h(ui::Font::Small);
    const int y = r.y + (r.h - lh * (b ? 2 : 1)) / 2;
    ui::text_center({r.x, y, r.w, lh}, a, style::kTextMuted, ui::Font::Small);
    if (b) ui::text_center({r.x, y + lh, r.w, lh}, b, style::kTextMuted, ui::Font::Small);
}

int journal_step() { return view_area().h - 24; }        // a page, keeping a little for context

bool journal_source(fs::File& f)
{
    char path[160];
    library::cache_path(game_dirs[game_sel], "JOURNAL.DAT", path, sizeof path);
    f = sd_fs().open(path, "r");
    return static_cast<bool>(f);
}

// A text piece's lines: each paragraph word-wrapped to the screen, a half
// line between paragraphs; returns its height (with its margins)
int journal_text_piece(int i)
{
    JournalView& v = *jv;
    const ui::Font f = journal_text_font();
    const int room = view_area().w - kTextPad * 2;
    v.line_px = ui::line_h(f) + 2;
    v.l0[i] = v.n_lines;
    const char* t = v.text;
    const int start = v.text_at[i];
    const int n = start + static_cast<int>(strlen(t + start));
    char buf[256];
    int p0 = start;
    while (p0 < n && v.n_lines < kMaxLines) {
        int end = p0;                                  // this paragraph: [p0, end)
        while (end < n && t[end] != '\n') ++end;
        int p = p0;
        while (p < end && v.n_lines < kMaxLines) {
            // The most words from p that fit
            int fit_end = p, k = p;
            while (k < end) {
                int w_end = k;
                while (w_end < end && t[w_end] != ' ') ++w_end;
                const int len = w_end - p;
                if (len >= static_cast<int>(sizeof buf)) break;
                memcpy(buf, t + p, len);
                buf[len] = 0;
                if (ui::text_width(buf, f) > room && fit_end > p) break;
                fit_end = w_end;
                k = w_end < end ? w_end + 1 : w_end;
                if (ui::text_width(buf, f) > room) break;          // one word wider than the screen
            }
            if (fit_end == p) fit_end = end;                       // (nothing measured: the rest)
            v.line_at[v.n_lines] = static_cast<uint16_t>(p);
            v.line_len[v.n_lines] = static_cast<uint16_t>(fit_end - p);
            ++v.n_lines;
            p = fit_end;
            while (p < end && t[p] == ' ') ++p;
        }
        if (end < n && v.n_lines < kMaxLines) {
            v.line_at[v.n_lines] = static_cast<uint16_t>(end);
            v.line_len[v.n_lines] = 0;                 // the gap
            ++v.n_lines;
        }
        p0 = end + 1;
    }
    v.ln[i] = v.n_lines - v.l0[i];
    int h = kTextPad * 2;
    for (int k = v.l0[i]; k < v.n_lines; ++k) h += v.line_len[k] ? v.line_px : v.line_px / 2;
    return h;
}

// Each piece's size on the screen: Column - across the screen (turned: its
// height across it); Whole - all of it in the view; text in the font Zoom
// picks. The pieces one under another, a little white between.
void journal_layout()
{
    JournalView& v = *jv;
    const ui::Rect a = view_area();
    v.total_h = 0;
    v.n_lines = 0;
    for (int i = 0; i < v.count; ++i) {
        if (v.text_at[i] >= 0) {
            v.out_w[i] = a.w;
            v.out_h[i] = journal_text_piece(i);
        } else {
            const journal::PieceInfo& p = v.piece[i];
            const int pw = v.turn ? p.h : p.w, ph = v.turn ? p.w : p.h;
            int64_t k = resample::fit(pw, a.w);
            if (v.zoom == kZoomWhole) {
                const int64_t kh = resample::fit(ph, a.h);
                if (kh < k) k = kh;
            }
            v.k[i] = k;
            v.out_w[i] = resample::shown(pw, k);
            v.out_h[i] = resample::shown(ph, k);
            if (v.out_w[i] > a.w) v.out_w[i] = a.w;
        }
        v.y0[i] = v.total_h + (i ? kPieceGap : 0);
        v.total_h = v.y0[i] + v.out_h[i];
    }
    const int max_top = v.total_h > a.h ? v.total_h - a.h : 0;
    if (v.top > max_top) v.top = max_top;
    if (v.top < 0) v.top = 0;
    v.sc_piece = -1;
}

bool open_journal(char kind, int number)
{
    if (!jv) jv = new (std::nothrow) JournalView;
    if (!jv) return false;
    jv->kind = kind;
    jv->number = number;
    jv->book = false;
    jv->top = 0;
    jv->zoom = kZoomColumn;
    jv->turn = false;
    jv->map = false;
    jv->have = false;
    jv->sc_piece = -1;
    jv->pal_black = -1;
    jv->game = false;
    const library::GameDir& g = game_dirs[game_sel];
    jv->has_pdf = g.journal[0] != 0;
    // Without the pictures: as the original game, the printed journal - or
    // the PDF as a book
    char named[40];
    if (kind == 'I') snprintf(named, sizeof named, "the Introduction");
    else journal::mention_name(kind, number, named, sizeof named);
    // (Tom, 2026-10-31: say plainly which reference and why - never guess
    // at an unknown edition)
    const bool any_journal = g.journal[0] || g.gbc[0];
    snprintf(jv->why, sizeof jv->why, "Read %s in your Adventurer's Journal.%s", named,
             !any_journal ? ""
                          : " This game's journal hasn't been prepared on the card (the scan's log says why): tap "
                            "Rescan on the library page.");
    fs::File f;
    if (journal_source(f)) {
        library::FileSource src(f);
        int first = 0;
        const bool dat = journal::read_info(src, jv->info);
        const bool found = dat && journal::find(src, jv->info, kind, number, &first, &jv->count);
        if (dat && !found) {
            // Prepared, without this one: the edition's journal doesn't have it
            char what[24];
            snprintf(what, sizeof what, "%s", named);
            if (what[0] >= 'a' && what[0] <= 'z') what[0] = static_cast<char>(what[0] - 32);
            snprintf(jv->why, sizeof jv->why, "%s isn't in this edition's journal (%s).%s", what,
                     g.gbc[0] ? "the Gold Box Companion's entries and the journal PDF's text"
                              : "what the card scan found in the journal PDF",
                     jv->has_pdf ? " Journal PDF shows the whole book." : "");
        }
        if (found && jv->count <= kMaxJournalPieces) {
            bool ok = true;
            jv->maxw = 0;
            free(jv->text);
            jv->text = nullptr;
            free(jv->cache);
            jv->cache = nullptr;
            int text_len = 0, n_text = 0;
            for (int i = 0; i < jv->count && ok; ++i) {
                ok = journal::piece(src, jv->info, first + i, jv->piece[i]) && jv->piece[i].w <= 1700;
                if (!ok) break;
                if (jv->piece[i].text()) {
                    ++n_text;
                    text_len += (jv->piece[i].h < 16000 ? jv->piece[i].h : 16000) + 1;
                } else if (jv->piece[i].w > jv->maxw) {
                    jv->maxw = jv->piece[i].w;
                }
            }
            jv->text_mode = ok && n_text == jv->count;
            if (jv->text_mode) jv->zoom = 1;               // (Medium)
            // A map: marked in the PDF's table; the Companion's pictures
            // (the Steam / SNEG journals) are all maps and drawings
            if (ok && jv->maxw > 0) {
                const journal::Table* t = journal::find_table(jv->info.pdf_id);
                jv->map = jv->info.version == 2 || (t && journal::is_map(*t, kind, number));
            }
            // The pictures' rows while drawing; each one's levels
            if (ok && jv->maxw > 0) {
                jv->cache = static_cast<uint8_t*>(malloc(resample::Scaler::cache_bytes(jv->maxw)));
                ok = jv->cache != nullptr;
                for (int i = 0; i < jv->count && ok; ++i)
                    jv->black[i] = jv->piece[i].text() ? 0 : journal::piece_black(src, jv->piece[i], jv->cache);
            }
            // Text pieces: their text, laid out in the engine's font
            if (ok && n_text) {
                jv->text = static_cast<char*>(malloc(static_cast<size_t>(text_len)));
                ok = jv->text != nullptr;
                int at = 0;
                for (int i = 0; i < jv->count && ok; ++i) {
                    jv->text_at[i] = -1;
                    if (!jv->piece[i].text()) continue;
                    const int len = jv->piece[i].h < 16000 ? jv->piece[i].h : 16000;
                    ok = src.read_at(jv->piece[i].offset, reinterpret_cast<uint8_t*>(jv->text + at), len) ==
                         static_cast<size_t>(len);
                    jv->text[at + len] = 0;
                    jv->text_at[i] = at;
                    at += len + 1;
                }
            } else {
                for (int i = 0; i < jv->count; ++i) jv->text_at[i] = -1;
            }
            if (ok && (jv->maxw > 0 || n_text)) {
                jv->have = true;
                // Text only: in the game's look when the canvas can be borrowed
                jv->game = jv->text_mode && jg_begin();
                if (jv->game) jg_layout();
                else journal_layout();
            }
            if (!ok) {
                memlog::note("journal entry: not enough memory");
                snprintf(jv->why, sizeof jv->why, "Not enough memory to show %s just now (free %u KB, largest block %u KB).",
                         named, (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
                         (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
            }
        }
        f.close();
    }
    go(Screen::Journal);
    return true;
}

// The book as text (Tom, 2026-10-31: the typeset Steam / SNEG journal
// shown on the board): BOOK.TXT, the text the card scan read from the
// player's own PDF, page p laid out as a text entry (Zoom: Small / Medium
// / Large text); Prev / Next go on to the page before / after. at_end: the
// page's end in view (Prev from the next page). False: no BOOK.TXT.
bool open_text_book(int p, bool at_end)
{
    const library::GameDir& g = game_dirs[game_sel];
    char path[160];
    library::cache_path(g, "BOOK.TXT", path, sizeof path);
    fs::File f = sd_fs().open(path, "r");
    if (!f) return false;
    library::FileSource src(f);
    const int n = journal::book_pages(src);
    uint32_t at = 0, len = 0;
    bool ok = n > 0 && journal::book_page(src, p, &at, &len);
    if (len > 16000) len = 16000;
    if (ok && !jv) jv = new (std::nothrow) JournalView;
    static const char kNoText[] = "(This page has only pictures.)";
    char* t = ok && jv ? static_cast<char*>(malloc(len + sizeof kNoText)) : nullptr;
    if (t) {
        if (src.read_at(at, reinterpret_cast<uint8_t*>(t), len) != len) len = 0;
        t[len] = 0;
        if (len == 0) memcpy(t, kNoText, sizeof kNoText);
    }
    f.close();
    if (!t) {
        if (ok) memlog::note("journal book (text): not enough memory");
        return false;
    }
    const bool was_book = jv->book;
    free(jv->text);
    jv->text = t;
    free(jv->cache);
    jv->cache = nullptr;
    jv->book = true;
    jv->book_page = p;
    jv->book_pages = n;
    jv->kind = 0;
    jv->number = 0;
    jv->count = 1;
    jv->piece[0] = journal::PieceInfo{};
    jv->piece[0].h = static_cast<int>(strlen(t));
    jv->text_at[0] = 0;
    jv->maxw = 0;
    jv->map = jv->turn = false;
    jv->have = jv->text_mode = jv->has_pdf = true;
    jv->sc_piece = -1;
    if (!was_book) jv->zoom = 1;                // (Medium; kept from page to page)
    jv->top = 0;
    jv->game = jg_begin();
    if (jv->game) {
        jg_layout();
        if (at_end) {
            jv->top = jv->n_lines;             // (the page's last screenful)
            jg_clamp();
        }
        go(Screen::Journal);
        return true;
    }
    journal_layout();
    if (at_end) {
        jv->top = jv->total_h;
        journal_layout();                      // (kept in range: the page's last screenful)
    }
    go(Screen::Journal);
    return true;
}

// Keys (Tom, 2026-10-09 / 10 / 24): with the entry, Back | Zoom | (Turn, on
// a map) | Prev | its page | Next; without it, Back | Journal PDF (when
// there is one)
enum JournalKey { kJBack, kJZoom, kJTurn, kJPrev, kJLabel, kJNext, kJPdf };
int journal_keys() { return jv && jv->have ? (jv->map ? 6 : 5) : (jv && jv->has_pdf ? 2 : 1); }
JournalKey journal_key_at(int cell)
{
    const int nk = journal_keys();
    if (nk <= 2) return cell == 0 ? kJBack : kJPdf;
    static const JournalKey k5[5] = {kJBack, kJZoom, kJPrev, kJLabel, kJNext};
    static const JournalKey k6[6] = {kJBack, kJZoom, kJTurn, kJPrev, kJLabel, kJNext};
    return nk == 6 ? k6[cell] : k5[cell];
}

// Picture piece i set up in the scaler (its levels in the palette)
void journal_scaler(library::FileSource& src, int i)
{
    JournalView& v = *jv;
    if (v.sc_piece == i) return;
    if (v.pal_black != v.black[i]) {
        for (int c = 0; c < 256; ++c) journal::level_rgb(c, v.black[i], &v.pal[c][0], &v.pal[c][1], &v.pal[c][2]);
        v.pal_black = v.black[i];
    }
    v.rows.src = &src;
    v.rows.p = v.piece[i];
    v.sc.begin(v.piece[i].w, v.piece[i].h, v.k[i], v.turn, v.cache, &v.rows, v.pal);
    v.sc_piece = i;
}

// Shown rows [r0, r1) of picture piece i (piece-relative) to the panel at y
void journal_draw_picture(library::FileSource& src, int i, int r0, int r1, int y)
{
    JournalView& v = *jv;
    journal_scaler(src, i);
    const int ox = (ui::width() - v.out_w[i]) / 2;
    LGFX& g = ui::gfx();
    if (!v.turn) {
        for (int r = r0; r < r1; ++r) {
            v.sc.line(r, 0, v.out_w[i], v.rgb);
            for (int x = 0; x < v.out_w[i]; ++x) v.line[x] = lgfx::rgb888_t(v.rgb[x * 3], v.rgb[x * 3 + 1], v.rgb[x * 3 + 2]);
            g.pushImage(ox, y + r - r0, v.out_w[i], 1, v.line);
        }
        return;
    }
    // Turned: a column of the screen at a time (each a row of the scan)
    const int n = r1 - r0;
    for (int x = 0; x < v.out_w[i]; ++x) {
        v.sc.column(x, r0, r1, v.rgb);
        for (int r = 0; r < n; ++r) v.line[r] = lgfx::rgb888_t(v.rgb[r * 3], v.rgb[r * 3 + 1], v.rgb[r * 3 + 2]);
        g.pushImage(ox + x, y, 1, n, v.line);
    }
}

void draw_journal()
{
    ui::clear();
    const ui::Rect a = view_area();
    // Just "2 of 3" (Tom, v0.66.1): the entry's number is in its picture
    char page[32];
    int pages = 1, at = 1;
    const bool gl = game_look();
    if (gl) {
        jg_pages(&at, &pages);
    } else if (jv && jv->have && jv->total_h > a.h) {
        pages = (jv->total_h - a.h + journal_step() - 1) / journal_step() + 1;
        at = jv->top + a.h >= jv->total_h ? pages : jv->top / journal_step() + 1;
    }
    snprintf(page, sizeof page, "%d of %d", at, pages);
    if (jv && jv->book) snprintf(page, sizeof page, "%d of %d", jv->book_page, jv->book_pages);   // (the PDF's pages)
    const int nk = journal_keys();
    if (nk >= 5) {
        const bool more = (gl ? jv->top + jg_lines() < jv->n_lines : jv->top + a.h < jv->total_h) ||
                          (jv->book && jv->book_page < jv->book_pages);
        const bool less = jv->top > 0 || (jv->book && jv->book_page > 1);
        for (int c = 0; c < nk; ++c) {
            const ui::Rect r = slim_key(c, nk);
            switch (journal_key_at(c)) {
            case kJBack: ui::key(r, "Back"); break;
            case kJZoom:
                if (gl) {
                    ui::key(r, kGameSlim[jg_zoom], jg_zoom ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
                    break;
                }
                ui::key(r, jv->text_mode ? kTextSlim[jv->zoom] : kZoomSlim[jv->zoom],
                        jv->zoom != (jv->text_mode ? 1 : kZoomColumn) ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
                break;
            case kJTurn: ui::key(r, "Turn", jv->turn ? ui::KeyStyle::Lit : ui::KeyStyle::Normal); break;
            case kJPrev: ui::key(r, "Prev", less ? ui::KeyStyle::Normal : ui::KeyStyle::Dim); break;
            case kJLabel: slim_label(r, page, nullptr); break;
            case kJNext: ui::key(r, "Next", more ? ui::KeyStyle::Normal : ui::KeyStyle::Dim); break;
            default: break;
            }
        }
    } else {
        ui::key(slim_key(0, nk), "Back");
        if (nk == 2) ui::key(slim_key(1, 2), "Journal PDF");
    }
    if (!jv || !jv->have) {
        wrap_text(ui::gap() * 3, a.y + ui::gap() * 2, ui::width() - ui::gap() * 6, jv ? jv->why : "",
                  ui::Font::Normal, style::kText, true);
        return;
    }
    if (gl) {
        jg_draw();                          // (the game's text screen)
#if defined(CYD_QEMU)
        qemu::mem_now("journal entry drawn (game look)");
#endif
        return;
    }
    // On white, like the journal's paper
    LGFX& g = ui::gfx();
    g.fillRect(0, a.y, a.w, a.h, TFT_WHITE);
    fs::File f;
    const bool pics = jv->maxw > 0 && journal_source(f);
    library::FileSource src(f);
    for (int i = 0; i < jv->count; ++i) {
        // The rows of this piece in view
        const int v0 = jv->y0[i] > jv->top ? jv->y0[i] : jv->top;
        const int v1 = jv->y0[i] + jv->out_h[i] < jv->top + a.h ? jv->y0[i] + jv->out_h[i] : jv->top + a.h;
        if (v1 <= v0) continue;
        if (jv->text_at[i] >= 0) {
            // A text piece, black on the white
            const ui::Font fnt = journal_text_font();
            g.setClipRect(a.x, a.y, a.w, a.h);
            int y = a.y + jv->y0[i] + kTextPad - jv->top;
            char buf[256];
            for (int k = jv->l0[i]; k < jv->l0[i] + jv->ln[i]; ++k) {
                const int lh = jv->line_len[k] ? jv->line_px : jv->line_px / 2;
                if (y + lh > a.y && y < a.y + a.h && jv->line_len[k]) {
                    const int len =
                        jv->line_len[k] < sizeof buf - 1 ? jv->line_len[k] : static_cast<int>(sizeof buf) - 1;
                    memcpy(buf, jv->text + jv->line_at[k], len);
                    buf[len] = 0;
                    ui::text(a.x + kTextPad, y, buf, TFT_BLACK, fnt);
                }
                y += lh;
                if (y >= a.y + a.h) break;
            }
            g.clearClipRect();
            continue;
        }
        if (!pics) continue;
        ui::card_draw_begin();
        journal_draw_picture(src, i, v0 - jv->y0[i], v1 - jv->y0[i], a.y + v0 - jv->top);
        ui::card_draw_end();
    }
    jv->sc_piece = -1;                    // (the file closes: the scaler's source with it)
    if (pics) f.close();
#if defined(CYD_QEMU)
    qemu::mem_now(jv->turn ? "journal entry drawn (turned)" : "journal entry drawn");
#endif
}

// The journal book needs ~50 KB while it draws a page; beside the Play
// Test that wasn't there any more (Tom, v0.51.0: "This page has no scanned
// picture." again - a memory failure reported as no picture). So while the
// book is open the game screen waits on the card (v0.52.0).
void canvas_park_path(char* out, size_t cap) { library::cache_path("CANVAS.TMP", out, cap); }

void close_book()
{
    pdfview::close();
    if (!frame::parked()) return;
    char path[96];
    canvas_park_path(path, sizeof path);
    if (!frame::unpark(path))
        play_error = "Not enough memory to bring the game screen back after the journal book. Tap Back, then start "
                     "the Play Test again.";
}

void leave_journal()
{
    delete jv;
    jv = nullptr;
    close_book();
    jg_end();                               // (the game screen back from the card)
    // The next one the same text named (Pool's "UNDER ENTRIES 23 AND 14",
    // its City Hall's proclamations): shown at once, one after the other
    char jk;
    int jn;
    if (!from_menu && play::journal_waiting() && play::journal_request(&jk, &jn)) {
        if (open_journal(jk, jn)) return;
        play::journal_failed(jk, jn, "Not enough memory to show the journal entry.", frame::canvas());
    }
    // The Menu (when it opened the entry or the book), or the game screen
    // as it was
    go(from_menu ? Screen::GameMenu : Screen::Play);
}

// The journal PDF as a book (the Menu's Journal PDF tab, or Open Journal
// PDF on an entry): false if there is none or it can't be read
bool open_book()
{
    if (!game_dirs[game_sel].journal[0]) return false;
    // A typeset journal: its text, as the scan read it
    if (book_ready(game_dirs[game_sel])) return open_text_book(1, false);
    char path[200];
    snprintf(path, sizeof path, "%s/%s", games::kRootDir, game_dirs[game_sel].journal);
    struct Job {
        const char* path;
        bool        ok;
    } job{path, false};
    char cpath[96];
    canvas_park_path(cpath, sizeof cpath);
    frame::park(cpath);                  // false: the canvas stays (the card wouldn't take it)
    // PDF parsing on a stack of its own (deep)
    if (!run_on_big_stack([](void* p) { auto* j = static_cast<Job*>(p); j->ok = pdfview::open(j->path); }, &job) ||
        !job.ok) {
        close_book();
        return false;
    }
    pdf_page = 1;
    pdf_fit_level = pdfview::Fit::Column;
    pdf_v = pdfview::View{};
    go(Screen::Pdf);
    return true;
}

// Next / Prev: a screenful, stopping where a piece starts (piece by piece)
void journal_next(const ui::Rect& a)
{
    int to = jv->top + journal_step();
    for (int i = 1; i < jv->count; ++i)
        if (jv->y0[i] > jv->top + 16 && jv->y0[i] < jv->top + a.h) {
            to = jv->y0[i];
            break;
        }
    jv->top = to;
}
void journal_prev(const ui::Rect& a)
{
    int to = jv->top - journal_step();
    for (int i = jv->count - 1; i >= 0; --i)
        if (jv->y0[i] < jv->top - 16 && jv->y0[i] >= jv->top - a.h) {
            to = jv->y0[i];
            break;
        }
    jv->top = to < 0 ? 0 : to;
}

void tap_journal(const ui::Tap& t)
{
    const int nk = journal_keys();
    const int cell = slim_hit(t, nk);
    if (cell < 0) return;
    const JournalKey k = journal_key_at(cell);
    if (k == kJBack) {
        if (jv && jv->book && from_menu) {
            // The menu's book: back to the Journal page (its list)
            page = Page::Journal;
            menu_note[0] = 0;
        }
        leave_journal();
        return;
    }
    if (k == kJPdf) {
        if (!open_book()) {
            strlcpy(jv->why, book_missing_text(), sizeof jv->why);
            dirty = true;
        }
        return;
    }
    if (!jv || !jv->have || k == kJLabel) return;
    if (game_look()) {
        // A page of lines at a time; past the ends, the book's page before /
        // after; Zoom keeps the line on top in view (its page)
        const int rows = jg_lines();
        if (k == kJPrev) {
            if (jv->top > 0) jv->top = jv->top > rows ? (jv->top - 1) / rows * rows : 0;
            else if (jv->book && jv->book_page > 1 && !open_text_book(jv->book_page - 1, true))
                memlog::note("journal book (text): page not shown");
        } else if (k == kJNext) {
            if (jv->top + rows < jv->n_lines) {
                jv->top = jv->top / rows * rows + rows;
                jg_clamp();
            } else if (jv->book && jv->book_page < jv->book_pages && !open_text_book(jv->book_page + 1, false)) {
                memlog::note("journal book (text): page not shown");
            }
        } else if (k == kJZoom) {
            const int off = jv->top < jv->n_lines ? jv->line_at[jv->top] : 0;
            jg_zoom = 1 - jg_zoom;
            jg_layout();
            int line = 0;
            while (line + 1 < jv->n_lines && jv->line_at[line + 1] <= off) ++line;
            jv->top = line / jg_lines() * jg_lines();
            jg_clamp();
        }
        dirty = true;
        return;
    }
    const ui::Rect a = view_area();
    if (k == kJPrev && jv->top == 0 && jv->book && jv->book_page > 1) {
        if (!open_text_book(jv->book_page - 1, true)) memlog::note("journal book (text): page not shown");
        dirty = true;
    } else if (k == kJNext && jv->top + a.h >= jv->total_h && jv->book && jv->book_page < jv->book_pages) {
        if (!open_text_book(jv->book_page + 1, false)) memlog::note("journal book (text): page not shown");
        dirty = true;
    } else if (k == kJPrev && jv->top > 0) {
        journal_prev(a);
        dirty = true;
    } else if (k == kJNext && jv->top + a.h < jv->total_h) {
        journal_next(a);
        journal_layout();                     // (kept in range)
        dirty = true;
    } else if (k == kJZoom || k == kJTurn) {
        // The next level / a quarter turn, the same part of the entry in view
        const int64_t mid = jv->total_h > 0 ? (static_cast<int64_t>(jv->top) + a.h / 2) * 65536 / jv->total_h : 0;
        if (k == kJTurn) jv->turn = !jv->turn;
        else jv->zoom = jv->text_mode ? (jv->zoom + 1) % 3 : 1 - jv->zoom;
        journal_layout();
        jv->top = static_cast<int>(mid * jv->total_h / 65536) - a.h / 2;
        journal_layout();
        dirty = true;
    }
}

// A drag on the entry moves it up or down (when the stylus lifts)
void tick_journal()
{
    int dx, dy;
    if (!pan_done(&dx, &dy) || !jv || !jv->have) return;
    if (game_look()) {
        // (lines of 8 x scale canvas rows; 1.5x on 480x320)
        const int line_px = 8 * jg_scale() * (ui::large() ? 3 : 2) / 2;
        jv->top -= (dy + (dy < 0 ? -line_px / 2 : line_px / 2)) / line_px;
        jg_clamp();
        dirty = true;
        return;
    }
    jv->top -= dy;
    journal_layout();
    dirty = true;
}

// ---- The journal PDF as a book ------------------------------------------
// A column at a time (Tom, 2026-10-24), its width across the screen,
// scrolling down it; Prev / Next go a screenful, then to the next column,
// then the next page. Zoom: Whole (the page) - a tap on the whole page
// shows the column there. Drag up / down to scroll.

ui::Rect pdf_area() { return view_area(); }

// Keys (Tom, 2026-10-09 / 10): Back | Zoom | Prev | the page | Next, slim,
// no title bar - drawn before the page (it takes a while) and again after
// it (the column count and the ends known then)
// (the zoom levels: Column - the start -, Page Width - one book page; a scan
// of two facing pages is two -, Whole - Tom, 2026-11-17)
bool pdf_scrolls() { return pdf_fit_level != pdfview::Fit::Whole; }
void pdf_keys(const ui::Rect& a, bool known)
{
    const bool column = pdf_scrolls();
    const bool width = pdf_fit_level == pdfview::Fit::Width;
    char page[24], col[32];
    snprintf(page, sizeof page, "%d of %d", pdf_page, pdfview::pages());     // just "3 of 48" (Tom, v0.66.1)
    if (width) snprintf(col, sizeof col, "%s", pdf_v.col == 0 ? "Left" : "Right");
    else snprintf(col, sizeof col, "Col %d of %d", pdf_v.col + 1, pdf_v.cols);
    const bool first = pdf_page == 1 && (!column || (pdf_v.col == 0 && pdf_v.vy == 0));
    const bool last = known && pdf_page == pdfview::pages() &&
                      (!column || (pdf_v.col + 1 >= pdf_v.cols && pdf_v.vy + a.h >= pdf_v.shown_h));
    ui::key(slim_key(0, 5), "Back");
    ui::key(slim_key(1, 5), width ? "Page Width" : column ? "Column" : "Whole",
            pdf_fit_level == pdfview::Fit::Column ? ui::KeyStyle::Normal : ui::KeyStyle::Lit);
    ui::key(slim_key(2, 5), "Prev", first ? ui::KeyStyle::Dim : ui::KeyStyle::Normal);
    const ui::Rect lr = slim_key(3, 5);
    ui::gfx().fillRect(lr.x, lr.y, lr.w, lr.h, style::kBackground);
    slim_label(lr, page, known && column && pdf_v.cols > 1 ? col : nullptr);
    ui::key(slim_key(4, 5), "Next", last ? ui::KeyStyle::Dim : ui::KeyStyle::Normal);
}

void draw_pdf()
{
    ui::clear();
    const ui::Rect a = pdf_area();
    pdf_keys(a, false);
    ui::text(ui::gap() * 3, a.y + ui::gap() * 2, "Reading the page...", style::kTextMuted, ui::Font::Small);
    // JPEG decoding on a stack of its own (deep)
    struct Job {
        ui::Rect        a;
        pdfview::Result r;
    } job{a, pdfview::Result::NoMemory};
    run_on_big_stack(
        [](void* p) {
            auto* j = static_cast<Job*>(p);
            j->r = pdfview::draw(pdf_page, j->a, pdf_fit_level, pdf_v);
#if defined(CYD_QEMU)
            qemu::mem_now("book page drawn (on the big stack)");
#endif
        },
        &job);
    LGFX& g = ui::gfx();
    const bool column = pdf_scrolls();
    pdf_keys(a, job.r == pdfview::Result::Ok);
    if (job.r != pdfview::Result::Ok) {
        g.fillRect(0, a.y, a.w, a.h, style::kBackground);
        char why[160];
        if (job.r == pdfview::Result::NoPicture)
            snprintf(why, sizeof why, "This page has no scanned picture.");
        else if (job.r == pdfview::Result::BadData)
            snprintf(why, sizeof why, "This page's picture couldn't be read.");
        else
            snprintf(why, sizeof why, "Not enough memory to show this page (free %u KB, largest block %u KB).",
                     (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024),
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024));
        wrap_text(ui::gap() * 3, a.y + ui::gap() * 2, a.w - ui::gap() * 6, why, ui::Font::Normal, style::kText, true);
    } else if (!column) {
        // Round the page (the "Reading" line)
        g.fillRect(a.x, a.y, a.w, pdf_v.fit.y - a.y, style::kBackground);
        g.fillRect(a.x, pdf_v.fit.y, pdf_v.fit.x - a.x, pdf_v.fit.h, style::kBackground);
    }
}

// A drag on the column moves it up or down (when the stylus lifts)
void tick_pdf()
{
    int dx, dy;
    if (!pan_done(&dx, &dy)) return;
    if (!pdf_scrolls()) return;
    pdf_v.vy -= dy;
    dirty = true;                    // pdfview::draw keeps the view on the column
}

// The next / previous screenful: down the column, the next column, the
// next page (Tom, 2026-10-24: "step through the columns, then pages")
void pdf_next(const ui::Rect& a)
{
    if (pdf_scrolls()) {
        if (pdf_v.vy + a.h < pdf_v.shown_h) {
            pdf_v.vy += a.h - 24;
            return;
        }
        if (pdf_v.col + 1 < pdf_v.cols) {
            ++pdf_v.col;
            pdf_v.vy = 0;
            return;
        }
    }
    if (pdf_page < pdfview::pages()) {
        ++pdf_page;
        pdf_v.col = 0;
        pdf_v.vy = 0;
    }
}
void pdf_prev(const ui::Rect& a)
{
    if (pdf_scrolls()) {
        if (pdf_v.vy > 0) {
            pdf_v.vy = pdf_v.vy > a.h - 24 ? pdf_v.vy - (a.h - 24) : 0;
            return;
        }
        if (pdf_v.col > 0) {
            --pdf_v.col;
            pdf_v.vy = pdfview::kBottom;
            return;
        }
    }
    if (pdf_page > 1) {
        --pdf_page;
        pdf_v.col = pdfview::kLastColumn;
        pdf_v.vy = pdf_scrolls() ? pdfview::kBottom : 0;
    }
}

void tap_pdf(const ui::Tap& t)
{
    const ui::Rect a = pdf_area();
    const int k = slim_hit(t, 5);
    if (k == 3) return;                                       // (the page cell isn't a key)
    if (k == 0) {
        if (from_menu && !jv) {
            // The menu's book: back to the Journal page (its list)
            close_book();
            page = Page::Journal;
            menu_note[0] = 0;
            go(Screen::GameMenu);
            return;
        }
        leave_journal();
        return;
    } else if (k == 2) {
        pdf_prev(a);
    } else if (k == 4) {
        pdf_next(a);
    } else if (k == 1) {
        // Column -> Page Width -> Whole -> Column; the place shown kept (the
        // column / page side under the middle of the view)
        const bool was_scroll = pdf_scrolls();
        pdf_fit_level = pdf_fit_level == pdfview::Fit::Column ? pdfview::Fit::Width
                      : pdf_fit_level == pdfview::Fit::Width  ? pdfview::Fit::Whole
                                                              : pdfview::Fit::Column;
        if (was_scroll && pdf_scrolls() && pdf_v.mid_x >= 0) {
            pdf_v.at_x = pdf_v.mid_x;
            pdf_v.at_y = pdf_v.mid_y;
        } else {
            if (pdf_v.col < 0) pdf_v.col = 0;
            pdf_v.vy = 0;
        }
    } else if (k < 0 && a.contains(t.x, t.y)) {
        if (pdf_fit_level == pdfview::Fit::Whole) {
            // Tap a spot on the whole page: its column, that spot in the middle
            if (!pdf_v.fit.contains(t.x, t.y) || pdf_v.fit.w <= 0 || pdf_v.fit.h <= 0) return;
            pdf_v.at_x = static_cast<int>(static_cast<int64_t>(t.x - pdf_v.fit.x) * pdf_v.page_w / pdf_v.fit.w);
            pdf_v.at_y = static_cast<int>(static_cast<int64_t>(t.y - pdf_v.fit.y) * pdf_v.page_h / pdf_v.fit.h);
            pdf_fit_level = pdfview::Fit::Column;
        } else {
            // The left / right quarter: the column (page side) before / after; above /
            // below the middle: up / down a screenful
            if (t.x < a.x + a.w / 4) {
                if (pdf_v.col > 0) {
                    --pdf_v.col;
                    pdf_v.vy = 0;
                } else {
                    return;
                }
            } else if (t.x >= a.x + a.w * 3 / 4) {
                if (pdf_v.col + 1 < pdf_v.cols) {
                    ++pdf_v.col;
                    pdf_v.vy = 0;
                } else {
                    return;
                }
            } else if (t.y < a.y + a.h / 2) {
                pdf_prev(a);
            } else {
                pdf_next(a);
            }
        }
    } else {
        return;
    }
    dirty = true;                    // pdfview::draw keeps the view on the page
}

void leave_play()
{
    kb_shown = false;
    row_flip = row_walking = false;     // (the next Play Test starts with what it needs)
    map_shown = false;
    delete jv;
    jv = nullptr;
    play::close();
    play_error = nullptr;
    play_depth = 4;
    if (frame::parked()) {
        // Left on the card after the journal book (no memory then): the
        // Play Test's memory is free now
        char path[96];
        canvas_park_path(path, sizeof path);
        frame::unpark(path);
    }
    frame::set_left(false);
    frame::set_scale(cfg->scale_15x ? frame::Scale::OneAndHalf : frame::Scale::One);
    go(Screen::Home);
}

// Shows what the scripts changed: the canvas rows, and the Companion when
// the party moved
// ---- The icon editor's big preview (Tom, 2026-10-10, v0.59.0): the NEW
// icon as large as fits - on 480x320 always, in the Companion strip; on
// 320x240 with Large Icons on (Game menu -> Options), in the empty right
// part of the editor's screen. A tap on it flips ready / action.
// An engine comfort, not the original's: CYD_BIG_ICON_PREVIEW (app/features.h)
// turns it off for ports to bigger screens.
bool big_action = false, big_was = false, big_force = false;

bool big_icon_on()
{
    return comfort_on(kCBigIcon) && play::icon_editing() &&
           (ui::large() || !play::icon_gallery());   // (320x240: the gallery fills the canvas)
}

ui::Rect big_icon_area()
{
    if (ui::large()) return {pic::kScreenW + 4, 4, ui::width() - pic::kScreenW - 8, pic::kScreenH - 8};
    return {140, 12, 168, 176};              // inside the editor's frame, right of the four icons
}

void draw_big_icon()
{
    uint8_t px[24 * 24];
    if (!play::icon_preview(big_action, px)) return;
    const ui::Rect a = big_icon_area();
    const int lh = ui::line_h(ui::Font::Small) + 4;
    int s = (a.w < a.h - lh ? a.w : a.h - lh) / 24;
    if (s < 1) s = 1;
    const int bx = a.x + (a.w - 24 * s) / 2, by = a.y + (a.h - lh - 24 * s) / 2;
    LGFX& g = ui::gfx();
    g.startWrite();
    g.fillRect(a.x, a.y, a.w, a.h, ui::large() ? style::kBackground : frame::colour(0));
    g.fillRect(bx, by, 24 * s, 24 * s, frame::colour(0));       // (behind the see-through pixels, as before)
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x)
            if (px[y * 24 + x] != 0xFF) g.fillRect(bx + x * s, by + y * s, s, s, frame::colour(px[y * 24 + x]));
    g.endWrite();
    ui::text_center({a.x, by + 24 * s + 2, a.w, lh}, big_action ? "Action" : "Ready", style::kText, ui::Font::Small);
}

// ---- The Companion panel's views (Tom, 2026-11-01; CYD_COMPANION_VIEWS,
// app/features.h; the drawing: game/companion.*). 480x320: a tap on the
// panel cycles Map -> Party -> (in a fight) Battle -> Map; a fight starts
// on Battle and gives back the player's view as it ends. 320x240: in a
// fight the Map key shows the Battle view over the game screen. Redrawn
// when what it shows changes (looked at every 150 ms), blinking dots every
// 400 ms; nothing kept but these few words.
struct LgfxPainter final : companion::Painter {
    void fill(int x, int y, int w, int h, uint16_t c) override { ui::gfx().fillRect(x, y, w, h, c); }
    void text(int x, int y, const char* s, uint16_t c) override { ui::text(x, y, s, c, ui::Font::Mono); }
    uint16_t colour(int v) override { return frame::colour(v); }
};
companion::View comp_view = companion::View::Map;   // what the panel shows
companion::View comp_kept = companion::View::Map;   // the player's own view (Map / Party) - back after a fight
bool     comp_fight = false;        // a fight was on at the last look
bool     comp_force = true;         // the panel drawn again whatever changed
bool     comp_blink_on = true;
uint32_t comp_sig = 0, comp_icon_sig = 0, comp_looked = 0, comp_blinked = 0;
bool     press_panel_lit = false;   // the panel lit as the stylus touched

bool comp_on() { return comfort_on(kCCompanion); }
ui::Rect comp_area() { return {pic::kScreenW + 1, 0, ui::width() - pic::kScreenW - 1, pic::kScreenH}; }
bool comp_tappable(int x, int y)
{
    return screen == Screen::Play && ui::large() && comp_on() && !big_icon_on() && !kb_shown && x > pic::kScreenW &&
           y < pic::kScreenH;
}

// 320x240's Map page: the party beside the map (outside fights; no
// startWrite round it - the icons are read from the card, which shares the
// C5's display bus)
void map_page_party(int x, int w)
{
    LgfxPainter p;
    companion::draw_party(p, {x, 0, w, pic::kScreenH}, true, false);
}

// 320x240's Map key in a fight: the battlefield over the game screen
bool draw_battle_page()
{
    if (ui::large() || !comp_on() || !play::fighting()) return false;
    LgfxPainter p;
    ui::gfx().startWrite();
    companion::draw_battle(p, {0, 0, pic::kScreenW, pic::kScreenH}, comp_blink_on, true);
    ui::gfx().endWrite();
    return true;
}

// The battlefield's blinking dots (the panel's, or 320x240's page)
void comp_blink()
{
    if (millis() - comp_blinked < 400) return;
    comp_blinked = millis();
    if (!companion::battle_blinks()) {
        comp_blink_on = true;
        return;
    }
    comp_blink_on = !comp_blink_on;
    LgfxPainter p;
    ui::gfx().startWrite();
    companion::blink_battle(p, comp_blink_on);
    ui::gfx().endWrite();
}

// ---- The 5.0" boards' Companion Strip (Tom, 2026-11-10; BOARD_SIDE_STRIP,
// Settings): 160 x 480 beside the game at 2x, drawn 1:1 with the 4.0"
// panel's pixels - the Party view at the top (room for 8), the map under
// it (in a fight the battlefield in the same 158 rows), the rows under
// that kept for the Companion buttons still to come. Drawn into the
// board's sprite, shown with strip_show; on the Play screen only.
#if defined(BOARD_SIDE_STRIP)
struct StripPainter final : companion::Painter {
    lgfx::LGFX_Sprite& s;
    explicit StripPainter(lgfx::LGFX_Sprite& sp) : s(sp) {}
    void fill(int x, int y, int w, int h, uint16_t c) override { s.fillRect(x, y, w, h, c); }
    void text(int x, int y, const char* t, uint16_t c) override
    {
        s.setFont(&fonts::Font0);
        s.setTextDatum(lgfx::textdatum_t::top_left);
        s.setTextColor(c);
        s.drawString(t, x, y);
    }
    uint16_t colour(int v) override { return frame::colour(v); }
};
constexpr int kStripPartyH = 219, kStripLowY = 220, kStripLowH = 158;   // (8 rows of 26 + the heading; the map's 145 + legend)
bool     strip_force = true, strip_fight = false, strip_blink_on = true;
uint32_t strip_sig = 0, strip_icon_sig = 0, strip_low_sig = 0, strip_looked = 0, strip_blinked = 0;
const geo::Map* strip_map = nullptr;
int      strip_x = -1, strip_y = -1, strip_dir = -1;

void strip_clear()
{
    lgfx::LGFX_Sprite* sp = ui::gfx().strip();
    if (!sp) return;
    sp->fillScreen(style::kBackground);
    ui::gfx().strip_show(0, 0, sp->width(), sp->height());
    strip_force = true;
}

void strip_update()
{
    lgfx::LGFX_Sprite* sp = ui::gfx().strip();
    static bool page_was = false;
    if (!sp) return;
    if (map_shown) {                     // (the Map key's page uses the battle view's geometry meanwhile)
        page_was = true;
        return;
    }
    if (page_was) {
        page_was = false;
        strip_force = true;
    }
    StripPainter p(*sp);
    const int w = sp->width() - 1;       // (column 0 the black edge beside the game)
    const bool fight = play::fighting() && comp_on();
    if (fight != strip_fight) {
        strip_fight = fight;
        strip_force = true;
    }
    if (strip_force) {
        sp->fillScreen(style::kBackground);
        ui::gfx().strip_show(0, 0, sp->width(), sp->height());
    }
    const bool force = strip_force;
    strip_force = false;
    // The party (Companion Views), its icons read only when they change
    if (comp_on() && (force || millis() - strip_looked >= 150)) {
        strip_looked = millis();
        const uint32_t is = play::panel_party_sig(true), sg = play::panel_party_sig(false);
        if (force || is != strip_icon_sig || sg != strip_sig) {
            companion::draw_party(p, {1, 0, w, kStripPartyH}, force || is != strip_icon_sig, false);
            ui::gfx().strip_show(0, 0, sp->width(), kStripPartyH);
        }
        strip_icon_sig = is;
        strip_sig = sg;
    }
    if (fight) {
        const uint32_t sg = play::panel_field_sig();
        if (force || sg != strip_low_sig) {
            companion::draw_battle(p, {1, kStripLowY, w, kStripLowH}, strip_blink_on, false, false);
            ui::gfx().strip_show(0, kStripLowY, sp->width(), kStripLowH);
        }
        strip_low_sig = sg;
        if (millis() - strip_blinked >= 400) {
            strip_blinked = millis();
            if (companion::battle_blinks()) {
                strip_blink_on = !strip_blink_on;
                companion::blink_battle(p, strip_blink_on);
                ui::gfx().strip_show(0, kStripLowY, sp->width(), kStripLowH);
            } else {
                strip_blink_on = true;
            }
        }
        return;
    }
    // The map: drawn again when the party moves, turns or the map changes
    const geo::Map* m = play::map();
    if (!force && m == strip_map && play::pos_x() == strip_x && play::pos_y() == strip_y && play::dir() == strip_dir) return;
    strip_map = m;
    strip_x = play::pos_x();
    strip_y = play::pos_y();
    strip_dir = play::dir();
    sp->fillRect(1, kStripLowY, w, kStripLowH, style::kBackground);
    if (m) {
        const int mx = 1 + (w - kCompCell * geo::kSize - 1) / 2;
        draw_map_grid(*sp, *m, kPlayMap, mx, kStripLowY, kCompCell);
        draw_map_legend(*sp, 1 + 5, kStripLowY + kCompCell * geo::kSize + 4, map_has_places(kPlayMap));
    }
    ui::gfx().strip_show(0, kStripLowY, sp->width(), kStripLowH);
}
#else
void strip_clear() {}
void strip_update() {}
#endif

// The panel as it should be now (480x320; big: the icon editor's preview has it)
void comp_update(bool big)
{
    if (!ui::large()) return;
    using companion::View;
    const bool fight = play::fighting();
    if (fight != comp_fight) {
        comp_fight = fight;
        if (fight && comp_on()) comp_view = View::Battle;
        else if (!fight && comp_view == View::Battle) comp_view = comp_kept;
        comp_force = true;
    }
    // (Save Slot Info: the slot's party is the game screen's - the panel keeps its view, Tom, 2026-12-12)
    if (!comp_on() && comp_view != View::Map) {
        comp_view = comp_kept = View::Map;
        comp_force = true;
    }
    if (big) return;
    if (comp_view == View::Map) {
        if (comp_force || play::pos_x() != play_last_x || play::pos_y() != play_last_y ||
            play::dir() != play_last_dir || play::map() != play_last_map) {
            play_last_x = play::pos_x();
            play_last_y = play::pos_y();
            play_last_dir = play::dir();
            play_last_map = play::map();
            draw_companion(kPlayMap);
        }
        comp_force = false;
        return;
    }
    // (the map drawn again when it comes back)
    play_last_map = nullptr;
    play_last_x = -1;
    if (!comp_force && millis() - comp_looked < 150) {
        if (comp_view == View::Battle) comp_blink();
        return;
    }
    comp_looked = millis();
    LgfxPainter p;
    const ui::Rect r = comp_area();
    const companion::Area a{r.x, r.y, r.w, r.h};
    if (comp_view == View::Party) {
        const uint32_t is = play::panel_party_sig(true), s = play::panel_party_sig(false);
        // (no startWrite round it: outside a fight the icons are read from
        // the card - the C5's card shares the display's bus)
        if (comp_force || is != comp_icon_sig) companion::draw_party(p, a, true);
        else if (s != comp_sig) companion::draw_party(p, a, false);
        comp_icon_sig = is;
        comp_sig = s;
    } else {
        const uint32_t s = play::panel_field_sig();
        if (comp_force || s != comp_sig) {
            ui::gfx().startWrite();
            companion::draw_battle(p, a, comp_blink_on);
            ui::gfx().endWrite();
        }
        comp_sig = s;
        comp_blink();
    }
    comp_force = false;
}

// A tap on the panel: its next view
void comp_cycle()
{
    using companion::View;
    comp_view = comp_view == View::Map ? View::Party : comp_view == View::Party && play::fighting() ? View::Battle : View::Map;
    if (comp_view != View::Battle) comp_kept = comp_view;
    comp_force = true;
    comp_update(false);
}

// The panel lit as the stylus touches it (Tom's tap rule): a gold frame
// round it, gone with the redraw
void comp_press_light()
{
    const ui::Rect r = comp_area();
    ui::gfx().drawRect(r.x, r.y, r.w, r.h, style::kGold);
    ui::gfx().drawRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, style::kGold);
    press_panel_lit = true;
}

// A fight swaps colours 0 and 8 (the field's black shows dark grey);
// Gateway's shows 8 black. Applied over the EGA palette - again whenever
// that palette is put back (draw_play: the game screen after the Game
// menu - Tom, 2026-11-22: PoolRad's wilderness field came back black)
int fight_colours = 0;
void fight_colours_apply()
{
    if (fight_colours == 1) {
        frame::set_palette(0, pic::kEga[8]);
        frame::set_palette(8, pic::kEga[0]);
    } else if (fight_colours == 2) {
        frame::set_palette(8, pic::kEga[0]);
    } else if (fight_colours == 3) {
        frame::set_palette(8, pic::kEga[1]);
    }
}

void present_play()
{
    // A VGA game in 256 colours: its palette changed - the whole screen again
    if (play_palette(false)) {
        frame::present();
        big_force = true;
        if (comp_view == companion::View::Party) comp_force = true;     // (the icons' colours)
    }
    if (play::fight_colours() != fight_colours) {
        fight_colours = play::fight_colours();
        frame::set_ega_palette();
        fight_colours_apply();
        frame::present();
        big_force = true;
        if (comp_view == companion::View::Party) comp_force = true;
    }
    int y0, y1;
    play::take_dirty(y0, y1);
    if (kb_shown && !ui::large() && y0 < text::kTextArea.y0 * 8) y0 = text::kTextArea.y0 * 8;   // under the keys
    if (y1 > y0) frame::present_rows(y0, y1);
    // The icon editor's big preview (after the canvas: on 320x240 it sits over it)
    const bool big = big_icon_on();
    if (big != big_was) {
        big_was = big;
        big_action = false;
        big_force = true;
        if (!big && ui::large()) {
            play_last_map = nullptr;      // the map back in the strip
            comp_force = true;
        }
    }
    if (big && (y1 > y0 || big_force)) draw_big_icon();
    big_force = false;
    const bool want_kb = play::input() != play::Input::None;
    if (want_kb && !kb_shown) {
        kb_shown = true;
        draw_keyboard();
    } else if (!want_kb && kb_shown) {
        kb_shown = false;
        dirty = true;               // the whole game screen again
        return;
    }
    if (kb_shown) return;
    // 320x240: the movement keys while the party can walk, the cursor keys otherwise
    if (!ui::large()) {
        const bool w = play::walking();
        if (w != row_walking) {
            row_walking = w;
            row_flip = false;               // the game moved on: back to what it needs
        }
        const Row want = play::fight_pad() ? Row::Fight : w == row_flip ? Row::Cursor : over_pad() ? Row::Over : Row::Move;
        if (row != want) draw_walk_keys("Look", "Game", true);
    } else if (play::fight_pad() != pad_fight || over_pad() != pad_over) {
        draw_walk_keys("Look", "Game", true);        // the fight's pad (an overland's) comes and goes
    }
    // (onto / off an overland: the movement keys as they act there)
    if (play::move_keys() != pad_look && !play::fight_pad() && (ui::large() || row == Row::Move || row == Row::Over))
        draw_walk_keys("Look", "Game", true);
    comp_update(big);
    strip_update();
}

void draw_play()
{
    if (play_error) {
        ui::clear();
        ui::header("Play Test", true);
        int y = ui::header_h() + ui::gap() * 3;
        wrap_text(ui::gap() * 3, y, ui::width() - ui::gap() * 6, play_error, ui::Font::Normal, style::kText, true);
        return;
    }
    map_shown = false;
    big_force = true;
    frame::set_ega_palette();
    play::draw(frame::canvas());
    play_palette(true);                  // (a VGA game in 256 colours: its palette)
    fight_colours = play::fight_colours();
    fight_colours_apply();               // (a fight's field colours over it, as present_play puts them)
    ui::clear();
    frame::present();
    int y0, y1;
    play::take_dirty(y0, y1);
    kb_shown = false;
    draw_walk_keys("Look", "Game", true);    // Play Test: the game's own Area is on its menu line; Game = the engine's Menu
    play_last_map = nullptr;
    play_last_x = -1;
    comp_force = true;
#if defined(BOARD_SIDE_STRIP)
    strip_force = true;
#endif
    present_play();
}

// The journal entry the game mentioned, shown on the player's next tap
bool play_journal()
{
    char jk;
    int jn;
    if (!play::journal_request(&jk, &jn)) return false;
    if (!CYD_JOURNAL_POPUP) {                        // (switched off: as the original, the tap goes on)
        while (play::journal_request(&jk, &jn)) {}       // (any more named with it too)
        return false;
    }
    if (!open_journal(jk, jn)) {
        play::journal_failed(jk, jn, "Not enough memory to show the journal entry.", frame::canvas());
        present_play();
    }
    return true;
}

// What a press will act on lit up as the stylus touched (Tom, 2026-10-17):
// a key (ui::tap_flash) or a thing on the game screen (play::tap_highlight);
// the tap then doesn't light it again, and a press that ends without a tap
// (a drag) puts it back
bool press_key_lit = false;
bool press_canvas_lit = false;
int  press_y0 = 0, press_y1 = 0;

// A tap on the game screen (or Select at the highlighted thing): what it
// acts on lights up first (Tom, 2026-10-09), then the game takes it
void play_canvas_tap(int cx, int cy)
{
    int y0, y1;
    if (press_canvas_lit) {
        press_canvas_lit = false;              // (lit as the stylus touched)
    } else if (play::tap_highlight(cx, cy, frame::canvas(), &y0, &y1)) {
        frame::present_rows(y0, y1);
        if (play::tap_highlight_blink(frame::canvas())) {
            delay(70);
            frame::present_rows(y0, y1);
        }
    }
    play::tap(cx, cy, frame::canvas());
    play::tap_highlight_end(frame::canvas());
    if (play::exit_requested()) {
        leave_play();
        return;
    }
    present_play();
}

void tap_play(const ui::Tap& t)
{
    if (play_error) {
        if (ui::back_rect().contains(t.x, t.y)) leave_play();
        return;
    }
    if (kb_shown) {
        tap_keyboard(t);
        present_play();
        return;
    }
    if (big_icon_on() && big_icon_area().contains(t.x, t.y)) {
        big_action = !big_action;              // the big preview: ready <-> action
        draw_big_icon();
        return;
    }
    static const play::Act kActs[kWMoveKeys] = {play::Act::TurnLeft, play::Act::StepLeft, play::Act::Forward,
                                                play::Act::StepRight, play::Act::TurnRight, play::Act::TurnAround,
                                                play::Act::Area, play::Act::Look, play::Act::Forward};
    if (map_shown) {
        // The movement keys move the party with the map kept up, redrawn
        // after each step (Tom, v0.84.0: no jumping back to the 3D view);
        // a step that starts something (a message, a menu, a fight) brings
        // the game screen back
        // (Pool's step scripts clear the text with an empty PRINTCLEAR and
        // run on over a few ticks: the map stays while they do - loop())
        for (int k = kWTurnL; k <= kWD7; ++k) {
            if (k > kWAround && k < kWD0) continue;
            const ui::Rect r = walk_key(k);
            if (r.w == 0 || !r.contains(t.x, t.y) || play::fight_pad()) continue;
            if (play::walk_pending()) return;          // (the last step still finishing)
            if (!play::walking()) continue;
            if (k >= kWD0) play::overland_dir(k - kWD0, frame::canvas());
            else play::act(kActs[k], frame::canvas());
            if ((play::walking() || play::walk_pending()) && play::map()) {
                int y0, y1;
                play::take_dirty(y0, y1);           // (shown when the map closes)
                draw_map_page();
                return;
            }
            map_shown = false;
            frame::present();
            redraw_side_keys();
            present_play();
            return;
        }
        // Any other tap closes the map; one on it or on the Map key does only that
        map_shown = false;
        frame::present();
        redraw_side_keys();
        if (t.y < pic::kScreenH || walk_key(kWMap).contains(t.x, t.y)) return;
    }
    if (comp_tappable(t.x, t.y)) {
        // The Companion panel: its next view (a journal entry waiting: that first)
        press_panel_lit = false;
        if (play_journal()) return;
        comp_cycle();
        return;
    }
    for (int k = 0; k < kWKeys; ++k) {
        const ui::Rect r = walk_key(k);
        if (r.w == 0 || !r.contains(t.x, t.y)) continue;
        if (k == kWArea) {          // the Game key: the engine's Menu
            kb_shown = false;
            open_menu();
            return;
        }
        if (k == kWMap) {                       // 320x240: the map over the game screen
            map_shown = true;
            draw_map_page();
            redraw_side_keys();
            return;
        }
        if (k == kWCursor || k == kWMove) {     // 320x240: the other set of keys, by hand
            row_flip = !row_flip;
            draw_walk_keys("Look", "Game", true);
            return;
        }
        // A journal entry the game mentioned: this tap shows it (the game still waits)
        if (play_journal()) return;
        if (k >= kWD0 && k <= kWD7) {
            if (play::fight_pad()) play::fight_dir(k - kWD0, frame::canvas());
            else play::overland_dir(k - kWD0, frame::canvas());
            present_play();
            return;
        }
        if (k == kWFSel) {
            play::fight_select(frame::canvas());
            present_play();
            return;
        }
        int cx, cy;
        switch (k) {
        case kWUp:    play::nav(play::Nav::Up, frame::canvas()); break;
        case kWDown:  play::nav(play::Nav::Down, frame::canvas()); break;
        case kWLeft:  play::nav(play::Nav::Left, frame::canvas()); break;
        case kWRight: play::nav(play::Nav::Right, frame::canvas()); break;
        case kWSel:
            if (play::nav_point(&cx, &cy)) {
                play_canvas_tap(cx, cy);
                return;
            }
            break;
        default: play::act(kActs[k], frame::canvas()); break;
        }
        present_play();
        return;
    }
    int cx, cy;
    if (frame::to_canvas(t.x, t.y, cx, cy)) {
        if (play_journal()) return;
        play_canvas_tap(cx, cy);
    }
}

// ---- Settings: one screen everywhere (the declarations and the comforts:
// above, before the Game menu) ------------------------------------------
// The board's keys (Tom, 2026-10-09): the Brightness slider in a key's
// space; Volume (Tom, 2026-10-24) one key, its left half - and right
// half +, 5% a tap, the percentage between (a muted speaker at 0%); Swap Red/Blue shows red, green and blue blocks to check the
// colours by; Game Sound (Tom, 2026-10-09): the games' effects as on a
// Tandy 1000 (the default) or a PC speaker, or Off; Logs; the board and
// memory line. Recalibrate Touch on every board (v0.103.5: a capacitive
// screen comes calibrated, but Tom's S3 may sit a little off - its own
// calibration, when made, wins); Asset Viewer's scale only on 480x320, not in the
// game (the game is always 1:1).
// What a key is called, and whether it has a "?" (Tom, v0.84.0: every
// switch says what it does)
const char* set_name(const SetEntry& e)
{
    if (e.comfort) return kComfortNames[e.id];
    switch (e.id) {
    case kBright: return "Brightness";
    case kVolume: return "Volume";
    case kSound: return "Game Sound";
    case kMusic: return "AdLib Music";
    case kInvert: return "Invert Colors";
    case kSwap: return "Swap Red/Blue";
    case kRotate: return "Rotate 180";
    case kCalibrate: return "Recalibrate Touch";
    case kScale: return "Asset Viewer";
    case kLogs: return "Logs";
    case kHand: return cfg->left_hand ? "Left Handed" : "Right Handed";
    case kStrip: return "Map / Party Strip";
    default: return "";
    }
}
bool set_has_help(const SetEntry& e)
{
    return e.comfort || e.id == kVolume || e.id == kSound || e.id == kMusic || e.id == kInvert || e.id == kSwap || e.id == kRotate ||
           e.id == kScale || e.id == kHand || e.id == kStrip;
}
const char* set_help_text(const SetEntry& e)
{
    if (e.comfort) return comfort_help_text(e.id);
    switch (e.id) {
    case kVolume:
        return "How loud the game sounds are. Tap the key's left side for 5% less, its right side for 5% more; "
               "at 0% the sound is off (a crossed speaker). Mute turns the sound off at once; tap it again for "
               "the volume you had.";
    case kSound:
        return "The games' own sound effects; tap to go round them. Tandy: the Tandy 1000's three voices and "
               "noise, the better of the two (the default). PC Speaker: the PC's one beeper. Darkness, Gateway, "
               "Treasures: the older games' effects played with that game's recordings, read from its folder "
               "(listed when that game is on the card); one it has no match for plays as Tandy. Pools of Darkness, Gateway and Treasures play their own. The Game menu's Sounds tab "
               "plays each effect.";
    case kMusic:
        return "The games' own music, where the originals play it: Pools of Darkness, Death Knights of Krynn, "
               "Gateway and Treasures of the Savage Frontier have songs at the title and in story scenes (a "
               "sound effect stops them, as in the originals). The card scan turns each song into a sound file "
               "once, from your own game files - it takes a while. The AdLib versions, at the Volume's level.";
    case kInvert:
        return "Some screens show every colour inverted, like a photo negative. If yours does, turn this on.";
    case kSwap:
        return "Some screens swap red and blue. If the Red block looks blue, turn this on.";
    case kRotate:
        return "Turns the picture upside down, for a board standing the other way up. Touch turns with it.";
    case kScale:
        return "Dev Tools' Resource Test: its pictures 1:1 or 1.5 times their size. The game itself is always "
               "shown 1:1, with the Map / Party panel beside it.";
    case kStrip:
        return "On: the game against the screen's left edge and, beside it, the party (classes, hit points, "
               "what ails them) over the map - in a fight the battlefield - drawn at the screen's full "
               "sharpness. Off: the game in the middle with black bars at both sides.";
    case kHand:
        return "Which hand taps the keys under the game. The keys move so that hand covers less of the game: "
               "Right Handed puts Game, Map and the key switch at the left end of the row and the arrows at the "
               "right; Left Handed the other way round. On 480x320 the movement and cursor pads change sides.";
    }
    return "";
}

// The brightness slider inside its cell
ui::Rect slider_track(const ui::Rect& r)
{
    const int lh = ui::line_h(ui::Font::Small);
    const int pad = ui::gap() * 3;
    const int top = r.y + ui::gap() + lh + ui::gap();
    return {r.x + pad, top, r.w - pad * 2, r.y + r.h - ui::gap() - top};
}

void draw_slider(const ui::Rect& r)
{
    LGFX& g = ui::gfx();
    ui::key(r, "");
    char b[32];
    const int v = cfg->brightness, lo = kMinBrightness;
    snprintf(b, sizeof b, "Brightness %d%%", v * 100 / 255);
    ui::text(r.x + ui::gap() * 2, r.y + ui::gap(), b, style::kText, ui::Font::Small);
    const ui::Rect t = slider_track(r);
    const int cy = t.y + t.h / 2, th = ui::large() ? 6 : 4;
    const int pos = t.x + (v - lo) * t.w / (255 - lo);
    g.fillRoundRect(t.x, cy - th / 2, t.w, th, th / 2, style::kKeyEdge);
    g.fillRoundRect(t.x, cy - th / 2, pos - t.x + 1, th, th / 2, style::kGold);
    int kr = t.h / 2 - 1;
    if (kr > (ui::large() ? 11 : 8)) kr = ui::large() ? 11 : 8;
    g.fillCircle(pos, cy, kr, style::kGold);
    g.drawCircle(pos, cy, kr, style::kText);
}

// ---- Game Sound (Tom, 2026-10-24): one key naming the mode in use, a tap
// goes round the modes there are - Tandy, PC Speaker, then Darkness /
// Gateway / Treasures (that game's own recordings, for the older games'
// effects) when that game is on the card. In Darkness, Gateway or
// Treasures the key names that game only (its own sound; no going round).
// No Off: Mute does that.
uint8_t own_sound_mode(games::Game g)
{
    return g == games::Game::PoolsOfDarkness              ? kSoundDarkness
         : g == games::Game::GatewayToTheSavageFrontier   ? kSoundGateway
         : g == games::Game::TreasuresOfTheSavageFrontier ? kSoundTreasures
                                                          : 0;
}
// The game in hand (none at Home)
games::Game sound_game() { return set_from == SetFrom::Home ? games::Game::Unknown : game_dirs[game_sel].game; }
bool sound_mode_ok(uint8_t m)
{
    if (m == kSoundTandy || m == kSoundPc) return true;
    for (int g = 0; g < n_games; ++g)
        if (game_dirs[g].format == library::Format::Dax && own_sound_mode(game_dirs[g].game) == m) return true;
    return false;
}
// The mode the key shows: the game's own, else the setting (Tandy when the
// setting's game isn't on the card)
uint8_t shown_sound_mode()
{
    const uint8_t own = own_sound_mode(sound_game());
    if (own) return own;
    return sound_mode_ok(cfg->sound) ? cfg->sound : kSoundTandy;
}
const char* sound_mode_name(uint8_t m)
{
    switch (m) {
    case kSoundPc: return "PC Speaker";
    case kSoundDarkness: return "Darkness";
    case kSoundGateway: return "Gateway";
    case kSoundTreasures: return "Treasures";
    default: return "Tandy";
    }
}
// What play gets (1 Tandy, 2 PC speaker, 3 off, 4 recorded): muted = off
// (no output at all); in Darkness, Gateway or Treasures their own
// recordings (play: as Tandy); in the older games Darkness / Gateway /
// Treasures = 4 with that game's folder (its ZOUNDS.DAX lent: play's
// lent_setup)
void apply_sound()
{
    const games::Game here = n_games > 0 ? game_dirs[game_sel].game : games::Game::Unknown;
    const uint8_t m = shown_sound_mode();
    uint8_t mode = cfg->volume_muted ? kSoundOff : m == kSoundPc ? kSoundPc : kSoundTandy;
    const char* rec_dir = nullptr;
    games::Game rec = games::Game::Unknown;
    if (mode == kSoundTandy && m != kSoundTandy && !own_sound_mode(here))
        for (int g = 0; g < n_games; ++g)
            if (game_dirs[g].format == library::Format::Dax && own_sound_mode(game_dirs[g].game) == m) {
                mode = 4;
                rec_dir = game_dirs[g].data_dir;
                rec = game_dirs[g].game;
                break;
            }
    play::set_sound(mode, settings_sound_volume(*cfg), rec_dir, rec);
    play::set_music(!cfg->music_off);
}

void draw_game_sound(const ui::Rect& r) { ui::key2(r, "Game Sound", sound_mode_name(shown_sound_mode())); }

void tap_game_sound(const ui::Rect& r)
{
    if (!own_sound_mode(sound_game())) {
        uint8_t m = shown_sound_mode();
        for (int k = 0; k < 6; ++k) {
            m = m == kSoundTandy ? kSoundPc : m == kSoundPc ? kSoundDarkness : m == kSoundTreasures ? kSoundTandy
                                                                                                      : static_cast<uint8_t>(m + 1);
            if (sound_mode_ok(m)) break;
        }
        if (m != cfg->sound) {
            cfg->sound = m;
            settings_save(*cfg);
            apply_sound();
        }
    }
    draw_game_sound(r);
}

// The Volume key (Tom, 2026-10-24): one key, the small "Volume" label at
// its top, "-" at the left and "+" at the right, the percentage between
// them - a crossed speaker at 0%. A tap on the left half takes 5% off, on
// the right half adds 5%; each half takes the tap highlight by itself.
void draw_mute(int cx, int cy, int s, uint16_t col)
{
    LGFX& g = ui::gfx();
    // the speaker: a box and its cone, s high, at the left of the centre
    const int h = s, bw = s / 3 > 2 ? s / 3 : 2, bh = h / 2;
    const int x0 = cx - s;
    g.fillRect(x0, cy - bh / 2, bw, bh, col);
    g.fillTriangle(x0 + bw - 1, cy - bh / 2, x0 + bw * 2 + 1, cy - h / 2, x0 + bw * 2 + 1, cy + h / 2, col);
    g.fillTriangle(x0 + bw - 1, cy - bh / 2, x0 + bw - 1, cy + bh / 2 - 1, x0 + bw * 2 + 1, cy + h / 2, col);
    // the cross, beside it
    const int c = h * 3 / 8, xc = cx + s / 2;
    for (int d = 0; d < (ui::large() ? 3 : 2); ++d) {
        g.drawLine(xc - c + d, cy - c, xc + c + d, cy + c, col);
        g.drawLine(xc - c + d, cy + c, xc + c + d, cy - c, col);
    }
}

// Volume's space: the - / + key, and Mute (half a key) at its right
// (Tom, 2026-10-24: a toggle - on, the sound at 0 with the crossed speaker
// in the Volume key; off, back at the volume it had)
ui::Rect mute_key(const ui::Rect& a) { return {a.x + a.w - a.w / 4, a.y, a.w / 4, a.h}; }
ui::Rect volume_key(const ui::Rect& a) { return {a.x, a.y, a.w - a.w / 4 - ui::gap(), a.h}; }

void draw_volume(const ui::Rect& a)
{
    LGFX& g = ui::gfx();
    ui::key_small(mute_key(a), "Mute", cfg->volume_muted ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    const ui::Rect r = volume_key(a);
    ui::key(r, "");
    ui::text(r.x + ui::gap() * 2, r.y + ui::gap(), "Volume", style::kText, ui::Font::Small);
    const ui::Rect t = slider_track(r);
    const int cy = t.y + t.h / 2;
    int s = t.h - 2;                                    // the - / + signs' size
    if (s > (ui::large() ? 20 : 14)) s = ui::large() ? 20 : 14;
    const int th = ui::large() ? 4 : 3;
    const int pct = settings_volume_pct(*cfg);
    const uint16_t minus = pct > 0 ? style::kGold : style::kTextMuted;
    const uint16_t plus = pct < 100 ? style::kGold : style::kTextMuted;
    g.fillRect(t.x, cy - th / 2, s, th, minus);
    const int px = t.x + t.w - s;
    g.fillRect(px, cy - th / 2, s, th, plus);
    g.fillRect(px + s / 2 - th / 2, cy - s / 2, th, s, plus);
    if (pct == 0) {
        draw_mute(t.x + t.w / 2, cy, s, style::kText);
    } else {
        char b[8];
        snprintf(b, sizeof b, "%d%%", pct);
        ui::text_center({t.x + s, t.y, t.w - s * 2, t.h}, b, style::kText, ui::Font::Normal);
    }
    // the halves: the tap highlight rings the one tapped
    ui::key_zone({r.x, r.y, r.w / 2, r.h});
    ui::key_zone({r.x + r.w / 2, r.y, r.w - r.w / 2, r.h});
}

// A tap in Volume's space at x: Mute on / off, or 5% down (the Volume
// key's left half) or up (its right half) - up while muted un-mutes at
// the volume it had; the keys redrawn either way (it takes the tap
// highlight's ring off)
bool tap_volume(const ui::Rect& a, int x)
{
    bool changed = false;
    const ui::Rect r = volume_key(a);
    if (x >= mute_key(a).x) {
        cfg->volume_muted = !cfg->volume_muted;
        changed = true;
    } else if (cfg->volume_muted) {
        if (x >= r.x + r.w / 2) cfg->volume_muted = 0, changed = true;
    } else {
        const int pct = settings_volume_pct(*cfg);
        int n = pct + (x < r.x + r.w / 2 ? -5 : 5);
        if (n < 0) n = 0;
        if (n > 100) n = 100;
        changed = n != pct;
        if (changed) settings_set_volume_pct(*cfg, n);
    }
    if (changed) {
        apply_sound();
        settings_save(*cfg);
    }
    draw_volume(a);
    return changed;
}

// Brightness from a point on the slider
bool slider_set(const ui::Rect& r, int x)
{
    const ui::Rect t = slider_track(r);
    const int lo = kMinBrightness;
    int v = lo + (x - t.x) * (255 - lo) / (t.w > 0 ? t.w : 1);
    if (v < lo) v = lo;
    if (v > 255) v = 255;
    if (v == cfg->brightness) return false;
    cfg->brightness = static_cast<uint8_t>(v);
    ui::gfx().setBrightness(cfg->brightness);
    return true;
}

void draw_swap(const ui::Rect& r, bool lit)
{
    LGFX& g = ui::gfx();
    ui::key(r, "", lit ? ui::KeyStyle::Lit : ui::KeyStyle::Normal);
    const int lh = ui::line_h(ui::Font::Normal);
    ui::text_center({r.x, r.y + ui::gap(), r.w, lh}, "Swap Red/Blue");
    const int gp = ui::gap();
    const int top = r.y + gp + lh + gp / 2, h = r.y + r.h - gp - top;
    const int w = (r.w - gp * 4) / 3;
    static const uint16_t kCol[3] = {0xF800, 0x07E0, 0x001F};      // pure red, green, blue
    static const char* const kName[3] = {"Red", "Green", "Blue"};
    for (int i = 0; i < 3; ++i) {
        const ui::Rect b{r.x + gp + i * (w + gp), top, w, h};
        g.fillRect(b.x, b.y, b.w, b.h, kCol[i]);
        ui::text_center(b, kName[i], i == 1 ? 0x0000 : 0xFFFF, ui::Font::Small);
    }
}

// The board, the firmware and the memory: three small lines
void draw_info(const ui::Rect& r)
{
    char l[3][64];
    const unsigned fr = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024);
    const unsigned lb = (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024);
    // PSRAM (extra RAM chip): none on the classic boards (their GPIO 16 / 17
    // drive the RGB LED - the original ESP32's PSRAM pins)
    char ps[24];
    if (ESP.getPsramSize()) snprintf(ps, sizeof ps, "PSRAM %u KB", (unsigned)(ESP.getPsramSize() / 1024));
    else snprintf(ps, sizeof ps, "no PSRAM");
    snprintf(l[0], sizeof l[0], "%s (%s)", env_.version, env_.build);
    snprintf(l[1], sizeof l[1], "%s", BOARD_NAME);
    snprintf(l[2], sizeof l[2], "Free %u KB, largest %u KB, %s", fr, lb, ps);
    const int lh = ui::line_h(ui::Font::Small) + 1;
    int y = r.y + (r.h - lh * 3) / 2;
    for (int i = 0; i < 3; ++i, y += lh) ui::text(r.x + ui::gap(), y, l[i], style::kTextMuted, ui::Font::Small);
}

void draw_set_entry(const ui::Rect& cell, const SetEntry& e)
{
    const ui::Rect r = set_has_help(e) ? comfort_key(cell) : cell;
    auto lit = [](bool on) { return on ? ui::KeyStyle::Lit : ui::KeyStyle::Normal; };
    if (e.comfort) {
        const int c = e.id;
        const bool on = comfort_on(c);
        const char* sub = on ? "On" : "Off";
        if (c == kCFont)
            sub = cfg->game_font == kFontClear       ? "Clear"
                : cfg->game_font == kFontClearCaps ? "Clear Caps"
                : cfg->game_font == kFontDarkness  ? "Darkness"
                                                   : "Original";
        ui::key2(r, kComfortNames[c], sub, lit(on));
    } else {
        const PanelPrefs& pp = panel_prefs_get();
        switch (e.id) {
        case kBright: draw_slider(r); break;
        case kVolume: draw_volume(r); break;
        case kSound: draw_game_sound(r); break;
        case kMusic: ui::key2(r, "AdLib Music", cfg->music_off ? "Off" : "On", lit(!cfg->music_off)); break;
        case kInvert: ui::key2(r, "Invert Colors", pp.invert ? "On" : "Off", lit(pp.invert)); break;
        case kSwap: draw_swap(r, pp.swap_rb); break;
        case kRotate: ui::key2(r, "Rotate 180", cfg->flipped ? "On" : "Off", lit(cfg->flipped)); break;
        case kCalibrate: ui::key(r, "Recalibrate Touch"); break;
        case kHand: ui::key(r, cfg->left_hand ? "Left Handed" : "Right Handed"); break;
        case kStrip: ui::key2(r, "Map / Party Strip", cfg->no_strip ? "Off" : "On", lit(!cfg->no_strip)); break;
        case kScale: ui::key2(r, "Asset Viewer", cfg->scale_15x ? "1.5x" : "1:1", lit(cfg->scale_15x)); break;
        case kLogs: ui::key(r, "Logs"); break;
        case kInfo: draw_info(r); break;
        }
    }
    if (set_has_help(e)) ui::key_help(comfort_qmark(cell));
}

// A board key tapped (the Display / Audio pages): false when nothing changed
bool tap_board_item(int id, const ui::Rect& r, int tx)
{
    PanelPrefs pp = panel_prefs_get();
    LGFX& g = ui::gfx();
    switch (id) {
    case kBright:
        if (slider_set(r, tx)) {
            draw_slider(r);
            settings_save(*cfg);
        }
        return false;                    // (drawn already)
    case kVolume: tap_volume(r, tx); return false;
    case kInfo: return false;
    case kSound: tap_game_sound(r); return false;
    case kMusic:
        cfg->music_off = !cfg->music_off;
        play::set_music(!cfg->music_off);
        break;
    case kInvert: pp.invert = !pp.invert; panel_prefs_set(g, pp); break;
    case kSwap: pp.swap_rb = !pp.swap_rb; panel_prefs_set(g, pp); break;
    case kRotate:
        cfg->flipped = !cfg->flipped;
        env_.apply_rotation(cfg->flipped);
        break;
    case kCalibrate: env_.recalibrate(); break;
    case kHand: cfg->left_hand = !cfg->left_hand; break;       // (the game's keys: drawn so on Back to Game)
#if defined(BOARD_SIDE_STRIP)
    case kStrip:
        cfg->no_strip = !cfg->no_strip;
        g.strip_set(!cfg->no_strip);
        break;
#endif
    default: return false;
    }
    settings_save(*cfg);
    return true;
}

// Dragging the brightness slider: the brightness follows; saved when the
// stylus lifts (Volume is - / + taps since 2026-10-24)
bool slider_dragged = false;

bool page_item_cell(int id, ui::Rect* out);
void settings_tick()
{
    int dx, dy, x, y;
    const bool dragging = ui::drag(dx, dy);
    ui::Rect r;
    if (dragging && !set_help_on && ui::touch_point(x, y) && page_item_cell(kBright, &r)) {
        if (slider_dragged || (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h)) {
            slider_dragged = true;
            if (slider_set(r, x)) draw_slider(r);
        }
    } else if (!dragging && slider_dragged) {
        slider_dragged = false;
        settings_save(*cfg);
    }
}

// Home's Settings: the menu pages without the game's own
void draw_settings() { draw_game_menu(); }
void tap_settings(const ui::Tap& t) { tap_game_menu(t); }

// The board key's cell on the page shown (the slider's drag)
bool page_item_cell(int id, ui::Rect* out)
{
    Item it[kMaxItems];
    const int n = page_items(page, it), first = page_pg * kPerScreen;
    for (int i = 0; i < kPerScreen && first + i < n; ++i)
        if (it[first + i].kind == kIBoard && it[first + i].id == id) {
            *out = comfort_cell(journal_area(), i);
            return true;
        }
    return false;
}


} // namespace

void begin(const Env& env, Settings& settings)
{
    env_ = env;
    cfg = &settings;
    frame::set_scale(cfg->scale_15x ? frame::Scale::OneAndHalf : frame::Scale::One);
    // The library as the last scan found it; a scan only when there is none
    // (Tom: scan once, then only on Rescan Card)
    close_file();
    // A restart that wasn't a power-on or reset: noted on the card
    // (_CYD/RESTART.TXT) so the cause can be found later
    const esp_reset_reason_t why = esp_reset_reason();
    const char* why_text = why == ESP_RST_PANIC     ? "a crash (panic)"
                         : why == ESP_RST_INT_WDT   ? "the interrupt watchdog"
                         : why == ESP_RST_TASK_WDT  ? "the task watchdog"
                         : why == ESP_RST_WDT       ? "a watchdog"
                         : why == ESP_RST_BROWNOUT  ? "a brownout (the power supply dipped)"
                                                    : nullptr;
    if (why_text) Serial.printf("[boot] the last restart was %s\n", why_text);
    // A crash's core dump: where it happened (S3, v0.103.1 - decoded on the
    // PC with the build's .elf)
    char* crash = why_text ? static_cast<char*>(malloc(400)) : nullptr;
    if (crash && !crash_summary(crash, 400)) {
        free(crash);
        crash = nullptr;
    }
    if (crash) Serial.printf("[boot] %s\n", crash);
    if (sd_begin() && why_text && sd_fs().exists(games::kRootDir)) {
        char path[96];
        library::cache_path("RESTART.TXT", path, sizeof path);
        fs::File rf = sd_fs().open(path, "a");
        if (rf) {
            rf.printf("%s (%s): the board restarted after %s\n", env.version, env.build, why_text);
            if (crash) rf.printf("  %s\n", crash);
            rf.close();
        }
    }
    free(crash);
    memlog::begin(env.version, BOARD_NAME);
    sendlog::set_build(env.version, env.build);
    if (sd_begin() && library::load_library(game_dirs, library::kMaxGames, &n_games)) {
        scan_result = library::ScanResult::Ok;
        Serial.printf("[library] loaded: %d game folder(s)\n", n_games);
        char line[64];
        snprintf(line, sizeof line, "library: %d game folder(s) from the last scan", n_games);
        memlog::note(line);
        // The pictures the scan makes, for this screen: made now if they're
        // missing (never while the library page shows - Tom, v0.103.1)
        int missing = 0, stale = 0, songs = 0, files = 0;
        for (int i = 0; i < n_games; ++i) {
            if (!picture_ready(game_dirs[i])) ++missing;
            if (journal_stale(game_dirs[i])) ++stale;
            if (!music_ready(game_dirs[i])) ++songs;
            if (!game_files_ready(game_dirs[i])) ++files;
        }
        if (missing || stale || songs || files) make_missing_pictures(missing > 0, stale > 0, songs > 0, files > 0);
        else go(Screen::Home);
    } else {
        rescan();            // ends at its log (Continue -> the library)
    }
}

// A press has started: light what it will act on at once
void press_feedback(const ui::Tap& p)
{
    if (ui::tap_flash(p) >= 0) {
        press_key_lit = true;
        return;
    }
    if (screen != Screen::Play || play_error || kb_shown || map_shown || dirty) return;
    if (big_icon_on() && big_icon_area().contains(p.x, p.y)) return;
    if (comp_tappable(p.x, p.y)) {
        comp_press_light();
        return;
    }
    int cx, cy;
    if (!frame::to_canvas(p.x, p.y, cx, cy)) return;
    int y0, y1;
    if (!play::tap_highlight(cx, cy, frame::canvas(), &y0, &y1)) return;
    frame::present_rows(y0, y1);
    if (play::tap_highlight_blink(frame::canvas())) {
        delay(70);
        frame::present_rows(y0, y1);
    }
    press_canvas_lit = true;
    press_y0 = y0;
    press_y1 = y1;
}

void tick()
{
    memlog::tick(screen == Screen::Play);
    ui::Tap t;
    if (ui::poll_press(t)) press_feedback(t);
    if (ui::poll_tap(t)) {
        if (!press_key_lit) ui::tap_flash(t);    // the tapped key lights up first (Tom, 2026-10-09)
        press_key_lit = false;
        switch (screen) {
        case Screen::Home:     tap_home(t); break;
        case Screen::Files:    tap_files(t); break;
        case Screen::Resources: tap_resources(t); break;
        case Screen::Blocks:   tap_blocks(t); break;
        case Screen::View:     tap_view(t); break;
        case Screen::Look:     tap_look(t); break;
        case Screen::Walk:     tap_walk(t); break;
        case Screen::Play:     tap_play(t); break;
        case Screen::Journal:  tap_journal(t); break;
        case Screen::Pdf:      tap_pdf(t); break;
        case Screen::GameMenu: tap_game_menu(t); break;
        case Screen::Settings: tap_settings(t); break;
        case Screen::GameSettings: tap_settings(t); break;
        case Screen::Dev:      tap_dev(t); break;
        case Screen::Logs:
            if (!logui::tap(t)) {
                if (logui::from_game()) {
                    close_book();            // (the game screen back from the card)
                    go(Screen::GameMenu);
                } else {
                    go(logui::from_scan() ? Screen::Home : Screen::Settings);
                }
            }
            break;
        }
        ui::tap_unflash();           // back as it was, unless the screen changed
        if (press_panel_lit) {       // (lit, but the tap went elsewhere)
            press_panel_lit = false;
            comp_force = true;
        }
        if (press_canvas_lit) {      // (lit, but the tap went elsewhere - a journal entry, the keyboard)
            press_canvas_lit = false;
            if (screen == Screen::Play) {
                play::tap_highlight_end(frame::canvas());
                frame::present_rows(press_y0, press_y1);
            }
        }
    } else if (!ui::pressed() && (press_key_lit || press_canvas_lit || press_panel_lit)) {
        // A press that ended without a tap (a drag): put it back
        if (press_panel_lit) {
            press_panel_lit = false;
            comp_force = true;           // (drawn again by the next present)
        }
        if (press_key_lit) ui::tap_unflash();
        if (press_canvas_lit && screen == Screen::Play) {
            play::tap_highlight_end(frame::canvas());
            frame::present_rows(press_y0, press_y1);
        }
        press_key_lit = press_canvas_lit = false;
    }
    if (screen == Screen::Logs && !dirty) logui::tick();
    if ((screen == Screen::Settings || screen == Screen::GameMenu) && page == Page::Display && !dirty) settings_tick();
#if defined(CYD_QEMU)
    {
        // (the emulator's script: open a journal entry from the game)
        char jk;
        int jn;
        if ((screen == Screen::Play || screen == Screen::Journal) && qemu::journal(&jk, &jn)) {
            from_menu = false;
            open_journal(jk, jn);
        }
        // (and run the game's script from an address: a fight for the screenshots)
        uint16_t ra;
        if (screen == Screen::Play && qemu::runat(&ra))
            Serial.printf("[qemu] runat %04X: %s\n", ra, play::qemu_run_at(ra, frame::canvas()) ? "run" : "not at the exploring menu");

    }
#endif
    if (screen == Screen::Journal && !dirty) tick_journal();
    if (screen == Screen::Pdf && !dirty) tick_pdf();
    if (screen == Screen::Look && !look_error && !dirty) {
        present(look::tick(millis(), frame::canvas()));
        int index = 0;
        const int colour = look::flash(index);
        show_flash(index, colour);
    }
    if (screen == Screen::Play && !play_error && !dirty && map_shown && play::walk_pending()) {
        // The map up while a step's scripts finish: ticks, the map redrawn
        // once the party can walk again; anything for the player brings the
        // game screen back
        play::tick(millis(), frame::canvas());
        if (play::walking() && play::map()) {
            int y0, y1;
            play::take_dirty(y0, y1);
            draw_map_page();
        } else if (!play::walk_pending()) {
            map_shown = false;
            frame::present();
            redraw_side_keys();
            present_play();
        }
    }
    if (screen == Screen::Play && !play_error && !dirty && map_shown && !ui::large() && comp_on() &&
        play::fighting())
        comp_blink();                // (320x240's battlefield page: its blinking dots)
    if (screen == Screen::Play && !play_error && !dirty && !map_shown) {
        play::tick(millis(), frame::canvas());
        present_play();
        int index = 0;
        const int colour = play::flash(index);
        show_flash(index, colour);
    }
    if (screen != Screen::Look && screen != Screen::Play) show_flash(0, -1, false);
#if defined(CYD_QEMU)
    {
        // (the emulator's script: the screen's pixels, once it's drawn)
        char shot_name[24];
        if (!dirty && qemu::shot(shot_name, sizeof shot_name)) ui::qemu_shot(shot_name);
    }
#endif
    if (!dirty) return;
    dirty = false;
    switch (screen) {
    case Screen::Home:     draw_home(); break;
    case Screen::Files:    draw_files(); break;
    case Screen::Resources: draw_resources(); break;
    case Screen::Blocks:   draw_blocks(); break;
    case Screen::View:     draw_view(); break;
    case Screen::Look:     draw_look(); break;
    case Screen::Walk:     draw_walk(); break;
    case Screen::Play:     draw_play(); break;
    case Screen::Journal:  draw_journal(); break;
    case Screen::Pdf:      draw_pdf(); break;
    case Screen::GameMenu: draw_game_menu(); break;
    case Screen::Settings: draw_settings(); break;
    case Screen::GameSettings: draw_settings(); break;
    case Screen::Dev:      draw_dev(); break;
    case Screen::Logs:      logui::draw(); break;
    }
}

} // namespace viewer
