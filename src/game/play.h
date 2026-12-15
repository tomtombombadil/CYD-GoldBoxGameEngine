// Play Test (milestones 4-5): Curse run by its own area scripts from the
// player's files. It starts at the games' party menu (Load Saved Game -
// the GOG release comes with a sample party - BEGIN Adventuring); then
// the opening, events, text, menus and pictures as the party walks.
// What needs more of the party than its list (combat, treasure, checks)
// is passed over and logged.
#pragma once

#include <cstdint>

#include "engine/games.h"
#include "engine/geo.h"
#include "engine/picture.h"
#include "engine/rules.h"

namespace play {

bool available(games::Game g);

// The game screen's depth for game g on this machine: 8 (a byte a pixel,
// the canvas's vga set) for a VGA game where the platform shows 256 colours
// (Pools of Darkness on the boards with PSRAM - plat::vga_screen), else 4
// (the original's EGA mode). The front end makes the canvas so before open.
int canvas_depth(games::Game g);

// Loads the shared pieces and shows the party menu. nullptr = ready, else
// why not. Draws into c. cache_dir: the engine's own folder for this game
// (_CYD/<folder>; what it keeps beside saved games), or nullptr.
const char* open(const char* data_dir, games::Game g, pic::Canvas& c, const char* cache_dir = nullptr);
void close();

// The game program's unpacked copy (Tom, 2026-10-24: slow starts):
// cache_dir/PROGRAM.BIN, made from the player's START.EXE / GAME.EXE when
// it's missing or of another program file (exepack::write_copy); the
// facts read from the program come from it then. The card scan makes it,
// open() checks it (and makes it when it must). made: true when it was
// made now. False: no copy (the program is read packed, as before).
bool prepare_program(const char* data_dir, games::Game g, const char* cache_dir, bool* made = nullptr);
// The card scan's step for a game's own files (Tom, 2026-11-29: everything made from a game's files is made
// by the scan, once): the Character Editor's item catalogue (_CYD/<folder>/ITEMCAT.BIN) and GOG Secret's save
// folder (made, the saves beside the game files moved in). Call it with no game open (after
// prepare_program). made: the catalogue was made now. game_prepared: its catalogue is there (a card
// scanned by an older version: run prepare_game for it before Home, as the boards' "Preparing" step).
bool prepare_game(const char* data_dir, games::Game g, const char* cache_dir, bool* made = nullptr);
bool game_prepared(const char* cache_dir);

enum class Act : uint8_t { TurnLeft, TurnRight, TurnAround, Forward, StepLeft, StepRight, Area, Look };

// Draws the whole game screen.
void draw(pic::Canvas& c);
// A key; false if it does nothing now. While text or a one-choice menu
// waits, any key goes on.
bool act(Act a, pic::Canvas& c);
// A tap on the canvas (pixel x, y): menu words, list lines, "press a key".
void tap(int x, int y, pic::Canvas& c);
// The tap highlight (Tom, 2026-10-09): call before tap(). Lights up what
// the tap will act on; true when the canvas changed (rows *y0..*y1 to
// show). When it was lit already it blanks it first: show that, then call
// tap_highlight_blink (lit again: show that too). tap_highlight_end after
// tap() puts it back unless something was drawn there (marks it dirty).
bool tap_highlight(int x, int y, pic::Canvas& c, int* y0, int* y1);
bool tap_highlight_blink(pic::Canvas& c);
void tap_highlight_end(pic::Canvas& c);
// Moves printing text and pauses on. Call often.
void tick(uint32_t now_ms, pic::Canvas& c);

// Continue (Tom, 2026-11-24 - the Android app's game chooser: "Continue (the
// last save) first"): newest_save - the open game's newest saved game ('A' -
// 'J'; 0 none) by its file's time (plat::file_stamp; without times: the last
// slot there); continue_game - straight from the title sequence (or the party
// menu) into that save, as the party menu's Load Which Game and then BEGIN
// Adventuring do. False: not loaded - the party menu is up, *why says why.
char newest_save();
bool continue_game(char slot, pic::Canvas& c, const char** why = nullptr);

// A save of the game as it is, for a problem report alone (Tom, 2026-11-28 - the Android app's Report a Problem:
// "it would just be at that moment and wouldn't take any of their save slots or overwrite anything"): the files a
// save to slot A writes (the game's own format; the vault, the journal's list), written into `dir` instead of the
// save folder - nothing of the game's own touched. False: no party in play (the titles, a demo, none yet) or it
// couldn't be written.
bool snapshot(const char* dir);

// Esc: back out of a question the Play Test asked (Load Which Game);
// false if there is none (the viewer leaves the Play Test).
bool back(pic::Canvas& c);
// Exit to DOS was chosen on the party menu: true once.
bool exit_requested();
// Where a tap picks the menu line's "Exit" word; false if the line shown
// has none. For a front end with a Back button (the PortMaster port): Back
// is back() first, then a tap here.
bool exit_point(int* x, int* y);

// Typing: the game asks for a number or a line of text (INPUT NUMBER /
// STRING). The front end shows a keyboard while input() != None and sends
// keys: 'A'-'Z', '0'-'9', ' ', punctuation, '\b' = delete, '\n' = done.
enum class Input : uint8_t { None, Number, Text };
Input input();
void input_key(char k, pic::Canvas& c);

// The game mentioned a journal entry ('J'), tavern tale ('T'), Pool's
// proclamation ('P') or the introduction ('I') and now waits for the
// player (Tom, 2026-10-10: the screen stays to be read; the next tap - or
// key - shows the entry instead of going on, and the game still waits
// after the viewer closes): journal_waiting() says one is due;
// journal_request() takes it (true once each, with what to show). A text
// that names several ("UNDER ENTRIES 23 AND 14") leaves the rest waiting:
// the viewer shows them one after the other as each is closed.
bool journal_waiting();
bool journal_request(char* kind, int* number);
// The viewer couldn't show it (memory): the request back, and an error on
// the menu line (it stays until tapped)
void journal_failed(char kind, int number, const char* why, pic::Canvas& c);

// The cursor keys (Tom, 2026-10-10): the games' arrow keys and Enter for
// the highlighted thing on screen - Up / Down move a list's highlight (the
// party menu, the game's list menus, items, goods, spells, a party pick),
// Left / Right the menu line's (Up / Down too when there's no list).
// false: nothing to move. Select: nav_point() gives where the highlighted
// thing is on the canvas; the front end taps there (tap_highlight, tap).
enum class Nav : uint8_t { Up, Down, Left, Right };
bool nav(Nav n, pic::Canvas& c);
bool nav_point(int* x, int* y);
// The party's movement keys are what's wanted now (exploring, or a fighter
// moving / aiming by hand); otherwise the cursor keys (320x240's row
// shows one set or the other - Tom, 2026-10-10)
bool walking();
// What the movement keys do where the party stands (Tom, 2026-11-22: the
// pad drawn so): Turns - turn / step as in a 3D area (Darkness's overland
// turns too); Steps4 - PoolRad's wilderness: Forward / the side-steps /
// Turn Around step north / east / west / south, the turn keys nothing;
// Steps6 - Champions' / Death Knights' / the Dark Queen's overland: those
// four, the turn keys a step north-west / north-east - and all eight ways by
// overland_dir (the name kept for the PortMaster port)
enum class MoveKeys : uint8_t { Turns, Steps4, Steps6 };
MoveKeys move_keys();
// On an overland whose keys step (move_keys() not Turns; Tom, 2026-11-27: the
// board's movement keys there are the fight's 8-way pad): a step that way (0
// north ... 7 north-west) as the original's key for it does; false - not now,
// or no such key in that game (PoolRad's wilderness: the four arrows only)
bool overland_dir(int dir, pic::Canvas& c);
// A step's scripts still running with nothing for the player yet (a script
// between its waits, an empty PRINTCLEAR being shown): the map over the
// game screen can stay up while ticks finish it
bool walk_pending();
// The Cheats tab (Tom, 2026-11-01; features.h CYD_CHEATS, Options::cheats):
// ready only while the party stands at the exploring menu; cheat_open opens
// 0 Healer (the game's temple, free), 1 Merchant (its shops' goods
// together, normal prices, Id free), 2 Sanctuary (its camp, rests never
// interrupted), 3 Trainer (its training hall's party menu: every class,
// free, Modify for anyone) on the game screen - false when not ready
bool cheats_ready();
bool cheat_open(int which, pic::Canvas& c);
#if defined(CYD_QEMU)
// The emulator build's script (TAPS.TXT "runat <hex>"): the game's script
// run from that address at the exploring menu, as the playsim's RUNAT (a
// LOAD MONSTER's address starts its fight) - false when not at the menu
bool qemu_run_at(uint16_t addr, pic::Canvas& c);
#endif
// The Quick tab (Tom, 2026-11-09; features.h CYD_QUICK_ACTIONS,
// Options::quick_acts) - the engine's Game menu draws it (viewer.cpp), the
// switches and their file live here: quick_ready - a game open with a
// party and no typing (in a fight too); quick_begin - QUICK.TXT read for
// the party, the tab's rows (the whole party - its own characters and its
// NPCs, Tom 2026-11-09 - in party order; 0: not ready); quick_name /
// quick_npc / quick_get - row r's character's name, whether it's an NPC
// (the computer's: kComputer as it starts) and its switches (quickacts' bits); quick_toggle - row r's column k flipped and QUICK.TXT
// written at once (false: not written, or no such row)
bool quick_ready();
int quick_begin();
bool quick_name(int r, char* out, size_t cap);
bool quick_npc(int r);
uint8_t quick_get(int r);
bool quick_toggle(int r, int k);

// ---- The Character Editor (Tom, 2026-11-29; the Cheats page; play_edit.inc) ----------------------------
// The engine's part of it - every front end (the boards' viewer.cpp, the PortMaster / Android port) draws
// its own page over these calls; docs/character_editor.md tells a front end what to build.
// Where: only where the other cheats open (edit_ready = cheats_ready: the exploring or travel menu, a
// party, no fight / camp / shop). A session: edit_begin keeps a copy of the party (Undo All) and reads the
// game's rule tables; every change acts on the party at once (the next save keeps it - the front end
// warns "save first" before it opens); edit_end(false) puts the copy back, edit_end(true) keeps the
// changes. Members are the party's, in its order (0 .. edit_members() - 1).
// Limits (Tom, 2026-11-29): game limits (the default - each game's own bounds where it has them: Modify's
// for the stats and hit points, the game's last level, the experience that level needs) or none (each
// field's storage: a byte 0-255, a word 0-65535, experience 0-2,147,483,647). Race / class can't change.
bool edit_ready();
bool edit_begin();
void edit_end(bool keep);
void edit_set_limits(bool game);
bool edit_game_limits();
int  edit_members();
bool edit_member_name(int m, char* out, size_t cap);
bool edit_set_name(int m, const char* name);            // (15 letters at most; the game's capitals as typed)
// A member's fields, in the order to show them: the six stats (with game limits Strength steps on through
// 18/01 ... 18/00 as Modify's; with none 18/xx is a field of its own), hit points now / most, experience,
// each held class's level, the coins the game has (by its own names), age, condition (a choice: the
// game's own words - Okay, Dead, Stoned ...)
enum class EditKind : uint8_t { Number, Choice };
struct EditField {
    char    label[24];          // "Strength", "Hit Points", "Fighter Level", "Gold" ...
    char    shown[24];          // the value as the game shows it ("18/50", "Okay", "1,250,000")
    int32_t value, lo, hi;      // (a Choice: value lo .. hi, shown[] its word)
    EditKind kind;
    uint8_t  big;               // 0: steps of 1; 1: a typed number is the easy way (experience, coins)
    // A step up / down changes it (game limits: the game's own step - Strength 18/xx goes up while its xx can, though
    // the field's value stays 18; Tom, 2026-12-12: "the plus next to strength when it has 18/xx does not light up")
    uint8_t  can_up = 0, can_down = 0;
};
int  edit_fields(int m);
bool edit_field(int m, int f, EditField& out);
bool edit_step(int m, int f, int dir);                  // a step down (-1) / up (+1); false: at its bound
bool edit_set(int m, int f, int32_t v);                 // typed: held to lo .. hi (game limits: the game's steps)
// A Choice field's word for value v (lo .. hi) as edit_field would show it - for a front end's list of them (the member
// is never changed); false: not a Choice, or v out of its bounds
bool edit_choice_word(int m, int f, int32_t v, char* out, size_t cap);
// Effects on a member: the ones the game names (its Effects screen's - spells, curses, diseases ...);
// the unnamed ones (a race's or an item's own workings) aren't listed and stay. edit_effect_remove takes
// one off (the numbers k are this list's)
int  edit_effects(int m);
bool edit_effect_name(int m, int k, char* out, size_t cap);
bool edit_effect_remove(int m, int k);
// Items
struct EditItem {
    char name[48];
    bool readied, cursed, unknown;      // (unknown: its name's words hidden - not identified)
    int  count;                         // the record's count / charges (0-255)
    bool pile;                          // a pile (arrows, potions ...: a count of 1 or more - the games' own mark;
                                        // a count of 0 is a single item that never piles: More / Less refused)
    bool bonus;                         // a weapon, a shield or armour: its magic bonus can change (PlusUp / PlusDown)
    int  plus;                          // its magic bonus (-128 .. 127; the name's "+2" word follows it)
    bool charged;                       // a wand, staff, ring ... used for a spell (Use), not a scroll: charges
    int  charges;                       // its charges (0x3C; 0: never runs out)
};
int  edit_items(int m);
bool edit_item(int m, int k, EditItem& out);
enum class ItemAct : uint8_t { Ready, Remove, Identify, Uncurse, More, Less, PlusUp, PlusDown, ChargeUp, ChargeDown,
                                Duplicate };
// Ready toggles; with game limits the game's own checks (class, hands, the slot's other item, a cursed one
// stays) - `why` gets the game's words when it refuses; with none only the hands and the slot. More / Less:
// a pile's count (1 - 255: Remove takes the last away). PlusUp / PlusDown (Tom, 2026-11-30): a weapon's, a shield's
// or armour's magic bonus a step - its name's plus word too ("Plate Mail" -> "Plate Mail +1"), only to a plus the
// game's own words name; game limits -5 .. +5. ChargeUp / ChargeDown: a charged item's charges (1 - 255; one that never
// runs out - 0 - stays so). Duplicate: a copy of it added to the member's items, not readied (Tom, 2026-11-30, from
// goldbox.robotlions.com's editor). False: refused (why says) or no such item.
bool edit_item_act(int m, int k, ItemAct a, char* why, size_t cap);
// The game's items (the catalogue): every item record of the player's own game files (its treasures'
// ITEMn / MONnITM.DAX, ITEM0.DAX rows, the Dark Queen's ITEM.DAT), each once, by name A-Z, kept in
// _CYD/<folder>/ITEMCAT.BIN (17 bytes an item, ~5 KB), made by the card scan (prepare_game below) - never
// on demand: not made, the list is empty (the page says to rescan).
int  edit_catalogue(bool magic_only);                  // how many (0: none / couldn't make it)
bool edit_catalogue_name(int k, char* out, size_t cap);
int  edit_catalogue_find(char letter);                 // the first whose name starts with it (-1: none)
bool edit_catalogue_add(int m, int k, char* why, size_t cap);   // given to member m, identified, not readied
// Spells: the member's spell book (book = true) and the spells they could learn now (false - training's
// list: the levels they have slots for, the spells they may use and don't know); a learnt one goes into
// the book (memorizing stays the game's own, at camp)
int  edit_spells(int m, bool book);
// The heading before spell k of the list when it starts a level ("Level 3" - a class's name too when the list mixes
// classes); out "" when it continues one
bool edit_spell_heading(int m, bool book, int k, char* out, size_t cap);
bool edit_spell_name(int m, bool book, int k, char* out, size_t cap);
bool edit_spell_learn(int m, int k);
// A fight wants the direction keys (Tom, 2026-10-10: a fight's own keys -
// the 8 ways and Select): a fighter moving or aiming by hand
bool fight_pad();
// A direction key in a fight (0 north ... 7 north-west): a step (into an
// enemy: an attack), or Manual aim's square moved; false: not now
bool fight_dir(int dir, pic::Canvas& c);
// Select in a fight: Move - the move ends (as a tap on the menu line);
// Manual aim - Target when it's offered
bool fight_select(pic::Canvas& c);
// The earlier game's save folder on the card (Add Character lists its
// characters too: Curse's Pool, Secret's Curse); "" or nullptr: none
void set_import_dir(const char* dir);
// The player's Pools of Darkness folder on the card (its 8X8D0.DAX: the
// third font choice, Options::font 2); "" or nullptr: none
void set_darkness_dir(const char* dir);
// The engine comforts (app/features.h) the player has on - Settings,
// shared by all games (Tom, 2026-10-11); a switch compiled out stays off
struct Options {
    bool gallery = true;          // the icon editor opens on the gallery (CYD_ICON_GALLERY)
    bool demo_tap = true;         // a tap stops the demo (CYD_DEMO_TAP_STOPS)
    bool more_guys = true;        // Add Character: saved games' members, the earlier game's folder (CYD_MORE_CHARACTERS)
    bool portrait = true;         // View Character: the icon portrait (CYD_ICON_PORTRAIT)
    bool item_fixes = true;       // the originals' item mistakes fixed - Pool's Flame Tongue (CYD_ITEM_FIXES)
    bool rolls = true;            // fights show the rolls just made under the messages (CYD_COMBAT_ROLLS)
    bool camp_fix = true;         // Pool's camp has Fix as the later games' (CYD_CAMP_FIX)
    bool cheats = true;           // the Game menu's Cheats tab (CYD_CHEATS)
    bool quick_acts = true;       // the per-character Quick Actions and the Game menu's Quick tab (CYD_QUICK_ACTIONS)
    bool read_time = true;        // timed messages at least 1 s (CYD_READ_TIME)
    uint16_t adnd = 0xFFFF;       // the AD&D 1E Rules on (rules::Adnd bits - CYD_ADND_RULES)
    rules::FixSet fixes_off;      // the Game Fixes switched off one by one (bit = rules::Fix; item_fixes off: all)
    bool auto_join = true;        // a taken item joins its taker's same pile (CYD_AUTO_JOIN)
    bool save_info = true;        // Save / Load Which show the slots' saves (CYD_SAVE_INFO)
    bool add_info = true;         // Add Character shows the highlighted character (CYD_ADD_INFO)
    bool keep_mem = true;         // an interrupted rest keeps the spells to memorize (CYD_KEEP_MEMORIZING)
    bool coin_exchange = true;    // Coin Exchange (an Enhancement - rules::kEnhCoins)
    bool oil_burns = true;        // Flasks of Oil burn (an Enhancement - rules::kEnhOil)
    bool thrown_str = true;       // Thrown Strength: Strength's damage on a hurled weapon (an Enhancement - rules::kEnhThrownStr)
    bool scroll_bundles = true;   // Scroll Bundles: Join ties scrolls into a bundle in every game (an Enhancement - rules::kEnhBundles)
    bool max_hp = false;          // hit dice at their highest (training, creation) - a cheat the player opts into (CYD_MAX_HP)
    bool no_race_limits = false;  // Disable Race Level Limits - a cheat the player opts into (CYD_NO_RACE_LIMITS)
    bool auto_identify = false;   // Auto-Identify: items come into the party identified - a cheat (CYD_AUTO_IDENTIFY)
    bool weak_enemies = false;    // Weak Enemies: foes fight with 1 hit point - a cheat (CYD_WEAK_ENEMIES)
    bool stacked_ac = false;      // Stacked AC Bonuses: armour, shield, rings, cloaks all add up - a cheat (CYD_STACKED_AC)
    // Paladins and Rangers (Tom, 2026-12-06; rules::kEnhPoolClasses): Pool of Radiance offers the two classes -
    // OFF unless the player turns it on (its saves are then not the original's; the front end says so)
    bool pool_classes = false;
    bool cloud_near = true;       // Cloud Placement: a 2 x 2 cloud spreads away from its caster (an Enhancement - rules::kEnhCloudNear)
    bool area_preview = true;     // Spell Areas: aiming an area spell shows the squares it will take (CYD_AREA_PREVIEW)
    uint8_t font = 0;             // the game's text (CYD_CLEAR_FONT): 0 its own (the default), 1 the engine's
                                  // Clear font, 2 the player's Pools of Darkness font (set_darkness_dir),
                                  // 3 Clear Caps (the Clear capitals only)
};
void set_options(const Options& o);
// No longer does anything (Tom, 2026-12-12): Save Slot Info always draws the
// slot's party in the game screen's right half, its place at the left; a
// Companion panel beside the game keeps the party in play and its map
void set_side_panel(bool on);
// Save / Load Which show a slot's save (Save Slot Info) in the game screen
bool saves_shown();
// The title's lightning (Pool): the colour palette entry `index` shows now,
// or -1 (as itself)
int flash(int& index);
// The title screens are up (Tom, 2026-11-15, for the PortMaster port: no
// Companion beside them): the title's pictures and its Play / Demo line, and
// Darkness's intro movie before them - not the demo's own game screens, and
// not once the party menu is reached
bool titles();
// The icon editor's NEW icon (Alter -> Icon, Create New Character) for the
// big preview (Tom, v0.59.0): its 24 x 24 colour indexes (0xFF: see-through)
// in the ready or action pose; false when the editor isn't up. (An engine
// comfort: CYD_BIG_ICON_PREVIEW in app/features.h switches the preview off.)
bool icon_editing();
bool icon_preview(bool action, uint8_t* out);
// The editor's icon gallery is up (CYD_ICON_GALLERY): it fills the game
// screen, so the 320x240 big preview (drawn over the canvas) stays off
bool icon_gallery();

// The journal entries ('J'), tavern tales ('T') ... the game has mentioned
// so far, in the order heard (the Menu's Journal list)
int journal_seen_count();
bool journal_seen(int i, char* kind, int* number);

// The journal's text screens (Tom, 2026-10-31: a typeset journal's text
// entries and book pages on black in the game font chosen in Settings,
// inside the game's own border): text_screen draws the frame the game puts
// round a full-screen text (its party menu's - each game's own tiles, bars
// or marble), the inside (cells 1-38 x 1-22) and row 24 black; false when
// no game is open (the font and frame aren't loaded). text_line prints n
// characters of s from pixel (x, y) in the game's text colour, each glyph
// scale x its size (1 or 2), ink only. The front end keeps the game screen
// on the card meanwhile and puts it back (the canvas is borrowed).
bool text_screen(pic::Canvas& c);
void text_line(pic::Canvas& c, const char* s, int n, int x, int y, int scale);

// Canvas rows changed since the last call (y1 == 0: none).
void take_dirty(int& y0, int& y1);
// The viewer's "show the changed rows now" (for a message before slow work
// inside a tap, e.g. saving); unset: nothing
void set_present_now(void (*fn)());
// While a fight (or the icon editor) is on screen, the games' combat
// palette: 1 colours 0 and 8 swap; 2 colour 8 shows black (Gateway's -
// DOSBox); 3 colour 8 shows blue (Gateway under water); 0 none
int fight_colours();
// The VGA palette (a VGA game on a 256-colour canvas): true when it
// changed since the last call (all: whenever there is one - a redraw),
// *rgb its 256 entries; the front end sets the panel's colours from it and
// shows the whole canvas again. False: no change (or no VGA palette).
bool palette(const pic::Rgb** rgb, bool all = false);

// The game's sound (Settings: 1 Tandy, 2 PC speaker, 3 Off, 4 recorded -
// a later game's recordings for an older game's effects: `rec`'s ZOUNDS.DAX
// in its folder `rec_dir` (a data_dir, under /GOLDBOX); the effects it has
// no match for as Tandy) and its volume 0-255; the Menu's sound test plays
// one of the game's sound effects (the games' numbers, engine/sound.h)
void set_sound(uint8_t mode, uint8_t volume, const char* rec_dir = nullptr,
               games::Game rec = games::Game::Unknown);
// Settings' Music (Tom, 2026-11-14): the songs the scan rendered, played
// where the game plays them (off: none)
void set_music(bool on);
// The songs' volume apart from the effects' (0-255; Tom, 2026-12-04 - the PortMaster / Android menus): never
// called, the songs keep set_sound's volume as before (the CYD boards' one slider)
void set_music_volume(uint8_t volume);
// What music a front end of its own should play now (Tom, 2026-12-04: the Gold Box Companion's music packs - the
// PortMaster and Android builds only): no game open (None), the title screens and a party menu with no party
// yet (Titles), a fight, an overland (PoolRad's
// wilderness, Darkness's / the Krynn games' / the Dark Queen's map, Gateway's wilderness, Treasures' overland),
// else exploring; area = the script file's area, block = the script block (the Companion's "area_NNN");
// fights_won counts the party's won fights (a change = play the Victory folder's track). No sound of the engine's
// own changes with it - the front end turns the engine's songs off (set_music(false)) while it plays its own.
enum class MusicScene : uint8_t { None, Titles, Explore, Overland, Fight };
struct MusicNow {
    MusicScene scene = MusicScene::None;
    int area = 0, block = 0;
    uint32_t fights_won = 0;
};
MusicNow music_now();
uint8_t sound_mode();
// (game: the game's own number - Darkness's SOUND v)
void sound_test(int id, bool game = false);

// For the companion panel
const geo::Map* map();
// Where map() came from: its GEO file's name ("GEO3.DAX") in file and the block, returned; -1 when map() is no
// GEO block's map (none, an overland's, the Dark Queen's) - a front end's key to pictures made for that map
int map_source(char* file, size_t cap);
// Secret of the Silver Blades' big areas (the Crevasses, the Ruins, the Mines): the party's place on the cluebook's
// drawing - its grid's u, v from the script's counters and the laps made round x; wrap: the drawing's lap width
// (another lap's place: u +- wrap); known: false after a saved game was read there (the lap a guess, 0). False: not in one
bool big_pos(int* u, int* v, int* wrap = nullptr, bool* known = nullptr);
int pos_x();
int pos_y();
int dir();
// The facing on the cluebook's map: dir() but in Secret's big areas, whose blocks may be laid turned in the world the
// book draws (the turn learnt from the last step - big_track)
int map_dir();
// A place on the map's square (x, y): PoolRad's wilderness - where its
// scripts have something at that square (a town's edge, a camp, a cave ...);
// false elsewhere
bool map_place(int x, int y);
// The party has walked through that side of the 3D map play::map() gives
// (this visit's record, kept while the same map is loaded)
bool map_walked(int x, int y, int dir);
// That side of the 3D map is a secret door (Tom, 2026-11-22: marked before
// it's found): a passable side drawn as the area's plain wall whose square's
// step script, run dry as a step that way (ecl::Vm::probe), doesn't refuse
// the step - or one the party has walked through. Worked out again after
// each script's run, when asked while nothing waits.
bool map_secret(int x, int y, int dir);
// That side is an archway: passable, its wall's picture see-through in the middle (Tom, 2026-11-27: drawn as an
// archway, not a door) - the loaded wall sets' pictures, worked out once a map and walls
bool map_arch(int x, int y, int dir);
// That side is stairs - or any side a step through which lands the party elsewhere on the same map (Tom, 2026-11-30:
// Champions' citadel stairs had been drawn as one-way doors): its step script, run dry, sets the party's square;
// tx / ty that square (its own: the stairs refused now); said what its words were (1 "up", 2 "down", 4 "stair"). Worked
// out with the secret doors
bool map_portal(int x, int y, int dir, int* tx, int* ty, int* said = nullptr);

// ---- Developer Mode (Tom, 2026-11-30: a hidden mode for checking maps without playing there - the PortMaster port
// and the Android app; the boards don't use it). dev_begin: at the exploring menu (dev_ready), the game saved into
// dir (a folder of the front end's, never a save slot - snapshot's files) and the game's save folder fenced
// (plat::write_fence: nothing written, removed or renamed there; the game's Save says "No Saving In Developer
// Mode!"). dev_resume: the mode back after a restart (the fence, no new save). dev_restore: that save loaded back -
// the game as it was (at the exploring menu, the party menu or the titles; false and *why if not). dev_end: the
// fence off. dev_maps: each script block of the game's ECL files that loads a map (its area, block, GEO file and
// block; the Dark Queen's: geo_file
// cluebook::kGlb, GEO.GLB's map of that id). dev_jump: to that script and a square on its map; dev_move: to a square of the map
// in hand. dev_portals: the map's portal sides (map_portal's). dev_where: the area and script block in play.
struct DevMap { uint8_t area, script, geo_file, geo_block; };
struct DevPortal { uint8_t x, y, dir, tx, ty, said; };
bool dev_active();
bool dev_ready();
bool dev_begin(const char* dir);
void dev_resume();
bool dev_restore(const char* dir, pic::Canvas& c, const char** why = nullptr);
void dev_end();
int  dev_maps(DevMap* out, int cap);
bool dev_jump(int area, int script, int x, int y, int dir);
bool dev_move(int x, int y, int dir);
int  dev_portals(DevPortal* out, int cap);
bool dev_where(int* area, int* script);
// No Random Encounters (every fight skipped - as if the party fled: "Developer Mode: no fight ...") and Walk
// Through Walls (a step through any side inside the map; the scripts' refusals stay) - while Developer Mode is on
void dev_options(bool no_fights, bool through_walls);
void describe(char* line1, char* line2, int cap);

// ---- The Companion panel's Party and Battle views (CYD_COMPANION_VIEWS;
// drawn by game/companion.*). Nothing here takes memory that stays.
// A member's effects, as bits (only those the game has)
enum PanelFx : uint16_t {
    kPxAsleep = 1, kPxParalysed = 2, kPxHeld = 4, kPxStunned = 8, kPxFleeing = 16, kPxCharmed = 32,
    kPxAfraid = 64, kPxPoisoned = 128, kPxDiseased = 256, kPxBlind = 512, kPxCursed = 1024, kPxSlowed = 2048,
    kPxBlessed = 4096, kPxHasted = 8192, kPxInvisible = 16384, kPxProtected = 32768,
};
// (the ones a Battle view's dot blinks for)
constexpr uint16_t kPxBlink = kPxAsleep | kPxParalysed | kPxHeld | kPxStunned | kPxFleeing;
struct PanelMember {
    char     name[16];
    int16_t  hp, hp_max;
    uint8_t  health;                    // party::Health
    bool     current;                   // the one whose turn it is (a fight), else the selected
    uint16_t fx;                        // PanelFx
    uint8_t  lv[8];                     // the classes' levels as View shows them (0: not shown);
                                        // cleric druid fighter paladin ranger magic-user thief monk
    uint8_t  stopped;                   // bit k: class k a dual-classed human's former one
    bool     krynn;                     // (magic-user = Mage, monk's place = Knight)
    bool     drained;                   // levels lost to a drain, not restored (create::drained)
    uint8_t  ready;                     // bit k: class k has the experience for its next level
    bool     knight;                    // monk's place = Knight (the three Krynn games; the Dark Queen keeps "Magic-User")
    uint8_t  xp_pct = 255;              // the way to the next level, 0-100 (100: may train), of the class nearest
                                        // it; 255: none (every class at its last level or stopped by its race)
};
int  panel_members();
bool panel_member(int i, PanelMember& m);
// Member i's combat icon, ready pose, as the game screen's values (a
// fight's: its own pictures; else made from the record, then let go):
// px w x h (24 x 24 at most - a 48-pixel picture halved), see bit k = pixel
// k see-through. False: none.
bool panel_icon(int i, uint8_t* px, uint8_t* see, int* w, int* h);
// Changes when what the Party view shows changes (icons: when its icons would)
uint32_t panel_party_sig(bool icons);
// A fight is on (the Battle view)
bool fighting();
struct PanelField {
    int16_t vx, vy;                     // the game screen's 7 x 7 window
    int16_t round;
    int16_t tx = -1, ty = -1, ts = 1;   // the square aimed at (-1: none), its footprint
    int16_t n;                          // fighters (panel_dot's range)
    int16_t tw = 1, th = 1;             // the aimed-at fighter's footprint across / down (Tom, 2026-12-05)
};
bool panel_field(PanelField& f);
// A battlefield square: 0 off the field, 1 open, 2 an obstacle that can be
// crossed, 3 a wall / barrier
int panel_square(int x, int y);
struct PanelDot {
    int16_t  x, y;
    uint8_t  size;                      // squares a side
    bool     enemy;                     // the other side (charmed ones switch)
    bool     current;                   // its turn
    bool     down;                      // a fallen party member's body
    bool     dead;
    uint16_t fx;                        // PanelFx
    uint8_t  health;
    int16_t  hp, hp_max;
    char     name[16];
    // (Tom, 2026-12-05 - the battle map with hit points, as the Gold Box Companion's)
    uint8_t  w = 1, h = 1;              // its footprint: squares across, down (a troll 1 x 2)
    bool     ally = false;              // on the party's side, not in the party (charmed, summoned)
};
// Fighter i (0 .. n-1): false when it isn't on the field, or is a foe none of the party can see (invisible,
// blinked away - combat::hidden: Tom, 2026-12-05, nothing the party can't see is shown)
bool panel_dot(int i, PanelDot& d);
// What the game's own fight panel tells of fighter i (its Aim's: name, hit points, AC, readied weapon, the status
// word) and the effects on it - the app's card when a fighter is tapped. False as panel_dot.
struct PanelCard {
    char     name[20];
    int16_t  hp, hp_max;
    char     ac[8];
    char     weapon[48];                // "" none
    char     status[24];                // the game's word when it is down ("Unconscious") - "" up
    uint16_t fx;                        // PanelFx
    uint8_t  side;                      // 0 the party, 1 an ally, 2 a foe
};
bool panel_card(int i, PanelCard& c);
uint32_t panel_field_sig();

// Curse's travel map (BIGPIC 0x79) - its places' names at their marks (Tom, 2026-12-05: the dots and squares say
// nothing of which place is which). While the map is up and the party's square would be shown on it: n places, each
// its name (the game's own spelling), the mark's centre on the canvas and whether the party is there. 0 otherwise.
struct MapLabel {
    const char* name;
    int16_t     x, y;                   // the mark's centre, canvas pixels
    bool        here;
};
int map_labels(MapLabel* out, int max);

} // namespace play
