// What the engine knows about each game's program (START.EXE / GAME.EXE):
// which release it is and where in the unpacked program the few tables the
// engine reads from it sit. Only sizes and addresses live here - the
// tables themselves are always read from the player's own copy (bring your
// own game).
//
// Plain C++ (no Arduino), host-tested in tools/host_tests/test_dax.cpp.
//
// Addresses are offsets in the program's data segment (DS); data_base is
// where DS:0 lies in the unpacked program. A program is recognised by its
// file size and unpacked size together; other releases need their own
// entry (the engine says "a version this engine doesn't know yet").
#pragma once

#include <cstdint>

#include "classes.h"
#include "rules.h"
#include "spells.h"
#include "combat.h"
#include "ecl.h"
#include "games.h"
#include "treasure.h"
#include "overland.h"
#include "sound.h"

namespace profile {

// The screen frame's tile layout tables (see layout.h). Each is one byte a
// cell: the frame tile to draw there.
struct FrameTables {
    uint16_t top;            // row 0, 40 cells
    uint16_t bar;            // a full-width bar between areas, 40 cells
    uint16_t bottom;         // row 23, 40 cells
    uint16_t left;           // column 0, rows 0-23
    uint16_t right;          // column 39, rows 0-23
    uint16_t view_split;     // column 16, rows 0-16 (exploring)
    uint16_t view_top;       // the 3D view's own frame: row 2, cols 2-14 (indexed by column)
    uint16_t view_bottom;    //   row 14, cols 2-14
    uint16_t view_left;      //   col 2, rows 2-14 (indexed by row)
    uint16_t view_right;     //   col 14, rows 2-14
    uint16_t combat_left;    // combat: column 0, rows 0-22
    uint16_t combat_split;   //   column 22, rows 0-22
    uint16_t combat_right;   //   column 39, rows 0-22
    uint16_t char_split = 0; // Gateway's View Character: column 19, rows 8-20 (at + row; 0: none)
    // Death Knights' View Character: columns 0 / 39, rows 1-22 (at + row; 0: none)
    uint16_t char_left = 0, char_right = 0;
};

// One step of the title sequence: a TITLE.DAX picture at a cell position,
// or (block 0) the credits screen; then a wait (a tap skips it).
struct TitleStep {
    uint8_t  block;          // 0 = credits
    uint8_t  row, col;       // where the picture's top left goes, in cells
    bool     clear;          // clear the screen first
    uint16_t wait_ms;        // 0 = go straight on
    uint8_t  sound;          // a sound effect as it shows (0 = none)
};

// One step of a picture show (the Dark Queen's ending - DQK.EXE 0x3878B,
// tools/devkit/oracles/qfinal.py): 'L' the library's entry v, 'F' its
// part 1 (the background) then part v when v > 0, 'W' a wait of v x 0.36 s
// (the frame shown; a key ends the wait)
struct ShowStep {
    char   op;
    int8_t v;
};

// A table of names in the program: Pascal strings, each in a fixed-size
// slot (class, race, alignment ... names)
struct NameTable {
    uint32_t at;                   // program image offset
    uint8_t  stride, count;
};

// A character's items menu and what its choices say (GAME.OVR offsets of
// Pascal strings), in this order
enum ItemWord {
    kUse, kTrade, kDrop, kHalve, kJoin, kSell, kId,          // " Use" ... " Id" (after "Ready")
    kMustUnready, kMustReady, kCantHalve,                    // "Must be unreadied" ...
    kYour, kGoneForever, kDropIt,                            // "Your " + item + " " + "will be gone forever", "Drop It? "
    kTradeWhom,                                              // "Trade with Whom?"
    kGiveYou, kGoldFor, kDeal, kSold, kOverloadPool,         // the shop's Sell
    kIdentify, kNothingNew, kSortOf, kNoMoney,               // the shop's Id
    kSelect,                                                 // "Select" (picking a character)
    kDeposit,                                                // Secret's " Deposit" (its vault: in Drop's place)
    kItemWords
};

// The shop's and temple's other words (GAME.OVR offsets of Pascal strings),
// in this order
enum ShopWord {
    kHealMenuMoney, kHealMenu, kHelpYou, kHealExit,             // the temple's menus, ", how can we help you?"
    kCureName,                                                  // 10 names in rules::Cure order
    kCastAnyway = kCureName + 10, kOnlyCost, kGoldPieces, kPayFor, kNotEnough, kCured,
    kNotBlind, kNotDiseased, kNotDead, kNotPoisoned, kNotCursed, kNotStoned,
    kPriestSays, kPriestRetrieve, kShopSays, kShopRetrieve,     // leaving coins on the counter
    kCollection, kGemsKey, kJewelryKey, kExitKey, kAppraisePrompt, kGemValued, kGp, kSellKey, kSellKeep, kYouCan,
    kJewelValued, kNoGems, kGemWord, kGemsWord, kJewelWord, kJewelsWord,   // Appraise
    kCoinType, kSelectWord, kHowMuch, kWillTake, kOverPool,     // Take
    kTrainConscious, kTrainCost, kTrainClass, kTrainExp,        // a training hall (Train Character)
    kWillBecome, kALevel, kAndALevel, kWishTrain, kCongrats,
    // Secret's temple (free; each cure says what it did - secret_facts_2.md 17)
    kTCanSee, kTIsHealed, kTMustRaise, kTStonemason, kTNotHere, kTNoNeed, kTFullyHealed,
    kTCantRaise, kTResurrected, kTNoLongerPoisoned, kTCurseLifted, kTTurnedFlesh,
    // Pools of Darkness (facts_shops.md 2): the shop's menu as one string;
    // Buy's "Personal funds:" / "Pooled funds:  ", " buys " / " buys a ",
    // "OverLoaded"; Sell's "Will you sell " "it? " "them? " "Your "
    // " is worthless to me." "Shall I dispose of it for you? " " are
    // worthless." "Would you like to discard them? " "I will give it to one
    // of my sons." "Very well.  I'll take them."; Appraise's " platinum.",
    // "gems : ", "jewelry : ", "Gems Jewelry Exit", "Sell Keep"; Take's "How
    // many " and its coin words ("Platinum ", "Gems ", "Jewelry ")
    kDkShopMenu, kDkPersonal, kDkPooled, kDkBuys, kDkBuysA, kDkOverLoaded,
    kDkWillSell, kDkIt, kDkThem, kDkYour, kDkWorthless, kDkDispose, kDkAreWorthless, kDkDiscard, kDkSons,
    kDkTakeThem,
    kDkPlatinumDot, kDkGemsCount, kDkJewelryCount, kDkAppraiseMenu, kDkSellKeep, kDkHowMany, kDkCoinWord,
    // ... its temple (facts_shops.md 3): "Heal View Repair Exit", "Heal", "is
    // beyond our help", "has no lost levels.", "is raised", "is healed"
    kDkTempleMenu = kDkCoinWord + 3, kDkHeal, kDkBeyond, kDkNoLostLevels, kDkRaised, kDkHealed,
    // ... its treasure (facts_shops.md 4): "View Take Pool Share Detect
    // Exit", "Take: " "Money Items Exit", the list's "Take", "there is still
    // treasure left. " "do you want to go back and claim it?"; its vault:
    // "View Take Pool Money Items Exit"
    kDkTreasureMenu, kDkTakeColon, kDkMoneyItems, kDkTakeKey, kDkStillTreasure, kDkClaimIt, kDkVaultMenu,
    kShopWords
};

// Spells and resting: GAME.OVR offsets of Pascal strings, in this order
enum MagicWord {
    kSpellsWord, kInMemory, kInGrimoire, kToMemorize, kChooseSpell, kMemorizeKey,   // "Spells " ... "Memorize"
    kMemorizeThese, kMemorizeThese2, kCanMemorize,              // "Memorize These Spells? ", "can memorize:"
    kClericSpells, kDruidSpells, kMuSpells,                     // "    Cleric Spells:" ...
    kCannotMemorize, kNoCondition, kMemorizeSpells,             // "cannot memorize any spells", "is in no condition to ", ...
    kRestTime, kRestMenu, kStopResting, kHealedAll, kHasMemorized, kInterrupted,
    kBonusSpells,                                               // the Krynn games' "Bonus      :" (the moon's extras)
    kSpellsKeep,                                                // Death Knights' "spells OK? " answers: "Keep" (+ Exit)
    kSpecialSpells,                                             // Champions' / Death Knights' "   Special :" (101-107)
    kMagicWords
};

// Casting in camp and the effects list (GAME.OVR offsets of Pascal strings),
// in this order
enum CastWord {
    kCastAny, kNoSpells, kCastKey, kCasts, kCantCastHere, kLoseIt, kCastOnWhom,   // "cast any spells" ... "Cast Spell on whom"
    kFullyHealed, kPartlyHealed, kIsCured, kIsUnaffected, kCanSee, kUnpoisoned,  // what a spell did
    kRaised, kUncursed, kItemUncursed, kNoEffects,                               // ... " <No Spell Effects>"
    kScribeKey, kOnScrolls, kToScribe, kNoCopyable, kAlreadyKnow, kAlreadyScribing,   // Scribe: "Scribe" ...
    kCannotScribe, kScribeThese, kScribeThese2, kScribeAny, kHasScribed,           // ... "has scribed"
    kToChoose, kLearnKey,                                                         // training's "to Choose", "Learn"
    kThatItem, kCombatOnly, kUseIt,                                               // "That Item", "is a combat-only item...", "Use it? "
    kUsesItem, kItemColon, kOops, kOnScroll,                                      // "uses an item", "Item:", "oops!", "on Scroll"
    kMiscasts,                                                                    // "miscasts" (the Robe of Vermin)
    kInBundle,                                                                    // "in Bundle" (Secret's scroll bundles)
    kCastWords
};

// The camp's Alter (GAME.OVR offsets of Pascal strings), in this order
enum AlterWord {
    kAlterPrompt, kPartyOrder, kHasBeenSelected,                 // "Alter: ", "Party Order: ", "has been selected"
    kSpeedIs, kSpeedRange, kFaster, kSlower, kSpeedExit, kSpeedPrompt,   // "Game Speed = " ... "Game Speed:"
    kWillBeGone, kDropFromParty, kQuitToDos, kBidsFarewell, kDumped, kRelief,
    kPicsOn, kAnimOn, kAnimOff, kPicsOff, kPicsExit,             // Pics: "Pics on  " ... "Exit"
    kCampQuitToDos,                                              // Pool: the camp save's "Quit TO DOS " (0: kQuitToDos)
    kNotSavedQuit,                                               // Darkness, Gateway: the party menu's "game not saved. quit anyway? "
    kPmQuitToDos,                                                // Darkness, Gateway: the party menu Exit's "Quit to DOS "
    kAlterWords
};

// The icon editor's words (GAME.OVR), in this order
enum IconWord { kIconOld, kIconReadyAction, kIconNew, kIconSmall, kIconLarge, kIconHair, kIconFace, kIconOk, kIconWords };

// Combat's words (GAME.OVR offsets of Pascal strings), in this order
enum FightWord {
    kBattleBegins, kFMove, kFViewAim, kFUse, kFCast, kFTurn, kFQuickDone,          // "A battle begins...", the menu
    kMoveLeft, kFleeAsk, kCantGo, kNotWithWeapon,                                  // "Move/Attack, Move Left = " ...
    kRangeIs, kFTarget, kNextPrevManual, kCenterExit, kAimPrompt,                  // "Range = " ... "Aim:"
    kFGuard, kDelayQuit, kFBandage, kSpeedExitW, kGuarding, kGameSpeed, kSpeedClose, kFSlower, kFFaster, kFExit,
    kBackstabs, kSlays, kAttacksW, kFromBehind, kCruelBlow, kHittingFor, kPointW, kPointsW, kOfDamage, kMisses,
    kLostSpell, kGoesDown, kIsDying, kIsKilled,
    kTeammateDying, kContinueBattle, kGotAway, kEscapeBlocked, kAttackAlly, kFleesPanic, kForcedFlee, kSurrenders,
    kBandaged, kSweeps, kHitpoints, kAcW, kHelpless,
    kHasFled, kLostFight, kHasWon, kFoundTreasure, kEachReceives, kExpPoints, kPressEnter, kRejoice, kPressAnyKey,
    kTakeColon, kMoneyItems, kViewPoolExit, kExitSp, kDetectExit, kViewTakePoolShare, kViewTakePool,
    kTreasureLeft, kClaimTreasure, kItemsColon, kTakeW,
    kTakes, kPointsOfDamage, kTakes1, kFromFire, kFromCold, kFromElec, kFromAcid, kFromMagic, kGoesDownS,
    kIsUnaffectedS, kCastsASpell, kSpellColon, kBeginsCasting, kCampOnly, kTurnsUndead, kIsTurned, kIsDestroyed,
    kNothingHappens, kAlreadyTargeted, kAbortSpell, kSpellAborted,               // ... "Abort Spell? ", "Spell Aborted"
    kNoxiousCloud, kAirClears, kPoisonCloud, kIsPoisoned, kIsCoughing,            // "Creates a noxious cloud" ...
    kIsSilenced, kFightingSnakes,                                                // a turn's start: "is silenced" ...
    // The monsters' specials: "engulfs ", "hugs ", "Avoids it", "is Paralyzed", "is paralyzed", "Suffocates",
    // the beholder's rays and their results, the gaze, spit, breath, thrown lightning, a troll getting up
    kEngulfs, kHugs, kAvoidsIt, kIsParalyzedC, kIsParalyzedL, kSuffocates,
    kRayDisint, kIsDisint, kRayStone, kIsStonedR, kRayDeath, kWoundsYou,
    kGazes, kReflects, kIsStonedG, kSpitsAcid, kSpitsMisses, kBreathesAcid, kBreathesFire, kBreathesFireH,
    kThrowsLightning, kStandsUp, kGetsBackUp,
    // Confusion's turns, Dispel Evil's blow, the fire shield ("flame type: ", "Hot Cold", "Abort spell? ", "Yes No")
    kIsConfusedT, kRunsAway, kGoesBerserk, kIsEnraged, kIsDispelled, kResistsDispel, kGetsZapped,
    kFlameType, kHotCold, kAbortSpellQ, kYesNoF,
    kGainsItem, kCollapses, kDiesFromPoison,                                     // "Gains an item" ...
    kIsAffectedW,                                                                // Detect's "is affected"
    kLostImage,                                                                  // Mirror Image: "lost an image"
    kIsWeakened, kAges,                                                          // the disease's "is weakened", Haste's "ages"
    kGoesBerzerk,                                                                // the Berserker's "goes berzerk"
    // Pool's monsters: "is drained ", "a level", " levels", "is dead forever", "is Diseased",
    // "Sucks some Blood", "is held fast", "Rakes...", "Gazes...", "is charmed", "Breathes!",
    // "Turns gaseous and escapes", "is paralyzed with fear", "is weakened by fear", "Rots...",
    // "Dies rots away"
    kIsDrained, kDrainLevel, kNLevels, kDeadForever, kIsDiseased, kSucksBlood, kHeldFast, kRakes, kGazesCharm,
    kIsCharmedG, kBreathesB, kGaseous, kFearParalyzed, kFearWeakened, kRotsW, kRotsAway,
    kDodge1, kDodge2,                                                            // Pool: "BUGBEAR", "GNOLL" (gnomes -4)
    kFoundTreasure2,                                                             // Secret: "treasure!" after "The party has found "
    kBreathesCold, kSwallowed, kStaresBlankly,                                   // Secret: "breathes cold", "is swallowed whole",
                                                                                 // "stares blankly"
    kBlastDelay, kSetsBlast, kBlastGoesOff,                                      // Secret's Delayed Blast Fireball: "Blast Delay in
                                                                                 // segments (1-50)? " ... "... goes off"
    kBelches, kDigested,                                                         // Secret's remorhaz after a swallow: "belches in
                                                                                 // satisfaction", "is digested instantly"
    kFMenuDk,                                                                    // Darkness: the menu on two rows ("Move Aim Use Cast
                                                                                 // Turn Guard Quick@Delay Bandage View Speed End")
    kBreathesPoison, kBreathesLightning,                                         // Darkness: "breathes poison", "breathes lightning"
    // Darkness's Aim and Speed (the fights' rules facts R15): one string
    // each, the words not offered left out - "Next Prev Manual Target
    // Center Exit", Manual's "Target Exit" with "(use cursor keys) ", the
    // range's "  " after its number; "game speed: " "(" n ") " "Faster
    // Slower Exit"
    kAimDk, kAimManualDk, kManualPromptDk, kRangeEndDk, kSpeedOpenDk, kSpeedWordsDk,
    // Darkness's monsters (the fights' rules facts R14): "is terrified" (dragon
    // fear), "is beheaded" (vorpal), "is slain" (a blessed bolt), the
    // paralysing gaze's "gazes...", the beholder's "is Stoned"
    kTerrifiedDk, kBeheadedDk, kSlainBoltDk, kParaGazeDk, kRayStonedDk,
    // Darkness's level drain (its ovr 0x1CF3B): "collapses from drainning"
    // ("gets drained" / "dies from drainning" are kIsDrained / kDeadForever)
    kCollapsesDrainDk,
    // Gateway's monsters: "drains blood from " / "constricts " (the victim's
    // name after), "regenerates", "Falls dead"
    kDrainsBloodGw, kConstrictsGw, kRegeneratesGw, kFallsDeadGw,
    // The arena's results (Curse / Pool; duel_word): "You have lost the duel."
    // (Curse: its "You have lost the fight."), "You have won the duel.",
    // "The duelist receives "
    kDuelLost, kDuelWon, kDuelistReceives,
    // Pool: an NPC's " takes and hides his share." (duel_word too; ovr6 +0x12E8)
    kNpcShare,
    // The Dark Queen's fall after a damage text (DQK.EXE res 0x8F04): "%s and
    // is Dying" round its "Goes Down" (kGoesDownS)
    kGoesDownDyingQ,
    // The Dark Queen under water: "That has no effect underwater!"
    kNoEffectWaterQ,
    kCantWaterQ,            // "Can't use that underwater"
    kWaterClearsGw,         // Gateway under water: "The water clears a little..." (GAME.OVR 0x129B6)
    kBreathesSteam,         // the Dark Queen's 0xCC: "breathes steam" (DQK.EXE 0x5466F)
    kEmitsStench,           // "emits an evil stench" (Champions GAME.OVR 0x13726, the Queen DS 0x41FF)
    kStenchAffected,        // "is affected" (Champions 0x1373B) / "Affected" (the Queen DS 0x41F6)
    kGrabbed,               // Treasures' yetis: "has been grabbed" (GAME.OVR 0x25181)
    kSqueezing,             // ... "is squeezing " + the name (0x25192)
    kReleased,              // ... "is released" (0x25175)
    kBreathesIce,           // Treasures' ice hound: "Breathes Ice" (0x2563C)
    kSpine, kSpineMisses,   // Treasures' manticore: "Throws a Spine" (0x248AE), "... and Misses" (0x248BD)
    kReflectsSpell,         // Death Knights' death knights: "reflects the spell" (DS 0x1F06)
    kParaPoisonQ,           // the Dark Queen's "paralyzed by poison" (DS 0x830E)
    kCrippledQ,             // ... "is crippled by venom." (DS 0x85E2)
    kGreenFire,             // ... "is turning to green fire!" (DS 0x8590)
    kGreenFireDies,         // ... "is engulfed by green fire!" (DS 0x8575)
    kSquirtedQ,             // ... "is squirted by anemone's acid!" (DS 0x863D)
    kGorgonBreathes,        // ... "breathes" (DS 0x8548)
    kGorgonStoned,          // ... "is petrified by the gorgon's breath" (DS 0x8551)
    kFlashesRay,            // ... "flashes ray" (DS 0x85AA)
    kRayGone,               // ... "is disintegrated" (DS 0x85B6)
    kEyeGazes,              // ... "gazes" (DS 0x8606)
    kEyeStunned,            // ... "is stunned by the Eye of the Deep's ..." (DS 0x860C)
    kSmashesCrystal,        // Treasures' villains: "smashes a crystal" (GAME.OVR 0x23CCC)
    kFrightened,            // Treasures' yetis: "is frightened." (GAME.OVR 0x254C2)
    kCrushed, kCrushing,    // ... its kampfult: "is being crushed" (0x24AC0), "is crushing " (0x24ADD)
    kSlows, kToStone,       // ... its stone golem: "slows " (0x24E3C), "returns to stone" (0x24E43)
    kGorgBreathes, kTurnedStone, kChangesForm, kChangesBack,   // ... its gorgimera: "Breathes" (0x25009), "is turned to stone" (0x25012)
    kFightWords
};

// A word made of two (Secret: "is " + an effect's name - "is Blessed";
// either part GAME.OVR or text::kInProgram); a word's offset
// text::kJoined | i is the profile's joined[i]
struct JoinedWord {
    uint32_t first, second;
};

// An effect's name in the effects list (Display): a GAME.OVR string
struct EffectName {
    uint8_t  type;
    uint32_t at;
};

// The Dark Queen's import maps' code (Profile::variant.q_import; qimport.h)
struct QImport { uint32_t base = 0, lo = 0, hi = 0; uint16_t words = 0, effects = 0, spells = 0; };

struct Profile {
    games::Game  game;
    const char*  release;        // shown to the player, e.g. "GOG"
    const char*  program;        // file name in the game folder
    uint32_t     program_size;   // bytes on disk
    uint32_t     image_size;     // unpacked bytes
    uint32_t     data_base;      // DS:0 in the unpacked program
    FrameTables  frame;
    const char*  tiles_file;     // the 8x8 tiles the frame is made of
    uint8_t      tiles_block;

