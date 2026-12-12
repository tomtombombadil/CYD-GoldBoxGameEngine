// Engine comforts beyond the original games - each one a switch, so a port
// to another platform (bigger screens, PortMaster ...) can drop it with a
// build flag, e.g. -DCYD_BIG_ICON_PREVIEW=0 in its build_flags.
#pragma once

// The icon editor's big preview (Tom, 2026-10-10, v0.59.0): the combat
// icons are 24 x 24 pixels, too small to judge on these 2.8" - 4.0"
// screens, so the editor (Alter -> Icon, Create New Character) also shows
// the NEW icon as large as fits - on 480x320 always, in the Companion
// strip; on 320x240 when Settings' Large Icon is on, in
// the editor's empty right side. A tap on it flips ready / action.
// Where: viewer.cpp (big_icon_* / draw_big_icon, the Settings key),
// play.cpp (play::icon_preview), settings.h (large_icons).
// Turn it off for screens where the game shows at a readable size.
#ifndef CYD_BIG_ICON_PREVIEW
#define CYD_BIG_ICON_PREVIEW 1
#endif

// The demo stops on a tap (Tom, 2026-10-10, v0.64.0): the title's Demo
// runs the game's own demo; in the original a key doesn't stop it (it runs
// until the demo party wins or falls). Here any tap or key ends it and the
// title comes back. 0: as the original (input is ignored while it runs).
// Where: play.cpp (demo_input / stop_demo).
#ifndef CYD_DEMO_TAP_STOPS
#define CYD_DEMO_TAP_STOPS 1
#endif

// The icon gallery (Tom, 2026-10-11, v0.71.0): the icon editor (Alter ->
// Icon, Create New Character) opens on pages of ready-made icons to tap -
// whole icons, then every head, every body / weapon and colour schemes,
// each shown on the character - instead of stepping through values one at
// a time with Next / Prev. Edit goes on to the original editor (its Exit
// comes back here); Done asks the original's "Is this icon ok?" (No: back
// here). The pictures are the player's own CHEAD / CBODY parts; the schemes
// and combinations are the engine's (engine/icon_looks.*).
// v0.74.0 (Tom): with the player's Gold Box Companion on the card
// (/GOLDBOX/GBC, its GOG release's DAX-Icons-EGA), its icon pairs follow as
// more pages; a pick is kept by the character's name (_CYD/<folder>/
// ICONS.TXT) and drawn in fights instead of the head / body icon. Never
// shipped: the Companion is its author's work (engine/gbc_icons.*).
// Where: play.cpp (gal_*), viewer.cpp (no 320x240 big preview over it).
// 0: the original editor only.
#ifndef CYD_ICON_GALLERY
#define CYD_ICON_GALLERY 1
#endif

// More characters to add (Tom, v0.56.0 / v0.58.0): Add Character also lists
// the members of saved games ("NAME from saved game A") and, for Pool of
// Radiance, the player's Pool of Radiance folder on the card; the original
// lists only its save folder's files. Where: play.cpp (find_guys).
#ifndef CYD_MORE_CHARACTERS
#define CYD_MORE_CHARACTERS 1
#endif

// Journal entries shown (Tom, 2026-10-10): when the game says "read entry
// N", the next tap opens the entry from the player's own journal (the
// original only prints the number). Where: viewer.cpp (play_journal).
#ifndef CYD_JOURNAL_POPUP
#define CYD_JOURNAL_POPUP 1
#endif

// The Clear font (Tom, 2026-10-11, v0.73.0): the engine's own upright, bold
// letters with real lower case (tools/fonts/clear8.txt, drawn for the
// engine) in place of the game's narrow slanted capitals - much easier to
// read on 2.8" - 4.0" screens. The game's symbols and frame pieces stay.
// Off unless the player picks it (Tom); switchable mid-game (Game menu ->
// Options), the text on screen changing with it.
// v0.74.0 (Tom): the switch is the Game Font key - Original / Clear /
// Darkness, the last the player's own Pools of Darkness font (8X8D0.DAX in
// their Pools of Darkness folder; offered only when it's on the card).
// Where: engine/font.* (set_letters), play.cpp (font_wanted), viewer.cpp,
// settings.h (game_font).
#ifndef CYD_CLEAR_FONT
#define CYD_CLEAR_FONT 1
#endif

