// The engine's own settings, saved in LittleFS (/settings.bin).
#pragma once

#include <cstdint>
#include "engine/rules.h"

// Game sound (Tom, 2026-10-09): Tandy unless the player picks another. Off
// (3) only in older files: since 2026-10-24 Mute does it (read as Tandy,
// muted). The later games' own effects (Tom, 2026-10-24): Darkness /
// Gateway / Treasures = that game's ZOUNDS.DAX recordings for an older
// game's effects (a choice only with that game on the card; in those
// games themselves the only mode, their own)
enum SoundMode : uint8_t {
    kSoundUnset = 0, kSoundTandy = 1, kSoundPc = 2, kSoundOff = 3,
    kSoundDarkness = 4, kSoundGateway = 5, kSoundTreasures = 6,
};
constexpr uint8_t kDefaultVolume = 230, kMinVolume = 10;

struct Settings {
    uint8_t brightness = 200;     // backlight 0-255 (floor kMinBrightness)
    uint8_t scale_15x  = 0;       // 480x320 panels: show the game 1.5x (else 1:1)
    uint8_t flipped    = 0;       // screen turned 180 degrees
    uint8_t sound      = kSoundTandy;     // Tandy (the default; 0 in older files = Tandy too), PC speaker, Off
    uint8_t volume     = kDefaultVolume;  // game sound 0-255 (0 in older files: kDefaultVolume)
    uint8_t large_icons = 0;      // 320x240: the icon editor's big preview (Tom, v0.59.0; 480x320 always;
                                  // CYD_BIG_ICON_PREVIEW in app/features.h)
    uint8_t comforts_off = 0;     // the engine comforts the player switched off (kOff*; 0 = all on,
                                  // as older files read; Tom, 2026-10-11)
    uint8_t game_font = 0;        // the game's text: kFontGame (the default - Tom, 2026-10-11), kFontClear
                                  // (the engine's Clear font), kFontClearCaps (its capitals only), kFontDarkness (the player's Pools of Darkness one)
    uint8_t volume_muted = 0;     // muted (Tom, 2026-10-24): the Mute key (volume keeps its level), or
                                  // Volume's - down to 0% (volume then keeps 5%'s)
    uint8_t comforts_off2 = 0;    // more comforts switched off (kOff2*; 0 in older files = all on)
    uint8_t max_hp = 0;           // the Max Hit Points cheat (CYD_MAX_HP): off unless the player turns it on
    uint8_t left_hand = 0;        // the Play Test's keys for a left-handed player (Tom, 2026-11-06; 0 = Right
                                  // Hand, the default and older files'): a board setting, not in As Original
    uint8_t no_strip = 0;         // the 5.0" boards' Companion Strip switched off (Tom, 2026-11-10; 0 = on,
                                  // older files too): a board setting, not in As Original
    uint8_t music_off = 0;        // Music (Tom, 2026-11-14): the games' songs, rendered by the scan, off
                                  // (0 = on, the default and older files')
    uint8_t rules_off = 0;        // the AD&D 1E Rules switched off (rules::Adnd bits 0-7 - CYD_ADND_RULES,
                                  // Tom 2026-11-17; 0 = all on, the default and older files')
    // ---- the settings file's second layout (SET2, v0.209.0 - the menus by Tom, 2026-11-17);
    // a SET1 file fills the fields above, these keep their defaults
    uint8_t rules_off2 = 0;       // rules::Adnd bits 8-15 switched off
    uint8_t fixes_off[8] = {};    // the Game Fixes switched off one by one (bit = rules::Fix)
    uint8_t original = 0;         // Original Games on: everything above off, the player's own set kept below
    uint8_t saved_comforts_off = 0, saved_comforts_off2 = 0, saved_rules_off = 0, saved_rules_off2 = 0;
    uint8_t saved_fixes_off[8] = {};
    uint8_t saved_max_hp = 0, saved_game_font = 0, saved_large_icons = 0;
    uint8_t comforts_off3 = 0;    // more comforts switched off (kOff3*; 0 in older files = all on)
    uint8_t saved_comforts_off3 = 0;
    uint8_t no_race_limits = 0;   // the Disable Race Level Limits cheat (CYD_NO_RACE_LIMITS; Tom, 2026-11-21): off unless turned on
    uint8_t saved_no_race_limits = 0;
    uint8_t auto_identify = 0;    // the Auto-Identify cheat (CYD_AUTO_IDENTIFY; Tom, 2026-11-30): off unless turned on
    uint8_t saved_auto_identify = 0;
    uint8_t weak_enemies = 0;     // the Weak Enemies cheat (CYD_WEAK_ENEMIES; Tom, 2026-11-30): off unless turned on
    uint8_t saved_weak_enemies = 0;
    uint8_t stacked_ac = 0;       // the Stacked AC Bonuses cheat (CYD_STACKED_AC; Tom, 2026-11-30): off unless turned on
    uint8_t saved_stacked_ac = 0;
    uint8_t pool_classes = 0;     // Paladins and Rangers in Pool of Radiance (CYD_POOL_CLASSES; Tom, 2026-12-06): off unless turned on
    uint8_t saved_pool_classes = 0;
    // the Game Fixes past the 64th (rules::Fix 64 on - v0.276.0, Tom's PoolRad fixes of 2026-12-14): 0 in older
    // files = on (Original Games: off - settings_load)
    uint8_t fixes_off2[2] = {};
    uint8_t saved_fixes_off2[2] = {};
};

