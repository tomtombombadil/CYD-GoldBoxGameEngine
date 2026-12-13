# The Character Editor - for front ends

Tom, 2026-11-29: a character editor on the Cheats page, in all three repos (the CYD boards, the
PortMaster port, the Android app). The engine does all of it (`src/game/play_edit.inc`, the
`play::edit_*` calls in `src/game/play.h`); a front end only draws a page over those calls. The
boards' page (`src/ui/viewer.cpp`, "The Character Editor") is one way to lay it out.

## Tom's decisions

- **Limits**: the game's own limits by default; a switch turns them off. "No limits" (Tom, 2026-11-30,
  after the limits tests below) is what the games' own tables cover, with room left under each number's
  storage for what the game adds itself (Aid's hit points, a treasure's coins): stats 3-25, levels to
  the game's last, experience to 2,000,000,000, age ten years under the race's greatest, hit points 225 (a byte's 255
  less a buffer), coins 60,000 (a word's 65,535 less a buffer).
- **No race or class changes.**
- **Where**: only where the other cheats open (`play::edit_ready()`: the exploring or travel menu, a
  party, no fight / camp / shop). The page or its key says to save the game first (the boards'
  key: "Save your game first"; their page's line: "Save your game first: every change acts at
  once. Undo All puts them back.").
- Behind `CYD_CHAR_EDITOR` (features.h) as every comfort / cheat.

## A session

| Call | What it does |
|---|---|
| `edit_ready()` | true when the editor may open (draw its key dimmed otherwise) |
| `edit_begin()` | opens a session: a copy of the party is kept (Undo All) and the game's rule tables are read (~16 KB asked for with `make_room`). False: not here / no memory |
| `edit_end(keep)` | closes it: `true` keeps the changes (Back), `false` puts the copy back. The game screen's party list is drawn again |
| Undo All | `edit_end(false)` then `edit_begin()` again (the boards do this) |

Every change acts on the party at once (nothing is written to the card until the player saves).
Members are the party's, in its order: `0 .. edit_members() - 1`, names by `edit_member_name`.

## Limits

`edit_set_limits(bool game)` / `edit_game_limits()`. Game limits:
- the six stats: what the game's own Modify Character reaches from where the member stands (its routines
  step by step - e.g. a paladin's Charisma 17-18; Strength steps through 18/01 ... 18/00 as Modify's);
- the most hit points: down to what Modify reaches; up to every hit die at its highest - level 1's most
  as the game makes it, then each level the member holds trained with the dice at their highest, the
  Constitution bonus each level (`create::hp_trained_most`; v0.257.1, Tom 2026-11-30: a 5th-level fighter
  with Constitution 18 is held to 70, not Modify's new-character 54). **Since v0.275.7 the rulebook's figure alone**
  (`create::hp_rule_most`, Tom 2026-12-12): each class's dice at their highest with its Constitution bonus a level
  (two dice at 1st level for a ranger and a monk only), fixed points past the last hit die, the classes' totals
  added, then divided once by the classes held - an 18-Constitution F6 / M7 / T7 is (84 + 42 + 56) / 3 = 60 (the
  game's training: 55, its per-level fractions), an 18-Constitution 8th-level cleric 8 x (8 + 2) = 80 (the game's
  training: 90 - Secret gives a cleric two dice at 1st level). A value already past it stays reachable;
- `EditField.can_up` / `can_down`: whether a step changes it - with game limits Strength's 18/xx steps while its
  value stays 18 (v0.275.6: the front ends' + went by value < hi and stayed dark). A game step counts only when the
  shown bytes move - the stat's own value, Strength's 18/xx (0x1D) - v0.275.7: Modify writes the in-use bytes too,
  so a member whose in-use Strength was apart from its own (a spell, an item) had its + lit at its top (Tom:
  Demeltina at 18/50); a call that only brings the in-use value into line is followed by a second;
- an item's magic bonus (`bonus`): weapons, arrows / quarrels, armour, shields and anything whose bonus is its
  armour class - rings / cloaks of protection (v0.275.6), whose saving-throw byte 0x33 follows the plus when it
  equalled it;
- the spells by class, then level; `edit_spell_heading` gives "Level n" where a level starts (a class's name too
  when the list mixes classes - v0.275.6);
- levels 1 .. the game's last level; experience up to the most the member's classes' tables ask;
- hit points 0 .. the most; coins 0-60,000; age to ten years under the race's greatest (where the game
  has one - a fight's ageing mustn't take them; else 0-60,000); condition the game's words.

No limits: stats 3-25 and Strength 18/xx a field of its own (`Strength 18/xx`, 0-100); levels 1 .. the
game's last; experience 0-2,000,000,000; most hit points 0-225; coins 0-60,000; age as above. A value
already past a bound (a save made elsewhere) stays: the bound widens to it.

## Fields (`edit_fields`, `edit_field`, `edit_step`, `edit_set`)

In order: Strength, Intelligence, Wisdom, Dexterity, Constitution, Charisma, (Strength 18/xx with no
limits), Hit Points, Most Hit Points, Experience, each held class's level ("Fighter Level" ...;
Krynn's "Knight Level"), the coins the game has (its own names: Copper ... Platinum, Gems, Jewelry;
Krynn's Steel / Bronze ...), Age, Condition.

`EditField`: `label`, `shown` (the value as the game shows it: "18/50", "1,250,000", "Okay"),
`value`, `lo`, `hi`, `kind` (`Number` or `Choice` - Condition: step through its words with
`edit_step`), `big` (1: a typed number is the easy way - experience, coins).

- `edit_step(m, f, -1 / +1)`: one step; false at a bound.
- `edit_set(m, f, v)`: a typed value, held to `lo .. hi` (with game limits stats and the most hit
  points are reached by the game's steps). Read the field again to show what it became.
- `edit_set_name(m, name)`: 15 letters at most.
- `edit_choice_word(m, f, v, out, cap)`: a `Choice` field's word for value `v` (`lo .. hi`), the member
  untouched - a front end's list of the words to pick from (the Android app's drop-down).

The field numbers change when the limits change (18/xx) or a level appears - read them again after
any change.

## Effects (`edit_effects`, `edit_effect_name`, `edit_effect_remove`)

Only the effects the game names (its Effects screen's: spells, curses, diseases ...). The unnamed
ones (a race's or an item's own workings) aren't listed and stay. `k` numbers this list.

## Items

- `edit_items(m)`, `edit_item(m, k, EditItem&)`: `name`, `readied`, `cursed`, `unknown` (not
  identified), `count`, `pile` (a count of 1 or more: the games' piles - arrows, potions; 0 is a single
  item that never piles), `bonus` (a weapon, a shield or armour), `plus` (its magic bonus).
- `edit_item_act(m, k, act, why, cap)`: `Ready` (toggles; game limits: the game's own checks -
  class, hands, the slot's other item, a cursed one stays readied; `why` gets the game's words
  when it refuses), `Remove`, `Identify`, `Uncurse`, `More` / `Less` (a pile's count, 1 - 255; refused on a
  single item), `PlusUp` / `PlusDown` (v0.249.0, Tom 2026-11-30: the magic bonus a step, the name's plus word
  with it - "Plate Mail" -> "Plate Mail +1"; only to a plus the game's own words name; game limits -5 .. +5,
  none -9 .. +9; Secret's stored names put right).

## The catalogue (Add Item)

Every item record of the player's own game files (the DAX games' ITEMn / MONnITM.DAX - Darkness' and
Treasures' MONnITM as 17-byte rows -, the Darkness-type ITEM0.DAX rows (block 1, never read as records too),
the Dark Queen's ITEM.DAT), each once, by name A-Z (a leading count or plus left out: "10 Arrows +1" among the
A's); a type past the game's table left out. Kept in `_CYD/<folder>/ITEMCAT.BIN` ("ICT3" since 0.273.3 - an
"ICT2" file, with Darkness' / Treasures' / Death Knights' misread items, is made again; a u16
count, 17 bytes an item) - ~20 KB of the game's files read, ~5 KB of memory, a moment.

- **Made by the card scan, never on demand** (Tom, 2026-11-29: everything made from a game's files is
  made once, by the scan): `play::prepare_game(data_dir, game, cache_dir, &made)` with no game open,
  after `prepare_program` - it also makes GOG Secret's save folder and moves the saves beside the
  game files into it. `play::game_prepared(cache_dir)`: the catalogue is there - a card scanned by an
  older version runs `prepare_game` before the game list (the boards' "Preparing Games" step at boot).
  The port: its scan's step for every game found, and its own "made at the first run" check.
  Not made: `edit_catalogue` returns 0 (the boards' page says to rescan).
- `edit_catalogue(magic_only)`: the list (all items, or the magic ones: a plus, a plus against, a
  curse, an effect / spells, oil) - returns its length.
- `edit_catalogue_name(k)`, `edit_catalogue_find(letter)` (the first whose words start with it).
- `edit_catalogue_add(m, k, why, cap)`: given to member m, identified, not readied; false when they
  carry the most items the game allows.

## Spells (`edit_spells`, `edit_spell_name`, `edit_spell_learn`)

`book = true`: the spell book; `false`: the spells they could learn now (training's list: the levels
they have slots for, the spells their classes may use, not known yet). A learnt spell goes into the
book; memorizing stays the game's own (camp).

## What storage-most values do (2026-11-30, Tom: "see if it works in View and in 3D mode walking around, and in a battle")

(The experiment that set today's No Limits - before it, no limits meant each value's storage.)

`tools/devkit/edit_limits.sh`: every member of save A set to each number's storage most (stats and 18/xx 255,
hit points 255, levels 255, experience 2,147,483,647, coins 65,535), a spell learnt, a magic item added and
readied, saved, loaded again - in the engine (sanitizer builds) View, a walk, the start's scripted fight and 8
random fights (the fuzzer's rule checks), all nine games; in the originals (DOSBox) the same saves loaded.
- **The engine**: no crash or memory fault anywhere; every fight ran to its end.
- **Age past the race's greatest age**: the games' own old age takes the member at a fight's end (Secret,
  Darkness, Treasures), and at the greatest age a fight's ageing (Haste) took two members - so Age stops ten years under it.
- **Experience at the most**: the originals add a fight's award and the number wraps negative (Gateway's View:
  "-2147483...", DOSBox); the engine now holds awards at 2,147,483,647 (party::exp_plus; SPEC 12).
- **Levels / stats past the games' tables** (they cover stats 3-25 and the game's last level): the originals
  read past their tables - Curse's View prints no level, Knights' "LEVEL 0", Curse's movement 12 where the
  engine says 3; in Secret both the original and the engine lost the first fight (the saves past the table
  failed - "the party has been destroyed"). Playable, but the numbers mean nothing there.
- Loaded and walked / fought in the originals: PoolRad, Curse, Gateway fought and won; Secret fought (lost, as
  the engine); Knights, Queen, Darkness, Treasures loaded and walked (no fight reached by the script).
  Champions: the test's save (made by moving the party to another block) didn't load in the original -
  the test's move, not the editor.

## Checks

`tools/devkit/edit_all.sh` runs the playsim's `EDITTEST` on save A of every game (fields with their
bounds both ways, steps, sets, the catalogue, an item added and readied, the spells, a save B).
2026-11-29 (v0.243.0): every game's save B so edited (Intelligence 18, most hit points 60,
experience 30,000, the name EDITED, a magic item added) loaded in the original under DOSBox - the
character screen checked (values and the item) in PoolRad, Curse, Secret, Champions, Knights and
Queen, the party list (name, hit points) in Darkness, Gateway and Treasures. Darkness's own saves
needed a fix for it (the .PTY's word after the look was 1, the original's 0 - "Unable to load 1
from 8x8d0" on every engine save until v0.243.0).