// v0.84.0 (Tom): Clear Caps, a fourth choice - the Clear font's capitals,
// digits and punctuation without its lower case (all capitals, as the
// games print).

// The icon portrait (Tom, 2026-10-11, v0.84.0): the games have no
// character portraits, but View Character leaves room for one (Pool of
// Radiance draws its head / body portrait there, top right). The engine
// shows the character's combat icon three times its size in that space,
// inside a frame of the game's own tiles (the 3D view's frame; Pool's
// box). Where the game has a portrait (Pool: every character, NPCs too)
// the portrait comes first and a tap on it swaps to the icon and back;
// otherwise a tap flips the icon's ready / action pose. 0: as the
// originals (Pool's portrait only; nothing in Curse's space).
// Where: play.cpp (view_box), engine/layout.* (picture_frame).
#ifndef CYD_ICON_PORTRAIT
#define CYD_ICON_PORTRAIT 1
#endif

// The originals' item mistakes fixed (Tom, 2026-10-12, v0.90.0): Pool of
// Radiance's "Long Sword +2 Flame Tongue" has no flame tongue in its record
// (0x3D 0x16 - its Use casts Find Traps - and no effect code), so it is a
// plain +2 sword whose blows aren't fire: a troll it fells gets back up.
// Fixed it is the AD&D Flame Tongue, as Curse's: a Long Sword +1 Flame
// Tongue, +2 against regenerating creatures, +3 against cold-using / avian
// ones, +4 against undead, its blows fire. The files keep the original's
// bytes (the fix is made as characters are read, items taken, the switch
// turned). 0: as the original. Where: engine/items.* (fix_item),
// rules.cpp (add_item, fix_items), play.cpp (character_read, set_options,
// write_character_files), profile.cpp (Pool's items.flame).
// The Settings key is "Game Fixes" (Tom, 2026-10-23; "Item Fixes" until
// v0.139.0): every fix of an original game's mistake - items and rules -
// with the originals' behaviour when off.
#ifndef CYD_ITEM_FIXES
#define CYD_ITEM_FIXES 1
#endif

// The menu highlight rule (Tom, 2026-10-24: "My preferences about the
// highlight should be on ALL games"): one rule for every game's menu line -
// (1) the highlight is a white box round the whole word (Treasures draws
// white letters, its words' first letters white anyway, so one-letter
// choices couldn't be told apart; its lists too); (2) a menu starts on its
// first word (Darkness / Treasures carried the last menu's place into the
// next - past a short menu's end that was its last word); questions keep
// the word their game starts them on (No; Darkness's / Gateway's Yes);
// (3) after a pick the highlight stays there: the same menu or question
// shown again (a reroll, a menu back after the one it opened) starts on
// the word picked last. Built in (no Settings key: it changes no play).
// 0: as the originals. Where: play.cpp (hl_apply, hl_remember, hl_plain,
// hl_inherit).
#ifndef CYD_MENU_HIGHLIGHT
#define CYD_MENU_HIGHLIGHT 1
#endif

// Spells chosen to memorize stay chosen when the camp breaks before they
// are learnt (Tom, 2026-10-31: a rest interrupted by the watch or monsters
// left them to be chosen again) - the next camp's Memorize asks "Memorize
// these spells?" with them, its Rest learns them (its time worked out
// again). The originals forget them as the camp breaks. Built in (no
// Settings key: it changes no play). 0: as the originals. Where: play.cpp
// leave_camp.
#ifndef CYD_KEEP_MEMORIZING
#define CYD_KEEP_MEMORIZING 1
#endif