    // Strings in the program: "Press any key to continue" (text windows)
    uint32_t     press_any_key;  // image offset of the Pascal string

    // The title sequence
    const char*      title_file;
    const TitleStep* title;
    int              title_steps;
    // After it, the version line and its menu ("Play Demo"): Pascal
    // strings in the program image (0 = none)
    uint32_t         title_version, title_menu;

    // GAME.OVR (the overlay file): the credits screen's print calls
    const char*  overlay;
    uint32_t     overlay_size;
    uint32_t     credits_at;     // first print call
    uint32_t     credits_base;   // its code segment's start in the file
    uint8_t      credits_bars[2];   // rows of the frame's bars on that screen

    // 3D areas: files GEOn / WALLDEFn / 8X8Dn / ECLn.DAX for areas
    // first_area .. last_area; the common wall tiles; the horizon picture
    uint8_t      first_area, last_area;
    uint8_t      common_tiles_block;   // in 8X8D1.DAX
    const char*  sky_file;
    uint8_t      horizon_block;
    const ecl::OpSet* ecl_ops;         // the script's opcodes (nullptr: unknown)

    // Scripts and the 3D view while playing
    uint16_t     sky_colours;          // DS offset of the 16 sky colours (area words
                                       // 0x4BFD / 0x4BFE pick one)
    uint8_t      start_area, start_script;   // a new game: ECL<area> block <script>