// The Volume key (Tom, 2026-10-24): 0-100% in 5% steps, kept in the 0-255
// volume byte - a step's byte is the nearest to its percentage, and the
// percentage shown the nearest step to the byte, so - then + comes back to
// the same byte (no drift). 0% = muted (volume_muted; the byte stays 5%'s;
// the Mute key leaves the byte as it was, so un-muting comes back to it).
inline int settings_volume_pct(const Settings& s)
{
    if (s.volume_muted) return 0;
    const int k = (s.volume * 20 + 127) / 255;          // nearest 5% step
    return (k < 1 ? 1 : k > 20 ? 20 : k) * 5;
}
inline void settings_set_volume_pct(Settings& s, int pct)
{
    if (pct > 100) pct = 100;
    const int k = pct <= 0 ? 1 : (pct + 2) / 5;
    s.volume = static_cast<uint8_t>((k * 255 + 10) / 20);
    s.volume_muted = pct <= 0;
}
// What the sound plays at (0 when muted)
inline uint8_t settings_sound_volume(const Settings& s) { return s.volume_muted ? 0 : s.volume; }

// comforts_off bits (app/features.h)
// game_font (CYD_CLEAR_FONT in app/features.h)
constexpr uint8_t kFontGame = 0, kFontClear = 1, kFontDarkness = 2, kFontClearCaps = 3;   // (the stored values)
constexpr uint8_t kOffGallery = 1, kOffBigIcon = 2, kOffDemoTap = 4, kOffJournal = 8, kOffMoreGuys = 16, kOffPortrait = 32,
                  kOffItemFixes = 64, kOffRolls = 128;
// (SET2 since v0.209.1: Tap to Stop Demo's and Journal Pop-Up's bits - their
// switches gone in v0.209.0 - are Coin Exchange's and Flasks of Oil's)
constexpr uint8_t kOffCoins = kOffDemoTap, kOffOil = kOffJournal;
// comforts_off2 bits (Tom, 2026-11-01): the camp's Fix in Pool (CYD_CAMP_FIX), the Cheats tab (CYD_CHEATS),
// the Companion panel's views (CYD_COMPANION_VIEWS), Quick Actions (CYD_QUICK_ACTIONS, Tom 2026-11-09)
constexpr uint8_t kOff2CampFix = 1, kOff2Cheats = 2, kOff2Companion = 4, kOff2Quick = 8,
                  kOff2ReadTime = 16,   // (Readable Messages, CYD_READ_TIME - Tom, 2026-11-10)
                  kOff2AutoJoin = 32,   // (Auto Join, CYD_AUTO_JOIN - Tom, 2026-11-16)
                  kOff2SaveInfo = 64,   // (Save Slot Info, CYD_SAVE_INFO - Tom, 2026-11-17)
                  kOff2KeepMem = 128;   // (Keep Memorizing, CYD_KEEP_MEMORIZING - a Settings key since v0.209.0)
// comforts_off3 bits
constexpr uint8_t kOff3AddInfo = 1,     // (Character Info on Add Character, CYD_ADD_INFO - Tom, 2026-11-18)
                  kOff3ThrownStr = 2,   // (Thrown Strength, CYD_THROWN_STRENGTH - Tom, 2026-11-27)
                  kOff3Bundles = 4,     // (Scroll Bundles, CYD_SCROLL_BUNDLES - Tom, 2026-11-28)
                  kOff3AreaPreview = 8, // (Spell Areas, CYD_AREA_PREVIEW - Tom, 2026-12-06)
                  kOff3CloudNear = 16;  // (Cloud Placement, CYD_CLOUD_NEAR - Tom, 2026-12-06)
// The AD&D 1E Rules' and the Game Fixes' switched-off sets, as one number
inline uint16_t settings_rules_off(const Settings& s) { return static_cast<uint16_t>(s.rules_off | s.rules_off2 << 8); }
inline void settings_set_rules_off(Settings& s, uint16_t v)
{
    s.rules_off = static_cast<uint8_t>(v);
    s.rules_off2 = static_cast<uint8_t>(v >> 8);
}
// (the first 64 fixes in fixes_off's 8 bytes, the next 16 in fixes_off2's 2 - saved: the saved_ pair)
inline rules::FixSet settings_fixes_off(const Settings& s, bool saved = false)
{
    const uint8_t* b = saved ? s.saved_fixes_off : s.fixes_off;
    const uint8_t* h = saved ? s.saved_fixes_off2 : s.fixes_off2;
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = v << 8 | b[i];
    return rules::FixSet::of(v, static_cast<uint64_t>(h[0] | h[1] << 8));
}
inline void settings_set_fixes_off(Settings& s, const rules::FixSet& f, bool saved = false)
{
    uint8_t* b = saved ? s.saved_fixes_off : s.fixes_off;
    uint8_t* h = saved ? s.saved_fixes_off2 : s.fixes_off2;
    uint64_t v = f.w[0];
    for (int i = 0; i < 8; ++i, v >>= 8) b[i] = static_cast<uint8_t>(v);
    h[0] = static_cast<uint8_t>(f.w[1]);
    h[1] = static_cast<uint8_t>(f.w[1] >> 8);
}


constexpr uint8_t kMinBrightness = 20;

Settings settings_load();
void settings_save(const Settings& s);