// The rolls shown in fights (Tom, 2026-10-31: "In combat there is room
// below the display of hits and misses to show the rolls and modifiers that
// were just rolled ... It will also help in troubleshooting combat issues"):
// under each message, at the foot of the fight's panel (its rows 19-21 -
// fewer when the message's own lines reach down; never over them), in light
// grey, the dice that message tells of as they came up, the modifiers'
// total and the result: "To Hit: 17+2=19" and "Needed: 14" (a weapon's
// blow: the modifiers counted from THAC0 20 - 20 - THAC0 plus the fight's
// own, the total needed 20 - the target's AC as it stood), "Damage: 4+3=7"
// when it hit (the dice, then all else to the points done); a miss shows
// the last d20 missed; a spell: its target's save ("Save: 12+1=13",
// "Needed: 14"; "immune") and its damage as rolled, before the target's
// defences and save (the message says what was taken), a touch's d20.
// Several blows in an attack: each hit's page its own. The engine writes
// the rolls down (combat::g_rolls) only while a fight runs with the switch
// on - nothing reads them back, so play is the same either way. On by
// default (ours, for the small screens and testing). 0: as the originals.
// Where: engine/combat.* (log_roll: attack, saving_throw, harm, cast's
// touches), play_fight.inc (RollShow, take_roll, page_roll, show_rolls),
// viewer.cpp (the Show Rolls key).
#ifndef CYD_COMBAT_ROLLS
#define CYD_COMBAT_ROLLS 1
#endif

// Spell Areas (Tom, 2026-12-06): while a caster aims an area spell - an
// area round a square (Fireball, Ice Storm, Dispel Magic ...), a cloud
// (Stinking Cloud, Cloudkill, Blade Barrier), a cone (Cone of Cold, Fear) or
// a bolt (Lightning Bolt, bounces and all) - the squares it would take from
// the square aimed at are dotted in yellow with the shape's edge round them,
// following the aim as it moves, so the spell can be lined up. Worked out as
// the cast works them out (combat::shape_squares). On by default; 0: as the
// originals (the aim's box alone). Where: engine/combat.* (shape_squares),
// play_fight.inc (aim_preview), viewer.cpp (the Spell Areas key).
#ifndef CYD_AREA_PREVIEW
#define CYD_AREA_PREVIEW 1
#endif

// Cloud Placement (Tom, 2026-12-06: "the target square shouldn't always be
// the NW square ... it should be the closest square to the caster"): a 2 x 2
// cloud (Stinking Cloud, Darkness's Blade Barrier) has the aimed square as
// its square nearest the caster and spreads away from them - the originals
// always spread it east and south of the aimed square, so a caster south of
// the foes had to aim a row deeper, at the edge of the spell's short range,
// not to gas their own line. The computer's casters too. An Enhancement
// (rules::kEnhCloudNear), on by default; 0: as the originals. Where:
// combat::cloud_corner (the cast, the computer's choice, Spell Areas' preview),
// viewer.cpp (the Cloud Placement key).
#ifndef CYD_CLOUD_NEAR
#define CYD_CLOUD_NEAR 1
#endif

// Paladins and Rangers in Pool of Radiance (Tom, 2026-12-06): the game's program
// has the two classes' names, to-hit rows, saves, hit dice, ages and money but
// never offers them. With the switch on (an Enhancement, rules::kEnhPoolClasses;
// OFF by default, off under Original Games) Create New Character offers humans
// both and half-elves the Ranger, with what the tables lack put in as Curse
// has it and the Player's Handbook gives it (pp.22-25): experience to 8th
// level, the paladin's saves, Protection from Evil, Heal, Cure and Turn Undead,
// the ranger's giant-class damage. Turned on, the key says that such saves
// will likely not work in the original game. Where: classes.cpp
// Tables::pool_extra, create.cpp, combat.cpp (pool_paladins, pool_ranger),
// play.cpp (paladin_heal_fx / paladin_cures), viewer.cpp (the key). SPEC 11.
#ifndef CYD_POOL_CLASSES
#define CYD_POOL_CLASSES 1
#endif