    // The wilderness map (a big picture): a blinking square marks the
    // party's place while the game waits for the player
    struct {
        uint8_t  bigpic;               // its BIGPIC block (0: no wilderness map)
        uint16_t city_var;             // script word holding the place's number
        uint16_t xs, ys;               // DS offsets of the places' columns / rows (8-px cells)
        uint8_t  count;                // places in those tables
        uint8_t  hide_pic;             // no square after this event picture was shown
    } wild;

    // The party menu (the games' first screen: Create New Character ...
    // Load Saved Game ... BEGIN Adventuring) and the party list
    struct {
        uint32_t items;                // program image offset of the menu table: `count`
        uint8_t  count, stride;        //   entries of a Pascal string[40] + an "on" byte
        uint32_t choose;               // GAME.OVR offsets of Pascal strings: "Choose a function "
        uint32_t load_which;           //   "Load Which Game: "
        uint32_t name, ac_hp;          //   the party list's headings "Name", "AC  HP"
        const char* cfg;               // the configuration file naming the save folder
        uint32_t save_which, slots;    // GAME.OVR: "Save Which Game: ", "A B C D E F G H I J"
        uint32_t saving;               //   "Saving...Please Wait"
        uint32_t camp_menu;            // program image: "Save View Magic Rest Alter Fix Exit"
        uint32_t camp, makes_camp;     // GAME.OVR: "Camp:", "The party makes camp..."
        // Add / Remove / Drop (GAME.OVR): "Add from where? ", "Curse Pool Hillsfar Exit",
        // "Add a character: ", "Add ", "* ", the party rules' three messages,
        // "Overwrite ", "? ", "Drop ", " forever? ", "Are you sure? ", "You dump ",
        // " out back.", " bids you farewell.", " breathes a sigh of relief.", "Yes No"
        uint32_t add_from, add_sources, add_prompt, add, added, paladin_evil, rangers, no_evil,
                 overwrite, qmark, drop, forever, sure, dump, out_back, farewell, relief, yes_no;
        // Modify Character (GAME.OVR): " can't be modified.", "Modify: ", "Keep Exit"
        uint32_t cant_modify, modify, keep_exit;
        // Pool characters from a saved game: "from saved game " (GAME.OVR)
        uint32_t from_saved;
        // Remove -> "Overwrite NAME? " -> No: "New file name: " (GAME.OVR; curse_finish_facts.md 6)
        uint32_t new_file;
        // Darkness: Load asks "Load from where? " "Pools Secret Exit" first (0: no question)
        uint32_t load_from = 0, load_sources = 0;
        // Gateway: the party menu's functions for a member ask "Pick
        // Character " "Select Exit" first (GAME.OVR; 0: the selected one);
        // training's "Who pays 1000 gp " (0: the trainee pays)
        uint32_t pick = 0, pick_menu = 0, who_pays = 0;
        // Treasures: training costs train_pt platinum a class trained - "Pay " N
        // " platinum for training? " (Yes first), then, when the trainee hasn't N,
        // "Who pays " N " pt? " over the party (GAME.OVR 0x1E499 / 0x1E5A0 /
        // 0x1E5C9; 0: no such cost)
        uint32_t pay_train = 0, pay_train2 = 0, who_pays2 = 0;
        uint16_t train_pt = 0;
        // Dark Queen: the party menu's entries as words (C strings -
        // text::kCString) in the engine's list order, instead of `items`
        const uint32_t* words = nullptr;
        uint8_t n_words = 0;
        // Dark Queen: the camp's Load - "Game not saved. Load anyway? "
        // unless saved in this camp, then the party menu's Load with the
        // party gone (0: no Load in the camp)
        uint32_t camp_load_anyway = 0;
        // The Dark Queen's Delete Character (DOSBox, 2026-11-14): the saved characters
        // not in the party listed under "delete a character: " with "Delete Exit",
        // "Delete %s forever? " Yes No, "Are you sure? "; none: "No characters to delete."
        uint32_t del_prompt = 0, del_menu = 0, del_ask = 0, del_none = 0;
    } party;

