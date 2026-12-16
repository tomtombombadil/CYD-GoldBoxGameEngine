// Combat (Curse first): the battlefield, who stands where, and the rules of
// a fight - initiative, moving, attacking, damage, dying, the monsters'
// choices, and the experience at the end.
//
// Plain C++ (no Arduino), host-tested in tools/host_tests/test_dax.cpp.
// Rules and layouts learned from coab (the Curse reimplementation; facts
// only, own code). The tables the rules use (the battlefield's ground
// pieces, the placement shapes, the outdoor terrain, the turn-undead table)
// are read from the player's own program through the profile.
//
// The battlefield is 50 x 25 squares of 24 x 24 pixels; a square holds a
// ground value (an index into the ground table: move cost, eye height,
// obstacle height, picture; 0 = off the field). Indoors it is drawn from
// the 3D map around the party (a slanted picture of it: a map square
// (dx, dy) from the party is a block of squares at (21 + 6dx + 5dy,
// 10 + 5dy)); outdoors it is a random field (streams, trees, rocks) by the
// place's terrain flags. Directions: 0 N, 1 NE, 2 E ... 7 NW (x right,
// y down), 8 none.
#pragma once

#include <cstddef>
#include <cstdint>

#include "classes.h"
#include "create.h"
#include "geo.h"
#include "items.h"
#include "party.h"
#include "quickacts.h"
#include "spells.h"