// The Companion panel's views (Tom, 2026-11-01): on 480x320 a tap on the
// panel beside the game cycles Map -> Party -> (in a fight) Battle. Party:
// each member's combat icon, name, hit points now / most with a bar (green,
// yellow under half, red under a quarter) and status / effects in words.
// Battle: the whole 50 x 25 battlefield (the part the fight uses, as
// large as fits - 3 px a square for an outdoor field, more indoors): walls
// grey, the party and allies green, the enemies red (charmed ones switch),
// asleep / held / paralysed / stunned / fleeing / fallen blinking, the
// game screen's 7 x 7 window outlined, the turn's fighter ringed white,
// what is aimed at gold. A fight starts on Battle; the view the player had
// comes back after it. 320x240 (and the 5.0" board's 2x view): in a fight
// the Map key shows the Battle view over the game screen until a tap. The
// originals have no such panel. Drawn straight to the screen, no memory
// kept. 0: the map alone. Settings key "Companion Views" (settings.h
// comforts_off2). Where: game/companion.* (drawing), play.cpp (panel_*:
// what they show), viewer.cpp (comp_*: views, taps, blinking).
#ifndef CYD_COMPANION_VIEWS
#define CYD_COMPANION_VIEWS 1
#endif

// The camp's Fix in every game (Tom, 2026-11-01: "add the Fix menu option
// to the PoolRad encamp menu (and any other game that lacks it)"): Curse
// added Fix to the camp - the healers rest, memorize their cure spells
// again and heal the party, as long as it takes (spells::fix_plan) - and
// every later game kept it; Pool of Radiance's camp has none ("Save View
// Magic Rest Alter Exit"). With this on, Pool's camp is "Save View Magic
// Rest Alter Fix Exit" and its Fix is Curse's with Pool's own cure spells,
// rest and memorizing (an encounter breaks it off as it does a Rest).
// Every other game's own camp already has Fix. A game "enhancement" -
// whether these get a list of their own beside Game Fixes is Tom's to
// decide (docs/TODO.md); it sits with the comforts meanwhile. 0: as the
// original. Where: play.cpp (camp_words, fix_party), viewer.cpp (the Camp
// Fix key).
#ifndef CYD_CAMP_FIX
#define CYD_CAMP_FIX 1
#endif

// The Cheats tab (Tom, 2026-11-01): the in-game Game menu's Cheats tab -
// Healer (the game's own temple, every cure free), Merchant (the game's
// own shop with the goods of all its shops together, Buy / Sell / Id /
// Appraise as its shops have them, at the goods' normal prices, Id free;
// the shop's / temple's own picture in the view) and Sanctuary (the game's own camp - Rest, Magic, Fix, View, Alter,
// Save - where nothing interrupts a rest: no wandering monsters, no city
// watch, no camp scripts) and Trainer (Tom, 2026-11-06: the game's own
// training hall - its party menu - training every class the game has,
// free, otherwise as its training: one level a visit, the experience
// kept, race limits, spells, hit points, its messages; and Modify
// Character for any character there, any time, within the game's Modify
// bounds; Begin Adventuring goes back). Only while the party stands at the exploring
// menu; leaving one goes back there as it was. Hidden with the Settings
// key Cheats Tab off. 0: no Cheats tab. Where: play.cpp (cheat_*),
// engine/ecl.* (find_shops: the goods the game's scripts sell),
// viewer.cpp (the tab, the key).
#ifndef CYD_CHEATS
#define CYD_CHEATS 1
#endif

// Max Hit Points (Tom, 2026-11-06): a cheat the player opts into - the
// Settings key Max Hit Points (also on the Cheats tab), OFF by default.
// On: every level gained by training (the halls, the Cheats tab's
// Trainer) and a new character's levels (Tom, 2026-11-06: creation too)
// take each hit die at its highest (fighter d10 -> 10, cleric
// d8 -> 8, thief d6 -> 6, magic-user d4 -> 4; two dice at 1st level as
// the game rolls them), the rest of the game's sum unchanged (Constitution,
// the multi-class division, past the last hit die, Pool's 2/3 rule
// moot; with the Game Fixes a multi-class's per-class rule). The save files are written as the
// game would with those rolls. 0: no such switch. Where: engine/create.*
// (Dice::max), play.cpp (train_yes_no, the creation's rolls), viewer.cpp (the keys).
#ifndef CYD_MAX_HP
#define CYD_MAX_HP 1
#endif