    // View Character: name tables in the program and the screen's words
    // in GAME.OVR
    struct {
        NameTable cls, race, alignment, sex, money, health;
        // GAME.OVR offsets of Pascal strings
        uint32_t npc, age, stats, level, exp, status, ac, hp, thac0, damage,
                 encumbrance, movement, exit;
        uint8_t  stats_stride;         // "STR ", "INT " ... one after another
    } view;

    // Items: the name words (word 1 first) in the program, the item type
    // table file, and item types the rules treat specially
    struct {
        NameTable   words;
        const char* types_file;
        uint8_t     arrow, quarrel, dart, flask;   // missiles, flask of oil (names)
        uint8_t     keep1, keep2;                  // name words that keep a missile's name singular
        uint8_t     elf_bonus[10];                 // +1 to hit for elves (bows, short / long sword)
        uint32_t    buy_items, buy;                // GAME.OVR: "Items: " (the shop's list), "Buy"
        uint32_t    list_next, list_prev, list_exit;   //   a list's " Next", " Prev", " Exit"
        uint32_t    shop_menu, shop_menu_money;    //   "Buy View Pool Appraise Exit" / with Take, Share
        uint32_t    no_money;                      //   "Not enough Money."
        uint32_t    overloaded;                    //   "Overloaded"
        // A character's items: "Items", "Ready Item", "Ready", " Yes  ", " No   ",
        // "It's Cursed", "Wrong Class", "already using ", "Your hands are full!",
        // "'s"; View Character's "Weapon", "Armor"
        uint32_t    title, heading, ready, yes, no, cursed, wrong_class, already, hands_full, plural_s,
                    weapon, armour;
        // The effects the stats are worked out with: Strength, the giant
        // strength potion's, Enlarge, Friends, Feeblemind, Constitution 20+'s healing
        uint8_t     stat_fx[6];
        uint8_t     hammer[4];                     // Spiritual Hammer: its effect, the item type, its two words
        uint8_t     detect[4];                     // Detect Magic: its effect, the spells that give it (treasure's Detect)
        uint8_t     berserk = 0;                   // the berserk effect an item gives (the Berserker sword)
        // What readied items' codes (byte 0x3E 0x80 + code) do in this game
        // (nullptr: Curse's), their effects' data (Curse 0xFF, Pool 12), the
        // Spiritual Hammer's code (Curse 0xA0, Pool 0x89)
        const items::Passive* passive = nullptr;
        uint8_t     effect_data = 0xFF, hammer_code = 0xA0;
        // GAME.OVR: "is stronger" (Pool's Ogre Power), "Must have Giant Strength" (Pool's boulder)
        uint32_t    stronger = 0, need_giant = 0;
        // Pool's Manual of Bodily Health (rules::manual_clock): reading's and
        // training's effects (0x04, 0x07), "starts to train", "is hardier"
        uint8_t     manual_fx[2] = {};
        uint32_t    manual_words[2] = {};
        // An item the original got wrong, fixed when wanted (items::FlameFix:
        // Pool's Flame Tongue; type 0 - nothing to fix)
        items::FlameFix flame = {};
        // Secret (rules::ItemFacts): the weapons' +1 for every race, the
        // Boots of Speed's effect; armour's +3 movement for magic armour only
        // - every game's own routine (Curse GAME.OVR 0x37920, Secret 0x3839C,
        // Darkness 0x34121, Gateway 0x3EE63, Treasures 0x3DF77, Champions
        // 0x36843, Death Knights 0x32439, the Dark Queen's 0x9DCF test the
        // armour's plus, byte 0x32): false only for a game whose routine
        // gives any armour the +3
        bool        light_magic_armour = true;
        uint8_t     race_weapon[3] = {};           // (rules::ItemFacts)
        uint8_t     speed_fx = 0;
        bool        sell_secret = false;           // a pile's price: Secret's rule (rules::sell_value)
        uint8_t     sell_keep = 0;                 // (Secret: a pile of this type sells for one's price)
        uint8_t     types_head = 2;                // the type file's bytes before row 0 (Darkness 0)
        uint8_t     types_stride = 16;             // a row's bytes (Gateway's ITEMS.1 24: 8 more each)
        // Armour class (rules::ItemFacts): an item type slot whose plus is a
        // bonus of its own - the last one readied counts, none at all with
        // magic armour on - as rings' slot 9 in every game. cloak_slot: the
        // cloaks' 7 in Darkness (GAME.OVR 0x341DC / 0x350E1) and Treasures
        // (0x3E03D / 0x3F000), counted from behind too; belt_slot: Treasures'
        // slot 5 (0x3E053 / 0x3F00A), not counted from behind. 0: none - the
        // plus is summed with the helm's and boots'
        uint8_t     cloak_slot = 0, belt_slot = 0;
        // Darkness: the items screen's menu as one string ("Ready Use Trade
        // Deposit Drop Halve Join Sell Id") - "Ready" and the item words
        // Use ... Id, Deposit taken from it (0: the words above / item_words)
        uint32_t    menu = 0;
        // Darkness's shops (facts_shops.md 1): SHOP n's goods - the range's
        // first and last at DS goods_first + n / goods_last + n, the rows at
        // DS goods_rows + k; a row is rows_file's block 1, 17 bytes a row
        // (1-based); row 0xFF a random magic-user scroll (its spells by the
        // spell table's class byte, DS spell_class + 16 s - 2 a magic-user's)
        uint16_t    goods_first = 0, goods_last = 0, goods_rows = 0, spell_class = 0;
        const char* rows_file = nullptr;
        // ... its temple's cures: their spells' numbers (DS, 11) - names
        // from magic.names (0: none)
        uint16_t    temple_spells = 0;
        // Treasures (treasures_facts.md 3): SHOP n's goods are the n-th run of
        // rows from DS goods_first + 2, each run ended by 0xFF (0 none, 0xFF
        // the random scroll; goods_last / goods_rows unused)
        bool        goods_runs = false;
        // Death Knights: DS goods_last + n is how many (from the first), SHOP's n
        // 1-8 (else 1)
        bool        goods_count = false;
        // Dark Queen: the words are C strings through a table of far pointers
        // (words.at: the table's word 1, 4 bytes a word; the pointers' offsets
        // in the data segment at data_base; words.stride unused)
        bool        words_far = false;
        bool        str_fighter_now = false;       // (rules::ItemFacts::str_fighter_now; with stat_fx)
        // The flask of oil for Flasks of Oil (an Enhancement) when it isn't
        // `flask` - a game whose flask has no name rule of Curse's (Treasures
        // 87 - its shops' "flask of oil"); 0: `flask`
        uint8_t     oil = 0;
        // Secret's scroll bundles (bundle.h; GAME.OVR Pascal strings): "Bundles
        // are limited to " " scrolls.", "There are no similar items to join
        // with.", "That cannot be joined with other items.", "Fool! You must
        // remove them from the bundle first!", " was going to scribe from
        // that scroll", "is it Okay to lose it? ", " was going to scribe from
        // that bundle" (0: the engine's own English, the other games')
        uint32_t    bundle_words[8] = {};
        // A game whose program has bundles but never makes them (the Dark
        // Queen - bundle::configure_own): its words "Bundle of" and "Scroll"
        // (0: none such)
        uint8_t     own_bundle_word = 0, own_scroll_word = 0;
    } items;