namespace combat {

constexpr int kW = 50, kH = 25;
constexpr int kMaxMonsters = 63;
constexpr int kMaxFighters = party::kMaxParty + kMaxMonsters;
// Room kept in every fight for fighters who join once it has started
// (summoned, called in): Curse and Pool have none - coab's LOAD MONSTERs
// all come before the fight, staged fights are fights of their own - but
// Secret / Darkness may (1.3 KB a fight)
constexpr int kSpareFighters = 8;
constexpr int kGroundValues = 0x47;        // (Darkness: 70 values; Curse 0x43; the Dark Queen 0x46 its kapak acid)
constexpr int kMaxGroups = 8;           // monster kinds a fight (icon slots 8 ...)
constexpr int kGroupItems = 8;
constexpr int kMonsterAffects = 12;    // the most in a monster file (9) and those a fight adds

int dx(int dir);
int dy(int dir);

// A bolt's segment (bolt_path): the picture flies from (x0, y0) to (x1, y1)
struct BoltSeg { uint8_t x0, y0, x1, y1; };

// ---- The program's tables (Curse: START.EXE's data segment)
// A cloud square the computer's step may take (round 15; each game's try -
// GAME.OVR PoolRad 0xB235, Curse 0xC176, Secret 0xD63D, Gateway 0xD7B2,
// Darkness 0xA0A7, Treasures 0xAEE9, Champions 0xCC6A, Death Knights
// 0xA8E5): one with an effect of eff, flags 2 & flags2, driven (combat
// +0x10: turned, run away in confusion), 7+ Hit Dice (hd7) - or, with save,
// a save against poison made; otherwise never
struct StepCloud {
    uint8_t kind;                       // 0 none, 1 the stinking cloud's ground, 2 the poison cloud's, 3 Darkness's knives, 4 the acid (Facts::acid_ground)
    uint8_t eff[6];                     // (0 ends the list)
    uint8_t flags2;
    bool    driven, save, hd7;
};
struct Tables {
    uint8_t ground[kGroundValues][4];   // move cost (0xFF: can't), eye height, obstacle height, picture
    uint8_t fallback[4][4];             // [team facing][attempt 1-3]: dungeon facing to move the start
    uint8_t formation[4][4];            // [team facing][attempt]: the formation's facing (dungeon facing)
    uint8_t facing[4];                  // dungeon half-facing -> battlefield direction (N->NW ...)
    uint8_t start_x[8], start_y[8];     // a rank's centre in the 11 x 6 grid
    uint8_t shapes[5][6][2];            // allowed columns (min, max) a row; [4] = the fallback shape
    uint8_t terrain[33];                // outdoors: terrain flags a place (city)
    uint8_t turn[14 * 13 + 16];         // turn undead: [undead type * turn_cols + column]
    bool    turn_known;                 // the turn table was found (Secret's not yet: no Turn)
    // 10: Curse's rows and rules; 11: Pools of Darkness's (the fights' rules
    // facts R13 - column 0 for level 0, the cleric or the paladin - 2, the
    // highest type first and a weaker one after a roll too low, 1d6 + 6 for D*)
    uint8_t turn_cols;
    // Whose rules for the 10- and 13-column tables (rules_round4_facts.md T):
    // 0 Curse's / Pool's (the cleric's skill level; 1-8 the cleric's own
    // level's column - with the Game Fixes the skill level's), 1 Gateway's
    // (the paladin - 2 too, the skill level's column), 2 Champions' (13
    // columns: the skill level itself, Majere's + 2; the highest type first,
    // a weaker one after a roll too low; as many as the undead loaded), 3
    // Death Knights' (11 columns: Darkness's, Majere's clerics + 2 - its
    // GAME.OVR 0x1FF25, record 0x23), 4 the Dark Queen's (DQK.EXE 0x25E77:
    // Darkness's walk, the plain levels - no former class - and Majere's
    // clerics + 2, record 0x19B)
    uint8_t turn_rule;
    // Darkness's Monster Summoning reserve (R10): MON block / CPIC by the
    // frame style 0-4 (none: 0)
    uint8_t reserve_mon[5], reserve_pic[5];
    // Pool: the races' foes by name (poolrad_combat_facts.md 2.2; Pascal
    // names 16 bytes apart: 4 the gnomes' foes, 8 the dwarves', 8 the
    // giants the dwarves and gnomes dodge - the last 3 the turn table's
    // bytes, never a name), and the two the gnomes dodge too (from its
    // GAME.OVR, set by the caller); by_name: these count, not the class bits
    bool    by_name;
    // Champions' computer steps (round 11; GAME.OVR 0xCC6A / 0xCF53, the
    // table DS 0x396): rows of 5 by combat byte 0x15 (the AI mood, 1-6) -
    // the five directions it tries, each added to the way it goes (8 = straight)
    bool    mood_known;
    uint8_t mood[36];                   // (row m, column c: m x 5 + c - rows 0-6, columns 1-5)
    // Round 15 (every DAX game - tools/devkit/oracles/aistep.py): the flee's
    // way + 1 (Darkness, Treasures, Death Knights), PoolRad's cost test, and
    // the cloud squares its try takes (StepCloud)
    uint8_t flee_inc;
    bool    step_pool;
    // The second step back's finder (finder_any): Darkness / Treasures scan
    // the list from one random place (GAME.OVR 0x22191 / 0x2A422), the
    // others pick at random up to 20 times
    bool    finder_scan;                // (set by read_tables)
    // The computer's area spells' centre (Darkness GAME.OVR 0x22976 =
    // Treasures 0x2AC37): a square's sum of the use test over the fighters
    // its area would take, read through each row's half-width (DS 0xA9E /
    // 0xBD6: index dy x 3 + radius, -12..24); two spell sets of its own
    // (code-segment sets: the window's low side the range alone / a
    // quarter of the shape)
    bool    area_known;
    int8_t  area_shape[37];
    uint8_t area_lo[2], area_quarter[2];
    // (its window's half: 18 squares - Death Knights' 9, GAME.OVR 0x23207;
    // the fireballs a square smaller outside: 0x2F and 0x73 - Death
    // Knights' 0x2F and 0x6C)
    uint8_t area_cap, area_fire[2];
    // (the Dark Queen's, DQK.EXE 0x2960A: sums in words; its half-widths a
    // word table, DS 0x5A40 + (dy + 3) x 6 + (radius - 1) x 2; under water
    // Ice Storm 0x57 a radius 3, Lightning Bolt 0x33 2)
    bool    area_queen;
    // The turn's first finder (round 17): Darkness / Treasures / Death
    // Knights ask it before the AI dice when the target is empty (GAME.OVR
    // 0x9AF2 / 0xA904 / 0xA239)
    bool    finder_first;
    // The Dark Queen's finder (round 18; DQK.EXE 0x28AFE): its AI loop's,
    // its turn's first (0x2DE39) - Curse-type but as many tries as the list
    // holds, a roll first, the taunted kender moved to the list's front
    bool    finder_queen;
    // Round 19 (every original's step routine, before its way: Curse
    // GAME.OVR 0xC49C, Secret 0xD8E8, Gateway 0xDAE8, Champions 0xCF11,
    // Death Knights 0xAB71, Darkness 0xA33C, Treasures 0xB18E, the Dark
    // Queen DQK.EXE 0x2E5A3 - not PoolRad's): one whose control byte has
    // 0x80 rolls a d100; on the party's side, the roll + the morale routine's
    // last figure (Battle::morale_fig) under the party's health figure
    // (Battle::enemy_health) - no step, the guard routine
    bool    step_npc;
    // A magic-user (class 5) not running doesn't step (the guard routine):
    // 1 - with no armour readied (Curse 0xC4FF, Champions 0xCF74, Death
    // Knights 0xABD2: the record's armour pointer, Curse +0x159), 2 - armour
    // or not (PoolRad 0xB44E, Darkness 0xA390, Treasures 0xB1E2, the Dark
    // Queen 0x2E5F0), 3 - Gateway's (0xDB70: with no armour, by the
    // distance to its target, 0xFE:0xBB - 0 / 1 the guard, 2 / 3 the way
    // turned round, more: on), 4 - Secret's (0xD94B: with no armour, unless
    // a human past its former class's level, 0x164:0x57); 0 - the engine's
    // own (any magic-user's level, no armour)
    uint8_t mage_rule;
    // The morale figure (control & 0x7F) x 2 over 102 counts as 0 (Curse
    // 0xCE3A ...); Darkness 0xAD1E, Treasures and the Dark Queen 0x2EF8A
    // have no such test (a byte: up to 254)
    bool    morale_cap;
    StepCloud clouds[4];
    // Round 20: the computer's spell choice by its original (profile::ai_cast;
    // null: the d7 rounds with Curse's judge)
    const struct AiCast* ai;            // (set after read_tables: play.cpp load_fight_tables)
    uint8_t foe_names[20][16];
    uint8_t dodge_names[2][16];
};
// COMSPR.DAX's marks (block numbers; 0: Curse's - the box under the one
// whose turn it is 0x19, the skull 11 + 0x80, the box round a target 0x19 +
// 0x80)
struct Comspr {
    uint8_t cursor = 0, skull = 0, outline = 0;
};
// Where they are (data segment offsets), from the profile
struct TableAt {
    uint16_t ground, fallback, formation, facing, start_x, start_y, shapes, terrain, turn;
    uint16_t race_names;                // Pool's foe names (0: none - the class bits)
    uint8_t  turn_cols = 10;            // the turn table's columns (Darkness 11, its rows 0-13)
    uint16_t reserve = 0;               // Darkness: the summoning reserve's MON blocks (5) and CPIC (5) by frame style
    uint8_t  turn_rule = 0;             // Tables::turn_rule
    uint16_t mood_rows = 0;             // Tables::mood (0: none)
    uint8_t  flee_inc = 0;              // Tables::flee_inc
    bool     step_pool = false;         // PoolRad's try: the ground's value < the moves, the cost <= the moves (else cost < moves)
    StepCloud clouds[4] = {};
    bool     finder_scan = false;       // Tables::finder_scan
    bool     finder_first = false;      // Tables::finder_first
    bool     finder_queen = false;      // Tables::finder_queen
    // The row table's stride (round 19: the Dark Queen's rows DS 0x5DB4 are
    // 6 bytes, mood x 6 + column - DQK.EXE 0x2E248; the DAX games' 5)
    uint8_t  mood_stride = 5;
    // Round 19 - each original's step routine (Curse GAME.OVR 0xC40C ...;
    // the Dark Queen DQK.EXE 0x2E4C0) and morale routine (Curse 0xCE2C):
    bool     step_npc = true;           // Tables::step_npc
    uint8_t  mage_rule = 1;             // Tables::mage_rule
    bool     morale_cap = true;         // Tables::morale_cap
    uint16_t area_shape = 0;            // Tables::area_shape's index 0 (0: no area finder)
    uint8_t  area_lo[2] = {}, area_quarter[2] = {};
    uint8_t  area_cap = 18;             // Tables::area_cap
    uint8_t  area_fire[2] = {0x2F, 0x73};   // Tables::area_fire
    bool     area_queen = false;        // Tables::area_queen: area_shape a word table, 6 bytes a row
};
// ---- The computer's spells (rules round 20; the Project's
// claude/rules_round20_facts.md, tools/devkit/oracles/aicast.py)
// The by-priority games' per-target use test (Darkness GAME.OVR 0x2249A,
// Treasures 0x2A74B, Death Knights 0x22CE4, DQK.EXE 0x2902C): the spells a
// rule is for and its tests on the target (all of them, any of them, or -
// Death Knights' 0x2F / 0x40 / 0x4A / 0x6C - the wrong side when all hold,
// else a use); a spell with no rule: a use when its row's effect is 0 or
// the target lacks it
enum AiOp : uint8_t {
    kAiEnd, kAiLacks, kAiHas, kAiCasterLacks, kAiNoFoeNear, kAiHurt, kAiPerson, kAiFlag, kAiFlag2, kAiNoFlag2,
    kAiSize, kAiHdBelow
};
struct AiUse {
    uint8_t spells[5];                  // (0 ends)
    uint8_t mode;                       // 0 all, 1 any, 2 the wrong side when all
    uint8_t op[4], arg[4];              // (kAiEnd ends)
};
struct AiCast {
    // 0: the d7 rounds of three picks from priority 7 down (PoolRad, Curse,
    // Secret, Gateway, Champions - Curse GAME.OVR 0xBC46, the judge
    // 0xBDEC); 1: by priority, the first with a use, then the fighters'
    // chance (Darkness 0x9FA9 / 0x9F36, Treasures 0xADE4, Death Knights
    // 0xA7F2 / 0xA787, DQK.EXE 0x2E116 / 0x2F92E)
    uint8_t kind = 0;
    uint8_t list_from = 1, list_to = 83;    // the memorized places looked at (the engine holds 0-83)
    bool    high_too = true;            // places with bit 7 (being memorized) in the d7 list - never a use
    bool    pool_area = false;          // PoolRad: an area catching a friend is no use (no save)
    uint8_t heal[3] = {3, 0, 0};        // judged by a hurt one near first (Gateway 3, 58, 71)
    uint8_t fight_cls[4] = {2, 3, 4, 0xFF};     // kind 1: classes lowering the chance (0xFF ends)
    bool    raw_levels = false;         // Death Knights: the recorded levels (others the skill levels)
    uint8_t globe5 = 0, globe4 = 0;     // effects stopping spells under the 5th / 4th level
    uint8_t mr_cap = 0x32;              // magic resistance over this: no use
    bool    queen_mr = false;           // the Queen: over 40 its tiers decide (over 130 none), the globes forgotten
    const AiUse* use = nullptr;
    uint8_t n_use = 0;
};

// Reads them: read(ctx, ds offset, out, n) gives the data segment's bytes
using ReadDs = bool (*)(void* ctx, uint16_t ds, uint8_t* out, size_t n);
bool read_tables(Tables& t, const TableAt& at, ReadDs read, void* ctx);

// The monsters' special abilities (monster_fx_facts.md): their effect types
struct MonFx {
    // After a hit: poison (+0 / -2: a save or killed), the thri-kreen's
    // paralysing bite, the dracolich's paralysing touch and chill (2d8 cold),
    // a fire touch (2d10), the ankheg's acid bite (1d4), engulfing, the owl
    // bear's hug; while a hit's damage is worked out: the salamander's heat
    // (+1d6, not against heat_proof)
    uint8_t poison, poison_m2, kreen_bite, draco_touch, chill, fire_touch, acid_bite, engulf, hug, heat;
    uint8_t heat_proof[3];
    // A weapon's hit: only magic weapons count (none / +0: nothing, +1-2
    // half), +0 weapons do nothing to it unless the attacker is a monster of
    // 4+ Hit Dice, half damage, piercing weapons do 1, a blessed quarrel
    // slays it, missiles from a +0 weapon are dodged, 60% of missiles dodged
    uint8_t stop_normal, need_magic, half, pierce_one, blessed_bane, missile_proof, missile_dodge;
    // Damage (spells, breath, specials): fire, cold, electricity none;
    // electricity heals 8; fire / cold a save for none (else half); fire
    // -1 a die; cold / fire half (+3 on its saves against them); death
    // magic none
    uint8_t no_fire, no_cold, no_elec, absorb_elec, fire_cold, efreet, resist_cold, resist_fire, death_ward;
    // Magic resistance: 50% / 15% (by the caster's level), no magic at all,
    // the minor globe (spells below level 4), the elves' 90% against sleep
    // and charm, no charm or sleep, no paralysis, no charm, sleep, paralysis
    // or poison (and every save against poison / paralysis made)
    uint8_t mr50, mr15, no_magic, globe, elf_sleep, charm_sleep, no_paralyze, mind;
    // The troll: hurt, it starts to regenerate (regen_wait 3 rounds, then
    // regen: 3 hit points a round); fallen to anything but fire or acid it
    // gets up again (troll_up: 3d6 rounds)
    uint8_t regen_hit, regen_wait, regen, troll_death, troll_up;
    // Invisible at the start; seeing the invisible; protection from evil
    // for those next to it
    uint8_t start_invisible, detect, prot_evil_near;
    // The computer's special actions: acid breath, the dracolich's fire
    // breath, the hell hound's fire, thrown lightning, the slug's and the
    // ankheg's acid, the stone gaze (reflected by a mirror when mirror_gaze),
    // the beholder's eye rays
    uint8_t acid_breath, fire_breath, hound_fire, lightning, slug_spit, ankheg_spit, stone_gaze, mirror_gaze, rays;
    // Effects they give: suffocating (engulfed), no moving, engulfing,
    // hugging, paralysed, poisoned, asleep
    uint8_t suffocate, held_fast, engulfing, hugging, paralyzed, poisoned, sleep;
    // The mirror's and the blessed quarrel's name words; the spells the
    // beholder casts when no ray fits (Fear, Slow, Sleep)
    uint8_t mirror_word, blessed_word;
    uint8_t ray_spells[3];
    // Pool of Radiance's own (poolrad_combat_facts.md 4; 0: none). After a
    // hit (either attack): one / two levels drained, the mummy's disease
    // (the rot's ten-day clock and the rot itself), the ghoul's paralysis
    // (63 rounds, not elves), the drider's (d9 + 10 rounds, a save at -2).
    // After attack 1's hit: the stirge's blood drain (sucking: on the
    // stirge, data its victim, the victim held fast), the mantis's bite and
    // hold (holding: as the stirge's), the tiger's rear claws (both claws
    // hit: two rakes of 2d4)
    uint8_t drain1, drain2, rot_touch, rot_clock, rot, ghoul, drider;
    uint8_t blood, sucking, bite_hold, holding, rake;
    // A weapon's blow: none but a magic or silver weapon's (the wight's),
    // a +0 silver weapon half and any other +0 none (the wraith's); the
    // silver name word; a flask of oil (its item type) 3d8 and fire or
    // magic a point more a die (the mummy's)
    uint8_t silver_only, silver_half, silver_word, oil_bane, oil_flask;
    // The computer's actions: the vampire's charming gaze (a save at -2),
    // lightning breath (3 a fight; a line of 10, its maximum hit points, a
    // save for half; after the first round only half its turns); at 0 hit
    // points the vampire turns gaseous and escapes
    uint8_t charm_gaze, lightning_breath, gas_escape;
    // A round's start: the dragon's fear (every round; Hit Dice 0-3
    // paralysed for the fight, 4-5 cursed), the mummy's (once a fight:
    // paralysed d4 rounds; the save +1 for a side of 6 or more, +2 humans)
    uint8_t dragon_fear, mummy_fear;
    // Magic resistance: the caster's level counts against it (Pool's: base
    // - 5 x (11 - level), weak casters get through more easily)
    uint8_t mr_low;
    // Poison at +4 / +2 (as poison; no Curse monster has them)
    uint8_t poison_p4, poison_p2;
    // Secret of the Silver Blades' own (secret_facts_2.md 15; 0: none).
    // A blow on it: none but a +3 weapon's or better (the iron golem); its
    // hit: a save against petrification or stoned (the cockatrice), a
    // natural 20 swallows the victim whole (the remorhaz); its turn: fire
    // at one next to it, 8 points (a breath save for half) while the round
    // is within its attacks byte (the pyrohydra), the confusing gaze at one
    // next to it (a save against spells or confused 1d10 + 2 rounds - the
    // umber hulk), cold breath (3 a fight, 3 lines of 7 squares, its
    // maximum hit points, a save for half - the white dragons); immune to
    // fear, to poison and paralysis (their saves made); the slug's spit by
    // Secret's rule (a chance of (11 - squares) x 10%, 4d8 acid, a save for
    // half)
    uint8_t need_plus3, petrify_hit, swallow, pyro_fire, confuse_gaze, cold_breath, no_fear, no_poison;
    bool    slug_secret;
    // More of Secret's (secret_facts_2.md 29.monsters; 0 / false: none, the
    // Curse rules). A blow with a blunt weapon (its type's byte 7 & 0x80)
    // does nothing (the giant slug, GAME.OVR 0x138B2); breath (damage kind
    // 0x20) does nothing (the dragons, 0x1310F); the iron golem's damage
    // (0x13354): fire and magic heals it, electricity slows it 3 rounds,
    // anything else nothing; the stone gaze sent back by this effect on its
    // target (0x1242D); its pseudo-spells' reaches - the gazes', the
    // slug's and the breaths' (spell 0x3D: 6 squares), the hound's and the
    // umber hulk's (spell 0x44: next to it); paralysis on a hit lasts these
    // rounds (0: 2d8 - 0x10CDF: 10)
    uint8_t blunt_proof = 0, no_breath = 0, golem = 0, reflect = 0;
    uint8_t far_reach = 0, near_reach = 0, para_rounds = 0;
    // Secret's ways (0x12D5F, 0x13457, 0x327F9, the lists after a hit at
    // 0x36289 / 0x362B4): the pyrohydra breathes at its own target from the
    // second round on, the hell hound every turn and fights on, a breath
    // never with a friend in its path (3 again when over 3), the -2 poison
    // and the paralysis after either attack's hit
    bool    secret_ways = false;
    // Pools of Darkness's dragons (the fights' facts F9; their handlers in
    // GAME.OVR's spell overlay, set at 0x311B4): the big red's fire (3 lines
    // of 9, 24d10 + 12), the green's poison (a burst of 3 squares round the
    // end of a 3-square line), the blue's lightning (a bolt, every turn
    // while it has breaths); the acid breath's damage kind (0: Curse's 0x30)
    uint8_t big_fire = 0, poison_breath = 0, dk_lightning = 0, acid_kind = 0;
    // Darkness's blows on it (F10; phase 5): only a +1 / +2 weapon or better
    // (0x67 / 0x7D - need_plus3 the +3's), a monster's bare blow getting
    // through from (N - 1) x 2 + 5 Hit Dice up (plus_hd; GAME.OVR 0x1BF78);
    // half from weapons under +3 / +4 (0x50 / 0x51), from piercing / cutting
    // weapons (their type's byte 7 at most 1 - 0x42) and crushing ones (over
    // 0x7F - 0x43); spells under 8th level do nothing to it (0x28, the
    // rakshasa's - GAME.OVR 0x1B917)
    uint8_t need_plus1 = 0, need_plus2 = 0, half_under3 = 0, half_under4 = 0, half_pierce = 0, half_crush = 0;
    uint8_t ward8 = 0;
    bool    plus_hd = false;
    // Darkness's hits (its phases 2 / 3): fire on its target after either
    // attack's hit (0x79: 2d6) or after attack 2's (0x68: 4d6, 0x6C: 2d6),
    // fire and magic, a save against spells for half (GAME.OVR 0x1D2C7,
    // 0x1D4D4, 0x1DBFE); after attack 2 only the deadly poison (0x40) - the
    // -2 poison and the paralysis after attack 1 alone (dk_ways)
    uint8_t fire2d6_hit = 0, fire4d6_2 = 0, fire2d6_2 = 0;
    bool    dk_ways = false;
    // Champions' draconians dying (krynn_facts; GAME.OVR seg 0x65): the
    // bozak explodes (0x44), the baaz turns to stone with the weapon that
    // slew it (0x43)
    uint8_t explode = 0, stone_death = 0;
    // ... and the kapak dissolves into acid (0x46; GAME.OVR 0x12C1F): its
    // square becomes an acid pool for a while (lay_acid)
    uint8_t acid_pool = 0;
    // The Dark Queen's breaths (its breath handler DQK.EXE 0x54A51, Darkness's
    // with two more): `death_breath` (0xB4, the Death Dragon) a line of 8,
    // "breathes death", kind 0x60, its maximum hit points (a save for half);
    // `para_breath` (0xCA, Baldric) one time in 2 "breathes paralysis" (a
    // spread of 5 - its shape 4: 3 lines here - a save against breath or 10
    // rounds paralysed, "is Unaffected" when made), else its cold
    uint8_t death_breath = 0, para_breath = 0;
    // its 0xCC: the poison breath's handler (0x5466F) with "breathes steam"
    uint8_t steam_breath = 0;
    // A spell's / element's damage halved by its kind (PoolRad's 0x5D fire,
    // 0x72 electricity, 0x76 cold - Gateway's 0x5D; events of group 6)
    uint8_t half_fire = 0, half_elec = 0, half_cold = 0;
    // PoolRad's vampire (0x7E, GAME.OVR 0x11A92, in the may-it-target test
    // 0x13880): never takes as its target one with a readied item named
    // with word 0x76 ("Mirror") or with word 0x98 and third word 0xFC
    uint8_t shuns = 0;
    // a second Protection from Good (Darkness's 0x2E, the same handler as
    // 0x09 - GAME.OVR 0x1ACFB; Marcus)
    uint8_t prot_good_too = 0;
    // The stench (Champions' ghast 0x4F, GAME.OVR 0x13747; the Dark Queen's
    // 0x89, DQK.EXE 0x50221) at its turn: "emits an evil stench", then each
    // foe within a square a save against spells (+0) - failed and without
    // `stench_skip`: "is affected" and `stenched` (time 0) given - to the
    // STENCH'S HOLDER in the originals (their mistake: the ghast -2 to hit);
    // with Game Fixes to the one affected, as AD&D's ghast. `stenched`: -2
    // to hit (Champions' 0x76, GAME.OVR 0x14452; the Queen's 0x94 = q.minus2)
    uint8_t stench = 0, stenched = 0, stench_skip = 0;
    // The breaths' handler checks its path as Secret's (Champions' fire 0x68
    // and cold 0x53, GAME.OVR 0x33079): none on it, or one of its own side
    // - no breath
    bool breath_check = false;
    // Death Knights' iron golem (0x42, GAME.OVR 0x1CDFF): a blow of no +3
    // weapon does nothing - but a monster's (race 7) of 4+ Hit Dice
    uint8_t need_plus3m = 0;
    // Treasures' yetis (0x99, GAME.OVR 0x25612): fire damage half again
    uint8_t fire_more = 0;
    // Treasures' stone guardian (0x85, GAME.OVR 0x241ED): magic, cold, fire
    // or electricity damage half (once)
    uint8_t half_magic = 0;
    // ... and its 0x8D (0x24814): a blow of a weapon type byte <= 1 a
    // quarter; of a type flagged 0x10 nothing
    uint8_t quarter_pierce = 0;
    // Treasures' yetis (0x95 / 0x96 / 0x97, GAME.OVR 0x251A0): a blow's
    // d20 of 20 "has been grabbed" (`yeti_held` 0x9C on it, the yeti's own
    // effect's data the one held); at its turn "is squeezing NAME" - the
    // dice (count, sides) - and its turn is over; it lets go as it falls
    // ("is released")
    uint8_t yeti[3] = {}, yeti_dice[3][2] = {}, yeti_held = 0;
    // its giant kampfult (0x90, 0x24AEA): the same hold on every hit of
    // attack 1, "is being crushed"; at its turn "is crushing NAME", 5
    uint8_t crush = 0, crush_dmg = 0;
    // its green hag (0x8C, GAME.OVR 0x245F6, event 0x13 = each round's
    // start, while active): "changes form" / "changes back" by turns (the
    // effect's data 0xFF = her own form); her icon stays (SPEC 12)
    uint8_t shape = 0;
    // Treasures' ice hound (0x9A, GAME.OVR 0x25649): at its turn one next to
    // it (its pick) - "Breathes Ice", 7 cold, a save against breath for half
    uint8_t ice_breath = 0;
    // ... its hell hound (0x8A, 0x24488): the same with fire, "Breathes Fire"
    uint8_t fire_hound = 0;
    // its giant slug's spit (0x89, 0x24333): Curse's, but 1d13 + 3 (its
    // routine 0xFB:0x52 with 1 and 13), a save against breath for half
    bool slug_d13 = false;
    // its manticore (0x8F, 0x248D7): at its turn its pick within 10 squares
    // takes six spines - each its to-hit roll (the d20 and its to-hit
    // against the AC; the original's hooks left out) for 1d6, "Throws a
    // Spine" / "Throws a Spine and Misses"; its turn is over
    uint8_t spines = 0;
    // its giant rat (0x91, 0x24D4B): a hit's 5 in 100 - one without Cause
    // Disease's effect saves against poison or "diseased" (the effect, its
    // handler at once: weakness and sickness)
    uint8_t rat_ill = 0;
    // its great vilstrak (0x92, 0x24E1D): its moves doubled in the first
    // round (the round count [0xA57D] 0)
    uint8_t first_dash = 0;
    // Death Knights' death knights' fear (0x48, GAME.OVR 0x1D63B)
    uint8_t terror = 0;
    // ... and their spell reflection (0x47, 0x1D502): a spell cast at one
    // whose aim byte isn't an area's (8-14) "reflects the spell" - the
    // caster takes it (the original's d10 decides nothing: both ways the
    // same test)
    uint8_t spell_reflect = 0;
    // ... and their one spell (0x4E, 0x2EBA3): at its turn it casts
    // `cast_spell` (0x2F) as the computer casts - its effect then gone
    uint8_t cast_once = 0, cast_spell = 0;
    // Death Knights' fire minion: 0x46 (0x1D430) at its turn 1d6 fire to
    // every other fighter next to it, friend or foe; 0x4A (0x1D7C1) a hit's
    // 2d6 more, a save against spells for half
    uint8_t fire_aura = 0, hit_2d6 = 0;
    // The Dark Queen's (DQK.EXE; events 3 / 4 / 5 of its hook switch):
    // 0xC7 (0x526C0) attack 2's hit: a save against spells at -4, then
    //   against poison, or paralyzed 10 rounds ("paralyzed by poison");
    // 0xCE (0x52874) attack 2's hit: a save against poison or "is crippled
    //   by venom." - 0xCF (q.tgt_minus1) for 1d4;
    // 0xD0 (0x5291D) attack 2's hit: the engulf's hold (0xB1-B3) on a d10
    //   of 4 or less - "constricts NAME";
    // 0xD3 (0x52C7F) attack 2's hit: a save against poison or 1d6 more and
    //   paralyzed 3d6 rounds;
    // 0xD4 (0x52CF3) attack 2's hit of 15 or less on one next to it: the
    //   original squirts the ATTACKER (its record in [0xAD67]) - 3d4, "is
    //   squirted by anemone's acid!"; Game Fixes: the one hit;
    // 0xC9 (0x52703) its damage: a save against spells or green fire (0xC4);
    // 0xC4 (0x522EC) green fire: 1d8 a round until dead or whole again;
    // 0xC5 (0x52426): a blow from next to it by no magic weapon does nothing
    uint8_t q_para2 = 0, q_cripple = 0, q_constrict = 0, q_para_bite = 0, q_squirt = 0, q_green_hit = 0,
            q_green = 0, q_blow_ward = 0;
    // the Dark Queen's gorgon (0xC3, DQK.EXE 0x527D9: 0xCB with 4 uses at
    // the fight's set-up; 0xCB 0x520EB at its turn): a use taken, then its
    // pick (spell 0x17's aim) - the cone (reach 6, 2 lines) with none of
    // its side on it: "breathes", each a save against petrification or "is
    // petrified by the gorgon's breath" (stoned); its turn over
    uint8_t q_gorgon = 0;
    // its eye of the deep: 0xC6 (0x52472) a ray once each 6 rounds (its
    // data 1 again when the round count is a multiple of 6): its pick (spell
    // 0x17's aim), a line of 13 with none of its side on it, "flashes ray",
    // each 4d4 - none on a save against breath - and "is disintegrated" as
    // it falls; 0xD1 (0x52A7C) every turn: the cone (reach 3, 2 lines),
    // "gazes", each a save against poison or "is stunned by the Eye of the
    // Deep's Blinding flash" - paralysed 2d4 rounds; either ends its turn
    uint8_t q_ray13 = 0, q_eye = 0;
    // Treasures' three villains (0x80 / 0x81 / 0x82, GAME.OVR 0x23BAC .. -
    // the hook switch's event 0xD, its fall): with the game block's +0x3C
    // set (script address 0x3D; Battle::crystal_ok) and none gone yet this
    // fight, every holder of one "smashes a crystal" and leaves the fight;
    // the game block's +0x3D (address 0x3E) = which (0 / 1 / 2), +0x3B
    // (address 0x3C) | its bit - the play side writes them (crystal_who)
    uint8_t crystal[3] = {};
    // Treasures' stone guardian (0x8E, GAME.OVR 0x24891 in event 9 - an
    // effect given): its helper 0x204D9 with 0 cancels every effect a spell
    // gives it
    uint8_t no_effects = 0;
    // Treasures' yetis' fear (0x98, GAME.OVR 0x254D1 at the fight's set-up):
    // only with the game block's +0x53 set (script address 0x54;
    // Battle::fright_ok), every foe a save against petrification or "is
    // frightened." - Fear's effect for 2 rounds, fleeing
    uint8_t fright = 0;
    // its stone golem (0x93, 0x24E74): its data 0xFF (stone) - a blow needs
    // +2 (or a monster of 7+ Hit Dice), at its turn its pick within 12
    // without Slow "slows NAME" (Slow, 6 rounds); else its data counts down
    // a turn, at 0xFF "returns to stone"; a spell other than 0 / `stone_spell`
    // (0x71) does it no harm and gives it nothing
    uint8_t stone_golem = 0, stone_spell = 0;
    // its white gorgimera (0x94, 0x25025): two uses (its data 0xFF -> 0xFD,
    // each taken before the pick) - its pick within 12, closer than 3:
    // "Breathes", its turn over; a petrification save or, without
    // dk.gaze_proof (0x7E), "is turned to stone"
    uint8_t gorgimera = 0;
};

// More spells' effects (spell_facts.md 2): Enlarge, Confusion (and going
// berserk in it), Dispel Evil (attacks on the caster by the evil -7; its
// hits dispel them), the fire shields (hot, cold; zap: those hitting it
// from next to it take twice the damage)
// Slow Poison (slow_poison, its hourly poison_damage), Spiritual Hammer,
// Animate Dead (the animated), Constitution 20+'s healing (con_regen: a
// hit point each time its 60 runs out)
struct SpellFx {
    uint8_t enlarge, confuse, berserk, evil_ward, evil_bane, hot, cold, zap;
    uint8_t slow_poison, poison_damage, hammer, animated;
    uint8_t con_regen;
    uint8_t giant;                      // the giant strength potion's (its data: the Strength)
    uint8_t shield;                     // Shield: AC 3 at worst, saves +1, Magic Missile stopped
    uint8_t enfeeble;                   // Ray of Enfeeblement: its blows do damage - damage / 4
    // Cause Disease's course (coab's facts, listing ovr013:1038 / 10C2): the
    // disease (its time out), then weakness (60 minutes, renewing: Strength
    // in use - 1, "is weakened"; at 3 helpless) and sickness (10 minutes,
    // renewing: 1 point of damage while over 1 HP, else helpless)
    uint8_t ill, weak, sick;
    // Secret's Power Word Stun's effect (0x6A): its turns lost while it lasts
    uint8_t stun = 0;
};

// The effects magic items give while readied (item 0x3E = 0x80: the effect
// in 0x3D; claude/behaviour_facts.md items, coab's facts): the Flame Tongue's
// bonus by the target's monster type (troll +1, types 9 / 12 +2, the
// animated dead +3), the Dragon Slayer's (dragons: +2 to hit, damage 3 x
// d12 + 4 + Strength's), the Frost Brand's (fire creatures +3), the Cloak of
// Displacement (the first attack on its wearer each fight misses), the Ring
// of Invisibility (invisible at a fight's start and at each round's end);
// the Robe of Vermin's effect - with it, or the Dragon Slayer's, no free
// attack on one stepping away (listing ovr014:0B37-0B68); Pool's sword
// against undead (effect 0x03: +2 to hit and damage on monster type 4 -
// its Two-Handed Sword +1 +3 vs Undead; poolrad_combat_facts.md 2.2); the
// elves' stealth (0x48, both games: Pool's Cloak of Elvenkind and its 6th
// level thieves - 95 in 100 invisible at a fight's start and each round's
// end, as the ring)
// Secret of the Silver Blades' (its effect phases, GAME.OVR 0x3624E;
// handlers DS 0x87EA + 4 x (effect - 1)): giant slaying (0x4B, at the roll
// and the damage: against a creature with flags 2 & 1 the d20 + 1 and the
// damage 6d6 + Strength's - 0x13162), the luck stone (0x4E, at a save: + 1 -
// 0x1333F), the ring of fire resistance (0x3D, at the damage and the save:
// fire without magic does nothing, magic fire 2 a die less - at least 1 a
// die - and saves against it + 4 - 0x1263F), the Boots of Speed (0x4A,
// before an attack on its wearer: AC 2 better - 0x13130), (a mirror's 0x48, the stone
// gaze sent back, is MonFx::reflect); and two its program never applies
// (rules::fixes() on: as AD&D) - displacement's handler (0x1385F, only at
// its wearer's own turn) never makes an attack miss, the Periapt of
// Health's immunity to disease (0x4C) has an empty handler (0x131C2)
// Secret's ring of fire resistance on magic fire's damage: 2 a die less, at
// least 1 a die (the original's byte arithmetic without Fire Ring Damage: a
// one-die fire of 1 point becomes 255)
int fire_ring_damage(int dmg, int dice);
struct ItemFx {
    uint8_t flame_tongue, dragon_slayer, frost_brand, displace, ring_invisible, vermin;
    uint8_t vs_undead, elvenkind;
    uint8_t giant_slayer = 0, luck = 0, fire_ring = 0, boots = 0, no_disease = 0;
    bool    displace_unused = false;        // Secret: displacement only with rules::fixes()
    uint8_t scrolls[2] = {};                // Secret's scrolls are these types (not slots 11-13)
    // Barkskin (0x0D; Secret GAME.OVR 0x11277, Darkness 0x1AE48, Treasures
    // 0x20927 - the saves' phase; the Dark Queen DQK.EXE 0x4E0AD - its save
    // event 0xC): a save + 1 unless the kind is magic (8)
    uint8_t barkskin = 0;
    // Death Knights' (its effect 0x30, handler GAME.OVR 0x1CB11 in events
    // 0xB and 0xC): AC 1 better against blows (record 0xCC / 0xCD), and a
    // save + 1 unless the spell cast is one of class 4 (the items' /
    // monsters' - [0xBE70]'s row byte 0)
    uint8_t barkskin_k = 0;
};

// The effects the fights' rules look at (per game, from the profile)
struct Facts {
    uint8_t held[4];                    // can't act, slain by any blow: snake charm, paralysed, asleep, helpless
    uint8_t bless, curse, prayer, haste, slow, invisible, prot_evil, prot_good, mirror;
    uint8_t backstab_weapons[6];        // the weapons a thief backstabs with (or none)
    uint8_t charm;                      // Charm Person's effect (its data: the caster's side << 7, the
                                        // charmed one's own << 6, 0x20, the caster's level)
    uint8_t fear;                       // Fear's effect (they flee; data 1: a party member made Quick by it)
    uint8_t cough;                      // coughing in a stinking cloud (a round: no items, no spells)
    // How a shot looks in flight, by the item type that flies: pointed (an
    // arrow's picture by direction), spinning, a flask, a sling's stone; the
    // rest a rock
    uint8_t shot_pointed[6], shot_spinning[3], shot_flask[2], shot_sling[3];
    // More effects (spell_facts.md): Bestow Curse (its attacks and saves
    // -4), Blink (attacks on it miss once it has acted), fumbling (its turn
    // lost), Silence (no spells or items for it and those next to it),
    // Entangle (no moving), Sticks to Snakes (its turn lost while the
    // snakes last; data: snakes), Faerie Fire (stored AC + 2), blinded
    // (attacks -4, AC 4 worse, saves -4), invisible to animals (an animal's
    // attacks -4), Feeblemind
    uint8_t bestow, blink, fumbling, silence, entangle, sticks, faerie, blinded, animals_blind, feeble;
    MonFx   mon;
    SpellFx sp;
    // The races' and rangers' effects (created with the character; the
    // original's handlers): Constitution's bonus to saves against spells
    // and wands (dwarves, gnomes, halflings: Con 4-6 +1, 7-10 +2, 11-13 +3,
    // 14-17 +4, 18-20 +5), the half-elves' 30% against sleep and charm,
    // +1 to hit orcs (dwarves: target flag 0x14B & 4) and the gnomes'
    // foes (0x14B & 2), -4 to be hit by giants / trolls (dwarves, gnomes)
    // and by kobold-kind (gnomes: type 1) of size 2, rangers' level as
    // extra damage against giants (0x14B & 8)
    // Secret (secret_flags): its handlers test the creatures' flag bytes -
    // the dwarf's +1 against flags 1 (0x14B) & 0x80, the gnome's against
    // flags 2 (Fighter::flags2) & 4, the ranger's level only next to the
    // giant; its program never applies con_save (in no effect phase) or
    // giants / gnome_extra (-4 against an attacker's flags 1 & 4 / & 0x20:
    // set before the d20 is rolled) - the engine does only with
    // rules::fixes() (an original's mistake, SPEC 12)
    struct RaceFx {
        uint8_t con_save, halfelf, dwarf_orc, gnome_foe, giants, gnome_extra, ranger_giant;
        bool    secret_flags = false;
        // the dwarves' Constitution bonus with poison too (Darkness's /
        // Treasures' 0x5E: saves of type 0, 2, 4 - GAME.OVR 0x1CABA / 0x227D8)
        uint8_t con_save_p = 0;
        // Pool of Radiance with Paladins and Rangers on: the ranger's bonus by its ranger level alone
        // (the program has no effect for it, and a number of our own would mean nothing to the original)
        bool    pool_ranger = false;
    } race{};
    ItemFx  items;
    // Berserk (the Berserker sword's effect, the listing's spl_berzerk): at
    // the start of each of its turns the wearer takes the nearest other
    // creature as its target and goes to the side against it ("goes
    // berzerk"), computer-run, no spells that turn
    uint8_t berserk = 0;
    // Mirror Image's data: the images alone (Pool) - Curse keeps them in the
    // high nibble with the caster's level
    bool    mirror_plain = false;
    // Pool's backstab (poolrad_combat_facts.md 5.1): body armour none or
    // this item type (leather; 0: any armour), and the blow times the thief
    // level / 4 + 2 (Curse: (level - 1) / 4 + 2)
    uint8_t backstab_armour = 0;
    bool    backstab_plain = false;
    // The computer's spells by their row's byte 14 (Curse: coab's
    // ShouldCastSpellX / sub_4001C; Pool: GAME.OVR ovr10 +0x2EB, ovr14
    // +0x1BF8): 0 = at itself / its side, usable with no further check (an
    // effect already on is cast again); spell 3 (Cure Light Wounds) only at
    // a hurt one next to it (heal_target); else at the enemy
    bool    foe_byte = false;
    // Secret's spell rules (secret_facts_2.md 29.spells): its "persons" by
    // race (Charm Person: Secret's race under 7 or flags 2 & 2; Hold Person:
    // never its races 0 / 7), no size or type rule for Faerie Fire and Charm
    // Monsters, Faerie Fire making the AC 2 worse (easier to hit), Sleep's 5
    // Hit Dice costing 20, its snakes by flags 1 & 0x10, Enlarge's 23 from
    // 12th level, Harm's byte damage, the Globe of Invulnerability
    bool    secret = false;
    uint8_t globe_major = 0;            // its Globe of Invulnerability's effect: spells up to the 4th level
    // The clouds' ground values (0: Curse's 0x1E / 0x1C - kCloudGround, kPoisonGround;
    // Secret's 0x1D / 0x1B, its ground table's pictures 28 / 26 - GAME.OVR 0x2F39F, 0x31A43)
    uint8_t cloud_ground = 0, poison_ground = 0;
    // Champions' kapak acid pool's ground (0x1D - GAME.OVR 0x12F1F; 0: none;
    // the Dark Queen's 0x46 - DQK.EXE 0x50A0E)
    uint8_t acid_ground = 0;
    // The Dark Queen's kapak (DQK.EXE 0x50BC8): its acid on its own square
    // and each of the 8 round it on a d2 of 1, on grounds of move cost 1
    bool    acid_spread = false;
    // The Dark Queen's Bozak (DQK.EXE 0x97A8): 1d6 to each within a square,
    // no save, no stun (Champions': 3d6, a save or stunned)
    bool    bozak_1d6 = false;
    // The cleric's +10% experience from this Wisdom in use (0: AD&D's 16;
    // Secret's program 15 - GAME.OVR 0x6E04 - the original's mistake,
    // applied with rules::fixes() off)
    uint8_t cleric_xp_wis = 0;
    // Experience a platinum piece is worth (0: Curse's 5; Darkness 2 -
    // GAME.OVR 0x4956, its money being platinum, gems, jewellery)
    uint8_t plat_xp = 0;
    // A seventh pointed shot type (Darkness 0x4A - GAME.OVR 0x20E3C; 0xFF none)
    uint8_t shot_pointed2 = 0xFF;
    // Pools of Darkness's own (the fights' rules facts R2-R14; 0: none):
    // Blade Barrier's ground and its damage dice; Otto's dancing (AC 4
    // worse); the dragons' fear at the fight's start (a save against
    // petrification at -4, else feared: -2 to hit, -2 damage); the
    // paralysing gaze (a save against petrification +3 or paralysed 10
    // rounds), gaze-proof (gazes always saved), the vampire's gaze (Charm
    // Person); the beholder's rays by distance; vorpal blows (a d20 of 17+
    // beheads, but flags 2 & 0x20); Kalistes' six weapons; the bulette's
    // rake (its second slot 8 attacks 1 in 4, else 4); killed by the
    // blessed bolts (an item of this type); immune to the disease
    struct DarkFx {
        uint8_t knives = 0, knife_n = 0, knife_sides = 0;
        uint8_t dancing = 0;
        uint8_t dragon_fear = 0, feared = 0;
        uint8_t para_gaze = 0, gaze_proof = 0, vamp_gaze = 0;
        uint8_t beholder = 0;
        uint8_t vorpal = 0, kalistes = 0, rake = 0;
        uint8_t blessed = 0, blessed_type = 0;
        uint8_t no_disease = 0, disease = 0;
        // its gazes' picture in flight (stone, confusion, paralysis): this one
        // of Curse's numbers (6, the lightning's - COMSPR 5), with no sound; 0: the game's own
        uint8_t gaze_pic = 0;
    } dk{};
    // Champions of Krynn's (champions_facts.md 5; 0: none): a kender's Yell
    // taunts the other side - this effect on each that fails its save
    // against spells (Intelligence over 3): their target is the kender
    uint8_t taunted = 0;
    // The Dark Queen's (DQK.EXE 0x53EA6, round 10): Feeblemind leaves the
    // spell under way to the fight's pages - "lost a spell" at once, as a
    // hurt caster's (the others drop it unsaid)
    bool feeble_lost = false;
    // ... and its effect 0x44's handler (0x53EA6, round 11): Intelligence /
    // Wisdom in use set to 3 there and then (the others' 7, recalculated),
    // every memorized entry still to be memorized (+ 0x80) cleared
    bool feeble_direct = false;
    // Death Knights' (GAME.OVR 0x2E610, round 15): its row's effect 0x44 is
    // its own drain-2 effect (mon.drain2: drains whoever its holder hits),
    // and the spell calls that effect's handler (0x1D3F8) at once - the
    // target's own target loses 2 levels; no Intelligence / Wisdom change,
    // no spell lost. An original's mistake: with the Game Fixes on, the
    // Darkness / Dark Queen Feeblemind (feeble_direct, no effect)
    bool feeble_drain = false;
    // The on-hit specials (hook events 2 / 3 - attack 1's / 2's) only when
    // the blow did damage (rounds 16 / 17, tools/devkit/oracles/onhit.py):
    // Death Knights GAME.OVR 0x204E8 ([0xBE6C] > 0; any holder's, the
    // party's own too - its feebleminded one drains whoever it hits),
    // Secret 0x16413 ([0x87D4]), Champions 0x1662F ([0x6B30]), Darkness
    // 0x1FD85 / Treasures 0x27E3C (the word [0xA7D8] / [0x9E20] > 0), the
    // Dark Queen DQK.EXE 0x2648B ([0xAE55] > 0, or the attacker has
    // hit_free); PoolRad / Curse / Gateway after any hit (their hook calls
    // 0x13F3C / 0x14B94 / 0x17A83: the target in the fight only)
    bool hit_needs_damage = false;
    uint8_t hit_free = 0;               // (the Dark Queen's 0xB8)
    // The target's facing at each attack (round 24, from the originals'
    // attack set-up: Curse GAME.OVR 0x14D43, Gateway 0x17C5A, Secret 0x165B0,
    // Darkness 0x1FEFB, Treasures 0x27FB8, Champions 0x167AE, Knights 0x20663,
    // PoolRad 0x1407F, the Dark Queen DQK.EXE 0x26636): the first `face_n`
    // attacks of a round turn it to face the attacker (PoolRad 2 - its test
    // is received < 3 - the rest 1); later ones leave it as it is - their
    // "turn about" (+4) is overwritten by the icon's redraw with the old
    // facing (the draw sets the facing: Curse 0x40C13, Gateway 0x4A271, the
    // Dark Queen 0x2ACCB ...)
    uint8_t face_n = 1;
    // The Dark Queen's stinking cloud (DQK.EXE 0x805D, round 11): this effect
    // keeps one from breathing it (with the undead, the nauseous, flags 2 &
    // 0x18); coughing and nausea 1d4 + 1 each, data 0xFF. 0: the others' rule
    uint8_t q_cloud_proof = 0;
    // The Dark Queen's to-hit hooks (round 16; DQK.EXE's hook switch 0x7202,
    // its handlers DS 0xBEE8 + 4 x effect, overlay segment 0x2B3A at file
    // 0x4DE90): the roll (d20, 20 = 100) changed by the attacker's effects
    // (event 0xA) and the target's (0x10) is a miss under 0 - then + to-hit
    // + side >= AC. Attacker: bless +1, curse -1, prayer +-1, `race_plus`
    // +1 against flags & 0x80, blind -4, accursed -4, terrified -2. Target:
    // invisible -4 (not to one seeing it), `animals` -4 when the TARGET'S
    // own flags & 0x45 and it doesn't see invisible (an original's mistake:
    // the attacker's with the Game Fixes), blinking / the cloak a miss,
    // `giants` -4 against an attacker of flags & 4 (always). No gnome +1,
    // no gnomes' dodge (0x30's handler is empty: with the Game Fixes),
    // Dispel Evil's -7 lost (event 0xB, before the d20). The target's AC
    // (event 0xB, after its recalculation): Shield 3 at worst - the front
    // only, undone by coughing's recalculation (kept with the Game Fixes),
    // coughing 2 worse front and rear, blind 4 worse, `dance` 4 worse,
    // `highlight` 2 worse, `iron_skin` 4 better. Its dragon fear (0x64):
    // no save - the other side's okay ones under 7 Hit Dice not immune
    // (mon.no_fear) are terrified
    struct QueenFx {
        bool    hooks = false;
        uint8_t race_plus = 0, giants = 0, animals = 0, dance = 0, highlight = 0, iron_skin = 0;
        // (unnamed ones: the attacker's +2 (0x50F39) and -2 (0x5039B), the
        // target's -1 (0x528F8))
        uint8_t plus2 = 0, minus2 = 0, tgt_minus1 = 0;
        // 0x83 (0x543D8, round 17; a hoopak-like weapon): the holder's to-hit
        // in use made its THAC0 base (record 0x87) + Strength's to-hit next to
        // its target (the scan's distance under 2), else + Dexterity's missile
        // bonus - kept in the record as the original; its damage words
        // (1d6 + 2 / 1d4 + 1) set there are lost (the blow's damage is worked
        // out after the roll)
        uint8_t hoopak = 0;
        // Its clock (0x5EFF, called by the time step 0x61AD with 1 minute
        // from the round's start 0x2336C): every effect a minute on as each
        // round STARTS - the first one too - not as it ends
        bool tick_at_start = false;
        // The Aurak (MONCHA.GLB 77 / 91 - DQK.EXE handlers by DS 0xBEE8 + 4 x
        // effect): `mad` (0x98, at its death 0x5070D) - up again with 20 hit
        // points, "goes mad!": `reborn` (0xA0), `immolate` (0xA1: each turn's
        // start "immolates", 1d6 fire, no save, to each foe within a square),
        // plus2 (0xA2) for ever, `mad_time` (0xA3, 6 rounds, called as it
        // ends: 0x50F52) - then the energy form: `no_harm` (0xA5: a blow's or
        // spell's damage 0), `blows_up` (0xA6, 3 rounds, called as it ends:
        // 0x5100F - gone, "explodes!", 3d6 / 16d8 with `greater` (0xBF) to
        // each within a square, no save; then a save against spells or "is
        // stunned" (mon.sleep for ever) unless it holds mad / reborn /
        // blows_up / mon.sleep), `turn_over` (0xD5: the computer's turn ends -
        // 0x2DE27). Reborn at its next death (0x50CF0): "rises in a new
        // form", no_harm, blows_up, `zaps` (0xA7: each turn's start the first
        // foe within a square "gets zapped!", 2d6 / 8d8, no save - the turn
        // over); its mad_time's removal runs the same ending (the energy form,
        // a blast in 3). `tag` (0x97) goes with them
        uint8_t mad = 0, reborn = 0, immolate = 0, mad_time = 0, no_harm = 0, blows_up = 0, zaps = 0;
        uint8_t greater = 0, turn_over = 0, tag = 0;
        // The mummy (MONCHA.GLB 38): `fire_dice` (0xA8, 0x5145A: fire with
        // magic - a blow's or a spell's - a point more a die), `magic_half`
        // (0xA9, 0x51478: a weapon of plus 1 or more does half), `fear_aura`
        // (0xAB, 0x5156B at the fight's set-up, then taken off: each foe a
        // save against paralysis, +2 for humans, +1 when its side has 6 or
        // more - else "is paralyzed with fear", mon.paralyzed for 1d4; made:
        // "is Unaffected"); its rot by mon.rot_touch (0xAA, 0x514B0: not on
        // one holding `rot_guard` 0x32 or the clock 0xD7) - the rot's data
        // d6 << 5 + 0x1F, a month off at each 0x20 (rot_shift 5)
        uint8_t fire_dice = 0, magic_half = 0, fear_aura = 0, rot_guard = 0, rot_shift = 0;
        // The Black Pudding (MONCHA.GLB 1): `dissolve` (0xBA, 0x51CC6 - the
        // attacker's damage, event 4): each readied armour (its type's slot
        // 2) of the one it hits a plus less - "is Disolving %s's armor!" -
        // or, at its floor (0; -1 for types 0x23 / 0x24 / 0x26), "Dissolves
        // %s's armor!" and gone; any armour so: the blow does no damage
        uint8_t dissolve = 0;
        // The shambling mound (MONCHA.GLB 39 - mon.engulf 0xB0, absorb_elec
        // 0xAD, suffocate / held_fast / engulfing / holding 0xB1-0xB3):
        // `fire_cold` (0xAE, 0x516FC - events 5 / 6): fire or cold half; a
        // save against spells made - none from a spell its row lets save;
        // `blow_half` (0xAF, 0x51754): a blow's damage half; `hold_ends`:
        // its blow at the one inside at its turn ends the turn (0x519E2);
        // `engulf_not`: not one holding 0x96
        uint8_t fire_cold = 0, blow_half = 0;
        // The 2-headed troll / giant anemone (MONCHA.GLB 42 / 16): `regen1`
        // (0xB5, 0x51A3A - events 0x13, each round's start, and 0x12, the
        // attacks counted at each turn): a hit point back while the monsters'
        // side has any standing (DS 0xB7F3) - okay, animated, unconscious or
        // dying, under its most (its heal with flag 1: even with 0xD7) - "is
        // fully / partially healed". `no_heal` (0xD7, the mummy rot's clock):
        // healed by nothing that heals with flag 0 - cure spells, rest, the
        // temple (0x25F7); a point every 10 days (0x52D77)
        uint8_t regen1 = 0, no_heal = 0;
        // The round 22 effects sweep's simple ones: spell effects not taken
        // (event 9 - 0x4FF6D 0x7B: charm, 0x23, paralysis, feeblemind, fear;
        // 0x50331 0x8A: 0x23; 0x50358 0x8D: charm, sleep); `cold_x2` (0x86,
        // 0x500A4) cold double; `cold_more` (0xC0, 0x52097) cold a fifth more;
        // `fire_heal` (0x87, 0x500B8): magic fire heals ("is healed"), then
        // nothing harms; `fire_less` (0xCD, 0x52852): fire four fifths, saves
        // against it + 4; `no_blows` (0xC1, 0x520B3): no blow harms (its
        // weapon test of plus 255 - and no magic, none either)
        struct Immune {
            uint8_t type, eff[5];
        };
        Immune  immune[3] = {};
        uint8_t cold_x2 = 0, cold_more = 0, fire_heal = 0, fire_less = 0, no_blows = 0;
        bool    hold_ends = false;
        uint8_t engulf_not = 0;
        // The Gas Spore (MONCHA.GLB 6): `spore` (0xB6, 0x51A6A at its death,
        // not with `spent` 0xC2): "explodes.", each within 2 not holding
        // `spore_proof` (0xB7) 6d6, a save against type 2 for half (0x2214);
        // `spore_touch` (0xB8, 0x51C06 - on any hit): the one hit, unless it
        // holds `spore_ward` (0x4C), gets `spore_ill` (0xB9, a day, called:
        // "dies from disease" - 0x51CA5) and "is Diseased"; the spore spent
        // and dead. The Enchanted Bozak / Sivak (MONCHA 89 / 90): `death_cast`
        // (0xBC / 0xBD, queued at death - 0x51FD7 / 0x52037, cast by 0x993F /
        // 0x9A8B): "explodes", then spell `death_spell` (0x57 Ice Storm / 0x7C
        // Meteor Swarm) at all within its area byte & 7 of the fallen one
        uint8_t spore = 0, spent = 0, spore_proof = 0, spore_touch = 0, spore_ward = 0, spore_ill = 0;
        // A holder of this effect always faces east (2) - the Dark Queen's
        // attack set-up DQK.EXE 0x266DF and its draw 0x2AD8C (effect 0xD5)
        uint8_t face_east = 0;
        uint8_t death_cast[2] = {}, death_spell[2] = {};
    } q{};
    // Gateway to the Savage Frontier's (its effect handlers DS 0x826A on, the
    // check lists of its work_on_00 - SPEC 6e; 0: none). `ways`: the deadly
    // poison (0x40) after attack 1's hit, not attack 2's, the paralysing bite
    // (0x43) after either; engulfing a d10 of 4 or less at each hit of attack
    // 1 (not both hits), never one engulfing already; the hug never on one
    // held fast; held fast, a turn starts with no moving and no spells (its
    // check 15); Mirror Image takes weapon blows and the hostile spells at
    // picked creatures (their row's byte 14) as Secret's images.
    struct GateFx {
        bool    ways = false;
        // After attack 1's hit, a d10 of 4 or less (not on one held fast, not
        // when it holds already): the stirge "drains blood from" its victim,
        // the squid "constricts" it - the victim held fast (no moving, no
        // spells), the holder's sucking / constricting effect on it. The
        // computer's step lets the stirge's go (its list 0D 3A 8B 90 96); the
        // squid's stays until it falls. Neither hurts after (the handler's
        // per-turn damage is never reached) - with rules::fixes() the stirge
        // drinks 1d4 a turn up to 12 (AD&D's, Pool's way) and the squid
        // squeezes 2 x 1d2 a turn (its handler's dice)
        uint8_t stirge = 0, sucking = 0, squid = 0, constrict = 0;
        // After attack 1's hit: the harpy's charm (a save against spells, else
        // charmed on its side: data side << 7 | 3), the mummy's disease (a
        // save against poison, else "is diseased": weakness and sickness
        // begin with a step each now - Cause Disease's course)
        uint8_t harpy = 0, mummy = 0;
        // The round's end: a hit point back while hurt ("regenerates")
        uint8_t regen1 = 0;
        // The morale check: under 20 hit points and alone on its side - it
        // "Surrenders" (unconscious); the enemy's adds 1 to this area word
        uint8_t surrender = 0;
        uint16_t surrender_word = 0;
        // A blow's damage: twice from a weapon with this name word (the
        // Icewind Dale sword on fire creatures; stonecutting on stone),
        // half from its own blows on one whose armour has this word (the
        // Glacier armour - the attacker's effect)
        uint8_t ice = 0, ice_word = 0, stone = 0, stone_word = 0, glacier = 0, glacier_word = 0;
        // Half from a blow whose weapon type's byte 7 is 0 or 1 (0x73); holy
        // water (this item type) does 1d6 + 1 (0x75) and gets past stop_normal
        // (0x3C); boulders (these types) dodged half the time (0x78)
        uint8_t half_edged = 0, holy = 0, holy_water = 0, boulder_dodge = 0, boulder[2] = {};
        // Fallen dying (under 6 below) or unconscious: it gets up with 6 - that
        // many hit points ("stands up and grins") and falls dead when its
        // d4 + 1 rounds run out (the boar: 0x63, then 0x5F)
        uint8_t fights_on = 0, falls_dead = 0;
        bool    mirror = false;
        // A blow with a flask of oil is fire (damage type 1) in the original
        // itself - Gateway's damage roll, GAME.OVR 0x16281: the readied
        // weapon's type 0x56 -> [0x8255] = 1; Curse's has no such test
        bool    oil_fire = false;
        // A fighter whose round starts on a stinking cloud's or a cloudkill's
        // square casts no spells and uses no items that round - Gateway's
        // round start, GAME.OVR 0x16035 (its own square's ground through
        // 0x4A3C3, direction 8): the combat bytes +1 / +2 = 0; Curse's sets
        // them to 1 always
        bool    cloud_still = false;
        // A spell aimed 3 (its row's byte 6 & 0x0F; Gateway's Prayer) goes to
        // every fighter on the caster's side, none picked - Gateway's fight
        // target routine GAME.OVR 0x184A4 (+0x6A: the fighter list, those
        // whose control byte 0x197 is the caster's); Curse's 0x15599 has no
        // such case (aim 3 = four picked)
        bool    aim3_side = false;
        // Fear leaves a holder of this effect unaffected (its death ward,
        // 0x85 - Gateway's Fear GAME.OVR 0x39B81, after the save; Curse's
        // 0x32A97 has no such test)
        uint8_t fear_ward = 0;
        // Effects Dispel Magic never takes (GAME.OVR 0x37FF3, the set at
        // cs:0x3459: 0x0D engulfed, 0x3A held fast); Curse's 0x31199 any
        uint8_t dispel_keep[2] = {};
    } gw{};
    // An effect of held that the Yell's held routine doesn't list (round 19:
    // Death Knights' 0xCF:0x48 has 0x1F 0x34 0x35 - not the snake charm 0x33)
    uint8_t yell_unheld = 0;
    // Haste's "ages once" mark in the effect's data byte: 0x10 (Curse's
    // family, Gateway, the Krynn DAX games); Darkness, Treasures and the Dark
    // Queen 0x20 (their handlers: GAME.OVR 0x1B89D, 0x21423; DQK.EXE 0x4E574)
    uint8_t haste_mark = 0x10;
    // the poison damage effect's renewal (rules::CureFacts::poison_renew): 0 = itself
    uint8_t poison_renew = 0;
    // Death Knights' Heal (GAME.OVR 0x2D454): its disease cure is an empty
    // routine (0x2C978 - nothing cured, nothing said), and the intellect it
    // gives back is effect 0x3D (its Feeblemind gives 0x44: the original's
    // slip, kept - Game Fixes: the spell's effect too)
    bool    heal_no_ills = false;
    uint8_t heal_feeble = 0, heal_feeble2 = 0;
    // Darkness's / Death Knights' Remove Curse looks for this effect (0x2B)
    // instead of Bestow Curse's (its handler's slip - spells::Facts::curse_dk;
    // Game Fixes: the curse); 0: the curse
    uint8_t curse_slip = 0;
    // A fallen party member's body on the field (each game's fall routine):
    // 0 = Curse's 0x1F (PoolRad, Curse, Gateway, Champions, Death Knights,
    // Darkness, Treasures, the Dark Queen); Secret 0x1E (GAME.OVR 0x427FB -
    // its 0x1F is past its ground table's end)
    uint8_t body_ground = 0;
    // A stoned member's body (0: the body's): Secret 0x1C, at the fall and
    // at the placing (GAME.OVR 0x427DD, 0xFF10); Darkness / Treasures 0x1E,
    // at the fall (GAME.OVR 0x3F63E / 0x4AB5C - the placing's is 0x1F)
    uint8_t stone_body = 0;
    bool    stone_at_place = false;
    // Darkness / Treasures: a member gone (status 8) leaves no body (GAME.OVR 0x3F5C3)
    bool    gone_no_body = false;
    // Grounds drawn as the ground under them with a COMSPR picture over it -
    // the ground table's picture byte is the COMSPR block (the slots 13 + n
    // the fight loads; bit v - 0x1A for the values 0x1A-0x21): Darkness,
    // Treasures, the Dark Queen 0x1B-0x1F (the knives, the two clouds, a
    // stoned body, a body), Death Knights 0x1C-0x1F (their field squares'
    // routine - Darkness GAME.OVR 0x3E5FF, its set at cs:0xEA; Treasures
    // 0x49A96, Death Knights 0x3B92C)
    uint8_t overlays = 0;
    // Magic resistance by the caster's level worked out signed (Darkness GAME.OVR 0x31C55, Treasures 0x3B5FF, the
    // Dark Queen DQK.EXE 0x701A: a word compare - under 0 never resists, over 100 always); the others keep a byte
    // (Pool, Curse, Gateway, Secret, Champions, Death Knights - a sum under 0 wraps to always resisted)
    bool    mr_signed = false;
    // Mirror Image takes weapon blows as well as spells - Champions' and Death Knights' handlers (GAME.OVR 0x11634,
    // 0x1C51B: a blow goes on to the images when no spell is being cast); Secret's, Darkness's, Treasures' by
    // `secret`, Gateway's by gw.mirror. PoolRad's and Curse's (ovl12:09C0, Curse 0x10643) only while a spell is
    // cast - the Mirror Image Blows fix (found 2026-12-15: the engine had Champions' and Death Knights' images
    // stop no blow)
    bool    mirror_blows = false;
    // The record's own magic resistance in the damage routine as well as against a spell's effect: the originals
    // call it from their damage event (6) and their effect event (9) - Secret GAME.OVR 0x3638F / 0x364BD, Darkness
    // 0x31ED9 / 0x32045, Treasures 0x3B980 / 0x3BB28, Champions 0x346D4 / 0x347EA, Death Knights 0x303D8 / 0x30512,
    // the Dark Queen DQK.EXE 0x7642 / 0x7896 (found 2026-12-15: the engine had it against effects only). When the
    // damage is tested: 1 a spell's magic damage (Secret 0x35FE0, Champions 0x344B5), 2 a spell's or any magic
    // damage (Darkness 0x31C2F, the Dark Queen 0x6FF5), 3 magic damage (Death Knights 0x301A4), 4 as 2 but never
    // the caster's own (Treasures 0x3B5C8 - its effect event too). The originals' tests hang on an affect byte
    // carried from the last affect added; the engine (Tom, 2026-12-16) tests every spell's damage and any magic
    // damage, each target on its own - only 4's caster rule kept from these values
    uint8_t rec_mr = 0;
    // Mirror Image's count above this many bits of the caster's level (Curse's and the later games' 4); the Dark
    // Queen's in the top three (DQK.EXE 0x4E429: the byte / 0x20; 0x4E4C6 puts the count back there, the level in
    // the low five)
    uint8_t mirror_shift = 4;
};

// ---- Monsters (LOAD MONSTER): a group per load (the record its copies
// start from, its items and icon), and per monster only what is its own
// (v0.137: the copies of a group share its record and each keeps just the
// bytes it changed - a monster's 540 bytes were 14 KB of Darkness's
// 30-monster fight)
struct Group {
    uint8_t id = 0, icon = 0;           // MON block, CPIC block
    uint8_t n_items = 0;
    uint8_t item[kGroupItems][items::kRecordSize] = {};
    uint8_t rec[party::kRecordSize] = {};   // the record as loaded (the copies' base)
};
constexpr int kMonsterChanges = 24;     // a monster's changed bytes kept in its list (past them: a record of its own)
struct Monster {
    const uint8_t* base = nullptr;      // its group's record
    uint8_t* own = nullptr;             // its own whole record (malloc'd) once its changes outgrew the list
    uint8_t (*aff)[party::kAffectSize] = nullptr;   // its effects (malloc'd, grown as needed up to kMonsterAffects)
    // Its own items (malloc'd) once it changed them - a shot, a charge, a
    // weapon readied: until then it uses its group's list (copy on write)
    uint8_t (*items)[items::kRecordSize] = nullptr;
    uint8_t n_items = 0;                // ... how many (with items)
    int     n_aff = 0;
    uint16_t ch_off[kMonsterChanges] = {};
    uint8_t ch_val[kMonsterChanges] = {};
    uint8_t n_ch = 0;
    uint8_t aff_cap = 0;
    uint8_t group = 0;
    uint8_t flags2 = 0, magic_res = 0;  // Secret's record 0x15E, 0x1A5 (no Curse place; Fighter)
    uint8_t get(int off) const;
    void    set(int off, uint8_t v);
    uint8_t* whole();                   // a whole record of its own (made at the first call; nullptr: no memory)
    bool    room_for_aff(int n);        // its effects' block holds n (false: no memory, or over kMonsterAffects)
    void    release();                  // its own blocks let go
};
// (realloc'd in their array: nothing in them may point into themselves)
static_assert(sizeof(Monster) < 128, "a monster keeps only its changes");

// A byte of a fighter's record: a party member's own, or a monster's
// (its changed bytes over its group's record)
class RecByte {
public:
    RecByte(uint8_t* p, Monster* m, int off) : p_(p), m_(m), off_(static_cast<uint16_t>(off)) {}
    operator uint8_t() const { return m_ ? m_->get(off_) : *p_; }
    RecByte& operator=(int v)
    {
        if (m_) m_->set(off_, static_cast<uint8_t>(v));
        else *p_ = static_cast<uint8_t>(v);
        return *this;
    }
    RecByte& operator=(const RecByte& o) { return *this = static_cast<int>(static_cast<uint8_t>(o)); }
    RecByte& operator+=(int v) { return *this = static_cast<uint8_t>(*this) + v; }
    RecByte& operator-=(int v) { return *this = static_cast<uint8_t>(*this) - v; }
    RecByte& operator|=(int v) { return *this = static_cast<uint8_t>(*this) | v; }
    RecByte& operator&=(int v) { return *this = static_cast<uint8_t>(*this) & v; }
    RecByte& operator^=(int v) { return *this = static_cast<uint8_t>(*this) ^ v; }
    RecByte& operator++() { return *this += 1; }
    RecByte& operator--() { return *this -= 1; }
    uint8_t  operator++(int) { const uint8_t v = *this; *this += 1; return v; }
    uint8_t  operator--(int) { const uint8_t v = *this; *this -= 1; return v; }
private:
    uint8_t* p_;
    Monster* m_;
    uint16_t off_;
};

// A fighter's record (Curse's layout, party::kRecordSize bytes): a party
// member's own block, or a monster's (Monster: its group's record and its
// changes). Bytes through [], whole runs through read / write.
class Rec {
public:
    Rec() = default;
    Rec(uint8_t* p) : p_(p) {}          // a whole record
    Rec(std::nullptr_t) {}
    explicit Rec(Monster* m) : m_(m) {}
    RecByte  operator[](int off) const { return RecByte(p_ ? p_ + off : nullptr, m_, off); }
    explicit operator bool() const { return p_ || m_; }
    bool     operator==(const Rec& o) const { return p_ == o.p_ && m_ == o.m_; }
    bool     operator!=(const Rec& o) const { return !(*this == o); }
    Monster* monster() const { return m_; }
    // The whole record as one block: a party member's own; a monster's own
    // made for it (Monster::whole - the tests' and tools' way to a monster's
    // bytes in one piece; nullptr: no memory)
    uint8_t* whole() const { return p_ ? p_ : m_ ? m_->whole() : nullptr; }
    // n bytes from off into out / from in (a monster: only those that differ become its changes)
    void     read(uint8_t* out, int off = 0, int n = static_cast<int>(party::kRecordSize)) const;
    void     write(const uint8_t* in, int off = 0, int n = static_cast<int>(party::kRecordSize)) const;
private:
    uint8_t* p_ = nullptr;
    Monster* m_ = nullptr;
};

// ---- A fighter: a party member or a monster
// (v0.136.1: its numbers are 16 bits - all small: squares, counts, indexes,
// spell numbers - and the pointers first: 112 bytes, was 168 with ints)
struct Fighter {
    Rec     rec;
    uint8_t (*aff)[party::kAffectSize] = nullptr;
    int*    n_aff = nullptr;
    uint8_t (*items)[items::kRecordSize] = nullptr;    // its items (a monster: its group's)
    int16_t max_aff = 0;
    int16_t n_items = 0;
    int16_t member = -1;                // party index, or -1 (a monster)
    int16_t monster = -1;               // index in the monsters, or -1
    int16_t icon = 0;                   // icon slot: party 0-7, monsters 8 + group
    int16_t x = 0, y = 0, size = 0;     // top-left square, footprint (0: not on the field)
    int16_t facing = 0;
    int16_t delay = 0;                  // initiative left (0: done this round)
    int16_t moves = 0;                  // half squares left
    int16_t attacks[2] = {};            // left this round (slot 1, slot 2)
    int16_t bleeding = 0;
    int16_t received = 0, turns = 0;    // attacks received this round, facing changes
    int16_t target = -1;
    int16_t ground = 0;                 // the square's ground before a body was left there
    int16_t down_size = 0;              // its footprint before it fell (a troll gets up again)
    int16_t spell = 0;                  // a spell being cast (it goes off at its delay)
    int16_t spell_n = 0;                // the computer's targets for it
    bool    guarding = false, quick = false, attacked = false, turned_undead = false, can_cast = true;
    bool    can_use = true;             // items this round (coughing: not)
    bool    coughed = false;            // "is coughing" said this round
    bool    swept = false;              // swept this round
    bool    gone = false;               // a monster there was no room for: not in the fight at all
    bool    fleeing = false;            // turned undead, panic: runs for the field's edge
    // Panic (a morale failure) lasts its turn only: the next turn's morale
    // test is taken again (the originals' FleeCheck clears it first - coab's
    // sub_3637F, Darkness ovr 0xACB6, Secret 0xE240, Dark Queen 0x2EF38);
    // turned undead and fear keep `fleeing` without it
    bool    panic = false;
    bool    escaped = false;            // turned gaseous and escaped (Pool's vampire): away, not down
    bool    crystal = false, crystal_said = false;   // (Treasures' villains: smashed a crystal and gone)
    uint8_t rise_how = 0;               // the Dark Queen's Aurak up again: 1 "goes mad!", 2 "rises in a new form" (to be said)
    uint8_t was_control = 0;            // its control byte before Animate Dead (back after the fight)
    uint8_t undead_turns = 0;           // Darkness: its Turn Undeads this fight (R13)
    uint8_t flee_last = 8, flee_back = 0;   // fleeing: this turn's last step (8 none), its steps back the way it came
    // Driven (combat +0x10, Darkness-type +0xF - round 15): turned by Turn
    // Undead or run away in confusion; the computer's step takes any cloud
    bool    driven = false;
    uint8_t blows = 0;                  // Darkness: its blows in the attack made now (Kalistes' weapons by number - R14)
    // The Dark Queen (round 17): what its own blow's hooks put on its stored
    // AC bytes (blind 0x4E502 -4, 0xA2 +2) - taken off when a blow on it
    // recalculates its AC (0x77E:0xBE2)
    int8_t  q_ac_shift = 0;
    // Secret's record bytes with no Curse place (secret_facts_2.md 19): flags
    // 2 (0x15E: 8 = unharmed by Slay Living and the Death Spell) and magic
    // resistance (0x1A5, % - by the caster's level as Curse's effects)
    uint8_t flags2 = 0, magic_res = 0;
    // Champions / Death Knights: a mage's robe (1 White, 2 Red, 3 Black - its
    // moon), 0 none; Champions: a cleric's god (Majere 2 turns undead better)
    uint8_t robe = 0, god = 0;
    // Champions' computer (GAME.OVR 0xC5B0-0xC614): its combat byte 0x15,
    // rolled at each of its turns' start - 1-4 kept unless a d4 gives 1,
    // else a d8 (8: a d2 + 4, otherwise a d4) - and the side count of that
    // last die (4, 2 after a d8 of 8): its Turn Undead's finder limit
    // (0xC772's unset [bp-6] holds it - the undead types up to it)
    uint8_t ai_mood = 0, ai_sides = 4;
    // Quick Actions (Tom, 2026-11-09; features.h CYD_QUICK_ACTIONS): what the
    // computer may do with this fighter (quickacts::kMelee ... bits; set by
    // the caller for the player's own Quick characters - kDefault with the
    // switch off -, kComputer for everyone else: as the games)
    uint8_t qa = quickacts::kComputer;
    // Quick Actions' Missile for one of the player's own Quick characters
    // (Tom, 2026-11-11: "If they have missile enabled, and they have a
    // missile weapon and ammo, and they are not engaged ... they should use
    // their missile attack"): a loaded bow / crossbow / sling whenever no
    // foe is next to it, whatever the games' rating says (choose_weapon)
    bool    qa_shoot = false;
    // One of the player's own Quick characters under Quick Actions (Tom,
    // 2026-11-25): its weapon by the damage it can be expected to do
    // (quick_weapon), not the games' rating
    bool    qa_own = false;
    uint8_t spell_t[24] = {};
    int8_t  spell_ax = -1, spell_ay = -1;   // (the computer's area spell begun: the square its area finder chose)
    int     team() const { return rec[0x197]; }
    bool    up() const { return rec[0x196] != 0; }          // able to fight
    int     hp() const { return rec[0x1A4]; }
    int     hp_max() const { return rec[0x78]; }
    int     status() const { return rec[0x195]; }
    bool    has(uint8_t type) const;
};

enum Result : uint8_t { Won = 0, Lost = 0x80, Fled = 0x81 };

struct Battle {
    uint8_t ground[kH][kW] = {};
    uint8_t who[kH][kW] = {};           // fighter + 1 on that square (0: none)
    // The fighters (the caller's storage, cap entries; v0.86.1: a fixed 71
    // took 11 KB - Tom's 4.0" ran out mid-fight). The fight's own plus
    // kSpareFighters for any that join while it's on (Tom, 2026-10-12: later
    // games summon and bring allies in stages) - add_fighter takes one.
    Fighter* f = nullptr;
    int     cap = 0;
    int     n = 0;
    int     party_size = 0;
    bool    duel = false;                   // an arena fight (Curse / Pool's CALL 0x8000 / 0x8001)
    int     round = 0, no_action = 15;
    int     surprise = 0;               // 1: our side surprised, 2: the enemies (the script's word 0x7ECB)
    // Pool: the way the monsters run when they flee (0-7; the party's the
    // other way), from the party's facing as the fight began (ovr10 +0x8C7:
    // facing - ((facing + 2) % 4) / 2) - -1: away from the nearest enemy
    int     flee_dir = -1;
    // Treasures' weather (game byte 0x52; its ovl 0x105 +0x1528): 0 snow -
    // everyone's moves x 3 / 5, 1 rain - x 2 / 5, others none; a fighter
    // with effect weather_free (0x9E) isn't slowed (0: no weather)
    uint8_t weather = 0xFF, weather_free = 0;
    int     enemy_health = 100;         // %
    int     vx = 0, vy = 0;             // the view's top-left square (7 x 7 shown)
    bool    indoors = true;
    int     to_hit_party = 0, to_hit_monsters = 0;  // the scripts' bonuses
    const Facts* fx = nullptr;
    // The computer's weapon rating (rules round 21, oracles/wrating.py - each
    // GAME.OVR's rating routine): the item type rated 8 against an undead
    // target (holy water: PoolRad / Curse / Gateway 0x55, Champions /
    // Death Knights 0x36; 0 none), a type's hands with those in use over 2
    // (Secret) or over 3 (the rest) rate 0, and Darkness / Treasures look at
    // the target's effects (the plus a weapon needs, halving by its blow)
    // The Dark Queen (DQK.EXE 0x2F081 / 0x2F1A6): Darkness's with no item
    // effect tests, the plus compared unsigned, and a weapon with a range
    // rated 0 while its game byte 0x3C is set
    struct AiRate {
        uint8_t holy = 0;
        bool    hands_ge3 = false, target_fx = false;
        bool    item_fx = true, plus_unsigned = false, no_ranged = false;
    } rate{};
    // The Dark Queen under water (its game byte 0x3C; rules round 22,
    // DQK.EXE's spell handlers): no effect from Burning Hands (9 / 64),
    // Fireball (47), Flame Strike (74), Delayed Blast Fireball (115), Fire
    // Touch (118), Meteor Swarm (124), the Necklace of Missiles (133);
    // Lightning Bolt (51) bursts as a fireball within 2 of the square aimed
    // at, both sides; Ice Storm (87) 1d10 for 3d10, over 3 round the aim;
    // nothing shoots (0x24CA1); moves a third without effect 0x96 (0xA767)
    bool    underwater = false;
    // Gateway under water (script word 0x4CF7 = its game block's +0x3EE,
    // set by ECL2's fights; round 22, GAME.OVR's 8 tests): nothing shoots
    // (0x42318), the computer never readies a missile weapon (0xEB39),
    // Fireball and the item fireball (0x2F / 0x40) "Nothing Happens."
    // (their handler 0x385FB, the spell spent)
    bool    gw_water = false;
    bool    crystal_ok = false;         // (Treasures: the game block's +0x3C set at the fight's start)
    int8_t  crystal_who = -1;           // (... the villain whose crystal was smashed this fight)
    int8_t  ai_cx = -1, ai_cy = -1;     // (the computer's area spell: the centre its area finder chose)
    int8_t  released = -1, released_by = -1;   // (Treasures' yetis: the one let go as its holder fell - "is released")
    bool    fright_ok = false;          // (Treasures: the game block's +0x53 set at the fight's start)
    int     morale_base = 0;            // the script's morale word (0x7EC6)
    // The morale routine's last figure (Curse DS 0x6FBC, Darkness 0xA7E1,
    // the Dark Queen 0xC2DE - round 19): 100 as a fighter is set up (Curse
    // GAME.OVR 0x10245), then each morale test's; read by Tables::step_npc
    int     morale_fig = 100;
    int     taunter = -1;               // Champions: the kender who yelled (-1: none - Yell offered)
    // Darkness's Turn Undead (R13): the undead loaded for the fight (each
    // cleric may turn that many times), the script's penalty (block +0x0E)
    int     undead_loaded = 0, turn_minus = 0;
    // Missiles: the item types (ITEMS) and the ammunition's types
    const items::Names* names = nullptr;
    uint8_t arrow = 0, quarrel = 0;
    // Clouds on the field (Stinking Cloud, Cloudkill)
    struct Cloud {
        uint8_t  x = 0, y = 0, rounds = 0;
        bool     poison = false;        // Cloudkill (3 x 3, ground 0x1C), else Stinking Cloud (2 x 2, 0x1E)
        bool     knives = false;        // Darkness's Blade Barrier (2 x 2, its ground: fx->dk.knives)
        bool     acid = false;          // Champions' kapak's acid pool (its one square, fx->acid_ground)
        uint8_t  level = 0;             // its caster's (Dispel Magic)
        bool     resisted = false;      // a Dispel Magic failed on it
        uint16_t present = 0;           // bit k = square k is cloud
        uint8_t  ground[9] = {};        // what was there
    };
    static constexpr int kMaxClouds = 8;
    // Set by the caller before a cast: the square aimed at (Dispel Magic's
    // clouds), the fire shield's flame (1 hot, 2 cold, 0 the computer's pick)
    int     aim_x = -1, aim_y = -1, flame = 0;
    int     lost_image = -1;            // harm(): the one whose mirror image took it ("lost an image")
    int     images_gone = -1;           // an area spell took all its images (the Area Spells Hit Images fix)
    // Gateway: the one that just got up again as it fell (its 0x63 - "stands
    // up and grins"; -1 none), a surrender that adds to the area word
    int     risen = -1;
    bool    yielded = false;
    // The fight's tables (set by the caller: a bolt's path), the last bolt's segments (its picture)
    const Tables* tables = nullptr;
    // The figures a party member would fight with with its item k readied (-1:
    // no weapon) - the caller's recalculation on a copy (Quick Actions'
    // weapon choice, quick_weapon); null: none given
    struct QuickFig { int hit = 0, dice = 0, sides = 0, bonus = 0, half = 2; };
    bool (*quick_fig)(void* ctx, int i, int k, QuickFig& out) = nullptr;
    void* quick_ctx = nullptr;
    // The experience each class's level needs ([class][level], from the
    // rule tables; set by the caller when a level can be drained - Pool)
    int32_t level_exp[8][13] = {};
    BoltSeg bolt[16];
    int     n_bolt = 0;
    Cloud   clouds[kMaxClouds];
    int     n_clouds = 0;
    int     acid_gone = 0;              // clouds_round(): acid pools that went (not counted as clouds)
    // Darkness's Meteor Swarm: where its meteors landed (the pictures)
    uint8_t meteor_x[4] = {}, meteor_y[4] = {};
    int     n_meteors = 0;
};

// Effects on a fighter
bool helpless(const Battle& b, const Fighter& f);
// Secret's Power Word Stun: its turns lost (SpellFx stun)
bool stunned(const Battle& b, const Fighter& f);
// A fighter joining the fight: the next free slot, cleared, n counted
// (nullptr: no room left - kSpareFighters used up; the caller says so)
Fighter* add_fighter(Battle& b);
// Whether `viewer` can't see `target`: invisible (unless it sees the
// invisible), or blinking once it has acted this round
bool hidden(const Battle& b, int viewer, int target);
// The start of a fighter's turn (spell_facts.md 1.8): what an effect does
// to it. Silenced: no spells or items this turn (it may still fight);
// Snakes / Fumbling: its turn is lost
// Suffocates: engulfed too long - killed
// Confusion: Confused (the turn lost), RunsAway (it flees), Berserk (it
// attacks the nearest, friend or foe), Enraged (it acts as ever)
// Berzerk: the Berserker's effect - on the side against the nearest other creature (its target)
enum class TurnFx : uint8_t { None, Silenced, Snakes, Fumbling, Suffocates, Confused, RunsAway, Berserk, Enraged, Berzerk };
TurnFx turn_effects(Battle& b, int i);
// A charm's end: back to their own side (the effect's data, bit 6)
void uncharm(const Rec& rec, const uint8_t* affect);
// What happened besides the plain blows: an attack's extras, the
// computer's special actions, the round's end. `who` says it (its name
// first), `to` the second name (or -1); `hit`: the attack's hit it follows.
enum class Ev : uint8_t {
    // said by `who` (of `to` when set)
    Engulfs, Hugs, BreathesAcid, BreathesFire, HoundFire, ThrowsLightning, SpitsAcid, SpitsMisses, Gazes,
    RayDisintegrate, RayStone, RayDeath, RayWounds,
    // a picture flying from `who` to (x, y): COMSPR `pic`, `frames` of it, `delay` ms a step
    Fly,
    // said of `who`
    Avoids, Poisoned, Paralyzed, ParalyzedLow, Reflects, Stoned, GazeStoned, Disintegrated, Killed, Damage,
    Unaffected, Down, Suffocates, StandsUp, GetsUp,
    // A bolt's picture along the Battle's bolt segments (from `who` to (x, y) first: COMSPR `pic`)
    BoltFly,
    // Dispel Evil's hit: "is dispelled" / "resists dispel evil"; a fire shield: "gets zapped"
    Dispelled, ResistsDispel, Zapped,
    // Slow Poison run out, still poisoned: "dies from poison"
    DiesPoison,
    // Constitution 20+: a hit point back - "is fully healed" / "is partially healed"
    Regen,
    // the beholder casts spell `amount` (the caller casts it, as the computer does)
    Cast,
    // Cause Disease's course: "is weakened"; Haste: "ages"
    Weakened, Ages,
    // Pool's: "is drained a level" / "N levels" (amount), "is dead forever",
    // "is Diseased", "Sucks some Blood" (to: the victim), "is held fast",
    // "Rakes...", the charming "Gazes..." and "is charmed", "Breathes!",
    // "is paralyzed with fear", "is weakened by fear"
    Drained, DeadForever, Diseased, SucksBlood, HeldFast, Rakes, CharmGaze, Charmed, Breathes, FearParalyzed,
    FearWeakened,
    // Secret's: "breathes cold", "is swallowed whole", "stares blankly"
    BreathesCold, Swallowed, StaresBlankly,
    // Darkness's: "breathes poison", "breathes lightning"
    BreathesPoison, BreathesLightning,
    // Darkness's (R14): "is terrified", "is beheaded", "is slain" (a blessed
    // bolt), the paralysing gaze's "gazes...", the beholder's "is Stoned",
    // the vampire's "gazes" (then Cast at `to`)
    Terrified, Beheaded, SlainBolt, ParaGazes, RayStoned, VampGazes,
    // Darkness's level drain (combat::g_dk_drain): "gets drained" (amount: the
    // levels), "dies from drainning", "collapses from drainning"
    DkDrained, DkDrainDies, DkDrainCollapses,
    // Gateway's: "drains blood from" / "constricts" (to: the victim),
    // "regenerates", "Falls dead"
    DrainsBlood, Constricts, Regenerates, FallsDead,
    // The Dark Queen's Aurak: its last form's time over - "explodes!" (the
    // blast is paged after: combat::aurak_blast)
    AurakExplodes,
    // The Dark Queen's Black Pudding (`to`: the one hit; amount: its item):
    // "is Disolving %s's armor!" (a plus less), "Dissolves %s's armor!" (gone)
    Dissolving, Dissolves,
    // The Dark Queen's "breathes death" / "breathes paralysis"
    BreathesDeath, BreathesPara, BreathesSteam,
    // the stench (Champions' ghast 0x4F, the Dark Queen's 0x89): "emits an
    // evil stench"; `to` failed its save: "is affected" / "Affected"
    EmitsStench, StenchAffected,
    // Treasures' yetis: "has been grabbed" (`who` the one held), "is
    // squeezing NAME" (`to` the one held), "is released"
    Grabbed, Squeezes, Released,
    BreathesIce,                        // Treasures' ice hound
    Spine, SpineMisses,                 // Treasures' manticore
    // the Dark Queen's: "paralyzed by poison", "is crippled by venom.",
    // "is turning to green fire!", "is engulfed by green fire!", "is
    // squirted by anemone's acid!"
    ParaPoisonQ, CrippledQ, GreenFire, GreenFireDies, SquirtedQ,
    GorgonBreathes, GorgonStoned,
    FlashesRay, RayGone, EyeGazes, EyeStunned,
    SmashesCrystal,                     // Treasures' villains: "smashes a crystal"
    Frightened,                         // Treasures' yetis' fear: "is frightened."
    Crushed, Crushing,                  // its kampfult: "is being crushed", "is crushing NAME"
    Slows, ToStone,                     // its stone golem: "slows NAME", "returns to stone"
    GorgBreathes, TurnedStone, ChangesForm, ChangesBack,          // its gorgimera: "Breathes", "is turned to stone"
};
struct Event {
    uint8_t who = 0;
    Ev      ev = Ev::Down;
    int8_t  to = -1;
    int8_t  hit = -1;
    int16_t amount = 0;                 // Damage: the points; Cast: the spell
    uint8_t kind = 0;                   // Damage: its kind (1 fire, 2 cold, 4 electricity, 8 magic, 0x10 acid)
    uint8_t x = 0, y = 0, pic = 0, frames = 0, delay = 0;
};
// Timed effects a round on (a minute); those run out go. Then the round's
// end: regeneration (3 hit points), a troll's getting up (events); the
// Ring of Invisibility and the elves' stealth (invisible for the next round)
int tick(Battle& b, Event* out = nullptr, int cap = 0);
// The fight's start: those invisible from the start become so (the dice:
// the elves' stealth, 95 in 100; none - the fight's last dice)
void battle_start(Battle& b, create::Dice* d = nullptr);
// The Dark Queen's troll / anemone (QueenFx regen1): fighter i a hit point
// back - true when it was
bool queen_regen(Battle& b, int i);
// The Dark Queen's mummy at the fight's set-up (QueenFx fear_aura): each
// one feared - Ev::FearParalyzed, or Ev::Unaffected for a save made
int queen_fear(Battle& b, create::Dice& d, Event* out, int cap);

// The footprint's squares: size 1 one, 2 one wide two tall, 3 two wide
// one tall, 4 two by two
int squares(int size, int* sx, int* sy);

// Builds the field
// rooms: tables and chairs in rooms (Curse, Secret, Gateway, Krynn; Pool's ovr11 and
// Darkness's / Treasures' indoor builders have none - no d10s)
void build_indoors(Battle& b, const Tables& t, const geo::Map& m, int px, int py, create::Dice& d, bool rooms = true);
void build_outdoors(Battle& b, const Tables& t, int city, create::Dice& d);
// Pools of Darkness's own (GAME.OVR 0xC51A; facts L9): the field plain
// (0x45), a river (when the area's script place 0x33 says so) with its
// fords, trees and logs, then scattered ground - by the terrain flags its
// program always takes (the table's entry 15)
void build_outdoors_dk(Battle& b, const Tables& t, bool river, create::Dice& d);
// Pool of Radiance (poolrad_combat_facts.md 1.2): no terrain table - the
// field's flags come from the place on its overland map (a byte of the
// program's map; `special`: the area's word says so) and its own
// generator lays out the stream (and a crossing, always), trees and the
// rest
int pool_terrain(int place, bool special);
// Pool, after either field is built (GAME.OVR ovr11 +0x0): every square
// whose ground shows picture 0x16 rolls d100 - 98 ground 0x1A, 99 0x1B,
// 100 (not in block 10, the graveyard) another d100 of 1 then d10: 1-6
// 0x1C, else 0x1D; x outer, y inner
void pool_debris(Battle& b, const Tables& t, int block, create::Dice& d);
void build_outdoors_pool(Battle& b, int flags, create::Dice& d);
// The square's ground entry (0 when off the field)
const uint8_t* tile(const Battle& b, const Tables& t, int x, int y);

// Adds the fighters (party first, then the monsters) and places them:
// the party facing `facing` (dungeon 0, 2, 4, 6) at its square, the
// enemies `distance` map squares ahead facing back. side(dir) = whether
// the start square's side that way is a solid wall (fallbacks), or null
// outdoors. Monsters that can't be placed are left off the field (their
// size 0) and out of the fight; downed party members leave a body.
using SolidSide = bool (*)(void* ctx, int dir);
// sides: Darkness's SETUP MONSTER sides (bits 0-3 N E S W; 0: ahead)
void place(Battle& b, const Tables& t, int facing, int distance, SolidSide solid, void* ctx, int sides = 0,
           int ox = 0, int oy = 0);
// Pool of Radiance's own (START.EXE ovr11 +0x1577, +0x19F5; checked side by
// side): the same tables, but a square off the grid in one direction ends
// the rank and the next one goes on (off in both: the next attempt), the
// square that passes the rank's count is still tried, an attempt's side
// is looked at from the team's own map square (m: the 3D map, null
// outdoors; px, py the party's square)
void place_pool(Battle& b, const Tables& t, int facing, int distance, const geo::Map* m, int px, int py);
#ifdef CYD_TEST_HOOKS
extern void (*g_place_hook)(const Battle& b);   // (tests: told the squares when place() is done)
// (tests: every fighter action told to the fight checker - the sweep's
// invariants, tools/playsim/fight_check.inc; `extra`: the attacks left, a
// spell, the hit points before ...). Board builds have none of it.
enum class TestAct : uint8_t { Attack, FreeAttack, AttackEnd, Bite, Cast, Step, Bandage, TurnUndead, Special, Taunt,
                               Flee, TurnStart, Harm, HarmEnd, Guard, UseItem };
extern void (*g_act_hook)(const Battle& b, int who, TestAct act, int target, int extra);
#define CYD_TEST_ACT(b, who, act, target, extra)                                                                     \
    do {                                                                                                         \
        if (::combat::g_act_hook) ::combat::g_act_hook(b, who, ::combat::TestAct::act, target, extra);           \
    } while (0)
#else
#define CYD_TEST_ACT(b, who, act, target, extra) \
    do {                                         \
    } while (0)
#endif
void occupancy(Battle& b);

// Distance and sight: the path from fighter a to square (x, y) (2 a
// straight step, 3 a diagonal one); false when something on the way is
// higher than the line of sight (unless ignore_walls). Range in squares =
// path / 2.
bool path(const Battle& b, const Tables& t, int a, int x, int y, bool ignore_walls, int* length);
// Between two fighters: the nearest pair of their squares
bool range(const Battle& b, const Tables& t, int a, int c, bool ignore_walls, int* squares);
int  direction(int fx, int fy, int tx, int ty);     // 0-7 toward, 8 here
bool adjacent(const Battle& b, int a, int c);

// What a step costs (half squares; diagonal 1.5): the highest move cost of
// the squares the footprint would cover; 0xFF when it can't go there (a
// wall, the field's edge: *edge set, someone else there: *blocker set)
int step_cost(const Battle& b, const Tables& t, int i, int dir, bool* edge, int* blocker);
void step(Battle& b, int i, int dir);

// ---- A round
// Dex reaction adjustment (initiative, missiles)
int dex_reaction(int dex);
// Initiative for everyone (d6 + Dex reaction, the surprised side -6),
// moves (movement x 2) and attacks for the round. The hasted age a year
// the first time (the effect's data + 0x10; "ages": Ev::Ages events, how many)
int start_round(Battle& b, create::Dice& d, Event* out = nullptr, int cap = 0);
// The next to act (highest delay; ties by d100), -1 when the round is over
int next(Battle& b, create::Dice& d);
// Attacks this round: half attacks (record 0x11C slot 1, 0x11D slot 2) by
// round (3 half attacks = 1, 2, 1, 2 ...)
int attacks_this_round(int half, int round);
// What fighter f's readied missile weapon shoots (its range over 1): the
// item that flies (the thrown weapon itself, the readied arrows / quarrels;
// -1 none); *can: it can shoot (a sling needs nothing)
int shot_item(const Battle& b, const Fighter& f, bool* can);
// Slot 1's attacks this round by the readied weapon (a missile weapon: the
// ITEMS file's number, at least 2, no more than the missiles); *ranged: so
int slot1_attacks(const Battle& b, const Fighter& f, bool* ranged);
// Slot 1's attacks worked out again when the weapon may have changed in
// the round (the computer's choice, View, Use): never giving back those
// used - once it has attacked only fewer count (a blow up to twice as
// many) - coab's facts (reclac_attacks), combat_rules_facts 3.1
void recount_attacks(Battle& b, int i);

// ---- Attacking
struct Hit {
    int  damage = 0;
    bool hit = false;
    uint8_t weapon = 0;                 // Darkness's Kalistes: the blow's weapon (1-6, R14), shown with "+4"
};
struct Attack {
    Hit  hits[8];
    int  n = 0;
    bool any = false;
    bool behind = false;
    bool down = false;                  // the target went down
    bool slain = false;                 // a helpless target: "slays helpless ... with one cruel blow"
    bool backstab = false;              // "-Backstabs-"
    bool avoided[8] = {};               // a hit dodged ("Avoids it"; counted a miss)
    bool image[8] = {};                 // a hit taken by a mirror image ("lost an image"; Secret)
    Event ev[8];                        // the extras after hits (poison, paralysis, a touch's damage, engulfing ...)
    int  n_ev = 0;
    int  shots = 0;                     // the weapon's (slot 1) attacks made: a shot uses one missile each
    bool rake = false;                  // (Pool's tiger: its rakes follow)
    int  roll_mods = 0;                 // the effects' change to the d20 (the originals' roll hooks)
};
// A backstab: a thief (backstabbing weapon or none) straight behind a man-
// sized target that has had an attack this round already: the rear AC 4
// worse, damage x ((thief level - 1) / 4 + 2); Pool: thief level / 4 + 2,
// and no body armour but leather (Facts backstab_*)
bool can_backstab(const Battle& b, int a, int c, const items::Names* names);
// A free attack on one stepping away (leaving enemy e's side): e isn't held,
// sees them, and either hasn't acted this round, hasn't been attacked this
// round, or has them in its front (its facing +- 2)
bool free_attack_ok(const Battle& b, const Tables& t, int e, int mover);
// A fighter's sweep (fighters: their level, once a round): fewer attacks
// left than the level, the target under 1 Hit Die and next to them, more
// such enemies next to them than attacks left. The ones swept (the target
// first, up to the level); 0: no sweep.
int sweep(const Battle& b, int a, int target, int* out, int cap);
// Attacks fighter c with fighter a's attacks left (slot 2 then slot 1), as
// the games do: to-hit d20 (1 misses, 20 hits) + to-hit value + the side's
// bonus >= the target's AC (the rear AC from behind); damage dice + bonus
// (the large dice against large targets), applied at once. The target turns
// to face the attacker (fewer than 2 attacks received).
Attack attack(Battle& b, int a, int c, const items::Names* names, create::Dice& d, bool from_behind = false);

// ---- The rolls just made, for the screen (the engine comfort
// CYD_COMBAT_ROLLS, Tom 2026-10-31): each d20 to hit, saving throw and
// damage roll as the dice came up and its modifiers' total, written down
// only while g_rolls is set (the fight's front end, the switch on). Nothing
// in the engine reads them back: play is the same either way.
enum class RollKind : uint8_t { None, Hit, Save, Damage };
struct Roll {
    uint8_t  who = 0;                   // the fighter rolled against (a blow's / a spell's target) or saving
    RollKind kind = RollKind::None;
    uint8_t  blow = 0xFF;               // a weapon attack's Hit / Damage: its number in Attack::hits (0xFF: other)
    int8_t   need = 0;                  // Hit / Save: the result needed. Hit: 20 - the target's AC as it
                                        // stood against the blow, the modifiers counted from THAC0 20
                                        // (20 - THAC0 + the fight's); Save: -1 made whatever (immune)
    int16_t  nat = 0;                   // the d20 / the damage dice as they came up
    int16_t  mod = 0;                   // the modifiers' total (the result is nat + mod)
};
static_assert(sizeof(Roll) == 8, "a roll kept small: a page holds two");
constexpr int kRollLog = 32;           // (at most 32: RollLog::taken's bits)
struct RollLog {
    Roll     r[kRollLog];
    int      n = 0;                     // (full: later rolls aren't written down)
    uint32_t taken = 0;                 // (the front end's: bit i - roll i is on a page already)
};
// A monster's change that needed a record of its own when memory was short (the code review, 2026-12-01): the
// front end's g_need_room is asked to make room first (nullptr: not asked); a change still lost is counted in
// g_lost_writes for the front end to report
extern bool (*g_need_room)(unsigned kb);
extern uint32_t g_lost_writes;
#ifdef CYD_TEST_HOOKS
extern int g_fail_whole;
#endif
extern RollLog* g_rolls;                // nullptr: nothing written down
// Pool's holds at a fighter's turn start (its effect group 15): a stirge
// sucks 1d4 blood from its victim ("Sucks some Blood"; full - its effect's
// time / 16 not over the blood - or either out of the fight: it lets go);
// a mantis holding its victim: *bite = the victim (bite_attack makes its
// one 3d4 attack), -1 none. The events said. Gateway's with rules::fixes()
// (GateFx): its stirge drinks so, its squid squeezes 2d2 and *go_on - the
// turn goes on.
int turn_holds(Battle& b, int i, create::Dice& d, Event* out, int cap, int* bite, bool* go_on = nullptr);
// The mantis's bite while it holds its victim: one attack of 3d4 (its
// attacks this round as they were); the victim out of the fight: it lets go
Attack bite_attack(Battle& b, int a, int c, const items::Names* names, create::Dice& d);
// Pool's level drain (its ovr13 routine): n levels off fighter c, as the
// original - its hit points by the share of a level, the class with the
// highest level (by its experience) a level less, the experience the new
// level needs; at level 1: dead forever. The class values (THAC0, saves,
// slots) are the caller's to work out again (a party member). Darkness
// (g_dk_drain set): its own routine through the caller, its words.
void drain(Battle& b, int c, int n, Event* out, int cap, int* n_out, int hit = -1);
// Darkness's own level drain (its ovr 0x1CF3B; set by the caller for its
// fights, nullptr otherwise - not in the Battle: its memory): the work on
// fighter c's record (create::dk_drain) - 0 lives, 1 collapses, 2 dies
extern int (*g_dk_drain)(Battle& b, int c, int n);
// PoolRad's drain of a party member under the AD&D 1E rule (rules::kAdndDrain;
// the caller's create::adnd_drain): 0 lives, 1 no hit points, 2 no level left
extern int (*g_adnd_drain)(Battle& b, int c, int n);
// Damage: HP 0 unconscious, -1..-9 dying (bleeding), -10 dead (HP kept 0
// when down); true when they went down
bool damage(Battle& b, int c, int amount);
// The general damage routine (spells, breath, specials, a monster's touch):
// the target's resistances, then its save if `save` >= 0 (`on_save` 1:
// none, 2: half). The damage done (0: none; *resisted when its defences
// took it all); *down when it went down.
struct Harm {
    int kind = 0;                       // 1 fire, 2 cold, 4 electricity, 8 magic, 0x10 acid, 0x20 breath, 0x40 death
    int level = 0;                      // the caster's level (magic resistance; 0: no spell)
    int dice = 0;                       // dice rolled (the efreet's -1 a die)
    int spell = 0, spell_level = 0;     // the spell (the minor globe)
    int save = -1, on_save = 0, bonus = 0;
    bool single = false;                // a spell at picked creatures (not an area): Mirror Image can take it
    bool hostile = false;               // its row's byte 14 (the computer casts it at foes): Gateway's images take it
    int caster = -1;                    // the spell's caster (Treasures: its own magic resistance never stops it)
};
int harm(Battle& b, int c, int amount, const Harm& h, create::Dice& d, bool* down, bool* resisted = nullptr);
// Magic resistance against a spell's effect on fighter c (`effect`: the
// effect type it gives, 0 none); true: it's unaffected
bool resists(Battle& b, int c, int effect, const Harm& h, create::Dice& d);
enum class Down : uint8_t { No, Unconscious, Dying, Dead };
Down down_state(const Fighter& f);

// End of a round: the clock (a minute, as the caller does), bleeding
// (dying +1 a round, dead past 9); the enemy side's health; whether the
// fight is over (a side gone, or 15 rounds without an attack)
bool end_round(Battle& b);
int  standing(const Battle& b, int team);
bool anyone_dying(const Battle& b);
// Bandage: the first dying party member becomes unconscious (bleeding
// stops); their index or -1
int bandage(Battle& b);

// ---- The computer's turn (monsters, Quick): one decision at a time
enum class Act : uint8_t { Done, Attack, Step, Guard, Flee };
struct Plan {
    Act act = Act::Done;
    int target = -1;
    int dir = 8;
    bool missile = false;               // Attack: a shot / a throw (`ammo` goes)
    int ammo = -1;
};
// The start of the computer's action step: holds it had (engulfing,
// hugging, held fast, suffocating) let go
void release_holds(Battle& b, int i);
// The computer's special actions (breath, spit, gazes, rays, thrown
// lightning) at the start of its step: the events (none: nothing done);
// *ends_turn when it may do nothing more this turn
int special(Battle& b, const Tables& t, int i, create::Dice& d, Event* out, int cap, bool* ends_turn);

// The readied missile weapon's reach (its range - 1, at least 1) when it can
// be used now: a bow / crossbow (type flags 1 / 0x80) with its arrows /
// quarrels readied, a thrown weapon (flag 0x10), another with a range (a
// sling); 0: none. `ammo`: the item a shot uses up (one of the pile; -1 none).
int missile(const Battle& b, const Fighter& f, int* ammo);

// ---- Pictures in flight (the combat sprites, COMSPR: 0-2 an arrow up /
// slanted / across, 3 an axe, 4 a flask, 5 a spell, 6 lightning, 7 a rock,
// 8 a sling stone, 9 sparkles, 10 a burst). A flight steps 8 pixels at a
// time (a third of a square), `delay` ms a step, cycling `frames` pictures.
struct Flight {
    uint8_t pic = 0, frames = 0, delay = 0, sound = 0;
    uint8_t slot[4] = {};               // the cycle: bit 0 the attack picture, bit 1 mirrored
};
enum class Shot : uint8_t { Pointed, Spinning, Flask, Sling, Rock };
Shot shot_kind(const Facts& fx, int item_type);
// What a shot by fighter f looks like (the readied sling's stone, else the
// item that flies - `ammo`, or the weapon) flying in direction `dir`, and
// its sound (the games' numbers: 0x0C a whistle, 6 a sling / flask, 9 a whoosh)
Flight shot_flight(const Battle& b, const Fighter& f, int ammo, int dir);
// A spell's flight (picture 5; lightning 6): the 4-picture cycle
Flight spell_flight(int pic, int delay);
// A flight's positions: from square (x0, y0) toward (x1, y1) in 8-pixel
// steps; the n-th position (1 = the first step) in 8-pixel cells, false past
// the last one drawn (a step short of the target; none when they're next to
// each other at most 2 cells apart)
struct FlightPath {
    int x = 0, y = 0;                   // the current cell
    int tx = 0, ty = 0, sx = 0, sy = 0, ax = 0, ay = 0, err = 0;
    int left = 0;                       // positions still to draw
};
void flight_begin(FlightPath& p, int x0, int y0, int x1, int y1);
bool flight_step(FlightPath& p);
// The computer's move: next to an enemy it attacks (its target first); else
// with a missile weapon it shoots at its target in reach and sight (or a
// random one there); else it steps toward its target; else it guards.
Plan think(Battle& b, const Tables& t, int i, create::Dice& d);
// The DAX games' target finder (range 0xFF, second argument 1 - Curse
// GAME.OVR 0x171AC; rounds 16 / 17): the target kept while seen, else one
// in a sight line and seen, else any - the AI loop's, the turn's first and
// the second step back's: the target set, or -1
int finder_any(Battle& b, const Tables& t, int i, create::Dice& d);
// The computer's guard (think's Act::Guard) as each DAX original's guard
// routine (round 18 - Curse GAME.OVR 0xCC32; tools/devkit/oracles/guard.py):
// held (Facts::held), a readied weapon whose type's range is over 1, or no
// moves left - the turn just ends, no guard; false then
bool guard_takes(const Battle& b, const Tables& t, int i);
// Leaving the fight: gets away (faster than every enemy able to reach, or
// even and d2) - status Running, off the field
bool flee(Battle& b, const Tables& t, int i, create::Dice& d);

// ---- Spells in fights: what each does (the profile's table, per game)
enum class SpellDoes : uint8_t {
    NotYet,                             // its workings aren't in the engine yet (not cast)
    Affect,                             // the effect on its targets ("is protected")
    Ours, Theirs,                       // ... only on the caster's side / the other side (Bless, Curse)
    Heal,                               // dice of hit points
    Damage,                             // dice of damage (touch spells roll to hit; a save as the table says)
    Sleep,                              // 4d4 by Hit Dice: 1 a die to 1, 2, 4, 6, then 10 / 20
    Hold,                               // a save (-2 / -3 one target, -1 two, 0 more) or held
    Mirror, Haste, Prayer,              // effects with their own data
    Bolt,                               // damage along a line from the target away from the caster
    Cloud,                              // a save against poison or helpless 1d4 + 1 rounds (word / word2 saved)
    Poison,                             // Cloudkill: those in it die by their Hit Dice (word: "is Poisoned")
    Charm,                              // a person (humanoid, man-sized; kind 1: any creature) joins the caster's side
                                        // (word; word2 not a person)
    Cone,                               // damage to those in a cone (cone(): 2 rays, the caster's (level + 1) / 2 squares)
    Fear,                               // those in a cone (3 rays, 6 squares) that fail a save flee (word)
    Slay,                               // a save or slain (word); saved: the dice of magic damage (Slay Living)
    Kill,                               // a save against poison or poisoned and killed (word, then "is killed")
    Fumble,                             // a save or clumsy (word, fumbling), saved slowed (word2); then a second
                                        // save: clumsy again, or unaffected
    Feeble,                             // a save (class-adjusted) or Int and Wis 7 for good (word)
    Entangle,                           // outdoors only: a save or no moving (word), 24 rounds
    Faerie,                             // the picked by size: the last one, non-persons and large ones unaffected,
                                        // else a save or highlighted (word)
    Snakes,                             // Sticks to Snakes: 6+ Hit Dice smash them (word2), else snakes (word)
    SnakeCharm,                         // snakes whose hit points the caster's cover, charmed for the fight (word)
    CureBlind,                          // blinded: "is Cured" (word2), "can see" (word)
    Enlarge,                            // Strength by the caster's level when more than theirs (word; else unaffected)
    Reduce,                             // a failed save takes Enlarge away (word); else nothing
    RemoveCurse,                        // Bestow Curse cured ("is Cured" word2, word), else the first cursed item comes
                                        // off (word3)
    Confuse,                            // the first 2d8 in the area: a save or confused (word)
    DispelEvil,                         // the caster: attacks by the evil -7, its hits dispel them (word)
    FireShield,                         // the caster: hot ("is protected", word) or cold (nothing said)
    Teleport,                           // Dimension Door: the caller moves the caster (teleport(); word)
    Dispel,                             // Dispel Magic: effects and clouds by level against level (word)
    SlowPoison,                         // the poisoned get back up (word), poisoned again when it runs out
    Hammer,                             // Spiritual Hammer: its effect on the caster (the caller hands over the hammer)
    Animate,                            // Animate Dead: the dead (not monsters) up on the caster's side (word)
    Restore,                            // Restoration: those with lost levels (word; the caller restores them)
    GiantStrength,                      // the potion: Strength 21 when more than their own (word); the effect
                                        // either way
    Defoliate,                          // the wand: a cone of 3 squares (1 ray), dice of damage - plants all of it,
                                        // the rest as when saved (the spell table's)
    Slow,                               // as Haste for the other side: at most the caster's level of them, a hasted
                                        // one cured of it instead (word2 "is Cured")
    // Secret of the Silver Blades (secret_facts_2.md 14)
    FullHeal,                           // Secret's Heal: disease cured (word3), blindness (word2), feeblemind (word4),
                                        // then to the most hit points less the dice (word); the table's effect too
    HarmTouch,                          // Harm: diseased (word), the hit points down to the dice
    Youth,                              // the Elixir of Youth: the age down by the dice + plus, at least 18 (word;
                                        // word2 when it stops at 18)
    DeathSpell,                         // 2 x 4d20 points spent on those in the area by Hit Dice (no save; flags 2's 8
                                        // unharmed): dead (word)
    Disintegrate,                       // a save or dead (word); saved: nothing
    Petrify,                            // Flesh to Stone: a save or stoned (word)
    Unstone,                            // Stone to Flesh: the stoned back up with 1 HP (word); else unaffected
    Stun,                               // Power Word Stun: by the hit points left (1-30 4d4, 31-60 2d4, 61-90 1d4
                                        // rounds) the table's effect - turns lost (word)
    // Pools of Darkness (the fights' rules facts R2-R10)
    Blade,                              // Blade Barrier: the caller lays the knives (cloud); those in it at the cast:
                                        // magic resistance, a save, else the word and the dice (no save for half)
    EnergyDrain,                        // a level drained from the one touched (the caller: drain(), its words)
    Destroy,                            // Destruction: magic resistance or unliving: unaffected; else gone (word)
    MassCharm,                          // Hit Dice up to 2 x level: persons, not large, of the other side; a save at -2
                                        // or charmed (word; word2 "is unaffected" for the rest)
    Dance,                              // Otto's: a touch's blow, then the lost turns (fumbling) and dancing, each
                                        // 1d4 + 1 rounds (word)
    WordBlind,                          // Power Word Blind: HP max up to 100 in total, blinded (word)
    Meteors,                            // Meteor Swarm: four meteors round the square aimed at (meteors())
    WordKill,                           // Power Word Kill: one of 11-60 HP max, else all of 10 or less (word)
    Summon,                             // Monster Summoning: the caller brings in the fight's reserve (word / word2)
    ProtFire,                           // Protection from Fire (GAME.OVR 0x2EFEC): one with a ranger level (or a former
                                        // one) the table's effect for the caster's level, the others Resist Fire's
                                        // for the spell's time (word)
    // Gateway to the Savage Frontier (its spell table lets Strength be cast
    // in fights: the camp's routine, coab's SpellStrength)
    Strength,                           // + d4 / d6 / d8 by class (magic-user, cleric or thief, fighter - the last
                                        // that fits), over 18 a fighter's / paladin's / ranger's 18/xx; the
                                        // spell's effect only when more than theirs (nothing said)
};
struct FightSpell {
    uint8_t   spell;
    SpellDoes does;
    uint8_t   n, sides, plus;           // dice
    uint8_t   per;                      // 1: + the caster's level, 2: (level + 1) / 2 missiles of 1d4 + 1 (7: PoolRad's level / 2 - AD&D's with rules::kAdndMissile), 3: level dice,
                                        // 5: 3, 5 or 7 dice, 6: level dice + the level; effects: the dice are rounds (4: x 10)
    uint8_t   kind;                     // damage: 1 fire, 2 cold, 4 electricity, 8 magic, 0x10 acid
    uint32_t  word;                     // what's said ("is Blessed", "falls asleep"; GAME.OVR, 0: nothing;
                                        // Heal: "is Healed" instead of fully / partly healed)
    uint32_t  word2 = 0;                // ... when they saved (clouds: "starts to cough")
    uint32_t  word3 = 0;                // a third ("has an item un-cursed")
    uint8_t   reach = 0;                // Bolt: its length (squares; the original's bolt with the square aimed at)
    uint32_t  word4 = 0;                // a fourth (Secret's Heal: "regains intellect")
};
// What happened to each target, in order
// Fallen: the skull, no words; Risen: "gets back up" / "stands up and grins"
// (Water: the Dark Queen's "That has no effect underwater!" - the spell spent)
enum class Did : uint8_t { Word, Damage, Unaffected, Misses, Healed, Down, Word2, Fallen, Word3, Risen, LostImage, Word4, Water,
                           Reflected };
struct SpellLine {
    uint8_t who;
    Did     did;
    int     amount;
};
// ---- Clouds that stay on the field (Stinking Cloud; facts: the Project's
// combat_fx_facts.md / combat_rules_facts.md 4.4): the square aimed at and
// those east, south-east and south of it - each that can be entered -
// become cloud (ground 0x1E, its picture) for `rounds` rounds (the
// caster's level); "The air clears a little..." when it goes.
// Cloudkill's poisonous cloud: the square aimed at and the 8 round it
// (ground 0x1C); those in it when it's laid, stepping in, and at each
// round's end: Hit Dice 0-4 die, 5 unless they save at -4, 6 unless they
// save, 7 and up are unaffected ("is Poisoned", "is killed").
constexpr uint8_t kCloudGround = 0x1E, kPoisonGround = 0x1C;
// The fighters a cloud at (x, y) would take in (each once)
int cloud_fighters(const Battle& b, int x, int y, int* out, int cap, bool poison = false);
// Dispel Magic on the clouds round (x, y): each a chance by level against
// its caster's (once: a failed one resists); how many end as the round does
int dispel_clouds(Battle& b, int x, int y, int level, create::Dice& d);
// Lays a cloud there (false: no room for another)
// The ground value a fallen party member's body lies on the field as (0: none)
uint8_t body_ground(const Battle& b, const Fighter& f, bool placing);
// Is ground value g a body (the game's own body grounds)
bool is_body(const Battle& b, int g);
// A square's ground as the game draws its picture: an overlay ground's
// (Facts::overlays) the ground under it - a cloud's memory, a body's
// remembered ground; else the square's own
int ground_drawn(const Battle& b, int x, int y);
bool lay_cloud(Battle& b, const Tables& t, int x, int y, int rounds, bool poison = false, bool knives = false);
// Darkness's Blade Barrier (R2): standing in its knives (the field's ground)
bool in_knives(const Battle& b, int x, int y);
// Its 8d8 (no save; magic resistance first) on one in it: the damage done
// (0: resisted / nothing), *down when it fell
int knives_cut(Battle& b, int i, create::Dice& d, bool* down);
bool in_cloud(const Battle& b, int x, int y);
bool in_poison(const Battle& b, int x, int y);
// Breathing the poison: true when it kills them (dead already, out of the fight)
bool breathe_poison(Battle& b, int i, create::Dice& d);
// Breathing it (laid on them, or stepping in): a save against poison or
// helpless d4 + 1 rounds (Word), saved (Word2: "starts to cough");
// Unaffected: already helpless or out
Did breathe_cloud(Battle& b, int i, create::Dice& d);
// Champions' kapak dying (GAME.OVR 0x12C1F): "dissolves into acid!" - its
// square becomes acid (fx->acid_ground; what was there kept, a stinking
// cloud's memory too) for 1d6 rounds ("The acid drains away.." when it
// goes - GAME.OVR 0x13894). Those with a square in it take 1d6 (no save)
// when they step in and as each round ends (GAME.OVR 0x34F7F; the
// footprint's grounds, ovl 0x116 +0xDBD). False: no room, or not on the field.
bool lay_acid(Battle& b, const Tables& t, int x, int y, create::Dice& d);
// The Dark Queen's kapak (DQK.EXE 0x50BC8; Facts::acid_spread): its square
// and each of the 8 round it on a d2 of 1 (a d2 for every one), inside the
// field and on a ground of move cost 1 - each its own 1d6 rounds. The squares laid
int lay_acid_spread(Battle& b, const Tables& t, int x, int y, create::Dice& d);
// May the computer's step go into (x, y) - its game's clouds (Tables::clouds)
bool cloud_ok(const Battle& b, const Tables& t, Fighter& f, int x, int y, create::Dice& d);
// Fighter i stands with a square in acid
bool on_acid(const Battle& b, int i);
// The acid's 1d6 on fighter i (the damage; *down when it fell)
int acid_burn(Battle& b, int i, create::Dice& d, bool* down);
// A round over: clouds run out, their ground comes back (a fallen party
// member's body where one lies); how many went (acid pools gone: b.acid_gone)
int clouds_round(Battle& b);

// Dimension Door: fighter i to the square (x, y) when it can stand there
// (a hug or an engulfing holding it lets go); false: not moved
bool teleport(Battle& b, const Tables& t, int i, int x, int y);
// Treasures' jump (GAME.OVR 0x2DBF3): fighter i to (x, y) as the original
// moves it - only another fighter standing there stops it (no ground
// looked at); false: someone is there (or off the field)
bool jump_to(Battle& b, int i, int x, int y);
// An effect of that type off fighter f (the first found); false: none
bool lose_aff(Fighter& f, uint8_t type);

// The fighters in an area: within r squares of (x, y), in the order an area
// spell takes them - the centre square first, then each ring outward, a ring
// clockwise from its north square (N, NE, E, SE, S, SW, W, NW on the first;
// Tom, 2026-12-05: "an expanding spiral"); a fighter of several squares by
// its square earliest in that order
int spiral_key(int dx, int dy);
int in_area(const Battle& b, const Tables& t, int x, int y, int r, int* out, int cap);
// Champions' bozak dying (GAME.OVR 0x124A1): each fighter within a square
// of it takes 3d6 and, failing a save against spells, is stunned (its
// effect, lasting - the original's call). out: the fighters hit (cap), the
// damage each (dmg), whether each went down (dn) and was stunned (st)
int bozak_burst(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, bool* st, int cap);
// Champions' baaz slain by a blow (GAME.OVR 0x129AD): a d20 at least the
// slayer's Dexterity - 3 and the weapon stays in the stone body
bool baaz_keeps_weapon(const Fighter& slayer, create::Dice& d);
// The Dark Queen's Aurak (QueenFx): its blast as its last form's time runs
// out (each within a square of `c`: dmg, down, stunned); at its turn's start
// the immolation (each foe within a square, 1d6 fire) or the zap (the first
// foe, 2d6 / 8d8 - *ends: the turn over): the ones hurt and the word (1
// immolates, 2 zaps; 0 none)
int aurak_blast(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, bool* st, int cap);
// The Dark Queen's Gas Spore at its death (QueenFx spore): each within 2 -
// the damage (6d6, half on a save), down
int spore_blast(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, int cap);
int aurak_turn(Battle& b, const Tables& t, int c, create::Dice& d, int* out, int* dmg, bool* dn, int cap, int* word, bool* ends);
bool saving_throw(const Fighter& f, int type, int bonus, create::Dice& d);
// Champions' Yell (its GAME.OVR ovl 0xDB +0x28): `kender` becomes the
// taunter; each fighter of the other side that is okay, has Intelligence
// over 3, isn't held (the game's held list - round 19) and fails a save
// against spells gets Facts::taunted (into out, up to cap: how many)
int taunt(Battle& b, int kender, create::Dice& d, int* out, int cap);
// The fighter whose turn it is and the damage's kind (saving throws look at
// them: protection from evil / good, resist fire / cold)
void set_actor(const Battle& b, int i);
// Casts the spell by fighter `caster` on `targets` (chosen as the spell's
// aim says); what it did. The spell left the caster's memory already.
// `pw`: the caster's level for it (0: their own; an item's: item_power).
int cast(Battle& b, const classes::Tables& st, int caster, int spell, const FightSpell& fs, const int* targets,
         int n, create::Dice& d, SpellLine* out, int cap, int pw = 0);
// The caster's level for a spell: by its kind; from an item 6 (the
// monsters' spells - the items' own - as the caster's)
// robe: Champions' / Death Knights' mage robe - its moon new: the mage's
// level - 1, full: + 1 past 5th (GAME.OVR 0x3911F / 0x34E8C)
int power_of(const Rec& rec, const classes::Tables& st, int spell, bool item = false, int robe = 0);
inline int power_of(const uint8_t* rec, const classes::Tables& st, int spell, bool item = false)
{
    return power_of(Rec(const_cast<uint8_t*>(rec)), st, spell, item);
}
int empowered(const Fighter& f);       // Treasures' effect 0x9F: + 3 (magic::set_empower)
int fire15(const Fighter& f, int spell);  // Death Knights' 15th-level Fireball (magic::set_fire15), else 0
inline int power_of(const Fighter& f, const classes::Tables& st, int spell, bool item = false)
{
    const int f15 = item ? 0 : fire15(f, spell);
    return (f15 ? f15 : power_of(f.rec, st, spell, item, f.robe)) + empowered(f);
}
// The moons' change to a mage's caster level (robe 1-3, its current mage
// level): new -1, full +1 past 5th; 0 otherwise (and outside Krynn)
int moon_level(const classes::Tables& st, int robe, int mage_level);
// The Dark Queen's caster level (DQK.EXE res 0xB4E0) from the levels of
// cleric, ranger, magic-user and knight, the engine's spell row code and
// the moon's change (moon_level)
int queen_power(int cl, int ra, int mu, int kn, int code, int moon);

// A cone (Fear, Cone of Cold; coab's facts): the line from the caster
// through (tx, ty) carried on (its steps repeated) to `reach` squares
// (straight steps 2 half-squares, slanted 3), stopped by the field's edge
// and before a wall; the fighters (not the caster) on the line to its end
// and - rays 2 / 3 - on the lines to the end moved a square to the right
// / and the left of the line's last step
int cone(const Battle& b, const Tables& t, int caster, int tx, int ty, int reach, int rays, int* out, int cap);

// A lightning bolt's squares: from (tx, ty) on, away from the caster, up to
// `len` squares or a wall / the field's edge; the fighters on them
int bolt_line(const Battle& b, const Tables& t, int caster, int tx, int ty, int len, int* out, int cap);
// The bolt as the original runs it (curse_finish_facts.md 2): from the
// square aimed at on, away from the caster, `length` squares (a budget of
// half squares); it stops at each creature, ends at the field's edge,
// bounces back off a wall indoors (`near_rule`: a bounce within 4 squares
// of the caster costs 8 more - Lightning Bolt's), and the original's byte
// sums for what's left after a bounce. The fighters it hits in order (not
// the one on the square aimed at; after a bounce anyone again, the caster
// too) and its segments (the picture flies along each). With Game Fixes
// (rules::fixes) it goes exactly `length` squares, bounces included (SPEC
// 12); off, the original's path, a bolt that would bounce for ever ended
// at its length.
int bolt_path(const Battle& b, const Tables& t, int caster, int tx, int ty, int length, bool near_rule, int* hits,
              int hit_cap, BoltSeg* segs, int* n_segs, int seg_cap);

// The squares a spell's shape covers from the square aimed at (Tom,
// 2026-12-06: shown while the caster aims - CYD_AREA_PREVIEW): the squares
// whoever stands on is taken, worked out as the cast works them out (area:
// in_area's walk round the centre; cloud: lay_cloud's 2 x 2 / 3 x 3; cone:
// cone()'s rays; bolt: bolt_path's segments). `xy` gets x, y pairs; their count back.
enum class Shape : uint8_t { None, Area, Cloud, Poison, Cone, Bolt };
struct ShapeAsk {
    Shape kind = Shape::None;
    int   r = 0;                        // Area: the radius
    int   reach = 0;                    // Cone: its reach; Bolt: its length
    int   rays = 1;                     // Cone: 1-3
    bool  near_rule = false;            // Bolt: Lightning Bolt's near rule
};
int shape_squares(const Battle& b, const Tables& t, int caster, const ShapeAsk& a, int ax, int ay, uint8_t* xy, int cap);
// A 2 x 2 cloud's top-left square for the square aimed at (Stinking Cloud,
// Blade Barrier): the originals' - the aimed square its top-left, the cloud
// going east and south whatever side the caster is on; with Cloud Placement
// (rules::kEnhCloudNear, Tom 2026-12-06) the aimed square is the cloud's
// square nearest the caster - it spreads away from them (a caster level with
// the square: east / south, as the originals)
void cloud_corner(const Battle& b, int caster, int* x, int* y);

// Sleep's chances for the fighters an area takes (`who`, in_area's order):
// cast() spends a 4d4 budget on them in that order, each its sleep cost,
// skipping the fallen, the animated dead, those asleep already (`affect`)
// and those it can't pay for. out[k]: 2 asleep whatever the dice (short of a
// resistance), 1 asleep on some rolls, 0 never.
void sleep_chances(const Battle& b, const int* who, int m, uint8_t affect, uint8_t* out);

// Picking creatures one by one (spell aim 5: Faerie Fire, Charm Monsters;
// curse_finish_facts.md 7): a budget - Faerie Fire the caster's level,
// the others 2d4 - and each pick's cost: by size (1 -> 1, 2 / 3 -> 2, 4 ->
// 4, else 0) or by Hit Dice (0 / 1 -> 1, 2 -> 2, 3 -> 4, more -> 8). The
// picking ends once 2 or more are picked and their costs pass the budget.
int pick_cost(const Fighter& f, bool by_size);
bool picks_done(const Battle& b, const int* picked, int n, int budget, bool by_size);

// The computer's spells (monsters): d7 rounds of 3 random picks from the
// memorized list, from priority 7 down; a spell is taken when its priority
// (table byte 13) reaches the round's, and it has a use - an enemy in its
// reach and sight (an area that would catch a friend failing a test save:
// not), or for the caster's own good (hurt: healing; an effect they lack).
// The spell (0: none) and its targets.
int choose_spell(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell* table, int n_table,
                 create::Dice& d, int* targets, int* n_targets);
// Round 20 - the judge of the d7 games (Curse GAME.OVR 0xBDEC; spell `jd`
// at the round's level): its priority reaching it; a heal spell (AiCast::
// heal) with a hurt one near (heal_target) a use, else judged as one at
// the enemy; one for itself (row byte 14 = 0) a use; else an enemy within
// its reach (seen or not) and - row byte 15 an area - no candidate's area
// catching a friend who fails a save (byte 8 = 1: friends not asked;
// PoolRad: any friend there no use)
// One of the d7 games' heal spells (AiCast::heal; null: Curse's 3)
bool ai_heal_spell(const AiCast* ai, int sp);
bool ai_judge(Battle& b, const Tables& t, const classes::Tables& st, int i, int jd, int level, create::Dice& d);
// The by-priority games' use test for target c (AiCast::use): -10 (the Queen
// -40) not on the side asked, 0 none, more a use
int ai_use(const Battle& b, const Tables& t, const classes::Tables& st, int i, int sp, int c, bool own);
// The targets of a spell the computer has chosen (the originals' computer
// aim - Curse GAME.OVR 0x15599 / 0x15384, Darkness 0x20480): none - the
// spell aborted
int ai_targets(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell& fs, int sp, int pw,
               create::Dice& d, int* targets, int judge = 0);
// The computer's spell-target finder (Curse GAME.OVR 0x171AC with its reach
// and no target kept; Darkness / Treasures 0x22191 scanning from a random
// place, own side or the enemy): -1 none
int finder_reach(Battle& b, const Tables& t, int i, int reach, bool own, create::Dice& d);
// The computer's area spell's centre in Darkness / Treasures / Death
// Knights / the Dark Queen (their area finder, GAME.OVR 0x22976 / 0x2AC37
// / 0x23207, DQK.EXE 0x2960A): false - no square with a use
bool ai_area_centre(const Battle& b, const Tables& t, const classes::Tables& st, int i, int sp, int reach, int r,
                    bool own, create::Dice& d, int* ox, int* oy);
const FightSpell* fight_spell(const FightSpell* table, int n, int spell);
// The targets for a spell the computer thinks of casting (as choose_spell):
// false when it has no use now
bool spell_targets(Battle& b, const Tables& t, const classes::Tables& st, int i, const FightSpell& fs, int spell,
                   int pw, create::Dice& d, int* targets, int* n_targets, int judge = 0);
// Cure Light Wounds by the computer (Facts::foe_byte; coab's
// find_healing_target, Pool ovr14 +0x1BF8): in the 3 x 3 squares round
// fighter i's square (the 8 directions, then its own) the hurt one of its
// side with the fewest hit points (itself first when under half); with
// none under 8 a body lying there (a party member down, not dead / stoned /
// gone - the original asks no side; rules::fixes(): its own side only)
// comes first. -1: no one
int heal_target(const Battle& b, int i);
// The computer's magic items (before its spells): d7 rounds from priority
// 7 down, the readied items that cast a spell (not scrolls) in order, each
// judged by the spell table's line 0x17 back for spells past 0x38 (the
// games' way); the first with a use. The item (-1: none), its targets.
int choose_item(Battle& b, const Tables& t, const classes::Tables& st, int i, const items::Names& names,
                const FightSpell* table, int n_table, create::Dice& d, int* targets, int* n_targets);

// Morale (monsters, NPCs): (control & 0x7F) x 2 (over 102: 0), Bless +5,
// Curse -5; when it's below the share of their hit points lost, their
// side's health is weighed against 100 - the script's morale (0x7EC6):
// below, they flee (when no enemy is faster) or surrender (Int over 5)
enum class Morale : uint8_t { Fight, Flee, Surrender };
Morale morale(Battle& b, const Tables& t, int i);

// Turn undead: one d20 for the attempt, d12 undead at most, the weakest
// in sight first (record 0xE9: undead type 1-12), the table by the
// cleric's level (1-8, 9-13, 14+): d20 >= |value| turns (positive: it
// flees) or destroys (0 or below; a few more may go). Out: the fighters
// turned (+1000 when destroyed); how many.
int turn_undead(Battle& b, const Tables& t, int cleric, create::Dice& d, int* out, int cap);
// Pool of Radiance with Paladins and Rangers on: `r` is of the ranger's giant class (by its name)
bool pool_giant_class(const Battle& b, const Rec& r);
// Turn is offered to fighter f (the game's rule: Tables::turn_rule / 11
// columns - Darkness's)
bool can_turn(const Battle& b, const Tables& t, const Fighter& f);
// A class's skill level (the level, and a human's former level in it once
// the new class has passed that)
int skill_level(const Rec& r, int cls);

// ---- The end
struct Outcome {
    Result result = Won;
    int    exp = 0;                     // each survivor's share
    int    money[7] = {};               // the beaten monsters' coins
};
Outcome finish(Battle& b, const Monster* monsters);
// Experience for the pool's money: gold worth + 250 a gem + 2200 a piece of
// jewellery
int money_exp(const int money[7], int plat_xp = 5);
// Shares `total` among the party (all but the animated dead: those who
// fell count too, as in the original) and gives it to those still standing
// (not animated): +10% for a high prime requisite (over 15), multi-classes
// divided by their classes; the share each got before that. give false:
// the share worked out but not given (Darkness's script place 0x1F -
// GAME.OVR 0x4A2C)
int award(Battle& b, int total, bool give = true);
// The readied weapon among the fighter's items (-1: none)
int weapon(const Fighter& f, const items::Names& names);

// ---- The computer's weapon (Quick members, NPCs; the facts' 5.3)
// A weapon's worth: dice x sides + 8 x its plus + 2 x the type's damage
// bonus (when above 0) + 2 x (attacks - 1) for a launcher + 3 one-handed;
// 0 when cursed or when the hands (`hands_used` besides the weapon and
// shield) would pass 3
int weapon_rating(const items::Names& names, const uint8_t* item, int hands_used);
// The computer's rating of a weapon for fighter i - each original's whole
// routine (rules round 21, oracles/wrating.py): byte sums as weapon_rating,
// holy water 8 against an undead target, 0 for a lightning item of another
// alignment (effect 0x84) or a paralysing gaze (0x53), Secret's hands rule,
// and Darkness / Treasures' target (Battle::rate)
// (`target`: the fighter it is rated against; -2 its own target)
int ai_rating(const Battle& b, int i, const uint8_t* item, int hands_used, int target = -2);
// The weapon fighter i should hold: each weapon its classes can use rated;
// the best missile weapon (a launcher with its arrows / quarrels readied, a
// sling, a thrown weapon) when it rates over half the best melee weapon
// (which must beat the bare hands' dice) and it can be used now (thrown, or
// no enemy next to them); else the best melee weapon (-1: bare hands).
// kKeep: as it is (already held, or the held one is cursed).
constexpr int kKeep = -2;
int choose_weapon(const Battle& b, int i);
// Quick Actions' weapon for one of the player's own Quick characters (Tom,
// 2026-11-25: "choose the weapon that is most likely to do the most damage"):
// each weapon it can use is readied on a copy (b.quick_fig - its to-hit,
// dice, damage bonus and attacks as the game works them out: Strength,
// Dexterity, pluses, the AD&D 1E thrown rule) and rated by its expected
// damage a round against the foes it could hit with it now: attacks (a
// launcher's / thrown weapon's rate of fire, the ammunition left) x the
// chance to hit their AC x the average damage (large foes' dice). With a foe
// next to it: the melee weapons (and bare hands); else, Missile ticked: the
// missile weapons that can hurt a foe in sight - flasks of oil only with
// Items ticked (Tom: an item, not a missile weapon) - those in range first.
// A cursed weapon held stays. kKeep as choose_weapon.
int quick_weapon(const Battle& b, int i);
// Expected damage a round (x 100) of these figures against a fighter of AC
// `ac` (the stored, 60-based) with `side` to hit - quick_weapon's measure
int expected_damage(const Battle::QuickFig& q, int ac, int side, int attacks_half, int ammo);
// A pure missile weapon (a bow, crossbow, sling: not thrown) held with an
// enemy next to them
bool missile_in_melee(const Battle& b, int i);

} // namespace combat