// Disable Race Level Limits (Tom, 2026-11-21: "I want to add a cheat ...
// which disables the limits on class level because of race"): a cheat, OFF
// by default (Options::no_race_limits; the Cheats page's key). On: no race
// stops a class's levels - an elf fighter trains past 7, a new Darkness
// character starts at the levels its experience gives; each game's own last
// level of a class stays, and the Dark Queen's knightly orders'. Nothing in
// the save files but the levels reached. 0: no such switch. Where:
// engine/create.* (set_race_limits, train_limited, gw_race_limited),
// play.cpp (set_options), viewer.cpp (the key).
#ifndef CYD_NO_RACE_LIMITS
#define CYD_NO_RACE_LIMITS 1
#endif

// Auto-Identify (Tom, 2026-11-30, from the Gold Box Companion's list): a
// cheat, OFF by default (Options::auto_identify; the Cheats page's key). On:
// an item taken from a treasure, bought, given or traded comes into the
// member's inventory identified - its full name shown, as the shops' Id
// (record 0x35's low 3 bits cleared), and it joins a known pile of the same.
// Items already carried stay as they are. 0: no such switch. Where:
// engine/rules.* (add_item, pile_onto), play.cpp (set_options), viewer.cpp.
#ifndef CYD_AUTO_IDENTIFY
#define CYD_AUTO_IDENTIFY 1
#endif

// Weak Enemies (Tom, 2026-11-30, from the Gold Box Companion's list): a cheat,
// OFF by default (Options::weak_enemies; the Cheats page's key). On: every
// foe in a fight - those there at its start and those that join it - has 1
// hit point of 1 (record 0x1A4 and 0x78), so a blow that lands fells it; its
// experience (rolled hit points x the game's factor + base) and treasure as
// the game gives. Breath that does the breather's hit points does 1. The
// party's side (NPCs, allies) is left alone. 0: no such switch. Where:
// play_fight.inc (weaken_foe), viewer.cpp.
#ifndef CYD_WEAK_ENEMIES
#define CYD_WEAK_ENEMIES 1
#endif

// Stacked AC Bonuses (Tom, 2026-11-30: "all armor, shield, and ring of
// protection ... would add together, none overlapping"): a cheat, OFF by
// default (Options::stacked_ac; the Cheats page's key). On: a ring of
// protection's plus counts over magic armour (the originals and DMG p.130 drop
// it), so do Darkness's / Treasures' / the Dark Queen's cloaks of protection
// and Treasures' slot-5 items, and two rings' pluses add (the originals take
// the better one). Armour against bracers stays the better of the two (both
// are the wearer's base armour class). No game has an amulet of protection.
// 0: no such switch. Where: engine/rules.* (recalc), play.cpp (set_options),
// viewer.cpp.
#ifndef CYD_STACKED_AC
#define CYD_STACKED_AC 1
#endif

// The Character Editor (Tom, 2026-11-29; the Cheats page, where the other
// cheats open): a member's stats, hit points, experience, levels, coins,
// age, condition and name; their items (ready / unready, remove, identify,
// uncurse, the count), any item of the game added (the catalogue: every
// item record of the player's own files); their effects taken off; spells
// learnt into the book. Game limits by default (each game's own bounds -
// Modify's, its last level), or none (each field's storage: 255 for a
// byte). No race or class changes. A save first is the player's (the page
// says so); Undo All puts the party back as it was when the page opened.
// 0: no editor. Where: play_edit.inc + play.cpp (play::edit_*), viewer.cpp
// (the page); docs/character_editor.md for other front ends.
#ifndef CYD_CHAR_EDITOR
#define CYD_CHAR_EDITOR 1
#endif