    // Character rules (making and training characters): the rule tables in
    // the program's data segment (DS:0 at image offset ds_image), a few
    // facts that are code in the program, and the creation screens' words
    struct {
        uint32_t        ds_image;
        classes::Layout tables;
        uint16_t        hp_count, hp_dice;    // DS: dice at level 1 / sides, 8 classes
        uint16_t        icon_colours;         // DS: the 6 default combat icon colours
        // effect (affect) types given at creation
        uint8_t         con_save, dwarf_orc, giants, gnome_giant, gnome_extra, elf_sleep, halfelf, prot_evil,
                        ranger_giant;
        // spells: a new magic-user's four, silent training's at levels 2-5
        uint8_t         mu_first[4], mu_level2, mu_level3[2], mu_level4, mu_level5;
        // GAME.OVR: "Pick Race", "Pick Gender", "Pick Class", "Pick Alignment", "Select",
        // "Reroll stats? ", "Character name: ", "Save ", "? "
        uint32_t        pick_race, pick_gender, pick_class, pick_alignment, select, reroll, char_name, save_q,
                        qmark;
        // Human Change: a new magic-user's spells; GAME.OVR "Pick New Class", " doesn't qualify.",
        // "Select", " is now a 1st level ", "."
        uint8_t         mu_change[4];
        uint32_t        pick_new, no_qualify, change_select, now_first, dot;
        // Pool (create_facts.md 1): dwarves' and halflings' poison effect;
        // its "Keep this character? " in place of "Reroll stats? " (Yes
        // keeps); the portrait picker's "Head Body Keep" (GAME.OVR) and the
        // HEAD / BODY blocks for heads 1-14 / bodies 1-12 (DS tables); the
        // list of characters made (CHARLIST.TXT, a name a line)
        uint8_t         poison_save;
        bool            keep_question;
        uint32_t        portrait_menu;
        uint16_t        head_blocks, body_blocks;
        const char*     charlist;
        // Secret: silent training's spells by magic-user level (create::Facts)
        const uint8_t (*mu_by_level)[8];
        uint8_t         mu_by_level_from, mu_by_level_n;
        // Darkness: a magic-user's book by its slots (create::Facts); the
        // starting kit's ITEM0 rows - a byte each, kind k's six from DS
        // kit + 6 k + 1 (create::dk_kit), ITEM0.DAX block kit_block
        const uint8_t (*mu_by_slot)[8];
        uint8_t         mu_by_slot_from, mu_by_slot_n, mu_all_levels, mu_all_slot;
        uint16_t        kit;
        uint8_t         kit_block;
        // Gateway: a new character's experience (one class's) and platinum (0: Curse's)
        uint32_t        start_xp = 0;
        uint16_t        platinum = 0;
        // Champions: a kender's fearless effect; DS: a new cleric's spells
        // (from the list's second byte, 0 ends); GAME.OVR "Pick God", DS the
        // gods' names (12 bytes, 0 None)
        uint8_t         kender_fear = 0;
        uint16_t        cleric_first = 0;
        uint32_t        pick_god = 0;
        uint16_t        god_names = 0;
        // Champions: DS the least stats for the Order of the Sword, then the Rose's (6 each)
        uint16_t        knight_mins = 0;
        // Death Knights: a new magic-user's other three spells (with mu_first)
        uint8_t         mu_more[4] = {};
        // Treasures (GAME.OVR 0x1BA04, at a new character's save and Modify's Keep): a magic-user's spells of
        // levels 1 .. mu_choose chosen by the player - four for every three slots of the level (0x1B97A) - and
        // mu_given always known (Darkness gives every spell of those levels instead: mu_all_levels); GAME.OVR
        // " level ", " spells remain" (the list's "4 level 1 spells remain")
        uint8_t         mu_choose = 0, mu_given = 0;
        uint32_t        remain_level = 0, remain_spells = 0;
    } create;

    // Items: Use Trade Drop Halve Join Sell Id and their words (ItemWord order)
    uint32_t item_words[kItemWords];

    // The shop's Take / Appraise, the temple (ShopWord order); the temple's
    // costs and the effects its cures take away; an appraised gem or jewel
    // kept: item type, name word
    uint32_t         shop_words[kShopWords];
    rules::CureFacts cures;
    uint8_t          gem_type, gem_word, jewel_word;

    // Spells: the camp's magic menu ("Cast Memorize Scribe Display Rest
    // Exit") and the level names ("1st Level") and spell names in the
    // program; the words above; script words for encounters while resting
    // (steps between checks, the chance in %)
    struct {
        uint32_t  menu;
        NameTable levels, names;
        uint32_t  words[kMagicWords];
        uint16_t  rest_period, rest_chance;
        // Casting: the words, what each spell does outside combat (spells
        // not listed and meant for fights "can't be cast here"), the
        // effect numbers the spells need
        uint32_t                  cast_words[kCastWords];
        const spells::CampSpell*  camp;
        uint8_t                   n_camp;
        spells::Facts             facts;
        // The effects list: effects named after the first spell (1-56)
        // that gives them, and those with names of their own
        const uint8_t*            spell_named;
        uint8_t                   n_spell_named;
        const EffectName*         named;
        uint8_t                   n_named;
        // Scrolls: the item word "With 1 Spell", Read Magic's effect
        uint8_t                   scroll_one_spell, read_magic;
        // Secret: the level names are "1st".."7th" (levels) and this word
        // after them (" Level", program image; 0: levels are whole names)
        uint32_t                  level_word = 0;
        // Secret: the effects' names, a name an effect number (program
        // image; at = effect 0) - in place of spell_named / named
        NameTable                 effect_names = {};
        // Secret: the confirmations are "Memorize" / "Scribe" + this (" these
        // spells?", program image; 0: the words kMemorizeThese ...)
        uint32_t                  these_spells = 0;
        // Secret: its scrolls by item type (mage's, clerics'), their spell
        // count in name word 1 (0x2F), only the spells the reader could cast
        // shown (magic::Scrolls)
        uint8_t                   scroll_types[2] = {};
        uint8_t                   scroll_count_at = 0x30;
        bool                      scroll_readers = false;
        // Darkness: the effects Display lists - a Pascal set of 32 bytes in
        // GAME.OVR (its Display, ovr 0xEBB1, tests each effect against it;
        // 0: every effect with a name)
        uint32_t                  effects_shown = 0;
        // Gateway: a list's headings are the level, a space, the kind
        // ("Clerical ", "Druidical ", "Magic-User ": program image, 3 names)
        // and this word ("Spells", GAME.OVR) - a heading where the level or
        // the kind changes; "NAME" over "can memorize:" (0: Curse's headings
        // and one line)
        NameTable                 kind_names = {};
        uint32_t                  heading_word = 0;
    } magic;

    // The camp's Alter: its menu ("Order Drop Speed Icon Pics Exit"), the
    // party order's "Select Exit" / "Place Exit" (START.EXE image), the
    // words above
    struct {
        uint32_t menu, select, place;
        uint32_t words[kAlterWords];
        // The icon editor (alter_icon_facts.md 1): its five menus (program
        // image: Parts.., Head Weapon Exit, Weapon Body xxxx.., " Keep
        // Exit", Next Prev Keep Exit) and its words (GAME.OVR)
        uint32_t icon_menu[5];
        uint32_t icon_words[kIconWords];
        // Secret: Level's choices ("Novice Squire Veteran Adept Champion",
        // program image; 0: no Level) - the difficulty, area word 0x4CF4
        uint32_t level_menu = 0;
        // Level's value for the first choice (Secret 0; Darkness 1: its
        // game byte 0x26 holds 1-5)
        uint8_t  level_base = 0;
        // Darkness: Order's and Speed's menus are one word list each ("Select
        // Place Exit", "Faster Slower Exit"; program image, read like `menu`)
        // the program shows some words of (0: select / place, words above)
        uint32_t order_list = 0, speed_list = 0;
        // Darkness: Drop asks "Pick Character " + "Select" first (program
        // image), then the party menu's Drop questions ("Drop NAME forever?",
        // "Are you sure?"), and does nothing with one member (0: Curse's Drop)
        uint32_t pick = 0, pick_menu = 0;
        // The editor's grey squares: this COMSPR block, its first picture
        // under both poses (0: block 25 and its + 0x80; Darkness 15)
        uint8_t  icon_box = 0;
        // Darkness: the editor's colour-part and size menus are whole lists
        // ("Weapon Body Hair Face Shield Arm Leg Exit", "Small Large Keep
        // Exit") a word is left out of (Face / Hair, the size the icon has)
        bool     icon_lists = false;
        // Darkness's menus keep the highlight's place from the menu before
        // (its menu routine's DS 0xAAE5), and "is this icon ok?" starts on Yes
        bool     kept_highlight = false;
    } alter;