// Quick Actions (Tom, 2026-11-09): what each party member may do when
// Quick (or, for an NPC, the computer) plays it in a fight - the Game
// menu's Quick tab, in the ENGINE's look on the whole screen under the tab
// bar (Tom: "I intended it for the game/settings menu of the engine where
// you could use smaller fonts and be more descriptive"): the whole party
// down the left (full names; NPCs marked "NPC"), the chosen member's eight
// switches as keys with a box and the full words - Melee, Missile, Spells,
// Items, Bandage First, Move, Turn Undead, Guard - what the switch last
// tapped does under them, Back to Game and a "?" (the whole story). A tap
// on a switch flips it and writes the file at once. Unticked: Melee - no
// melee attacks; Missile - no shots or throws (no missile weapon readied);
// Spells - casts nothing (ticked: casts its memorized spells - the
// originals' Magic On, Alt-M in a fight, off as each fight starts); Items -
// uses no items; Move - never steps toward enemies (holds its square,
// fights what is in reach or range; with Melee unticked and no missile to
// use it never steps either); Turn Undead - never turns; Guard - ends its
// turn instead of guarding. Bandage First ticked: a dying friend is
// bandaged at the turn's start in every game (PoolRad too); unticked: the
// game's own order (the move step; PoolRad's computer never bandages).
// Defaults: the player's own characters all ticked but Bandage First and
// Spells - each original's Quick, Magic Off; the party's NPCs (Tom,
// 2026-11-09) all but Bandage First, Spells ticked - the originals' AI for
// them (spells whatever the flag), so nothing changes until the player
// unticks one (our comfort - SPEC 11 / 12). Kept by the character's NAME in
// /GOLDBOX/_CYD/QUICK.TXT (a line a name: the eight switches, the name), so
// it follows the character across save slots and into the later games; a
// name not there starts by its kind then (own / NPC); read at each fight's
// start and when the tab opens. The Settings key Quick Actions (on by
// default; As Original turns it off): off, Quick and NPCs are each
// original's own and the tab is hidden. 0: no such switch. Where:
// engine/quickacts.* (the file's lines, the columns' names and words),
// engine/combat.cpp think / choose_weapon (Fighter::qa), play_fight.inc
// ai_step, play_quick.inc (the masks, the file, the tab's model:
// play::quick_begin / quick_toggle ...), viewer.cpp (the tab, the key).
#ifndef CYD_QUICK_ACTIONS
#define CYD_QUICK_ACTIONS 1
#endif

// CYD_READ_TIME (Tom, 2026-11-10: "messages ... flash past so quickly you
// can't read them. That's not acceptable"): a message the originals show
// for their delay alone and then take away - the menu line's ("Not Enough
// Experience" at a training hall, a shop's word, "Not enough Money."), a
// camp spell's lines, a script's pause after its text, Pool's treasure
// lines - stays at least kReadMs (1 s) or until a tap (a tap puts it away
// as before). The originals' delay is the game's Speed x 100 ms (Pool's x
// 225) - nothing at all at speed 0. Fights keep the Speed setting's
// timing (the player's own choice there). Settings key Readable Messages
// (on by default; As Original turns it off). Where: play.cpp read_ms().
#ifndef CYD_READ_TIME
#define CYD_READ_TIME 1
#endif

// CYD_AUTO_JOIN (Tom, 2026-11-16: "when picking up things, auto-join them
// with items already in inventory that are exactly the same"): an item
// taken from a treasure joins a pile its taker already carries that the
// game's own Join would make one of (arrows with arrows, +1 arrows with +1
// arrows - rules::same_pile), so it needs no slot of its own (the originals
// stop at 16 items; Join by hand after). Settings key Auto Join (on by
// default; As Original turns it off). Where: play_fight.inc take_loot,
// rules::pile_onto.
#ifndef CYD_AUTO_JOIN
#define CYD_AUTO_JOIN 1
#endif

// CYD_ADND_RULES (Tom, 2026-11-17: "We implemented the AD&D rules. We didn't
// find an error in the game code"): the AD&D 1E Rules - 1st edition rules the
// originals left out, each its own switch (rules::Adnd; Settings::rules_off),
// on by default; As Original turns them off. Thrown Weapons: a hurled weapon
// takes Dexterity's missile bonus to hit and Strength's damage (a dagger /
// hand axe / spear: Strength to hit in melee, Dexterity thrown) -
// rules::recalc, combat::attack. Raising the Dead: Raise Dead and
// Resurrection cost no Constitution (spells.cpp, play.cpp's temples). The
// other 1E rules still under Game Fixes move here with the menu rework.
#ifndef CYD_ADND_RULES
#define CYD_ADND_RULES 1
#endif

// CYD_SAVE_INFO (Tom, 2026-11-17: "The textbox above the menu is mostly
// empty when either saving or loading a savegame"): Save Which Game's
// letters grey for an empty slot, white for one with a save; while Save /
// Load Which asks, the highlighted slot's save in the text box above the
// menu - when it was written (where the platform has a clock: the
// handhelds), where the party is, its members' levels, hit points and state
// - the save's party in the screen's right half (the Companion's views keep
// the party in play and its map - Tom, 2026-12-12). Settings key
// Save Slot Info (on by default; As Original turns it off). Where: play.cpp
// SavePeek, slot_info, text::Menu::dim.
#ifndef CYD_SAVE_INFO
#define CYD_SAVE_INFO 1
#endif

// CYD_ADD_INFO (Tom, 2026-11-18: "the Add Character screen is half empty"):
// while Add Character to Party lists the characters, the screen's right half
// shows the highlighted one in the game's own View Character style - name,
// sex and race, alignment, class, levels, the six scores beside the combat
// icon (twice its size), AC, hit points, THAC0, the readied weapon and
// armour, the saved game it comes from, its state; a saved game's line
// shortened to the name and the slot letter. Settings key Character Info
// (on by default; As Original turns it off). Where: play.cpp AddPeek,
// add_info_draw.
#ifndef CYD_ADD_INFO
#define CYD_ADD_INFO 1
#endif

// Each comfort compiled in can also be switched off by the player: the
// game's Settings page (Tom, 2026-10-11, v0.72.0; one set for all games,
// settings.h comforts_off), the one Settings screen (Home, a game's page, the
// in-game Game menu's Settings tab - v0.91.0).

// Coin Exchange (Tom, 2026-11-17 - an Enhancement): any mix of coins pays,
// the purse, a paid service's pooled money and the shared-out money kept in
// the highest coins (the five-coin games). Settings key, on by default.
#ifndef CYD_COIN_EXCHANGE
#define CYD_COIN_EXCHANGE 1
#endif

// Flasks of Oil (Tom, 2026-11-17 - an Enhancement: "non-magical and as
// ordinary as a Molotov Cocktail"): a thrown flask burns - fire damage.
// Settings key, on by default.
#ifndef CYD_OIL_BURNS
#define CYD_OIL_BURNS 1
#endif

// Thrown Strength (Tom, 2026-11-27 - an Enhancement: the AD&D 1E books give a
// thrown weapon no Strength, DMG p.64): a hurled weapon adds Strength's damage
// bonus - darts and javelins, and a dagger, hand axe or spear thrown. Settings
// key, on by default.
#ifndef CYD_THROWN_STRENGTH
#define CYD_THROWN_STRENGTH 1
#endif

// Scroll Bundles (Tom, 2026-11-28 - an Enhancement): Join on a scroll ties the
// character's scrolls into a "Bundle of N Scrolls" (up to 10) in every game,
// as Secret of the Silver Blades does (its own always; engine/bundle.h).
// Settings key, on by default.
#ifndef CYD_SCROLL_BUNDLES
#define CYD_SCROLL_BUNDLES 1
#endif