    // Combat: the program's tables, the words, the effects that end with
    // a fight
    struct {
        combat::TableAt tables;
        uint32_t        words[kFightWords];
        uint8_t         ends[20];
        combat::Facts   facts;
        const combat::FightSpell* spells;
        uint8_t         n_spells;
        // COMSPR.DAX: the game's picture for each of Curse's numbers 0-15 (0-2
        // arrows, 3 axe, 4 flask, 5 spell, 6 lightning, 7 rock, 8 sling stone, 9
        // sparkles, 10 burst; all 0: Curse's), its marks
        uint8_t         comspr[16] = {};
        combat::Comspr  marks = {};
        // Darkness's Kalistes: its six weapons' names and "+4" (R14; shown in
        // the panel's weapon rows at each blow - read when shown, facts L7)
        uint32_t        kalistes_words[7] = {};
        // Gateway's maze fights (Ascore's arena, its script word 0x4D01 = 1):
        // "All enemies destroyed. (more)", "Continue through the (more)",
        // "maze off any map edge. (more)" (GAME.OVR 0x4A536 on - shown by its
        // fighter-down routine 0x4A87F) and "No enemies remain here." (0x3C033)
        uint32_t        maze_words[4] = {};
    } fight;

    // The script machine's own words (GAME.OVR), in ecl::ScriptWord's order
    uint32_t script_words[ecl::kScriptWords];

    // Random treasure (TREASURE 0x80 + n): the rules' numbers, and where the
    // program keeps its rows of ready-made items (DS offset, 7 x 16 bytes)
    const treasure::Facts* random_items;
    uint16_t               random_rows;

    // The sound driver's tables and byte code (its segment in the program)
    sound::Layout sound;
    // Or the effects as digitised samples in a file of their own (Darkness)
    sound::Clips clips;

    // Locked doors (door_facts.md): "Bash", " Pick", " Knock", " Exit",
    // "Locked. " (GAME.OVR) and the Knock spell's number
    struct {
        uint32_t bash, pick, knock, exit, locked;
        uint8_t  knock_spell;
    } door;
    // The game won (PROGRAM 8; curse_finish_facts.md 1): the end texts
    // (GAME.OVR, the pages' lines one after another), the pictures (PIC
    // animations played once with pages 2 and 3, the picture drawn faded
    // with page 4, the head and body for page 5, the big picture for the
    // last page and its fireworks), the fade's colour table (DS: the new
    // colour for each of 16), the area word that stops Begin and the
    // training mask word (everyone may train, free)
    struct {
        uint32_t text[24];
        uint8_t  page_lines[6];
        uint8_t  anim[2];
        uint8_t  fade_pic, head, body, bigpic;
        uint16_t fade_table;
        uint16_t begin_word, train_word;
    } won;

    // How an older program does things Curse does otherwise (Pool of
    // Radiance; poolrad_facts.md, screen_facts.md). All zero: as Curse.
    struct {
        // Frames are boxes drawn by code, not tables: block 202's tiles
        // for every corner / junction, the left and right sides, the top
        // and bottom (0: the frame tables)
        uint8_t box[3];
        uint8_t credits_stride;        // the credits' print calls (0: 32 bytes, with a background)
        // The 3D view's background: four flat bands (sky / a line / a band
        // / the floor; 43, 1, 2 and 42 rows) instead of sky, black line,
        // ground and the horizon picture; the line, band and floor colours
        bool    flat_view;
        uint8_t view_line, view_band, view_floor;
        uint8_t title_flash;           // the title's last picture: lightning on this colour (0: none)
        bool    unfinished;            // being built: its tests and Play Test under Dev Tools, no Play key
        bool    program_words;         // some words are in the program, not GAME.OVR (marked text::kInProgram)
        bool    pool_files;            // Pool's character files (285-byte records, .CHA / .ITM / .SPC) and saves (no wall sets)
        bool    pool_rest_keys;        // the Rest menu's keys: R Y(days) H M I(+) D(-) E, not Curse's R D H M A S E
        uint16_t overland_map;         // DS: the overland map (44 a row) outdoor fights are made from (Pool; 0: none)
        uint8_t  overland_area;        // the first of the three wilderness areas on it, 13 places each side by side
        // PROGRAM 8 (Pool; poolrad_combat_facts.md 8): FINAL<area>.DAX's
        // pictures and animations with the dragon's words (won.text, three
        // pages of won.page_lines), then the script goes on
        bool     final_end;
        // Alter -> Pics is "Monsters on/off  Portraits on/off  Exit" (Pool,
        // its ovr16 +1D02): the area word 0x4BFF's bit 1 = the monsters'
        // encounter pictures, bit 0 = the portrait on View Character
        // (Curse: Pics / Animation)
        bool     pics_portraits;
        // Secret (secret_facts.md 3): the frame tiles past 39 - block 202's
        // tiles 0-19 and 20 from this one are kept (0: 20); bars drawn by
        // code with these tiles (layout::Tables::bars; 0: none)
        uint8_t  tile_window = 0;
        uint8_t  bars[8] = {};
        // Secret's character files (439-byte records .SAV / .WHO, items .STF
        // of 67 bytes, effects .SFX) and saves (no script bytes)
        bool     secret_files = false;
        // PICTURE ids from here up are big pictures (BIGPIC; 0: Curse's 0x78 -
        // Secret's are blocks 112-119)
        uint8_t  bigpic_from = 0;
        // The treasure screen's picture (a PIC block; 0: none - the 3D view)
        uint8_t  treasure_pic = 0;
        // The camp's picture (a PIC block; 0: none - the 3D view stays)
        uint8_t  camp_pic = 0;
        // Appraise: gems and jewels worth Curse's divided by this (0: 1;
        // Secret 2 - secret_facts_2.md 17)
        uint8_t  appraise_div = 0;
        // The Dark Queen (DQK.EXE 0x4A03C's case table, round 10): its
        // 41-50 jewel 250 + random(1500), not Curse's halved 1250 (0: the
        // division's)
        uint16_t jewel41_span = 0;
        // Secret: its fight pictures already have dark grey where Curse's
        // have black (DUNGCOM's floor), so its fights don't swap colours
        // 0 and 8 (Curse's palette while fighting) and the field's empty
        // squares are dark grey (DOSBox)
        bool     fight_unswapped = false;
        // Gateway: in the icon editor colour 8 shows black, 0 stays black
        // (its palette then; its fights swap 0 and 8 as Curse's - DOSBox)
        bool     eight_black = false;
        // Gateway: in a fight its pictures (the field, the fighters) are
        // drawn with 0 and 8 swapped, the rest of the screen as it is
        bool     field_swap = false;
        // Death Knights: in a fight the fighters' pictures (CPIC, CBODY /
        // CHEAD) show their colour 8 black - drawn, not see-through (the
        // field's dark grey stays: DOSBox, the first fight - Tom, 2026-11-18)
        bool     icon_eight_black = false;
        // Pools of Darkness: its pictures are VGA blocks (picture.h; the EGA
        // colours of each on a 4-bit canvas - the original's EGA mode)
        bool     vga = false;
        // Darkness's character files (510-byte records .SAV / .PC, items
        // .THG of 63 bytes, effects .EFX) and saves (SAVGAMx.PTY: the game
        // block; POOL4.CFG's first folder) - darkness_facts.md 30-33
        bool     darkness_files = false;
        // The party menu's column (0: 2, the first letter white; Darkness 9,
        // all green - DOSBox)
        uint8_t  party_menu_col = 0;
        // Darkness's overland (byte 0x24 = 1): the regions' map pictures
        // (BIGPIC; a DS table of 5 by the region byte 0x3A - 0: none) and
        // the party's marker (a VGA block of this file)
        uint16_t dk_overland_pics = 0;
        const char* marker_file = nullptr;
        uint8_t  marker_block = 0;
        // Gateway to the Savage Frontier (gateway_facts.md): its pictures and
        // animations in its own format (picture.h: five bit planes, a colour
        // map), its frame tables' values from tile 20 (0: Curse's 30), and a
        // family's file without a number (PIC.DAX, 8X8D.DAX, WALLDEF.DAX,
        // BIGPIC.DAX) looked in when the area's hasn't the block
        bool     sf_pics = false;
        uint8_t  frame_base = 0;
        bool     common_files = false;
        uint8_t  party_menu_row = 0;       // the party menu's first row (0: 12; Gateway 15)
        // Gateway: wall sets' tile numbers per set, up to 210 tiles a set
        // (view3d::World::per_set)
        bool     per_set_walls = false;
        // Gateway's wilderness (gateway_facts.md 14): where area word 0x4BE6
        // is 0 the view is the region's map - each GEO square's plane-0 byte
        // a tile (0-209: LOAD PIECES' three 8X8D blocks, 70 each, no
        // WALLDEF), the window kept inside the map, the party an arrow (a
        // step's hours are its scripts' ECL CLOCK)
        bool     tile_wild = false;
        // The move mode's prompt before its Exit (GAME.OVR; 0: none)
        uint32_t move_prompt = 0;
        // Treasures of the Savage Frontier (treasures_facts.md; the Darkness
        // engine a year on): its BORD.DAX frame, the wall slots' own tiles
        // (op 0x42), its overland drawn in the view box (OVER.DAX), LUCK.DAX's
        // texts, Gateway's characters imported
        bool     tr = false;
        // PICTURE ids from this one on are PIC1A.DAX's (0: all in PIC<area>)
        uint8_t  pic_split = 0;
        // The title's picture shown in the 16-colour mode instead of
        // title_ega[0] (Treasures: block 5 for 4; 0: none)
        uint8_t  title_ega[2] = {};
        // The camp's picture is game byte 0x4F's when it's set (Treasures:
        // its scripts set 132 indoors - ov105+0x3149; else camp_pic)
        bool     camp_pic_byte = false;
        // The demo's ECL1 block (0: 0x52; Treasures 4 - its CONTROL "INTRO 1")
        uint8_t  demo_block = 0;
        // Treasures' camp words (GAME.OVR / the program, text::kInProgram):
        // the camp menu with Crown, "The party has acquired the...", the
        // crystals' names, the romance's "Accept Reject" and "HIS" / "HER"
        uint32_t tr_crown_menu = 0, tr_acquired = 0, tr_crystal[3] = {}, tr_accept = 0, tr_his = 0, tr_her = 0;
        // "The lucky paper of " / " reads:" (GAME.OVR)
        uint32_t tr_paper[2] = {};
        // Treasures' own items (GAME.OVR 0x2E15B: byte 0x3E 0x0F / 0x10 / 0x11):
        // "is already affected", "cannot go there", "is free to move",
        // "jumps", the effect 0x9F's "Is empowered"; that effect (+3 caster
        // levels - its caster routine 0x40DEF) and the held one a jump ends
        uint32_t tr_item_words[5] = {};
        uint8_t  tr_empower = 0, tr_held = 0;
        // "Battle in snow! Movement restricted." / "... rain! ..." (GAME.OVR)
        uint32_t tr_weather[2] = {};
        // Old age after a fight (Treasures ovl 0x62 +0x3F0, Darkness too): the races' greatest ages
        // (DS words by its race number), "is looking very old", "The strain
        // of this last battle has worn heavily on ", ".  ", "He", "She", " breathes
        // deeply ...", "Sadly, no party member witnesses ...", " weeps at the
        // loss ...", " The remaining party members ...", "'s body for valuables."
        uint16_t tr_max_age = 0;
        uint32_t tr_age_words[10] = {};
        // Secret's old age (GAME.OVR 0xB772, after a fight when someone aged -
        // its [0x7D44]): no table - each race's greatest age is the compare in
        // that routine (its races 1-6: GAME.OVR offsets of the cmp's on the
        // age, record 0x6E; "is looking very old" ten under); words as above
        uint32_t sv_old_age[6] = {};
        // Champions of Krynn (champions_facts.md): its characters (409-byte
        // records .SAV / .WHO, items .STF of 63 bytes, effects .SFX; races,
        // knight order, god, robe - party::from_krynn) and the three moons
        // on the frame's top bar (frame.top: its top row's tiles, the moons'
        // cells from their phases)
        bool     krynn = false;
        // A shop or temple opens over the script's words (Champions: its
        // "WHERE DO YOU WISH TO GO?" stays - DOSBox; back from Buy / Heal the
        // area is clear as the others')
        bool     shop_words_stay = false;
        // Champions' interpreter (GAME.OVR ovl 0x3E +0x11B5): a one-choice
        // menu whose choice is the first of these words shows the second
        // instead ("PRESS BUTTON OR RETURN TO CONTINUE." -> "PRESS
        // <ENTER>/<RETURN> TO CONTINUE"; GAME.OVR; 0: none)
        uint32_t press_words[2] = {};
        // Champions' View: the knight's order after the class (" of the
        // Crown", " of the Sword", " of the Rose"; GAME.OVR)
        uint32_t order_words[3] = {};
        // Champions' fights: a kender's "Yell " on the menu and what each
        // taunted one says ("wants to kill " + the kender's name; GAME.OVR)
        uint32_t yell_words[2] = {};
    // Champions: "explodes!", "is stunned" (a bozak's death), "loses his
    // weapon" (a baaz's) - GAME.OVR
    uint32_t burst_words[3] = {};
    // Champions: "dissolves into acid!" (a kapak's death), "The acid drains
    // away.." - GAME.OVR
    uint32_t acid_words[2] = {};
    // The Dark Queen's Aurak: "goes mad!", "rises in a new form", "immolates",
    // "gets zapped!", "explodes!" (combat QueenFx)
    uint32_t aurak_words[5] = {};
    // The Dark Queen's Black Pudding: "is Disolving %s's armor!", "Dissolves %s's armor!"
    uint32_t pudding_words[2] = {};
    // The Dark Queen's Gas Spore "explodes.", Enchanted Bozak / Sivak
    // "explodes", the spore's disease "dies from disease"
    uint32_t qdeath_words[3] = {};
    // The Dark Queen's "breathes %s" and its kinds (Fire, cold, acid, death, paralysis)
    uint32_t qbreath_words[6] = {};
    // Champions' Knight Change Classes (GAME.OVR): "Exit", "is petitioning to
    // become a", "sword", "rose", "Knight Of The ", " is too inexperienced.",
    // " does not qualify.", " may become a", "Knight Of The Sword", "Change
    // Exit", " is too inexperienced", "Knight Of The Rose"
    uint32_t knight_words[12] = {};
    // Dark Queen: Move's buttons "Undo Done" (a C string)
    uint32_t undo_done = 0;
    // Dark Queen: Inv's names - a far table of 40 (its file offset) - and
    // its "Empty!"
    uint32_t queen_inv = 0, inv_empty = 0;
    // Dark Queen: its import of a Death Knights character (DQK.EXE 0x33EC5 the record, 0x3497B the items,
    // 0x34858 the effects) puts some numbers through three far functions of its own - C switches - before
    // they are the Queen's: an item's name words, its spells, an effect number. File offsets of the code
    // window holding the three (lo..hi), its segment's base (CS:0 - the switches' tables are CS-relative)
    // and each function's CS offset; run in engine/x86 at the import
    QImport  q_import = {};
    // Death Knights of Krynn (deathknights_facts.md): Darkness's engine at its
    // EGA stage with Krynn's rules - its characters (216-byte records .GAM
    // with a 220-byte spell part .WIZ, items .JNK of 63 bytes, effects
    // .EFF; party::from_dkk), its saves (.PTY: Curse's memory as bytes, no
    // script), the scripts' memory at Curse's addresses a byte each
    // (ecl::OpSet::curse_bytes), its frame tables naming tiles directly
    // (layout::Tables::direct) with the three moons on the top row
    bool     dkk = false;
    // The Dark Queen of Krynn (queen_facts.md): its files are HLIB libraries
    // (.TLB pictures, .GLB data in DISK1-3 - hlib.h): the scripts ECL.GLB's
    // entries by id (stored as they are, no DAX prefix), the maps GEO.GLB's
    // (any size up to geo::kMaxSquares), its pictures VGA parts drawn
    // through their own EGA tables on the 16-colour boards; its program a
    // plain MZ (exepack Info::plain: offsets are DQK.EXE's own) with C
    // strings
    bool     hlib = false;
        // Dark Queen: its knights' orders' words (" of the Crown", " of the
        // Sword", " of the Rose": three C strings one after another; a file
        // offset)
        uint32_t queen_orders = 0;
        // View Character's menu prompt (Pool: "View:"; GAME.OVR - 0: none)
        uint32_t view_prompt = 0;
        // Pool: the buy list's heading ("Shop" at column 17, row 1; the goods
        // from row 4, opened a line down - GAME.OVR; 0: Curse's list)
        uint32_t shop_heading = 0;
        uint32_t loot_heading = 0;      // (Pool: the treasure's items list's, "Loot", as the shop's)
        // Pool: the party destroyed shows its own screen (GAME.OVR ovr6
        // +0x15B9): this title ("The END!", row 1, centred), the monsters'
        // rejoicing from row 5, column 2 (wrapped before column 38), "Press
        // any key to continue" in magenta; 0: Curse's (the text at row 3)
        uint32_t the_end = 0;
        // Pool: an NPC's View portrait tables (DS; heads [sex * 8 + d8] 16
        // bytes, then bodies [sex * 5 + d5] 10 each: cleric, fighter,
        // magic-user, thief - its ovr18 +0x1262); 0: none
        uint16_t npc_look = 0;
        // Death Knights: its Fireball at 15th level for a caster with this
        // effect (its caster routine GAME.OVR 0x34EFB, magic::set_fire15); 0: none
        uint8_t  fire15 = 0;
        // Gateway's own Fix (GAME.OVR 0x2158D - spells::fix_plan_gw, up to 4
        // rounds, the diseases cured): its "Nothing to fix" (GAME.OVR); 0: Curse's Fix
        uint32_t gw_fix = 0;
    } variant;
    // Pool's wilderness map (overland.h; null: none)
    const overland::Facts* overland;
    // The game's 8x8 font: block 201 of this file (nullptr: tiles_file's;
    // Secret keeps it in 8X8D5.DAX)
    const char* font_file = nullptr;
    // Words made of two (text::kJoined | index)
    const JoinedWord* joined = nullptr;
    uint8_t           n_joined = 0;
    // Secret's vault (secret_facts_2.md 24): its file in the save folder
    // (nullptr: no vault) and its menu's words ("View", " Take", " Pool Exit")
    struct {
        const char* file = nullptr;
        uint32_t    view = 0, take = 0, pool_exit = 0;
        // Darkness (facts_shops.md 5): the vault a save slot's (this name
        // with the slot letter; `file` the one in use while playing), 3 coin
        // counts (platinum gems jewelry) and 63-byte items (0: Secret's 7 /
        // its .STF items)
        const char* slot_file = nullptr;
        uint8_t     coins = 7, item_size = 0;
        // Gateway (gateway_facts.md 12; GAME.OVR overlay 0x4E7F): its menu's
        // six words one after another - "Deposit" " Withdraw" " Vault"
        // " Pool" " Share" " Exit" - the first's place (0: the menu above)
        uint32_t menu6 = 0;
    } vault;
    // Secret's version screen: the game's name (row 22) over the version
    // line (row 23), black on a green bar, and the menu's own prompt (its
    // spaces) on row 24 - program image strings (0: Curse's one line,
    // title_version as the menu's prompt)
    uint32_t title_name = 0, title_prompt = 0;
    // Miles AIL music (the Dark Queen; music_make.cpp): the program's song
    // tables (image offsets: `count` words each - a song's XMIDI file number
    // and its sequence in it), the name of its AdLib files' prefix ("ADDQ":
    // <prefix><file>.XMI) and the AdLib driver / timbre library's files
    struct MusicAil {
        uint32_t files = 0, seqs = 0, prefix = 0;
        uint8_t count = 0;
        const char* driver = nullptr;
        const char* timbres = nullptr;
        const char* dir = nullptr;   // the folder they're in
    } music_ail;
    // Electronic Arts' sound drivers (Champions; music_make.cpp): the title
    // tune - SOUND.DAX's song block played by the AdLib driver (MIDI.DAX
    // block: the sound type's + 1), ticked at the program's PIT divisor
    struct MusicEa {
        const char* driver_file = nullptr;
        uint8_t driver_block = 0;
        const char* song_file = nullptr;
        uint8_t song_block = 0;
        uint16_t pit = 0;
    } music_ea;
    // The Dark Queen's ending (its PROGRAM 1; play.cpp qf_*): the show's
    // steps, its picture library (anchored at 8, 8 as the big pictures)
    const ShowStep* finale = nullptr;
    int finale_steps = 0;
    const char* finale_file = nullptr;
    // The Dark Queen's second delay (DQK.EXE 0xD380: Delay(table[speed]) - 10 u16 ms by speed 0-9, image
    // offset; 0: none): its fights' "Casts a Spell", damage-from lines and the waiting 0xB14E lines
    uint32_t delay_table = 0;
    // Gateway's VGA mode: GAME.OVR's routine setting colours 16 and 17 once
    // (its first `mov dh, r`; then ch = g, cl = b, the same again for 17 -
    // gateway_vga_facts.md) - those two never come from a block (0: none)
    uint32_t sf_vga_fixed = 0;
    // ... and its fight under water's colour 8 (GAME.OVR: mov ax, 8 / push /
    // mov al, r / push / mov al, g / push / mov al, b - EGA mode's is blue)
    uint32_t sf_vga_water = 0;
};

// The game's program file name (to look for it), or nullptr if no
// release of that game is known yet.
const char* program_name(games::Game g);
// The game's first known release (nullptr: none) - its recorded effects'
// facts when the player's release isn't one the engine knows
const Profile* first(games::Game g);
// The arena's result words (kDuelLost ... kDuelistReceives, GAME.OVR's
// ovr6) of a game with duels; 0: none
uint32_t duel_word(const Profile& p, int word);

// View Character's menu beyond Items / Exit (the originals': Items Spells
// Trade Drop Heal Cure Exit - Secret: Deposit before Drop; coab's ovr020
// for the rules, the games' own words in GAME.OVR), in this order
enum ViewWord {
    kVwSpells, kVwTrade, kVwDeposit, kVwDrop, kVwHeal, kVwCure,       // "Spells " ... "Cure "
    kVwTradeTo, kVwCoinType, kVwHowMuch, kVwWillTrade, kVwWillDrop,   // "Trade to?", "Select type of coin " ...
    kVwHealWhom, kVwFeelsBetter, kVwUnaffected,                       // "Heal whom? ", " feels better", " is unaffected"
    kVwCureWhom, kVwNotDiseased, kVwCureAnyway, kVwIsCured,          // "Cure whom? ", "is not diseased", "cure anyway: ",
                                                                      // " is cured"
    kVwWillDeposit,                                                   // Secret's "will you deposit? " (its vault)
    kViewWords
};
struct ViewFacts {
    uint32_t words[kViewWords];
    // The paladin's heal (once a day: its effect) and cure of disease (the
    // record's 0x191 a week - its effect gives them back when it ends)
    uint8_t  paladin_heal, paladin_cure;
    // Darkness: the menu as one string ("Items Spells Trade Deposit Drop
    // Lay Cure Exit"), its words taken for Spells ... Cure (0: words[])
    uint32_t menu = 0;
    // Gateway: the coin question's own " Select" (after "Select type of
    // coin "; 0: the items' "Select")
    uint32_t coin_select = 0;
};
// The game's (all zero: none of it)
const ViewFacts& view_facts(games::Game g);

// A VGA game's colour cycling (darkness_facts.md 7 4.3; its VGA mode only):
// the program's table at DS `table` - 15 entries of up to 4 ranges (first
// entry, count, speed in 5/100 s), a byte each - and which entry a picture
// takes: the event pictures pic[i] (PIC ids) take entry i, the big pictures
// big .. big + bigs - 1 entries n_pic on (ov111+0x0, a test per picture)
struct CycleFacts {
    uint16_t table;
    uint8_t  pic[8];
    uint8_t  n_pic;
    uint8_t  big, bigs;
};
// The game's (nullptr: no cycling)
const CycleFacts* cycle_facts(games::Game g);

// Whether title step `step` is the one with the lightning (the last
// picture, when the profile has variant.title_flash)
bool title_flash_step(const Profile& p, int step);

// A game the engine plays (a release known and not still being built)
bool ready(games::Game g);

// The script buffer a game's scripts need (ecl::kCodeSize but Treasures')
uint32_t code_cap(games::Game g);

// The profile matching a program, or nullptr.
const Profile* find(games::Game g, uint32_t program_size, uint32_t image_size);
// The computer's spell choice of the game's original (rules round 20)
const combat::AiCast* ai_cast(games::Game g);
// Whether any release of the game has items the engine can fix (items::FlameFix)
bool has_item_fixes(games::Game g);

} // namespace profile
